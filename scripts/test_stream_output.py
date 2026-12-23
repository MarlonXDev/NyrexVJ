#!/usr/bin/env python3
import argparse
import array
import base64
import hashlib
import hmac
import json
import os
import re
import shutil
import math
import signal
import socket
import ssl
import statistics
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from rtmp_test_server import RtmpServer

PHASE = re.compile(r"STREAM-OUT-PHASE (\w+)")
VIDEO_LINE = re.compile(r"Video: (\w+).*?, (\d+)x(\d+)")
FPS_LINE = re.compile(r"([\d.]+) fps")

PALETTE = [
    (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0),
    (255, 0, 255), (0, 255, 255), (255, 255, 255), (0, 0, 0),
]
SCALE_W = 64
SCALE_H = 36
START_SECONDS = 240
RUN_SECONDS = 300


def free_port(kind):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM if kind == "udp" else socket.SOCK_STREAM)
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    sock.close()
    return port


FFMPEG_LINE = re.compile(r"^\[(?:srt|rtsp|tcp|rtmp|rtmps|tls) @ [^\]]*\] ")
LOG_STAMP = re.compile(r"^\[\s*([\d.]+)\]")


def md5_hex(text):
    return hashlib.md5(text.encode("latin-1"), usedforsecurity=False).hexdigest()


def digest_response(user, realm, password, method, uri, nonce, qop=None, nc=None, cnonce=None):
    ha1 = md5_hex("%s:%s:%s" % (user, realm, password))
    ha2 = md5_hex("%s:%s" % (method, uri))
    if qop:
        return md5_hex("%s:%s:%s:%s:%s:%s" % (ha1, nonce, nc, cnonce, qop, ha2))
    return md5_hex("%s:%s:%s" % (ha1, nonce, ha2))


def digest_vector_holds():
    return digest_response("Mufasa", "testrealm@host.com", "Circle Of Life", "GET", "/dir/index.html", "dcd98b7102dd2f0e8b11d0f600bfb0c093", "auth", "00000001", "0a4f113b") == "6629fae49393a05397450978507c4ef1"


def new_secret(prefix):
    return "%s-%s" % (prefix, os.urandom(5).hex())


