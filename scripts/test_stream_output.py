#!/usr/bin/env python3
import argparse
import json
import os
import re
import shutil
import signal
import socket
import statistics
import subprocess
import sys
import tempfile
import threading
import time

PHASE = re.compile(r"STREAM-OUT-PHASE (\w+)")
VIDEO_LINE = re.compile(r"Video: (\w+).*?, (\d+)x(\d+)")
FPS_LINE = re.compile(r"([\d.]+) fps")

PALETTE = [
    (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0),
    (255, 0, 255), (0, 255, 255), (255, 255, 255), (0, 0, 0),
]
SCALE_W = 64
SCALE_H = 36


def free_port(kind):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM if kind == "udp" else socket.SOCK_STREAM)
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    sock.close()
    return port


BENIGN = ("Connection", "Immediate exit", "Input/output error", "Unexpected reply", "Broken pipe", "End of file")


def benign(line):
    return any(text in line for text in BENIGN)


DECODER_NOISE = ("error while decoding", "concealing", "decode_slice_header error", "no frame!", "Missing reference picture", "reference picture missing", "non-existing PPS", "co located POCs unavailable", "corrupt")


def decoder_noise(line):
    return any(text.lower() in line.lower() for text in DECODER_NOISE)


def unexpected(lines):
    return [line for line in lines if not benign(line) and not decoder_noise(line)]


def noise_count(lines):
    return len([line for line in lines if decoder_noise(line)])


def nearest_hue(pixel):
    best = 0
    best_distance = None
    for index, colour in enumerate(PALETTE):
        distance = sum((pixel[i] - colour[i]) ** 2 for i in range(3))
        if best_distance is None or distance < best_distance:
            best = index
            best_distance = distance
    return best


class Display:
    def __init__(self):
        self.number = None
        self.process = None
        for number in range(90, 140):
            if os.path.exists("/tmp/.X%d-lock" % number) or os.path.exists("/tmp/.X11-unix/X%d" % number):
                continue
            process = subprocess.Popen(["Xvfb", ":%d" % number, "-screen", "0", "1280x720x24", "-nolisten", "tcp"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            deadline = time.time() + 15
            while time.time() < deadline and process.poll() is None and not os.path.exists("/tmp/.X11-unix/X%d" % number):
                time.sleep(0.1)
            if process.poll() is None and os.path.exists("/tmp/.X11-unix/X%d" % number):
                self.number = number
                self.process = process
                return
            if process.poll() is None:
                process.kill()
                process.wait()
        raise RuntimeError("no virtual display could be started")

    def close(self):
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()


class Receiver:
    def __init__(self, ffmpeg, args, env):
        self.command = [ffmpeg, "-hide_banner", "-loglevel", "info", "-nostats", "-nostdin", "-fflags", "nobuffer", "-flags", "low_delay", "-probesize", "32768", "-analyzeduration", "0"] + args + ["-an", "-fps_mode", "passthrough", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (SCALE_W, SCALE_H), "pipe:1"]
        self.env = env
        self.frames = []
        self.errors = []
        self.info = {}
        self.process = subprocess.Popen(self.command, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.reader = threading.Thread(target=self.read_video, daemon=True)
        self.watcher = threading.Thread(target=self.read_log, daemon=True)
        self.reader.start()
        self.watcher.start()

    def read_video(self):
        size = SCALE_W * SCALE_H * 3
        centre = ((SCALE_H // 2) * SCALE_W + SCALE_W // 2) * 3
        stream = self.process.stdout
        while True:
            data = b""
            while len(data) < size:
                chunk = stream.read(size - len(data))
                if not chunk:
                    return
                data += chunk
            self.frames.append((time.time(), (data[centre], data[centre + 1], data[centre + 2])))

    def read_log(self):
        for raw in self.process.stderr:
            line = raw.decode("utf-8", errors="replace").rstrip()
            match = VIDEO_LINE.search(line)
            if match and "codec" not in self.info:
                self.info["codec"] = match.group(1)
                self.info["size"] = "%sx%s" % (match.group(2), match.group(3))
                fps = FPS_LINE.search(line)
                if fps:
                    self.info["fps"] = float(fps.group(1))
            lowered = line.lower()
            if "error" in lowered or "invalid" in lowered or "non-existing" in lowered or "corrupt" in lowered or "missing" in lowered:
                self.errors.append(line[:200])

    def alive(self):
        return self.process.poll() is None

    def freeze(self):
        os.kill(self.process.pid, signal.SIGSTOP)

    def thaw(self):
        os.kill(self.process.pid, signal.SIGCONT)

    def kill(self):
        if self.process.poll() is None:
            try:
                os.kill(self.process.pid, signal.SIGCONT)
            except OSError:
                pass
            self.process.kill()
            self.process.wait()
        self.reader.join(timeout=2)
        self.watcher.join(timeout=2)

    def count(self):
        return len(self.frames)


class RtspSink:
    def __init__(self, port, small_buffer=False):
        self.port = port
        self.small_buffer = small_buffer
        self.listener = None
        self.running = False
        self.thread = None
        self.lock = threading.Lock()
        self.session = None
        self.sessions = []
        self.paused = threading.Event()

    def start(self):
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        if self.small_buffer:
            listener.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        listener.bind(("127.0.0.1", self.port))
        listener.listen(4)
        listener.settimeout(0.3)
        self.listener = listener
        self.running = True
        self.thread = threading.Thread(target=self.accept, daemon=True)
        self.thread.start()

    def stop(self):
        self.running = False
        self.paused.clear()
        if self.listener is not None:
            self.listener.close()
            self.listener = None
        with self.lock:
            sessions = list(self.sessions)
        for item in sessions:
            item["drop"] = True
            try:
                item["socket"].close()
            except OSError:
                pass
        if self.thread is not None:
            self.thread.join(timeout=3)

    def accept(self):
        while self.running:
            try:
                client, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            item = {"socket": client, "sdp": "", "methods": [], "packets": 0, "bytes": 0, "idr": 0, "nal_types": {}, "payload_types": set(), "first_nal": None, "sequence_ok": True, "last_sequence": None, "recording": False, "drop": False, "frames": []}
            with self.lock:
                self.sessions.append(item)
                self.session = item
            threading.Thread(target=self.serve, args=(item,), daemon=True).start()

    def reply(self, client, cseq, headers=None):
        lines = ["RTSP/1.0 200 OK", "CSeq: " + cseq, "Server: nyrexvj-test"]
        for key, value in (headers or {}).items():
            lines.append(key + ": " + value)
        client.sendall(("\r\n".join(lines) + "\r\n\r\n").encode())

    def note_rtp(self, item, packet):
        if len(packet) < 13:
            return
        item["packets"] += 1
        item["bytes"] += len(packet)
        item["payload_types"].add(packet[1] & 0x7F)
        sequence = (packet[2] << 8) | packet[3]
        if item["last_sequence"] is not None and sequence != ((item["last_sequence"] + 1) & 0xFFFF):
            item["sequence_ok"] = False
        item["last_sequence"] = sequence
        nal = packet[12] & 0x1F
        if nal == 28 and len(packet) > 13:
            if packet[13] & 0x80:
                nal = packet[13] & 0x1F
            else:
                return
        elif nal == 24 and len(packet) > 15:
            nal = packet[15] & 0x1F
        item["nal_types"][nal] = item["nal_types"].get(nal, 0) + 1
        if item["first_nal"] is None:
            item["first_nal"] = nal
        if nal == 5:
            item["idr"] += 1

    def serve(self, item):
        client = item["socket"]
        client.settimeout(0.3)
        buffer = b""
        try:
            while self.running and not item["drop"]:
                while self.paused.is_set() and self.running and not item["drop"]:
                    time.sleep(0.05)
                try:
                    chunk = client.recv(4096)
                except socket.timeout:
                    continue
                if not chunk:
                    return
                buffer += chunk
                while buffer:
                    if buffer[0:1] == b"$":
                        if len(buffer) < 4:
                            break
                        length = (buffer[2] << 8) | buffer[3]
                        if len(buffer) < 4 + length:
                            break
                        if buffer[1] == 0:
                            self.note_rtp(item, buffer[4:4 + length])
                        buffer = buffer[4 + length:]
                        continue
                    end = buffer.find(b"\r\n\r\n")
                    if end < 0:
                        break
                    head = buffer[:end].decode("latin-1")
                    lines = head.split("\r\n")
                    method = lines[0].split(" ")[0]
                    headers = {}
                    for line in lines[1:]:
                        if ":" in line:
                            key, value = line.split(":", 1)
                            headers[key.strip().lower()] = value.strip()
                    length = int(headers.get("content-length", "0"))
                    if len(buffer) < end + 4 + length:
                        break
                    body = buffer[end + 4:end + 4 + length]
                    buffer = buffer[end + 4 + length:]
                    item["methods"].append(method)
                    cseq = headers.get("cseq", "0")
                    if method == "OPTIONS":
                        self.reply(client, cseq, {"Public": "OPTIONS, ANNOUNCE, SETUP, RECORD, TEARDOWN"})
                    elif method == "ANNOUNCE":
                        item["sdp"] = body.decode("latin-1")
                        self.reply(client, cseq)
                    elif method == "SETUP":
                        self.reply(client, cseq, {"Transport": "RTP/AVP/TCP;unicast;interleaved=0-1;mode=record", "Session": "4711"})
                    elif method == "RECORD":
                        item["recording"] = True
                        self.reply(client, cseq, {"Session": "4711"})
                    elif method == "TEARDOWN":
                        self.reply(client, cseq, {"Session": "4711"})
                        return
                    else:
                        self.reply(client, cseq)
        except OSError:
            return

    def current(self):
        with self.lock:
            return self.session

    def drop_current(self):
        item = self.current()
        if item is not None:
            item["drop"] = True
            try:
                item["socket"].shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                item["socket"].close()
            except OSError:
                pass


class Run:
    def __init__(self, binary, spec, out_json, env):
        self.out_json = out_json
        self.lines = []
        self.events = {}
        self.times = {}
        command = [binary, "--fresh", "--no-update-check", "--no-welcome", "--stream-out-selftest", spec, "--bench-out", out_json]
        self.process = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def event(self, name):
        if name not in self.events:
            self.events[name] = threading.Event()
        return self.events[name]

    def read(self):
        for line in self.process.stdout:
            self.lines.append(line.rstrip("\n"))
            match = PHASE.search(line)
            if match:
                name = match.group(1)
                self.times.setdefault(name, []).append(time.time())
                self.event(name).set()
        self.process.stdout.close()

    def wait_for(self, name, seconds):
        return self.event(name).wait(seconds)

    def clear(self, name):
        self.event(name).clear()

    def finish(self, seconds):
        try:
            self.process.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            print("the program did not end in time", flush=True)
            for line in self.lines[-25:]:
                print("    | " + line[:200], flush=True)
            self.process.kill()
            self.process.wait()
        self.reader.join(timeout=3)
        return self.process.returncode

    def kill(self):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()


def load_json(path):
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return None


class Context:
    def __init__(self, args):
        self.args = args
        self.work = args.work
        self.env = dict(os.environ)
        self.env["LIBGL_ALWAYS_SOFTWARE"] = "1"
        if not self.env.get("NYREXVJ_DATA_DIR"):
            data = os.path.join(self.work, "data")
            os.makedirs(data, exist_ok=True)
            self.env["NYREXVJ_DATA_DIR"] = data
        self.display = None
        if not self.env.get("DISPLAY"):
            self.display = Display()
            self.env["DISPLAY"] = ":%d" % self.display.number
        self.results = []

    def close(self):
        if self.display is not None:
            self.display.close()

    def record(self, name, passed, details):
        self.results.append({"scenario": name, "passed": bool(passed), **details})
        print("%-22s %s" % (name, "passed" if passed else "FAILED"), flush=True)
        for key, value in details.items():
            if key != "problems":
                print("    %s: %s" % (key, value), flush=True)
        for problem in details.get("problems", []):
            print("    problem: %s" % problem, flush=True)

    def receiver(self, kind, port, path="live"):
        if kind == "srt_listen":
            arguments = ["-i", "srt://127.0.0.1:%d?mode=listener&latency=120000" % port]
        elif kind == "srt_call":
            arguments = ["-i", "srt://127.0.0.1:%d?mode=caller&latency=120000" % port]
        elif kind == "rtsp_listen":
            arguments = ["-rtsp_flags", "listen", "-listen_timeout", "120", "-rtsp_transport", "tcp", "-i", "rtsp://127.0.0.1:%d/%s" % (port, path)]
        else:
            raise ValueError(kind)
        return Receiver(self.args.ffmpeg, arguments, self.env)

    def receiver_when_listening(self, kind, port, tries=40):
        for _ in range(tries):
            receiver = self.receiver(kind, port)
            time.sleep(0.8)
            if receiver.alive():
                return receiver
            receiver.kill()
            time.sleep(0.3)
        return None


def run_scenario(ctx, name, spec, receiver_kind, port, mid, need_frames=20, expect_codec="h264", size="640x360", receiver_first=True):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    receivers = []
    run = None
    try:
        if receiver_first:
            first = ctx.receiver(receiver_kind, port)
            receivers.append(first)
            time.sleep(1.0)
        run = Run(ctx.args.binary, spec, out_json, ctx.env)
        if not receiver_first:
            if not run.wait_for("started", 60):
                problems.append("the program did not start")
            first = ctx.receiver_when_listening(receiver_kind, port)
            if first is None:
                problems.append("the receiver could not connect")
            else:
                receivers.append(first)
        mid_result = mid(run, receivers, problems) if mid is not None and not problems else None
        code = run.finish(200)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        for item in receivers:
            item.kill()
        if run is not None:
            run.kill()
    report = load_json(out_json)
    if report is None:
        problems.append("no result file")
        details["problems"] = problems
        ctx.record(name, False, details)
        return None
    output = report.get("output", {})
    first = receivers[0] if receivers else None
    if first is not None:
        if first.info.get("codec") != expect_codec:
            problems.append("codec %s" % first.info.get("codec"))
        if first.info.get("size") != size:
            problems.append("size %s" % first.info.get("size"))
        encoded = report.get("output", {}).get("framesEncoded", 0)
        if first.count() < need_frames:
            problems.append("only %d pictures arrived of %s handed to the encoder" % (first.count(), encoded))
        bad = unexpected(first.errors)
        if bad and mid is None:
            problems.append("receiver reported: %s" % bad[0])
    if not report.get("passed"):
        problems.append("the program reported a failure: %s %s" % (output.get("error"), output.get("lastError")))
    details.update({
        "role": report.get("role"),
        "encoder": output.get("encoder"),
        "connectSeconds": round(report.get("firstConnectSeconds", -1.0), 2),
        "framesEncoded": output.get("framesEncoded"),
        "receivedPictures": first.count() if first is not None else 0,
        "receiverCodec": first.info.get("codec") if first is not None else None,
        "receiverSize": first.info.get("size") if first is not None else None,
        "queueMax": output.get("queueMax"),
        "stopSeconds": round(report.get("stopSeconds", 0.0), 2),
        "captureMsMax": round(output.get("captureMsMax", 0.0), 2),
    })
    details["problems"] = problems
    details["_report"] = report
    details["_receivers"] = receivers
    details["_mid"] = mid_result
    return details


def finish_scenario(ctx, name, details):
    if details is None:
        return
    report = details.pop("_report")
    details.pop("_receivers")
    details.pop("_mid")
    ctx.record(name, not details["problems"], details)
    return report


def scenario_srt_caller(ctx):
    port = free_port("udp")
    spec = "balanced@srt://127.0.0.1:%d|seconds=6" % port
    details = run_scenario(ctx, "srt_caller", spec, "srt_listen", port, None)
    finish_scenario(ctx, "srt_caller", details)


def scenario_srt_listener(ctx):
    port = free_port("udp")
    spec = "balanced@srt://127.0.0.1:%d?mode=listener|seconds=6" % port
    details = run_scenario(ctx, "srt_listener", spec, "srt_call", port, None, receiver_first=False)
    finish_scenario(ctx, "srt_listener", details)


def scenario_rtsp(ctx):
    port = free_port("tcp")
    spec = "balanced@rtsp://127.0.0.1:%d/live|seconds=6" % port
    details = run_scenario(ctx, "rtsp_publisher", spec, "rtsp_listen", port, None)
    finish_scenario(ctx, "rtsp_publisher", details)


def reconnect_case(ctx, name, listen_kind, call_kind, url_template, receiver_first, port_kind):
    port = free_port(port_kind)
    spec = ("balanced@" + url_template + "|seconds=5|reconnect=1|limit=150") % port
    holder = {}

    def mid(run, receivers, problems):
        if not run.wait_for("connected", 90):
            problems.append("the output never connected")
            return None
        time.sleep(2.5)
        first = receivers[0]
        before = first.count()
        killed = time.time()
        first.kill()
        run.clear("lost")
        if not run.wait_for("lost", 40):
            problems.append("the loss of the receiver was not reported")
            return None
        holder["lostSeconds"] = run.times["lost"][-1] - killed
        time.sleep(1.5)
        restarted = time.time()
        second = ctx.receiver_when_listening(call_kind, port)
        if second is None:
            problems.append("the second receiver could not connect")
            return None
        receivers.append(second)
        if not run.wait_for("reconnected", 60):
            problems.append("the output did not reconnect")
            return None
        holder["reconnectSeconds"] = run.times["reconnected"][-1] - restarted
        holder["firstBefore"] = before
        return holder

    details = run_scenario(ctx, name, spec, listen_kind if receiver_first else call_kind, port, mid, need_frames=8, receiver_first=receiver_first)
    if details is None:
        return
    report = details["_report"]
    receivers = details["_receivers"]
    problems = details["problems"]
    output = report.get("output", {})
    if output.get("reconnects", 0) < 1:
        problems.append("no reconnect was counted")
    if len(receivers) >= 2:
        second = receivers[1]
        if second.count() < 10:
            problems.append("the second receiver got only %d pictures" % second.count())
        if second.info.get("codec") != "h264":
            problems.append("the second receiver did not recognise h264: %s" % second.info.get("codec"))
        bad = unexpected(second.errors)
        details["receiverDecoderMessages"] = noise_count(second.errors)
        if bad:
            problems.append("the second receiver reported: %s" % bad[0])
    mid_result = details["_mid"] or {}
    details["lostSeconds"] = round(mid_result.get("lostSeconds", -1.0), 2)
    details["reconnectSeconds"] = round(mid_result.get("reconnectSeconds", -1.0), 2)
    details["reconnects"] = output.get("reconnects")
    details["connectAttempts"] = output.get("connectAttempts")
    details["framesAway"] = output.get("framesAway")
    windows = report.get("windows", {})
    away = [windows[key] for key in windows if key not in ("connected",)]
    details["captureMsMaxAway"] = round(max([item["captureMs"]["max"] for item in away] or [0.0]), 2)
    finish_scenario(ctx, name, details)


def scenario_reconnect_srt_caller(ctx):
    reconnect_case(ctx, "reconnect_srt_caller", "srt_listen", "srt_listen", "srt://127.0.0.1:%d", True, "udp")


def scenario_reconnect_srt_listener(ctx):
    reconnect_case(ctx, "reconnect_srt_listener", "srt_call", "srt_call", "srt://127.0.0.1:%d?mode=listener", False, "udp")


def scenario_reconnect_rtsp(ctx):
    reconnect_case(ctx, "reconnect_rtsp", "rtsp_listen", "rtsp_listen", "rtsp://127.0.0.1:%d/live", True, "tcp")


def stall_case(ctx, name, receiver_kind, url_template, port_kind, size, quality_spec):
    port = free_port(port_kind)
    spec = ("balanced@" + url_template + "|seconds=4|reconnect=1|limit=150|size=" + size + "|" + quality_spec) % port
    holder = {}

    def mid(run, receivers, problems):
        if not run.wait_for("connected", 90):
            problems.append("the output never connected")
            return None
        time.sleep(2.0)
        first = receivers[0]
        first.freeze()
        frozen = time.time()
        run.clear("lost")
        if not run.wait_for("lost", 60):
            first.thaw()
            problems.append("a receiver that stands still was not detected")
            return None
        holder["lostSeconds"] = run.times["lost"][-1] - frozen
        first.thaw()
        first.kill()
        time.sleep(1.0)
        second = ctx.receiver_when_listening(receiver_kind, port)
        if second is None:
            problems.append("a new receiver could not connect")
            return None
        receivers.append(second)
        if not run.wait_for("reconnected", 60):
            problems.append("the output did not come back after the stall")
        return holder

    details = run_scenario(ctx, name, spec, receiver_kind, port, mid, need_frames=0, size=size)
    if details is None:
        return
    report = details["_report"]
    problems = details["problems"]
    output = report.get("output", {})
    mid_result = details["_mid"] or {}
    windows = report.get("windows", {})
    baseline = report.get("baselineFrameMs", {})
    worst_capture = max([item["captureMs"]["max"] for item in windows.values()] or [0.0])
    worst_frame_p99 = max([item["frameMs"]["p99"] for item in windows.values()] or [0.0])
    queue_limit = {"low": 3, "balanced": 6, "smooth": 10}["balanced"]
    if output.get("queueMax", 0) > queue_limit:
        problems.append("the queue grew to %s, limit %s" % (output.get("queueMax"), queue_limit))
    if worst_capture > 150.0:
        problems.append("a capture call took %.1f ms while the receiver stood still" % worst_capture)
    if output.get("poolBytes", 0) > 300 * 1024 * 1024:
        problems.append("the picture memory is not bounded: %s" % output.get("poolBytes"))
    details["lostSeconds"] = round(mid_result.get("lostSeconds", -1.0), 2)
    details["sendTimeouts"] = output.get("sendTimeouts")
    details["framesStale"] = output.get("framesStale")
    details["framesAway"] = output.get("framesAway")
    details["poolMB"] = round(output.get("poolBytes", 0) / 1048576.0, 1)
    details["baselineFrameMsP99"] = round(baseline.get("p99", 0.0), 2)
    details["worstFrameMsP99"] = round(worst_frame_p99, 2)
    details["worstCaptureMs"] = round(worst_capture, 2)
    details["lastError"] = output.get("lastError")
    finish_scenario(ctx, name, details)


def scenario_stall_rtsp(ctx):
    name = "stall_rtsp_backpressure"
    port = free_port("tcp")
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    sink = RtspSink(port, small_buffer=True)
    sink.start()
    run = None
    holder = {}
    try:
        run = Run(ctx.args.binary, "balanced@rtsp://127.0.0.1:%d/live|size=1920x1080|quality=100|seconds=4|reconnect=1|limit=150" % port, out_json, ctx.env)
        if not run.wait_for("connected", 90):
            problems.append("the output never connected")
        else:
            time.sleep(2.5)
            first = sink.current()
            holder["packetsBeforeStall"] = first["packets"]
            holder["firstNal"] = first["first_nal"]
            holder["idrBefore"] = first["idr"]
            holder["sdpH264"] = "H264" in first["sdp"] and "packetization-mode=1" in first["sdp"]
            holder["methods"] = list(first["methods"])
            sink.paused.set()
            stalled = time.time()
            run.clear("lost")
            if not run.wait_for("lost", 60):
                problems.append("a receiver that stopped reading was not detected")
            else:
                holder["lostSeconds"] = run.times["lost"][-1] - stalled
                sink.paused.clear()
                sink.drop_current()
                time.sleep(1.0)
                if not run.wait_for("reconnected", 60):
                    problems.append("the output did not come back after the stall")
        code = run.finish(200)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        sink.paused.clear()
        sink.stop()
        if run is not None:
            run.kill()
    report = load_json(out_json)
    if report is None:
        problems.append("no result file")
        report = {}
    output = report.get("output", {})
    windows = report.get("windows", {})
    worst_capture = max([item["captureMs"]["max"] for item in windows.values()] or [0.0])
    with sink.lock:
        sessions = list(sink.sessions)
    if holder.get("packetsBeforeStall", 0) < 20:
        problems.append("the server received only %s packets before the stall" % holder.get("packetsBeforeStall"))
    if not holder.get("sdpH264"):
        problems.append("the announced description is not H.264 with packetization mode 1")
    if holder.get("methods", [])[:4] != ["OPTIONS", "ANNOUNCE", "SETUP", "RECORD"]:
        problems.append("unexpected request order %s" % holder.get("methods", [])[:4])
    if len(sessions) >= 2:
        second = sessions[1]
        if second["first_nal"] not in (5, 7, 8):
            problems.append("the first picture after the reconnect is not a key frame (nal %s)" % second["first_nal"])
        if second["packets"] < 20:
            problems.append("only %d packets after the reconnect" % second["packets"])
    else:
        problems.append("no second session was opened")
    for item in sessions:
        if 96 not in item["payload_types"] or len(item["payload_types"]) != 1:
            problems.append("unexpected payload types %s" % sorted(item["payload_types"]))
        if not item["sequence_ok"]:
            problems.append("the RTP sequence numbers are not continuous")
    queue_limit = 6
    if output.get("queueMax", 0) > queue_limit:
        problems.append("the queue grew to %s, limit %s" % (output.get("queueMax"), queue_limit))
    if worst_capture > 150.0:
        problems.append("a capture call took %.1f ms while the server stopped reading" % worst_capture)
    if output.get("sendTimeouts", 0) < 1:
        problems.append("the write timeout was never hit")
    if output.get("poolBytes", 0) > 300 * 1024 * 1024:
        problems.append("the picture memory is not bounded: %s" % output.get("poolBytes"))
    details.update({
        "lostSeconds": round(holder.get("lostSeconds", -1.0), 2),
        "writeTimeoutSeconds": 3.0,
        "sendTimeouts": output.get("sendTimeouts"),
        "queueMax": output.get("queueMax"),
        "framesStale": output.get("framesStale"),
        "framesAway": output.get("framesAway"),
        "poolMB": round(output.get("poolBytes", 0) / 1048576.0, 1),
        "worstCaptureMs": round(worst_capture, 2),
        "sessions": len(sessions),
        "packetsPerSession": [item["packets"] for item in sessions],
        "idrPerSession": [item["idr"] for item in sessions],
        "firstNalPerSession": [item["first_nal"] for item in sessions],
        "lastError": output.get("lastError"),
    })
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_stall_srt(ctx):
    stall_case(ctx, "stall_srt_frozen_receiver", "srt_listen", "srt://127.0.0.1:%d", "udp", "1280x720", "quality=100")


def latency_case(ctx, profile):
    name = "latency_" + profile
    port = free_port("udp")
    spec = "%s@srt://127.0.0.1:%d|seconds=10|markers=1|step=0.4|size=640x360|fps=30" % (profile, port)
    details = run_scenario(ctx, name, spec, "srt_listen", port, None, need_frames=30)
    if details is None:
        return None
    report = details["_report"]
    receivers = details["_receivers"]
    problems = details["problems"]
    markers = report.get("markers", [])
    latencies = []
    if receivers:
        previous = None
        for stamp, pixel in receivers[0].frames:
            hue = nearest_hue(pixel)
            if previous is not None and hue != previous:
                sent = [m["unix"] for m in markers if m["hue"] == hue and m["unix"] <= stamp]
                if sent:
                    latency = stamp - sent[-1]
                    if 0.0 < latency < 3.0:
                        latencies.append(latency * 1000.0)
            previous = hue
    if len(latencies) < 5:
        problems.append("only %d picture changes could be timed" % len(latencies))
    else:
        latencies.sort()
        details["latencyMsMedian"] = round(statistics.median(latencies), 0)
        details["latencyMsP95"] = round(latencies[min(len(latencies) - 1, int(len(latencies) * 0.95))], 0)
        details["latencyMsMin"] = round(latencies[0], 0)
        details["changesTimed"] = len(latencies)
    finish_scenario(ctx, name, details)
    return details.get("latencyMsMedian")


def scenario_latency(ctx):
    medians = {}
    for profile in ("low", "balanced", "smooth"):
        medians[profile] = latency_case(ctx, profile)
    problems = []
    if None in medians.values():
        problems.append("a latency run failed")
    else:
        if medians["low"] > medians["smooth"]:
            problems.append("the low latency profile is slower than the smooth profile")
        if medians["low"] > 1500:
            problems.append("low latency profile median %s ms" % medians["low"])
        if medians["smooth"] > 3000:
            problems.append("smooth profile median %s ms" % medians["smooth"])
    ctx.record("latency_summary", not problems, {"medians_ms": medians, "problems": problems})


def scenario_no_receiver(ctx):
    port = free_port("udp")
    out_json = os.path.join(ctx.work, "no_receiver.json")
    problems = []
    run = Run(ctx.args.binary, "balanced@srt://127.0.0.1:%d|noconnect=1|seconds=14" % port, out_json, ctx.env)
    code = run.finish(120)
    run.kill()
    report = load_json(out_json)
    details = {}
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        output = report.get("output", {})
        windows = report.get("windows", {})
        details["connectAttempts"] = output.get("connectAttempts")
        details["stopSeconds"] = round(report.get("stopSeconds", 0.0), 2)
        details["framesEncoded"] = output.get("framesEncoded")
        details["lastError"] = output.get("lastError")
        if output.get("framesEncoded", 0) != 0:
            problems.append("pictures were encoded although nobody was connected")
        if output.get("connectAttempts", 0) < 2:
            problems.append("no new attempts were made")
        worst = max([item["captureMs"]["max"] for item in windows.values()] or [0.0])
        details["worstCaptureMs"] = round(worst, 2)
        if worst > 150.0:
            problems.append("a capture call took %.1f ms while nobody was connected" % worst)
    details["problems"] = problems
    ctx.record("no_receiver_keeps_trying", not problems, details)


def scenario_reject(ctx):
    cases = [
        ("udp", "udp://239.1.1.1:5000"),
        ("http", "http://example.com/live"),
        ("rtsp_without_path", "rtsp://127.0.0.1:8554/"),
        ("rtsp_with_options", "rtsp://127.0.0.1:8554/live?x=1"),
        ("srt_without_port", "srt://127.0.0.1"),
        ("file", "file:///tmp/out.ts"),
    ]
    problems = []
    for label, url in cases:
        out_json = os.path.join(ctx.work, "reject_%s.json" % label)
        run = Run(ctx.args.binary, "%s|reject=1" % url, out_json, ctx.env)
        code = run.finish(60)
        run.kill()
        report = load_json(out_json)
        if code != 0 or report is None or report.get("accepted") is not False or not report.get("message"):
            problems.append("%s was not refused: exit %s" % (label, code))
    ctx.record("refused_addresses", not problems, {"cases": len(cases), "problems": problems})


def scenario_loopback(ctx):
    port = free_port("udp")
    out_send = os.path.join(ctx.work, "loop_send.json")
    out_receive = os.path.join(ctx.work, "loop_receive.json")
    problems = []
    details = {}
    receive_env = dict(ctx.env)
    receive = None
    send = None
    try:
        receive_command = [ctx.args.binary, "--fresh", "--no-update-check", "--no-welcome", "--stream-selftest", "once,balanced@srt://127.0.0.1:%d?mode=listener" % port, "--bench-out", out_receive]
        receive = subprocess.Popen(receive_command, env=receive_env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        lines = []
        threading.Thread(target=lambda: [lines.append(line) for line in receive.stdout], daemon=True).start()
        time.sleep(6.0)
        send = Run(ctx.args.binary, "balanced@srt://127.0.0.1:%d|seconds=12|markers=1|step=0|size=640x360" % port, out_send, ctx.env)
        code_send = send.finish(150)
        try:
            code_receive = receive.wait(timeout=120)
        except subprocess.TimeoutExpired:
            receive.kill()
            receive.wait()
            code_receive = -1
        if code_send != 0:
            problems.append("sender exit code %s" % code_send)
        if code_receive != 0:
            problems.append("receiver exit code %s" % code_receive)
    finally:
        if receive is not None and receive.poll() is None:
            receive.kill()
        if send is not None:
            send.kill()
    received = load_json(out_receive)
    sent = load_json(out_send)
    if received is None or sent is None:
        problems.append("a result file is missing")
    else:
        live = received.get("live", {})
        pixel = live.get("centerPixel")
        details["receiverState"] = live.get("state")
        details["receiverSize"] = live.get("size")
        details["receiverCodec"] = live.get("codec")
        details["receiverCenterPixel"] = pixel
        details["receiverPictures"] = live.get("uploaded")
        details["senderFrames"] = sent.get("output", {}).get("framesEncoded")
        if not live.get("live"):
            problems.append("the receiving NyrexVJ never showed a live picture")
        if pixel is None or not (pixel[0] >= 200 and pixel[1] <= 60 and pixel[2] <= 60):
            problems.append("the received picture is not red: %s" % pixel)
        if live.get("size") != "640x360":
            problems.append("received size %s" % live.get("size"))
    details["problems"] = problems
    ctx.record("loopback_nyrexvj", not problems, details)


SCENARIOS = {
    "reject": scenario_reject,
    "no_receiver": scenario_no_receiver,
    "srt_caller": scenario_srt_caller,
    "srt_listener": scenario_srt_listener,
    "rtsp": scenario_rtsp,
    "reconnect_srt_caller": scenario_reconnect_srt_caller,
    "reconnect_srt_listener": scenario_reconnect_srt_listener,
    "reconnect_rtsp": scenario_reconnect_rtsp,
    "stall_srt": scenario_stall_srt,
    "stall_rtsp": scenario_stall_rtsp,
    "latency": scenario_latency,
    "loopback": scenario_loopback,
}

DEFAULT = ["reject", "no_receiver", "srt_caller", "srt_listener", "rtsp", "reconnect_srt_caller", "reconnect_srt_listener", "reconnect_rtsp", "stall_srt", "stall_rtsp", "latency", "loopback"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default="build/NyrexVJ")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--scenario", action="append")
    parser.add_argument("--out")
    parser.add_argument("--work")
    args = parser.parse_args()
    if not os.path.exists(args.binary):
        print("the program was not found: %s" % args.binary, file=sys.stderr)
        return 2
    args.binary = os.path.abspath(args.binary)
    if shutil.which(args.ffmpeg) is None and not os.path.exists(args.ffmpeg):
        print("ffmpeg was not found: %s" % args.ffmpeg, file=sys.stderr)
        return 2
    cleanup = args.work is None
    args.work = args.work or tempfile.mkdtemp(prefix="nvj-streamout-")
    os.makedirs(args.work, exist_ok=True)
    ctx = Context(args)
    names = args.scenario or DEFAULT
    try:
        for name in names:
            if name not in SCENARIOS:
                print("unknown scenario %s" % name, file=sys.stderr)
                return 2
            SCENARIOS[name](ctx)
    finally:
        ctx.close()
        if cleanup:
            shutil.rmtree(args.work, ignore_errors=True)
    if args.out:
        with open(args.out, "w", encoding="utf-8") as handle:
            json.dump(ctx.results, handle, indent=2)
            handle.write("\n")
    failed = [item["scenario"] for item in ctx.results if not item["passed"]]
    print("%d of %d scenarios passed" % (len(ctx.results) - len(failed), len(ctx.results)), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