class RtspAuth:
    REALM = "nyrexvj-test"

    def __init__(self, scheme, user, password, qop=False):
        self.scheme = scheme
        self.user = user
        self.password = password
        self.qop = qop
        self.nonce = os.urandom(16).hex()

    def challenge(self):
        if self.scheme == "basic":
            return 'Basic realm="%s"' % self.REALM
        text = 'Digest realm="%s", nonce="%s"' % (self.REALM, self.nonce)
        if self.qop:
            text += ', qop="auth"'
        return text

    def check(self, method, header):
        if not header:
            return "missing"
        name, _, value = header.partition(" ")
        if name.lower() != self.scheme:
            return "wrong"
        if self.scheme == "basic":
            try:
                given = base64.b64decode(value.strip(), validate=True)
            except ValueError:
                return "wrong"
            wanted = ("%s:%s" % (self.user, self.password)).encode("latin-1")
            return "ok" if hmac.compare_digest(given, wanted) else "wrong"
        fields = {}
        for key, quoted, bare in re.findall(r'(\w+)=(?:"([^"]*)"|([^,\s]*))', value):
            fields[key.lower()] = quoted if quoted else bare
        if fields.get("username") != self.user or fields.get("nonce") != self.nonce or fields.get("realm") != self.REALM:
            return "wrong"
        if self.qop != (fields.get("qop") == "auth"):
            return "wrong"
        expected = digest_response(self.user, self.REALM, self.password, method, fields.get("uri", ""), self.nonce, "auth" if self.qop else None, fields.get("nc"), fields.get("cnonce"))
        return "ok" if hmac.compare_digest(expected, fields.get("response", "")) else "wrong"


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
    def __init__(self, ffmpeg, args, env, quick=False):
        self.log = []
        self.command = [ffmpeg, "-hide_banner", "-loglevel", "info", "-nostats", "-nostdin"] + (["-fflags", "nobuffer"] if quick else []) + ["-flags", "low_delay", "-probesize", "32768", "-analyzeduration", "0"] + args + ["-an", "-fps_mode", "passthrough", "-enc_time_base", "-1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (SCALE_W, SCALE_H), "pipe:1"]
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
            if len(self.log) < 400:
                self.log.append(line)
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

    def wait_count(self, wanted, seconds):
        end = time.time() + seconds
        while time.time() < end and self.count() < wanted and self.alive():
            time.sleep(0.05)
        return self.count()

    def settle(self, seconds=15.0, quiet=2.5):
        end = time.time() + seconds
        seen = self.count()
        changed = time.time()
        while time.time() < end and self.alive() and time.time() - changed < quiet:
            time.sleep(0.05)
            if self.count() != seen:
                seen = self.count()
                changed = time.time()
        if not self.alive():
            self.reader.join(timeout=5)


class RtspSink:
    AUTH_METHODS = ("ANNOUNCE", "SETUP", "RECORD")

    def __init__(self, port, small_buffer=False, auth=None):
        self.port = port
        self.small_buffer = small_buffer
        self.auth = auth
        self.requests = []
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

    def outcomes(self):
        with self.lock:
            return list(self.requests)

    def reply(self, client, cseq, headers=None, status="200 OK"):
        lines = ["RTSP/1.0 " + status, "CSeq: " + cseq, "Server: nyrexvj-test"]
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
                    if self.auth is not None and method in self.AUTH_METHODS:
                        outcome = self.auth.check(method, headers.get("authorization"))
                        with self.lock:
                            self.requests.append((method, outcome))
                        if outcome != "ok":
                            self.reply(client, cseq, {"WWW-Authenticate": self.auth.challenge()}, status="401 Unauthorized")
                            continue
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
        self.srt_encryption = None

    def close(self):
        if self.display is not None:
            self.display.close()

    def skip(self, name, reason):
        self.results.append({"scenario": name, "passed": False, "skipped": True, "reason": reason})
        print("%-22s skipped (not run)" % name, flush=True)
        print("    reason: %s" % reason, flush=True)

    def record(self, name, passed, details):
        self.results.append({"scenario": name, "passed": bool(passed), **details})
        print("%-22s %s" % (name, "passed" if passed else "FAILED"), flush=True)
        for key, value in details.items():
            if key != "problems":
                print("    %s: %s" % (key, value), flush=True)
        for problem in details.get("problems", []):
            print("    problem: %s" % problem, flush=True)

    def receiver(self, kind, port, path="live", passphrase=None, quick=False):
        extra = "&passphrase=%s" % passphrase if passphrase else ""
        if kind == "srt_listen":
            arguments = ["-i", "srt://127.0.0.1:%d?mode=listener&latency=120000%s" % (port, extra)]
        elif kind == "srt_call":
            arguments = ["-i", "srt://127.0.0.1:%d?mode=caller&latency=120000%s" % (port, extra)]
        elif kind == "rtsp_listen":
            arguments = ["-rtsp_flags", "listen", "-listen_timeout", str(START_SECONDS), "-rtsp_transport", "tcp", "-i", "rtsp://127.0.0.1:%d/%s" % (port, path)]
        else:
            raise ValueError(kind)
        return Receiver(self.args.ffmpeg, arguments, self.env, quick)

    def receiver_when_listening(self, kind, port, seconds=90.0, passphrase=None):
        end = time.time() + seconds
        while time.time() < end:
            receiver = self.receiver(kind, port, passphrase=passphrase)
            if receiver.wait_count(1, min(30.0, end - time.time())) > 0:
                return receiver
            receiver.kill()
            time.sleep(0.3)
        return None


def lines_with(lines, secrets):
    return {secret: len([line for line in lines if secret in line]) for secret in secrets if any(secret in line for line in lines)}


def files_with(directory, secrets):
    hits = set()
    for root, _, names in os.walk(directory):
        for name in names:
            full = os.path.join(root, name)
            try:
                if os.path.getsize(full) > 4 * 1024 * 1024:
                    continue
                with open(full, "rb") as handle:
                    data = handle.read()
            except OSError:
                continue
            if any(secret.encode() in data for secret in secrets):
                hits.add(os.path.relpath(full, directory))
    return sorted(hits)


def scrub(line, secrets):
    for secret in secrets:
        line = line.replace(secret, "****")
    return line


def check_secrets(ctx, run, secrets, problems, details):
    if not secrets:
        return
    lines = list(run.lines)
    own = [line for line in lines if LOG_STAMP.match(line)]
    other = [line for line in lines if not LOG_STAMP.match(line)]
    own_hits = lines_with(own, secrets)
    file_hits = files_with(ctx.env["NYREXVJ_DATA_DIR"], secrets)
    details["secretInProgramLog"] = bool(own_hits)
    details["secretInLogFile"] = file_hits
    details["secretOnErrorOutput"] = sum(lines_with(other, secrets).values())
    if own_hits:
        problems.append("a secret is in the program's own log lines")
    if details["secretOnErrorOutput"]:
        problems.append("a secret is on the error output of the program, written by FFmpeg: %d lines" % details["secretOnErrorOutput"])
    if file_hits:
        problems.append("a secret is in a file of the data folder: %s" % ", ".join(file_hits))


def srt_encryption_available(ctx):
    if ctx.srt_encryption is not None:
        return ctx.srt_encryption
    port = free_port("udp")
    base = "srt://127.0.0.1:%d?latency=120000&passphrase=%s" % (port, new_secret("Probe"))
    sender = subprocess.Popen([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-re", "-f", "lavfi", "-i", "color=c=red:size=160x90:rate=25", "-t", "8", "-c:v", "mpeg2video", "-f", "mpegts", base + "&mode=listener"], env=ctx.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    works = False
    try:
        time.sleep(1.0)
        result = subprocess.run([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-i", base + "&mode=caller", "-frames:v", "3", "-f", "null", "-"], env=ctx.env, capture_output=True, timeout=25)
        works = result.returncode == 0
    except (OSError, subprocess.TimeoutExpired):
        works = False
    finally:
        if sender.poll() is None:
            sender.kill()
        sender.wait()
    ctx.srt_encryption = works
    return works


def run_scenario(ctx, name, spec, receiver_kind, port, mid, need_frames=20, expect_codec="h264", size="640x360", receiver_first=True, passphrase=None, secrets=(), quick=False):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    receivers = []
    run = None
    try:
        if receiver_first:
            first = ctx.receiver(receiver_kind, port, passphrase=passphrase, quick=quick)
            receivers.append(first)
            time.sleep(1.0)
        run = Run(ctx.args.binary, spec, out_json, ctx.env)
        if not receiver_first:
            if not run.wait_for("started", START_SECONDS):
                problems.append("the program did not start")
            first = ctx.receiver_when_listening(receiver_kind, port, passphrase=passphrase)
            if first is None:
                problems.append("the receiver could not connect")
            else:
                receivers.append(first)
        mid_result = mid(run, receivers, problems) if mid is not None and not problems else None
        code = run.finish(RUN_SECONDS)
        if code != 0:
            problems.append("exit code %s" % code)
        for item in receivers:
            item.settle()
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
        if first.count() < min(need_frames, max(4, encoded // 2)):
            problems.append("only %d pictures arrived of %s handed to the encoder" % (first.count(), encoded))
        bad = unexpected(first.errors)
        if bad and mid is None:
            problems.append("receiver reported: %s" % bad[0])
    if not report.get("passed"):
        problems.append("the program reported a failure: %s %s" % (output.get("error"), output.get("lastError")))
    if run is not None:
        check_secrets(ctx, run, secrets, problems, details)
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
    spec = ("balanced@" + url_template + "|seconds=8|reconnect=1|limit=280") % port
    holder = {}

    def mid(run, receivers, problems):
        if not run.wait_for("connected", START_SECONDS):
            problems.append("the output never connected")
            return None
        first = receivers[0]
        before = first.wait_count(10, 60)
        killed = time.time()
        first.kill()
        run.clear("lost")
        if not run.wait_for("lost", 60):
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
        if not run.wait_for("reconnected", 90):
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
        if second.count() < 5:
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


def capture_limit(report):
    return min(1500.0, max(150.0, 5.0 * report.get("baselineFrameMs", {}).get("p99", 0.0)))


def check_backlog(output, problems, details, limit=1.5):
    target = (output.get("targets") or [{}])[0]
    details["framesDropped"] = target.get("framesDropped")
    details["queueSecondsMax"] = round(target.get("queueSecondsMax", 0.0), 2)
    if target.get("queueSecondsMax", 0.0) > limit + 1.2:
        problems.append("the packets of %.1f s waited for the receiver, limit %.1f s" % (target.get("queueSecondsMax"), limit))


def stall_case(ctx, name, receiver_kind, url_template, port_kind, size, quality_spec):
    port = free_port(port_kind)
    spec = ("balanced@" + url_template + "|seconds=6|reconnect=1|limit=280|size=" + size + "|" + quality_spec) % port
    holder = {}

    def mid(run, receivers, problems):
        if not run.wait_for("connected", START_SECONDS):
            problems.append("the output never connected")
            return None
        first = receivers[0]
        if first.wait_count(5, 60) < 5:
            problems.append("only %d pictures arrived before the stall" % first.count())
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
        if not run.wait_for("reconnected", 90):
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
    if worst_capture > capture_limit(report):
        problems.append("a capture call took %.1f ms while the receiver stood still, limit %.1f ms" % (worst_capture, capture_limit(report)))
    if output.get("poolBytes", 0) > 300 * 1024 * 1024:
        problems.append("the picture memory is not bounded: %s" % output.get("poolBytes"))
    check_backlog(output, problems, details)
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
        run = Run(ctx.args.binary, "balanced@rtsp://127.0.0.1:%d/live|size=1920x1080|quality=100|seconds=6|reconnect=1|limit=280" % port, out_json, ctx.env)
        if not run.wait_for("connected", START_SECONDS):
            problems.append("the output never connected")
        else:
            time.sleep(2.5)
            first = sink.current()
            end = time.time() + 60.0
            while time.time() < end and (first["packets"] < 20 or first["idr"] < 1):
                time.sleep(0.1)
            holder["packetsBeforeStall"] = first["packets"]
            holder["firstNal"] = first["first_nal"]
            holder["idrBefore"] = first["idr"]
            holder["sdpH264"] = "H264" in first["sdp"] and "packetization-mode=1" in first["sdp"]
            holder["methods"] = list(first["methods"])
            sink.paused.set()
            stalled = time.time()
            run.clear("lost")
            if not run.wait_for("lost", 120):
                problems.append("a receiver that stopped reading was not detected")
            else:
                holder["lostSeconds"] = run.times["lost"][-1] - stalled
                sink.paused.clear()
                sink.drop_current()
                time.sleep(1.0)
                if not run.wait_for("reconnected", 90):
                    problems.append("the output did not come back after the stall")
        code = run.finish(RUN_SECONDS)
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
    if worst_capture > capture_limit(report):
        problems.append("a capture call took %.1f ms while the server stopped reading, limit %.1f ms" % (worst_capture, capture_limit(report)))
    if output.get("sendTimeouts", 0) < 1:
        problems.append("the write timeout was never hit")
    if output.get("poolBytes", 0) > 300 * 1024 * 1024:
        problems.append("the picture memory is not bounded: %s" % output.get("poolBytes"))
    check_backlog(output, problems, details)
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
    details = run_scenario(ctx, name, spec, "srt_listen", port, None, need_frames=12, quick=True)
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
    code = run.finish(RUN_SECONDS)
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
        if worst > capture_limit(report):
            problems.append("a capture call took %.1f ms while nobody was connected, limit %.1f ms" % (worst, capture_limit(report)))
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
        code = run.finish(START_SECONDS)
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
    lines = []
    try:
        send = Run(ctx.args.binary, "balanced@srt://127.0.0.1:%d|seconds=20|limit=200|markers=1|step=0|size=640x360" % port, out_send, ctx.env)
        if not send.wait_for("started", START_SECONDS):
            problems.append("the sender did not start")
        receive_command = [ctx.args.binary, "--fresh", "--no-update-check", "--no-welcome", "--stream-selftest", "once,balanced@srt://127.0.0.1:%d?mode=listener" % port, "--bench-out", out_receive]
        receive = subprocess.Popen(receive_command, env=receive_env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        threading.Thread(target=lambda: [lines.append(line.rstrip("\n")) for line in receive.stdout], daemon=True).start()
        code_send = send.finish(RUN_SECONDS)
        try:
            code_receive = receive.wait(timeout=RUN_SECONDS)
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
        details["receiverPassed"] = received.get("passed")
        details["receiverClipFound"] = received.get("clipFound")
        details["receiverFps"] = live.get("fps")
        details["receiverRoute"] = live.get("route")
        details["receiverSecondsToFirstPicture"] = live.get("secondsToFirstPicture")
        details["receiverLatencyMs"] = live.get("latencyMs")
        details["receiverJitterMs"] = live.get("jitterMs")
        details["receiverReleasedWhenUnused"] = received.get("releasedWhenUnused")
        details["receiverThreadsBefore"] = received.get("threadsBefore")
        details["receiverThreadsAfter"] = received.get("threadsAfter")
        output = sent.get("output", {})
        details["senderFrames"] = output.get("framesEncoded")
        details["senderPassed"] = sent.get("passed")
        details["senderEverConnected"] = sent.get("everConnected")
        details["senderFirstConnectSeconds"] = sent.get("firstConnectSeconds")
        details["senderStopReason"] = sent.get("stopReason")
        details["senderConnectAttempts"] = output.get("connectAttempts")
        details["senderReconnects"] = output.get("reconnects")
        details["senderBytes"] = output.get("bytes")
        details["senderLastError"] = output.get("lastError")
        if not live.get("live"):
            problems.append("the receiving NyrexVJ never showed a live picture")
        if pixel is None or not (pixel[0] >= 200 and pixel[1] <= 60 and pixel[2] <= 60):
            problems.append("the received picture is not red: %s" % pixel)
        if live.get("size") != "640x360":
            problems.append("received size %s" % live.get("size"))
        if received.get("passed") is False:
            explained = False
            if received.get("releasedWhenUnused") is False:
                problems.append("the receiver still held the live input after its layer was cleared (releasedWhenUnused is false)")
                explained = True
            before = received.get("threadsBefore")
            after = received.get("threadsAfter")
            if isinstance(before, int) and isinstance(after, int) and before >= 0 and after > before:
                problems.append("the receiver had more threads after the run than before (%d after, %d before)" % (after, before))
                explained = True
            if not explained and live.get("live") and pixel is not None and pixel[0] >= 200 and pixel[1] <= 60 and pixel[2] <= 60:
                problems.append("the receiver judged its own run as failed for a reason that the fields above do not show, see receiverOutputTail")
    if problems:
        details["receiverOutputTail"] = [line[:200] for line in lines[-30:]]
    details["problems"] = problems
    ctx.record("loopback_nyrexvj", not problems, details)


PATIENCE = 6.0


def check_refusal(report, problems, details, tries, patience=PATIENCE, shown=0.8):
    output = report.get("output", {})
    details["triedSeconds"] = round(report.get("triedSeconds", 0.0), 2)
    details["tries"] = tries
    if not patience <= report.get("triedSeconds", 0.0) <= patience + 30.0:
        problems.append("the output stopped after %.1f s of refusals instead of %.1f s" % (report.get("triedSeconds", 0.0), patience))
    if not 4 <= tries <= 12:
        problems.append("the output tried %s times" % tries)
    windows = report.get("windows", {})
    if windows.get("refused", {}).get("seconds", 0.0) < shown * patience:
        problems.append("the refusal was not shown the whole time: %s" % {key: round(item["seconds"], 1) for key, item in windows.items()})
    if output.get("framesEncoded", 0) != 0 and not report.get("everConnected"):
        problems.append("pictures were encoded although nobody was connected")


def noconnect_case(ctx, name, url, start_peer, stop_peer, secrets=(), peer_check=None, seconds=8, listener=False, refusal=False, extra=""):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    mode = "refusal=1|limit=60|patience=%g" % PATIENCE if refusal else "noconnect=1"
    run = Run(ctx.args.binary, "balanced@%s|%s|seconds=%d%s" % (url, mode, seconds, extra), out_json, ctx.env)
    try:
        start_peer()
        code = run.finish(RUN_SECONDS)
    finally:
        stop_peer()
        run.kill()
    report = load_json(out_json)
    if report is None:
        problems.append("no result file")
    else:
        output = report.get("output", {})
        details.update({
            "everConnected": report.get("everConnected"),
            "connectAttempts": output.get("connectAttempts"),
            "framesEncoded": output.get("framesEncoded"),
            "stopSeconds": round(report.get("stopSeconds", 0.0), 2),
            "lastError": output.get("lastError"),
        })
        if report.get("everConnected"):
            problems.append("the output connected although it must not")
        if output.get("framesEncoded", 0) != 0:
            problems.append("pictures were encoded although nobody was connected")
        if refusal:
            details["error"] = output.get("error")
            if not str(report.get("stopReason")).startswith("failed"):
                problems.append("the output did not stop by itself: %s" % report.get("stopReason"))
            if "refuse" not in str(output.get("error")):
                problems.append("the message does not say that the server refuses: %s" % output.get("error"))
            check_refusal(report, problems, details, output.get("connectAttempts", 0))
        elif report.get("stopReason") != "ran":
            problems.append("stop reason %s" % report.get("stopReason"))
        if report.get("stopSeconds", 99.0) >= 10.0:
            problems.append("stopping took %.1f s" % report.get("stopSeconds", 99.0))
        if listener:
            if code not in (0, 1):
                problems.append("exit code %s" % code)
        else:
            if code != 0:
                problems.append("exit code %s" % code)
            if output.get("connectAttempts", 0) < 2:
                problems.append("no new attempts were made")
    said = sorted({scrub(FFMPEG_LINE.sub("", line), secrets).split(" failed: ")[-1][:120] for line in list(run.lines) if FFMPEG_LINE.match(line)})
    details["ffmpegSaid"] = said
    check_secrets(ctx, run, secrets, problems, details)
    if peer_check is not None:
        peer_check(run, problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


class CallerLoop:
    def __init__(self, ctx, port, passphrase):
        self.ctx = ctx
        self.port = port
        self.passphrase = passphrase
        self.starts = 0
        self.pictures = 0
        self.log = []
        self.stopping = threading.Event()
        self.thread = threading.Thread(target=self.loop, daemon=True)

    def loop(self):
        while not self.stopping.is_set():
            receiver = self.ctx.receiver("srt_call", self.port, passphrase=self.passphrase)
            self.starts += 1
            until = time.time() + 2.0
            while time.time() < until and receiver.alive() and not self.stopping.is_set():
                time.sleep(0.1)
            self.pictures += receiver.count()
            self.log.extend(receiver.log)
            receiver.kill()

    def start(self):
        self.thread.start()

    def stop(self):
        self.stopping.set()
        if self.thread.is_alive():
            self.thread.join(timeout=10)


def srt_pass_case(ctx, name, role, passphrase_ok):
    if not srt_encryption_available(ctx):
        ctx.skip(name, "the ffmpeg of this run cannot make an encrypted SRT connection")
        return
    port = free_port("udp")
    good = new_secret("Good")
    given = good if passphrase_ok else new_secret("Bad")
    if role == "caller":
        url = "srt://127.0.0.1:%d?passphrase=%s" % (port, given)
        program_secret = given
        if passphrase_ok:
            details = run_scenario(ctx, name, "balanced@%s|seconds=6" % url, "srt_listen", port, None, passphrase=good, secrets=(program_secret,))
            finish_scenario(ctx, name, details)
            return
        holder = {}

        def start_peer():
            holder["receiver"] = ctx.receiver("srt_listen", port, passphrase=good)
            time.sleep(1.0)

        def stop_peer():
            if "receiver" in holder:
                holder["receiver"].kill()

        def peer_check(run, problems, details):
            receiver = holder["receiver"]
            details["receiverPictures"] = receiver.count()
            said = [line for line in receiver.log if "passphrase" in line.lower() or "BADSECRET" in line]
            details["receiverSaid"] = said[-1][-90:] if said else ""
            if receiver.count() != 0:
                problems.append("the receiver got %d pictures with a wrong passphrase" % receiver.count())
            if "refused at once" not in (details.get("lastError") or ""):
                problems.append("the last error does not say that the connection was refused: %s" % details.get("lastError"))

        noconnect_case(ctx, name, url, start_peer, stop_peer, secrets=(program_secret,), peer_check=peer_check, refusal=True)
        return
    url = "srt://127.0.0.1:%d?mode=listener&passphrase=%s" % (port, good)
    program_secret = good
    if passphrase_ok:
        details = run_scenario(ctx, name, "balanced@%s|seconds=6" % url, "srt_call", port, None, receiver_first=False, passphrase=given, secrets=(program_secret,))
        if details is not None and details["problems"]:
            said = [line for line in details["_receivers"][0].log if "BADSECRET" in line] if details["_receivers"] else []
            if said:
                details["problems"].append("the receiver rejected the key of the sender (BADSECRET) although both passphrases are the same: the SRT library of this ffmpeg and the one in the FFmpeg that the program loaded do not agree on the key exchange when the listener is the sender; two ffmpeg processes of these two builds show the same without NyrexVJ")
        finish_scenario(ctx, name, details)
        return
    loop = CallerLoop(ctx, port, given)

    def peer_check(run, problems, details):
        details["callerStarts"] = loop.starts
        details["callerPictures"] = loop.pictures
        if loop.starts < 3:
            problems.append("the caller tried only %d times" % loop.starts)
        if loop.pictures != 0:
            problems.append("the caller got %d pictures with a wrong passphrase" % loop.pictures)

    noconnect_case(ctx, name, url, loop.start, loop.stop, secrets=(program_secret,), peer_check=peer_check, listener=True)


def rtsp_publish_case(ctx, name, scheme, qop=False, credentials="right"):
    if scheme == "digest" and not digest_vector_holds():
        ctx.record(name, False, {"problems": ["the digest calculation of the test server does not match the RFC 2617 example"]})
        return
    port = free_port("tcp")
    user = "operator"
    password = new_secret("Pw")
    sink = RtspSink(port, auth=RtspAuth(scheme, user, password, qop))
    if credentials == "right":
        given = password
    elif credentials == "wrong":
        given = new_secret("Bad")
    else:
        given = None
    url = "rtsp://%s:%s@127.0.0.1:%d/live" % (user, given, port) if given else "rtsp://127.0.0.1:%d/live" % port
    secrets = (given,) if given else ()

    def peer_check(run, problems, details):
        outcomes = sink.outcomes()
        challenged = len([1 for _, outcome in outcomes if outcome != "ok"])
        accepted = sorted({method for method, outcome in outcomes if outcome == "ok"})
        answered_wrong = len([1 for _, outcome in outcomes if outcome == "wrong"])
        details["scheme"] = scheme + (" with qop" if qop else "")
        details["serverChallenges"] = challenged
        details["serverAccepted"] = accepted
        details["clientAnsweredWithWrongCredentials"] = answered_wrong
        if credentials == "right":
            if challenged < 1:
                problems.append("the server never answered 401, so the login was not exercised")
            if accepted != ["ANNOUNCE", "RECORD", "SETUP"]:
                problems.append("the server accepted %s" % accepted)
            session = sink.current()
            if session is None or session["packets"] < 20:
                problems.append("the server received only %s packets" % (session["packets"] if session else 0))
            else:
                details["packets"] = session["packets"]
        else:
            if accepted:
                problems.append("the server accepted %s" % accepted)
            if challenged < 2:
                problems.append("the server answered 401 only %d times" % challenged)
            if credentials == "wrong" and answered_wrong < 1:
                problems.append("the client never answered the challenge with the wrong credentials")
            if credentials == "missing" and answered_wrong != 0:
                problems.append("the client sent credentials that were not in the address")

    if credentials != "right":
        noconnect_case(ctx, name, url, sink.start, sink.stop, secrets=secrets, peer_check=peer_check, refusal=True)
        return
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    sink.start()
    run = Run(ctx.args.binary, "balanced@%s|seconds=5" % url, out_json, ctx.env)
    try:
        code = run.finish(RUN_SECONDS)
    finally:
        sink.stop()
        run.kill()
    report = load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        output = report.get("output", {})
        if not report.get("passed"):
            problems.append("the program reported a failure: %s %s" % (output.get("error"), output.get("lastError")))
        details["connectSeconds"] = round(report.get("firstConnectSeconds", -1.0), 2)
        details["framesEncoded"] = output.get("framesEncoded")
    check_secrets(ctx, run, secrets, problems, details)
    peer_check(run, problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_leak_output(ctx):
    port = free_port("udp")
    passphrase = new_secret("Leak")
    streamid = new_secret("Stream")
    url = "srt://127.0.0.1:%d?passphrase=%s&streamid=%s" % (port, passphrase, streamid)

    def probe(run, problems, details):
        seen = [line for line in list(run.lines) if line.startswith("[srt @")]
        details["ffmpegConnectionLines"] = len(seen)
        details["passphraseOnErrorOutput"] = len([line for line in seen if passphrase in line])
        details["streamidOnErrorOutput"] = len([line for line in seen if streamid in line])
        if not seen:
            problems.append("FFmpeg wrote no connection line, so nothing could be measured")
        if details["passphraseOnErrorOutput"] or details["streamidOnErrorOutput"]:
            problems.append("FFmpeg writes the passphrase or the streamid to the error output of the program")

    noconnect_case(ctx, "leak_srt_output", url, lambda: None, lambda: None, secrets=(passphrase, streamid), peer_check=probe, seconds=12)


def probe_file(ctx, path):
    tool = os.path.join(os.path.dirname(ctx.args.ffmpeg), "ffprobe") if os.path.dirname(ctx.args.ffmpeg) else "ffprobe"
    result = subprocess.run([tool, "-hide_banner", "-loglevel", "error", "-show_streams", "-show_packets", "-of", "json", path], env=ctx.env, capture_output=True, timeout=120)
    return json.loads(result.stdout or b"{}")


def tone_strength(samples, rate, hertz):
    step = 2.0 * math.pi * hertz / rate
    real = sum(value * math.cos(step * i) for i, value in enumerate(samples))
    imag = sum(value * math.sin(step * i) for i, value in enumerate(samples))
    return 2.0 * math.hypot(real, imag) / max(len(samples), 1)


def channel_tones(ctx, path):
    result = subprocess.run([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-i", path, "-ss", "1.5", "-t", "0.5", "-vn", "-f", "f32le", "-ar", "48000", "pipe:1"], env=ctx.env, capture_output=True, timeout=60)
    data = array.array("f")
    data.frombytes(result.stdout[:len(result.stdout) // 8 * 8])
    left = data[0::2]
    right = data[1::2]
    return {name: {hertz: round(tone_strength(side, 48000, hertz), 3) for hertz in (440, 660)} for name, side in (("left", left), ("right", right))}


def check_capture(ctx, path, problems, details, kbps, key_seconds, profile="High", color_range=None, sound=True):
    info = probe_file(ctx, path)
    video = next((item for item in info.get("streams", []) if item.get("codec_type") == "video"), None)
    audio = next((item for item in info.get("streams", []) if item.get("codec_type") == "audio"), None)
    if video is None:
        problems.append("the receiver has no video")
        return
    details["video"] = "%s %s %sx%s b-frames %s range %s" % (video.get("codec_name"), video.get("profile"), video.get("width"), video.get("height"), video.get("has_b_frames"), video.get("color_range"))
    if video.get("codec_name") != "h264" or video.get("profile") != profile:
        problems.append("the video is %s %s" % (video.get("codec_name"), video.get("profile")))
    if video.get("has_b_frames"):
        problems.append("the video has B-frames")
    if color_range and video.get("color_range") != color_range:
        problems.append("the colour range is %s" % video.get("color_range"))
    packets = [item for item in info.get("packets", []) if item.get("codec_type") == "video"]
    times = [float(item["pts_time"]) for item in packets]
    keys = [float(item["pts_time"]) for item in packets if "K" in item.get("flags", "")]
    size = sum(int(item["size"]) for item in packets)
    if len(times) < 20:
        problems.append("only %d pictures arrived" % len(times))
        return
    gaps = [b - a for a, b in zip(keys, keys[1:])]
    details["keyframeGaps"] = [round(gap, 2) for gap in gaps[:8]]
    if not packets[0].get("flags", "").startswith("K"):
        problems.append("the stream does not start with a key frame")
    slowest = max([b - a for a, b in zip(times, times[1:])] or [0.0])
    if not gaps or max(gaps) > key_seconds + slowest + 0.05:
        problems.append("the key frames are too far apart: %s" % gaps)
    details["videoKbps"] = round(size * 8 / 1000.0 / max(times[-1] - times[0], 0.1))
    if kbps and details["videoKbps"] > kbps * 1.3:
        problems.append("the bit rate %s is far above %s" % (details["videoKbps"], kbps))
    if not sound:
        return
    if audio is None:
        problems.append("the receiver has no sound")
        return
    details["audio"] = "%s %s Hz %s channels" % (audio.get("codec_name"), audio.get("sample_rate"), audio.get("channels"))
    if audio.get("codec_name") != "aac" or audio.get("sample_rate") != "48000" or audio.get("channels") != 2:
        problems.append("the sound is %s" % details["audio"])
    sound_times = [float(item["pts_time"]) for item in info.get("packets", []) if item.get("codec_type") == "audio"]
    if len(sound_times) < 20:
        problems.append("only %d sound packets arrived" % len(sound_times))
        return
    steps = [b - a for a, b in zip(sound_times, sound_times[1:])]
    details["soundStepMs"] = [round(min(steps) * 1000.0, 1), round(max(steps) * 1000.0, 1)]
    if min(steps) <= 0 or max(steps) > 0.05:
        problems.append("the sound has gaps: %s" % details["soundStepMs"])
    details["soundEndMinusVideoEndMs"] = round((sound_times[-1] - times[-1]) * 1000.0)
    if abs(sound_times[-1] - times[-1]) > 0.4:
        problems.append("sound and picture end %d ms apart" % details["soundEndMinusVideoEndMs"])
    tones = channel_tones(ctx, path)
    details["tones"] = tones
    if not (tones["left"][440] > 0.1 > 5 * tones["left"][660] and tones["right"][660] > 0.1 > 5 * tones["right"][440]):
        problems.append("the test tone is not in the right channels: %s" % tones)


def capture_case(ctx, name, listen_url, send_url, options, kbps, key_seconds, suffix, input_options=(), **checks):
    path = os.path.join(ctx.work, name + suffix)
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    receiver = subprocess.Popen([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-y", *input_options, "-i", listen_url, "-map", "0", "-c", "copy", path], env=ctx.env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    time.sleep(1.0)
    run = Run(ctx.args.binary, "balanced@%s|seconds=9|markers=1|%s" % (send_url, options), out_json, ctx.env)
    try:
        code = run.finish(RUN_SECONDS)
        try:
            _, said = receiver.communicate(timeout=15)
        except subprocess.TimeoutExpired:
            receiver.send_signal(signal.SIGINT)
            _, said = receiver.communicate(timeout=15)
    finally:
        run.kill()
        if receiver.poll() is None:
            receiver.kill()
            receiver.wait()
    report = load_json(out_json) or {}
    if code != 0 or not report.get("passed"):
        problems.append("the program reported a failure: exit %s, %s, %s" % (code, report.get("error"), report.get("output", {}).get("lastError")))
    if os.path.exists(path) and os.path.getsize(path) > 1000:
        check_capture(ctx, path, problems, details, kbps, key_seconds, **checks)
    else:
        problems.append("nothing was received: %s" % said.decode("utf-8", errors="replace")[-200:])
    details["framesEncoded"] = report.get("output", {}).get("framesEncoded")
    details["reportedKbps"] = [round(item["kbps"]) for item in report.get("output", {}).get("targets", [])]
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_rtmp(ctx):
    port = free_port("tcp")
    key = new_secret("Key")
    capture_case(ctx, "rtmp_vrchat_preset", "rtmp://127.0.0.1:%d/live/%s" % (port, key), "rtmp://127.0.0.1:%d/live" % port, "key=%s|service=vrchat|size=640x360|bitrate=1500|sound=tone" % key, 1500, 1.0, ".flv", input_options=("-listen", "1"), color_range="tv")


def scenario_srt_sound(ctx):
    port = free_port("udp")
    capture_case(ctx, "srt_sound_full_range", "srt://127.0.0.1:%d?mode=listener" % port, "srt://127.0.0.1:%d" % port, "service=twitch|size=640x360|bitrate=1200|sound=tone|range=full|h264=main", 1200, 2.0, ".ts", profile="Main", color_range="pc")


def scenario_rtsp_sound(ctx):
    port = free_port("tcp")
    capture_case(ctx, "rtsp_sound", "rtsp://127.0.0.1:%d/live" % port, "rtsp://127.0.0.1:%d/live" % port, "service=vrcdn|size=640x360|bitrate=1200|sound=tone", 1200, 1.0, ".mkv", input_options=("-rtsp_flags", "listen", "-listen_timeout", str(START_SECONDS), "-rtsp_transport", "tcp"))


def rtmp_wrong_key(ctx, name, mode):
    port = free_port("tcp")
    server = RtmpServer(port, key=new_secret("Right"), mode=mode)
    given = new_secret("Wrong")
    patience = 3.0 * PATIENCE if mode == "close" else PATIENCE
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    server.start()
    run = Run(ctx.args.binary, "balanced@rtmp://127.0.0.1:%d/live|key=%s|refusal=1|limit=90|patience=%g" % (port, given, patience), out_json, ctx.env)
    try:
        code = run.finish(RUN_SECONDS)
    finally:
        server.stop()
        run.kill()
    report = load_json(out_json) or {}
    output = report.get("output", {})
    details["error"] = output.get("error")
    if code != 0:
        problems.append("the output did not stop by itself: exit %s" % code)
    if "stream key" not in str(output.get("error")):
        problems.append("the message does not name the stream key: %s" % output.get("error"))
    check_refusal(report, problems, details, len(server.all()), patience, 0.1 if mode == "close" else 0.8)
    if any(session.accepted for session in server.all()):
        problems.append("the server accepted the wrong key")
    if mode != "refuse_app" and not all(session.key == given for session in server.all()):
        problems.append("the server got another key: %s" % [session.key for session in server.all()])
    check_secrets(ctx, run, (given,), problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_busy_server(ctx):
    name = "rtmp_busy_server"
    port = free_port("tcp")
    key = new_secret("Key")
    servers = [RtmpServer(port, key=key, mode="busy")]
    problems = []
    details = {}
    out_json = os.path.join(ctx.work, name + ".json")
    servers[0].start()
    run = Run(ctx.args.binary, "balanced@rtmp://127.0.0.1:%d/live|key=%s|seconds=4|reconnect=1|limit=200|patience=8|service=vrchat|size=640x360|bitrate=1200" % (port, key), out_json, ctx.env)
    tries = []
    code = None
    try:
        if not run.wait_for("started", START_SECONDS):
            problems.append("the program did not start")
        else:
            time.sleep(5.0)
            tries.append(len(servers[0].all()))
            servers[0].mode = "refuse"
            if not run.wait_for("connected", 30):
                problems.append("the output did not connect when the server let go of the old session")
            else:
                time.sleep(9.0)
                servers[0].stop()
                servers.append(RtmpServer(port, key=key, mode="busy"))
                servers[1].start()
                time.sleep(12.0)
                tries.append(len(servers[1].all()))
                servers[1].mode = "refuse"
        code = run.finish(RUN_SECONDS)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        for server in servers:
            server.stop()
        run.kill()
    report = load_json(out_json) or {}
    details["triesWhileBusy"] = tries
    details["stopReason"] = report.get("stopReason")
    details["reconnects"] = report.get("output", {}).get("reconnects")
    if len(tries) < 1 or tries[0] < 3:
        problems.append("the output did not go on trying: %s" % tries)
    live = [[session for session in server.all() if session.video] for server in servers]
    details["pictures"] = [len(sessions[-1].video) if sessions else 0 for sessions in live]
    if len(details["pictures"]) != 2 or min(details["pictures"]) < 5:
        problems.append("the server did not get the picture before and after its restart: %s" % details["pictures"])
    check_secrets(ctx, run, (key,), problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def stream_gaps(frames):
    steps = [(b[0] - a[0], b) for a, b in zip(frames, frames[1:])]
    return max([step for step, _ in steps] or [0.0])


def gap_limit(report):
    slowest = max([item["frameMs"]["max"] for item in report.get("windows", {}).values()] or [0.0])
    return 1.0 + 2.0 * slowest / 1000.0


def scenario_several_targets(ctx):
    name = "several_targets"
    port_a = free_port("tcp")
    port_b = free_port("tcp")
    port_c = free_port("tcp")
    key = new_secret("Key")
    steady = RtmpServer(port_a, key=key)
    dying = RtmpServer(port_b, key=key)
    sink = RtspSink(port_c)
    problems = []
    details = {}
    out_json = os.path.join(ctx.work, name + ".json")
    steady.start()
    dying.start()
    sink.start()
    spec = "balanced@rtmp://127.0.0.1:%d/live|key=%s|target=rtmp://127.0.0.1:%d/live^%s|target=rtsp://127.0.0.1:%d/live|target=rtmp://127.0.0.1:%d/live^%s|seconds=24|markers=1|service=vrchat|size=640x360|bitrate=1200|sound=tone" % (port_a, key, port_b, key, port_c, free_port("tcp"), key)
    run = Run(ctx.args.binary, spec, out_json, ctx.env)
    second = None
    try:
        if not run.wait_for("connected", START_SECONDS):
            problems.append("the output never connected")
        else:
            time.sleep(7.0)
            dying.stop()
            time.sleep(4.0)
            second = RtmpServer(port_b, key=key)
            second.start()
        code = run.finish(RUN_SECONDS)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        steady.stop()
        dying.stop()
        sink.stop()
        if second is not None:
            second.stop()
        run.kill()
    report = load_json(out_json) or {}
    output = report.get("output", {})
    encoded = output.get("framesEncoded", 0)
    details["framesEncoded"] = encoded
    details["targets"] = [{key_: item[key_] for key_ in ("slot", "link", "framesDropped", "reconnects", "connectAttempts")} | {"kbps": round(item["kbps"])} for item in output.get("targets", [])]
    first = steady.all()[0] if steady.all() else None
    again = second.all()[-1] if second is not None and second.all() else None
    rtsp = sink.current()
    if first is None or len(first.video) < max(20, encoded - 10) or len(first.audio) < 100:
        problems.append("the steady server got %s pictures of %d and %s pieces of sound" % (len(first.video) if first else 0, encoded, len(first.audio) if first else 0))
    else:
        details["steadyPictures"] = len(first.video)
        details["steadyLongestGapMs"] = round(stream_gaps(first.video) * 1000.0)
        if len(steady.all()) != 1:
            problems.append("the steady server was connected %d times" % len(steady.all()))
        if stream_gaps(first.video) > gap_limit(report):
            problems.append("the steady server waited %.1f s for a picture, limit %.1f s" % (stream_gaps(first.video), gap_limit(report)))
    if again is None or len(again.video) < 10:
        problems.append("the restarted server got only %d pictures" % (len(again.video) if again else 0))
    else:
        details["restartedPictures"] = len(again.video)
        if not again.video[0][2]:
            problems.append("the restarted server did not start with a key frame")
        if again.video[0][1] > 100:
            problems.append("the time of the restarted stream starts at %d ms" % again.video[0][1])
    if rtsp is None or rtsp["packets"] < 100 or rtsp["first_nal"] not in (5, 7, 8, 9):
        problems.append("the RTSP server got %s" % (rtsp and (rtsp["packets"], rtsp["first_nal"])))
    links = {item["slot"]: item for item in output.get("targets", [])}
    if links.get(0, {}).get("framesDropped", 1) != 0 or links.get(2, {}).get("framesDropped", 1) != 0:
        problems.append("a target that was never disturbed lost pictures")
    if links.get(1, {}).get("reconnects") != 1:
        problems.append("the killed target counted %s reconnects" % links.get(1, {}).get("reconnects"))
    if links.get(3, {}).get("link") not in ("retrying", "connecting"):
        problems.append("the target without a server is %s" % links.get(3, {}).get("link"))
    check_secrets(ctx, run, (key,), problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_slow_target(ctx):
    name = "slow_target"
    port_a = free_port("tcp")
    port_b = free_port("tcp")
    fast = RtmpServer(port_a, key="fast")
    slow = RtmpServer(port_b, key="slow", bytes_per_second=60000)
    problems = []
    details = {}
    out_json = os.path.join(ctx.work, name + ".json")
    fast.start()
    slow.start()
    run = Run(ctx.args.binary, "balanced@rtmp://127.0.0.1:%d/live|key=fast|target=rtmp://127.0.0.1:%d/live^slow|seconds=55|service=vrchat|size=1280x720|bitrate=8000|sound=tone" % (port_a, port_b), out_json, ctx.env)
    try:
        if run.wait_for("connected", START_SECONDS):
            time.sleep(40.0)
        slow.bytes_per_second = 0
        code = run.finish(RUN_SECONDS)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        fast.stop()
        slow.stop()
        run.kill()
    report = load_json(out_json) or {}
    links = {item["slot"]: item for item in report.get("output", {}).get("targets", [])}
    details["fast"] = {key: links.get(0, {}).get(key) for key in ("framesDropped", "reconnects", "queueSecondsMax")}
    details["slow"] = {key: links.get(1, {}).get(key) for key in ("framesDropped", "reconnects", "queueSecondsMax", "sendTimeouts")}
    quick = fast.all()[0] if fast.all() else None
    if quick is None or len(quick.video) < 100 or links.get(0, {}).get("framesDropped") != 0 or stream_gaps(quick.video) > gap_limit(report):
        problems.append("the fast target was disturbed: %s" % details["fast"])
    if links.get(1, {}).get("framesDropped", 0) < 10:
        problems.append("the slow target dropped nothing: %s" % details["slow"])
    if links.get(1, {}).get("queueSecondsMax", 99.0) > 2.0:
        problems.append("the queue of the slow target grew to %s s" % links.get(1, {}).get("queueSecondsMax"))
    resumed = 0
    broken = 0
    usual = max([250] + [after[1] - before[1] for before, after in zip(quick.video, quick.video[1:])]) if quick is not None else 250
    details["longestStepMs"] = usual
    for session in slow.all():
        for before, after in zip(session.video, session.video[1:]):
            if after[1] - before[1] > usual and after[2]:
                resumed += 1
            elif after[1] - before[1] > usual:
                broken += 1
    details["resumedAtKeyframe"] = resumed
    if broken or not resumed:
        problems.append("after a gap the slow target went on without a key frame %d times, with one %d times" % (broken, resumed))
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_rtmps(ctx):
    name = "rtmps_certificate"
    folder = os.path.join(ctx.work, "tls")
    os.makedirs(folder, exist_ok=True)
    cert = os.path.join(folder, "server.pem")
    private = os.path.join(folder, "server.key")
    made = subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-keyout", private, "-out", cert, "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost,IP:127.0.0.1"], capture_output=True)
    if made.returncode != 0:
        ctx.skip(name, "openssl could not make a certificate")
        return
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, private)
    problems = []
    details = {}
    for trusted in (True, False):
        port = free_port("tcp")
        key = new_secret("Key")
        server = RtmpServer(port, key=key, tls=context)
        server.start()
        env = dict(ctx.env)
        env.pop("SSL_CERT_FILE", None)
        if trusted:
            env["SSL_CERT_FILE"] = cert
        out_json = os.path.join(ctx.work, "%s_%s.json" % (name, trusted))
        mode = "seconds=6" if trusted else "noconnect=1|seconds=6"
        run = Run(ctx.args.binary, "balanced@rtmps://localhost:%d/live|key=%s|%s" % (port, key, mode), out_json, env)
        try:
            code = run.finish(RUN_SECONDS)
        finally:
            server.stop()
            run.kill()
        output = (load_json(out_json) or {}).get("output", {})
        sessions = server.all()
        label = "trusted" if trusted else "untrusted"
        details[label] = {"exit": code, "sessions": len(sessions), "tlsFailures": server.tls_failures, "lastError": output.get("lastError")}
        if trusted and (code != 0 or not sessions or len(sessions[0].video) < 20):
            problems.append("no stream over TLS with a certificate that is trusted")
        if not trusted and any(session.key for session in sessions):
            problems.append("the stream key was sent to a server without a trusted certificate")
        check_secrets(ctx, run, (key,), problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_aspect(ctx):
    name = "other_aspect"
    port = free_port("udp")
    path = os.path.join(ctx.work, name + ".ts")
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    receiver = subprocess.Popen([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-y", "-i", "srt://127.0.0.1:%d?mode=listener" % port, "-c", "copy", path], env=ctx.env)
    time.sleep(1.0)
    run = Run(ctx.args.binary, "balanced@srt://127.0.0.1:%d|seconds=5|markers=1|step=0|size=640x360|picture=360x640" % port, out_json, ctx.env)
    try:
        code = run.finish(RUN_SECONDS)
        try:
            receiver.wait(timeout=15)
        except subprocess.TimeoutExpired:
            receiver.send_signal(signal.SIGINT)
            receiver.wait(timeout=10)
    finally:
        run.kill()
        if receiver.poll() is None:
            receiver.kill()
    result = subprocess.run([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-i", path, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "pipe:1"], env=ctx.env, capture_output=True, timeout=60)
    picture = result.stdout
    if code != 0 or len(picture) < 640 * 360 * 3:
        problems.append("no picture arrived: exit %s" % code)
    else:
        row = [tuple(picture[(180 * 640 + x) * 3:(180 * 640 + x) * 3 + 3]) for x in range(640)]
        coloured = [x for x, pixel in enumerate(row) if pixel[0] > 128]
        details["coloured"] = [coloured[0], coloured[-1]] if coloured else []
        width = coloured[-1] - coloured[0] + 1 if coloured else 0
        if not 196 <= width <= 210 or abs((coloured[0] + coloured[-1]) / 2.0 - 319.5) > 3:
            problems.append("the picture is %d pixels wide instead of about 202 in the middle" % width)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_soak(ctx):
    name = "soak"
    seconds = ctx.args.soak_seconds
    ports = [free_port("tcp") for _ in range(2)]
    key = new_secret("Key")
    servers = [RtmpServer(port, key=key) for port in ports]
    problems = []
    details = {}
    out_json = os.path.join(ctx.work, name + ".json")
    for server in servers:
        server.start()
    run = Run(ctx.args.binary, "balanced@rtmp://127.0.0.1:%d/live|key=%s|target=rtmp://127.0.0.1:%d/live^%s|seconds=%d|limit=%d|service=vrchat|size=640x360|bitrate=1500|sound=tone" % (ports[0], key, ports[1], key, seconds, seconds + 120), out_json, ctx.env)
    memory = []
    restarts = 0
    try:
        run.wait_for("connected", START_SECONDS)
        end = time.time() + seconds - 20
        next_kill = time.time() + 60
        while time.time() < end and run.process.poll() is None:
            time.sleep(5)
            try:
                with open("/proc/%d/statm" % run.process.pid, "r", encoding="ascii") as handle:
                    memory.append(int(handle.read().split()[1]) * os.sysconf("SC_PAGE_SIZE") / 1048576.0)
            except OSError:
                pass
            if time.time() >= next_kill:
                next_kill = time.time() + 120
                servers[-1].stop()
                time.sleep(3)
                servers.append(RtmpServer(ports[1], key=key))
                servers[-1].start()
                restarts += 1
        code = run.finish(180)
        if code != 0:
            problems.append("exit code %s" % code)
    finally:
        for server in servers:
            server.stop()
        run.kill()
    output = (load_json(out_json) or {}).get("output", {})
    links = {item["slot"]: item for item in output.get("targets", [])}
    steady = servers[0].all()
    details["seconds"] = seconds
    details["restarts"] = restarts
    details["reconnects"] = links.get(1, {}).get("reconnects")
    details["steadyConnections"] = len(steady)
    if steady and steady[0].video and steady[0].audio:
        details["steadyPictures"] = len(steady[0].video)
        details["steadyLongestGapMs"] = round(stream_gaps(steady[0].video) * 1000.0)
        details["soundMinusPictureMsStart"] = steady[0].audio[0][1] - steady[0].video[0][1]
        details["soundMinusPictureMsEnd"] = steady[0].audio[-1][1] - steady[0].video[-1][1]
        if abs(details["soundMinusPictureMsEnd"]) > 400:
            problems.append("sound and picture drifted %d ms apart" % details["soundMinusPictureMsEnd"])
    else:
        problems.append("the steady server got nothing")
    if len(steady) != 1 or links.get(0, {}).get("reconnects") != 0:
        problems.append("the steady target was connected %d times" % len(steady))
    if links.get(1, {}).get("reconnects", 0) < restarts - 1:
        problems.append("only %s reconnects after %d restarts" % (links.get(1, {}).get("reconnects"), restarts))
    if len(memory) > 20:
        early = statistics.median(memory[5:15])
        late = statistics.median(memory[-10:])
        details["memoryMiB"] = [round(early), round(late)]
        if late - early > 80:
            problems.append("the memory grew from %d to %d MiB" % (early, late))
    details["problems"] = problems
    ctx.record(name, not problems, details)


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
    "srt_pass_caller": lambda ctx: srt_pass_case(ctx, "srt_pass_caller", "caller", True),
    "srt_pass_caller_wrong": lambda ctx: srt_pass_case(ctx, "srt_pass_caller_wrong", "caller", False),
    "srt_pass_listener": lambda ctx: srt_pass_case(ctx, "srt_pass_listener", "listener", True),
    "srt_pass_listener_wrong": lambda ctx: srt_pass_case(ctx, "srt_pass_listener_wrong", "listener", False),
    "rtsp_basic": lambda ctx: rtsp_publish_case(ctx, "rtsp_basic", "basic"),
    "rtsp_digest": lambda ctx: rtsp_publish_case(ctx, "rtsp_digest", "digest"),
    "rtsp_digest_qop": lambda ctx: rtsp_publish_case(ctx, "rtsp_digest_qop", "digest", qop=True),
    "rtsp_basic_wrong": lambda ctx: rtsp_publish_case(ctx, "rtsp_basic_wrong", "basic", credentials="wrong"),
    "rtsp_digest_wrong": lambda ctx: rtsp_publish_case(ctx, "rtsp_digest_wrong", "digest", credentials="wrong"),
    "rtsp_no_credentials": lambda ctx: rtsp_publish_case(ctx, "rtsp_no_credentials", "basic", credentials="missing"),
    "leak_srt_output": scenario_leak_output,
    "rtmp": scenario_rtmp,
    "srt_sound": scenario_srt_sound,
    "rtsp_sound": scenario_rtsp_sound,
    "rtmp_wrong_key": lambda ctx: rtmp_wrong_key(ctx, "rtmp_wrong_key", "refuse"),
    "rtmp_wrong_key_closed": lambda ctx: rtmp_wrong_key(ctx, "rtmp_wrong_key_closed", "close"),
    "rtmp_wrong_app": lambda ctx: rtmp_wrong_key(ctx, "rtmp_wrong_app", "refuse_app"),
    "rtmp_busy_server": scenario_busy_server,
    "rtmps": scenario_rtmps,
    "several_targets": scenario_several_targets,
    "slow_target": scenario_slow_target,
    "aspect": scenario_aspect,
    "soak": scenario_soak,
}

DEFAULT = ["reject", "no_receiver", "srt_caller", "srt_listener", "rtsp", "reconnect_srt_caller", "reconnect_srt_listener", "reconnect_rtsp", "stall_srt", "stall_rtsp", "latency", "loopback", "srt_pass_caller", "srt_pass_caller_wrong", "srt_pass_listener", "srt_pass_listener_wrong", "rtsp_basic", "rtsp_digest", "rtsp_digest_qop", "rtsp_basic_wrong", "rtsp_digest_wrong", "rtsp_no_credentials", "leak_srt_output", "rtmp", "srt_sound", "rtsp_sound", "rtmp_wrong_key", "rtmp_wrong_key_closed", "rtmp_busy_server", "rtmps", "several_targets", "slow_target", "aspect"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default="build/NyrexVJ")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--scenario", action="append")
    parser.add_argument("--out")
    parser.add_argument("--work")
    parser.add_argument("--soak-seconds", type=int, default=1800)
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
    skipped = [item["scenario"] for item in ctx.results if item.get("skipped")]
    ran = [item for item in ctx.results if not item.get("skipped")]
    failed = [item["scenario"] for item in ran if not item["passed"]]
    summary = "%d of %d scenarios passed" % (len(ran) - len(failed), len(ran))
    if skipped:
        summary += ", %d not run: %s" % (len(skipped), ", ".join(skipped))
    print(summary, flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
