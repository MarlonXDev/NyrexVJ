#!/usr/bin/env python3
import argparse
import base64
import hashlib
import hmac
import http.server
import json
import math
import os
import random
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

PHASE = re.compile(r"STREAM-PHASE (\w+)")


def free_port(kind):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM if kind == "udp" else socket.SOCK_STREAM)
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    sock.close()
    return port


class FfmpegSender:
    def __init__(self, ffmpeg, source, codec_args, url, env, log_path=None, loglevel="error"):
        self.command = [ffmpeg, "-hide_banner", "-loglevel", loglevel, "-re", "-f", "lavfi", "-i", source] + codec_args + ["-f", "mpegts", url]
        self.env = env
        self.log = open(log_path, "ab") if log_path else subprocess.DEVNULL
        self.wanted = False
        self.alive = True
        self.process = None
        self.starts = 0
        self.lock = threading.Lock()
        self.thread = threading.Thread(target=self.watch, daemon=True)
        self.thread.start()

    def watch(self):
        while self.alive:
            with self.lock:
                if self.wanted and (self.process is None or self.process.poll() is not None):
                    self.process = subprocess.Popen(self.command, env=self.env, stdout=subprocess.DEVNULL, stderr=self.log)
                    self.starts += 1
            time.sleep(0.25)

    def start(self):
        with self.lock:
            self.wanted = True

    def stop(self):
        with self.lock:
            self.wanted = False
            if self.process is not None and self.process.poll() is None:
                self.process.kill()
                self.process.wait()
            self.process = None

    def close(self):
        self.stop()
        self.alive = False
        self.thread.join(timeout=2)
        if self.log is not subprocess.DEVNULL:
            self.log.close()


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


def read_jpeg(data):
    pos = 2
    tables = {}
    width = height = 0
    sampling = None
    scan = None
    while pos < len(data):
        if data[pos] != 0xFF:
            pos += 1
            continue
        marker = data[pos + 1]
        if marker == 0xD8 or marker == 0x01 or 0xD0 <= marker <= 0xD7:
            pos += 2
            continue
        if marker == 0xD9:
            break
        length = struct.unpack(">H", data[pos + 2:pos + 4])[0]
        segment = data[pos + 4:pos + 2 + length]
        if marker == 0xDB:
            i = 0
            while i < len(segment):
                precision = segment[i] >> 4
                table_id = segment[i] & 15
                i += 1
                size = 128 if precision else 64
                tables[table_id] = segment[i:i + size]
                i += size
        elif marker == 0xC0:
            height, width = struct.unpack(">HH", segment[1:5])
            sampling = segment[7]
        elif marker == 0xDA:
            end = data.rfind(b"\xff\xd9")
            scan = data[pos + 2 + length:end]
            break
        pos += 2 + length
    kind = {0x21: 0, 0x22: 1}[sampling]
    return {"width": width, "height": height, "type": kind, "tables": tables[0] + tables.get(1, tables[0]), "scan": scan}


def jpeg_packets(frame, sequence, stamp, ssrc, mtu=1400):
    packets = []
    data = frame["scan"]
    offset = 0
    while offset < len(data):
        header = bytes([0]) + offset.to_bytes(3, "big") + bytes([frame["type"], 255, frame["width"] // 8, frame["height"] // 8])
        extra = b""
        if offset == 0:
            extra = struct.pack(">BBH", 0, 0, len(frame["tables"])) + frame["tables"]
        room = mtu - 12 - len(header) - len(extra)
        chunk = data[offset:offset + room]
        last = offset + len(chunk) >= len(data)
        rtp = struct.pack(">BBHII", 0x80, (0x80 if last else 0) | 26, sequence & 0xFFFF, stamp & 0xFFFFFFFF, ssrc)
        packets.append(rtp + header + extra + chunk)
        sequence += 1
        offset += len(chunk)
    return packets, sequence


def mulaw(value):
    sample = int(max(-1.0, min(1.0, value)) * 32635)
    sign = 0x80 if sample < 0 else 0
    size = abs(sample) + 132
    exponent = size.bit_length() - 8
    return ~(sign | exponent << 4 | (size >> (exponent + 3)) & 15) & 0xFF


class RtspServer:
    AUTH_METHODS = ("DESCRIBE", "SETUP", "PLAY")
    SOUND_RATE = 8000
    SOUND_HERTZ = 440
    SOUND_FRAMES = 160

    def __init__(self, port, jpeg, fps=25, auth=None, sound=False):
        self.port = port
        self.sound = sound
        self.setups = []
        self.frame = read_jpeg(jpeg)
        self.fps = fps
        self.auth = auth
        self.requests = []
        self.running = False
        self.listener = None
        self.clients = []
        self.lock = threading.Lock()
        self.thread = None

    def outcomes(self):
        with self.lock:
            return list(self.requests)

    def start(self):
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("127.0.0.1", self.port))
        listener.listen(4)
        listener.settimeout(0.5)
        self.listener = listener
        self.running = True
        self.thread = threading.Thread(target=self.accept, daemon=True)
        self.thread.start()

    def stop(self):
        self.running = False
        if self.listener is not None:
            self.listener.close()
            self.listener = None
        with self.lock:
            clients = list(self.clients)
            self.clients = []
        for client in clients:
            try:
                client.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            client.close()
        if self.thread is not None:
            self.thread.join(timeout=2)
            self.thread = None

    def accept(self):
        while self.running:
            try:
                client, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            with self.lock:
                self.clients.append(client)
            threading.Thread(target=self.serve, args=(client,), daemon=True).start()

    def reply(self, client, write_lock, cseq, headers=None, body=b"", status="200 OK"):
        lines = ["RTSP/1.0 " + status, "CSeq: " + cseq, "Server: nyrexvj-test"]
        for key, value in (headers or {}).items():
            lines.append(key + ": " + value)
        if body:
            lines.append("Content-Length: " + str(len(body)))
        data = ("\r\n".join(lines) + "\r\n\r\n").encode() + body
        with write_lock:
            client.sendall(data)

    def serve(self, client):
        write_lock = threading.Lock()
        buffer = b""
        channels = {}
        playing = threading.Event()
        client.settimeout(0.5)
        try:
            while self.running:
                try:
                    chunk = client.recv(4096)
                except socket.timeout:
                    continue
                if not chunk:
                    return
                buffer += chunk
                while True:
                    if buffer.startswith(b"$"):
                        if len(buffer) < 4:
                            break
                        size = struct.unpack(">H", buffer[2:4])[0]
                        if len(buffer) < 4 + size:
                            break
                        buffer = buffer[4 + size:]
                        continue
                    end = buffer.find(b"\r\n\r\n")
                    if end < 0:
                        break
                    head = buffer[:end].decode("latin-1")
                    buffer = buffer[end + 4:]
                    lines = head.split("\r\n")
                    method = lines[0].split(" ")[0]
                    fields = {}
                    for line in lines[1:]:
                        if ":" in line:
                            key, value = line.split(":", 1)
                            fields[key.strip().lower()] = value.strip()
                    cseq = fields.get("cseq", "0")
                    if self.auth is not None and method in self.AUTH_METHODS:
                        outcome = self.auth.check(method, fields.get("authorization"))
                        with self.lock:
                            self.requests.append((method, outcome))
                        if outcome != "ok":
                            self.reply(client, write_lock, cseq, {"WWW-Authenticate": self.auth.challenge()}, status="401 Unauthorized")
                            continue
                    if method == "OPTIONS":
                        self.reply(client, write_lock, cseq, {"Public": "OPTIONS, DESCRIBE, SETUP, PLAY, PAUSE, TEARDOWN, GET_PARAMETER"})
                    elif method == "DESCRIBE":
                        sdp = "\r\n".join([
                            "v=0",
                            "o=- 0 0 IN IP4 127.0.0.1",
                            "s=NyrexVJ test stream",
                            "c=IN IP4 0.0.0.0",
                            "t=0 0",
                            "a=control:*",
                            "m=video 0 RTP/AVP 26",
                            "a=rtpmap:26 JPEG/90000",
                            "a=control:streamid=0",
                        ] + (["m=audio 0 RTP/AVP 0", "a=rtpmap:0 PCMU/%d" % self.SOUND_RATE, "a=control:streamid=1"] if self.sound else []) + [""]).encode()
                        self.reply(client, write_lock, cseq, {"Content-Type": "application/sdp", "Content-Base": "rtsp://127.0.0.1:%d/live/" % self.port}, sdp)
                    elif method == "SETUP":
                        track = 1 if lines[0].split(" ")[1].endswith("streamid=1") else 0
                        asked = re.search(r"interleaved=(\d+)", fields.get("transport", ""))
                        channel = int(asked.group(1)) if asked else 2 * track
                        channels[track] = channel
                        self.reply(client, write_lock, cseq, {"Transport": "RTP/AVP/TCP;unicast;interleaved=%d-%d" % (channel, channel + 1), "Session": "12345678;timeout=60"})
                    elif method == "PLAY":
                        self.reply(client, write_lock, cseq, {"Session": "12345678", "Range": "npt=0.000-"})
                        playing.set()
                        with self.lock:
                            self.setups.append(sorted(channels))
                        if 0 in channels:
                            threading.Thread(target=self.stream, args=(client, write_lock, channels[0]), daemon=True).start()
                        if 1 in channels:
                            threading.Thread(target=self.stream_sound, args=(client, write_lock, channels[1]), daemon=True).start()
                    elif method == "TEARDOWN":
                        self.reply(client, write_lock, cseq, {"Session": "12345678"})
                        return
                    else:
                        self.reply(client, write_lock, cseq, {"Session": "12345678"})
        except OSError:
            return
        finally:
            client.close()

    def stream_sound(self, client, write_lock, channel):
        started = time.monotonic()
        sequence = random.randint(0, 60000)
        packet = 0
        while self.running:
            due = started + packet * self.SOUND_FRAMES / self.SOUND_RATE
            delay = due - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            first = packet * self.SOUND_FRAMES
            samples = bytes(mulaw(0.5 * math.sin(2 * math.pi * self.SOUND_HERTZ * (first + i) / self.SOUND_RATE)) for i in range(self.SOUND_FRAMES))
            data = struct.pack(">BBHII", 0x80, 0, (sequence + packet) & 0xFFFF, first & 0xFFFFFFFF, 0x4E595832) + samples
            try:
                with write_lock:
                    client.sendall(b"$" + bytes([channel]) + struct.pack(">H", len(data)) + data)
            except OSError:
                return
            packet += 1

    def stream(self, client, write_lock, channel):
        sequence = random.randint(0, 60000)
        started = time.monotonic()
        count = 0
        while self.running:
            due = started + count / self.fps
            delay = due - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            packets, sequence = jpeg_packets(self.frame, sequence, int(count * 90000 / self.fps), 0x4E595831)
            try:
                with write_lock:
                    for packet in packets:
                        client.sendall(b"$" + bytes([channel]) + struct.pack(">H", len(packet)) + packet)
            except OSError:
                return
            count += 1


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


MALLOC_DEBUG = "/lib/x86_64-linux-gnu/libc_malloc_debug.so.0"


def debugger_usable():
    if "ASAN_OPTIONS" in os.environ or "TSAN_OPTIONS" in os.environ or not shutil.which("gdb"):
        return False
    try:
        result = subprocess.run(["gdb", "-batch", "-nx", "-return-child-result", "-ex", "run", "--args", "/bin/true"], capture_output=True, text=True, errors="replace", timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return False
    return result.returncode == 0


class Run:
    def __init__(self, binary, spec, out_json, env, timeout, mode="plain"):
        command = [binary, "--fresh", "--no-update-check", "--no-welcome", "--stream-selftest", spec, "--bench-out", out_json]
        if mode != "plain" and debugger_usable():
            prefix = ["gdb", "-batch", "-nx", "-return-child-result", "-ex", "set pagination off"]
            if mode == "gdb-heap" and os.path.exists(MALLOC_DEBUG):
                prefix += ["-ex", "set environment LD_PRELOAD " + MALLOC_DEBUG, "-ex", "set environment MALLOC_CHECK_ 3"]
            prefix += ["-ex", "run", "-ex", "bt 40", "-ex", "thread apply all bt 12", "--args"]
            command = prefix + command
        self.process = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        self.lines = []
        self.events = {}
        self.timeout = timeout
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
                self.event(match.group(1)).set()
        self.process.stdout.close()

    def wait_for(self, name, seconds):
        return self.event(name).wait(seconds)

    def diagnose(self):
        pid = self.process.pid
        print("the program did not end in time, pid %d" % pid, flush=True)
        try:
            for tid in sorted(os.listdir("/proc/%d/task" % pid), key=int):
                base = "/proc/%d/task/%s/" % (pid, tid)
                parts = []
                for name in ("comm", "wchan", "syscall"):
                    try:
                        with open(base + name, "r", errors="replace") as handle:
                            parts.append(handle.read().strip().split(" ")[0])
                    except OSError:
                        parts.append("?")
                print("    thread %s %s" % (tid, " ".join(parts)), flush=True)
        except OSError:
            pass
        if shutil.which("gdb"):
            command = ["gdb", "-p", str(pid), "-batch", "-ex", "thread apply all bt 14"]
            for prefix in ([], ["sudo", "-n"]):
                try:
                    result = subprocess.run(prefix + command, capture_output=True, text=True, errors="replace", timeout=90)
                except (OSError, subprocess.TimeoutExpired):
                    continue
                lines = [line for line in result.stdout.splitlines() if line.startswith("#") or line.startswith("Thread")]
                if lines:
                    for line in lines[-160:]:
                        print("    gdb " + line[:220], flush=True)
                    break
        print("    last lines of the program:", flush=True)
        for line in self.lines[-30:]:
            print("    | " + line[:200], flush=True)

    def finish(self, seconds):
        try:
            self.process.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            self.diagnose()
            self.process.kill()
            self.process.wait()
        self.reader.join(timeout=3)
        return self.process.returncode

    def kill(self):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()


def reddish(pixel):
    return pixel is not None and pixel[0] >= 200 and pixel[1] <= 60 and pixel[2] <= 60


def load_json(path):
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return None


def sender_args(codec):
    table = {
        "mpeg2": ["-c:v", "mpeg2video", "-b:v", "2M", "-g", "25", "-pix_fmt", "yuv420p"],
        "mpeg4": ["-c:v", "mpeg4", "-b:v", "1M", "-g", "25"],
        "h264": ["-c:v", "libopenh264", "-b:v", "2M", "-g", "25", "-pix_fmt", "yuv420p"],
        "mjpeg": ["-c:v", "mjpeg", "-q:v", "4", "-pix_fmt", "yuvj420p"],
    }
    return table[codec]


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

    def record(self, name, passed, details):
        self.results.append({"scenario": name, "passed": bool(passed), **details})
        print("%-18s %s" % (name, "passed" if passed else "FAILED"), flush=True)
        for key, value in details.items():
            if key != "problems":
                print("    %s: %s" % (key, value), flush=True)
        for problem in details.get("problems", []):
            print("    problem: %s" % problem, flush=True)

    def skip(self, name, reason):
        self.results.append({"scenario": name, "passed": False, "skipped": True, "reason": reason})
        print("%-18s skipped (not run)" % name, flush=True)
        print("    reason: %s" % reason, flush=True)


def phases_scenario(ctx, name, spec_for, start_sender, stop_sender, profile="balanced", size="640x360", live_limit=120):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, "%s@%s" % (profile, spec_for), out_json, ctx.env, 400)
    try:
        start_sender()
        if not run.wait_for("live", live_limit):
            problems.append("no picture arrived")
        else:
            time.sleep(1.0)
            stop_sender()
            if not run.wait_for("lost", 60):
                problems.append("the lost signal was not reported")
            else:
                start_sender()
                if not run.wait_for("recovered", 120):
                    problems.append("the stream did not come back")
        code = run.finish(90)
    finally:
        stop_sender()
        run.kill()
    report = load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        live = report.get("live", {})
        loss = report.get("loss", {})
        recovery = report.get("recovery", {})
        if not reddish(live.get("centerPixel")):
            problems.append("the picture is not red: %s" % live.get("centerPixel"))
        if live.get("size") != size:
            problems.append("size %s" % live.get("size"))
        if not report.get("releasedWhenUnused"):
            problems.append("the input was not released")
        if report.get("threadsAfter", 0) > report.get("threadsBefore", 0):
            problems.append("threads grew from %s to %s" % (report.get("threadsBefore"), report.get("threadsAfter")))
        details = {
            "profile": report.get("profile"),
            "codec": live.get("codec"),
            "size": live.get("size"),
            "firstPictureSeconds": round(live.get("secondsToFirstPicture", 0.0), 2),
            "pictureRate": round(live.get("fps", 0.0), 1),
            "jitterMs": round(live.get("jitterMs", 0.0), 2),
            "lossDetectedSeconds": round(loss.get("detectedAfterLastPictureSeconds", 0.0), 2),
            "recoveredSeconds": round(recovery.get("secondsAfterLoss", 0.0), 2),
        }
    details["problems"] = problems
    ctx.record(name, not problems, details)


FAILED_ATTEMPT = "Stream input could not connect: "
CONNECTED_LINE = "Stream input connected: "
LOG_STAMP = re.compile(r"^\[\s*([\d.]+)\]")


def new_secret(prefix):
    return "%s-%s" % (prefix, os.urandom(5).hex())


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


def failure_lines(run):
    return [line for line in list(run.lines) if FAILED_ATTEMPT in line]


def failure_message(line):
    return line.rsplit(": ", 1)[-1].strip()


def stamp_of(line):
    match = LOG_STAMP.match(line)
    return float(match.group(1)) if match else None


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


def own_lines(lines):
    return [line for line in lines if LOG_STAMP.match(line)]


def check_secrets(ctx, run, secrets, problems, details):
    if not secrets:
        return
    lines = list(run.lines)
    own = own_lines(lines)
    other = [line for line in lines if not LOG_STAMP.match(line)]
    own_hits = lines_with(own, secrets)
    file_hits = files_with(ctx.env["NYREXVJ_DATA_DIR"], secrets)
    stderr_hits = lines_with(other, secrets)
    details["secretInProgramLog"] = bool(own_hits)
    details["secretInLogFile"] = file_hits
    details["secretOnErrorOutput"] = sum(stderr_hits.values())
    if own_hits:
        problems.append("a secret is in the program's own log lines")
    if stderr_hits:
        problems.append("a secret is on the error output of the program, written by FFmpeg: %d lines" % sum(stderr_hits.values()))
    if file_hits:
        problems.append("a secret is in a file of the data folder: %s" % ", ".join(file_hits))


def once_scenario(ctx, name, url, start_peer, stop_peer, size="640x360", secrets=(), peer_check=None, options="once"):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, "balanced,%s@%s" % (options, url), out_json, ctx.env, 120)
    try:
        start_peer()
        code = run.finish(120)
    finally:
        stop_peer()
        run.kill()
    report = load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        live = report.get("live", {})
        if not live.get("live"):
            problems.append("no picture arrived")
        if not reddish(live.get("centerPixel")):
            problems.append("the picture is not red: %s" % live.get("centerPixel"))
        if live.get("size") != size:
            problems.append("size %s" % live.get("size"))
        if not report.get("releasedWhenUnused"):
            problems.append("the input was not released")
        details.update({"codec": live.get("codec"), "size": live.get("size"), "firstPictureSeconds": round(live.get("secondsToFirstPicture", 0.0), 2)})
    details["connectedLines"] = len([line for line in run.lines if CONNECTED_LINE in line])
    details["failedAttempts"] = len(failure_lines(run))
    check_secrets(ctx, run, secrets, problems, details)
    if peer_check is not None:
        peer_check(run, problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def blocked_scenario(ctx, name, url, start_peer, stop_peer, attempts=3, hold=0.0, wait=90.0, expect_text=None, secrets=(), peer_check=None):
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, "balanced,once@" + url, out_json, ctx.env, 120)
    began = time.time()
    try:
        start_peer()
        while time.time() - began < wait and run.process.poll() is None:
            if len(failure_lines(run)) >= attempts and time.time() - began >= hold:
                break
            time.sleep(0.2)
        time.sleep(0.5)
    finally:
        stop_peer()
        run.kill()
        run.reader.join(timeout=3)
    lines = list(run.lines)
    failures = failure_lines(run)
    details["failedAttempts"] = len(failures)
    details["connectedLines"] = len([line for line in lines if CONNECTED_LINE in line])
    details["pictureReported"] = any("STREAM-PHASE live" in line for line in lines)
    if len(failures) < attempts:
        problems.append("only %d failed attempts were logged, expected %d" % (len(failures), attempts))
    if failures:
        details["message"] = failure_message(failures[-1])
        if expect_text is not None and not any(expect_text.lower() in failure_message(line).lower() for line in failures):
            problems.append("the message does not mention %r" % expect_text)
    if details["connectedLines"] or details["pictureReported"]:
        problems.append("the input connected although it must not")
    check_secrets(ctx, run, secrets, problems, details)
    if peer_check is not None:
        peer_check(run, problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_srt_caller(ctx, codec="mpeg2", profile="balanced"):
    port = free_port("tcp")
    url = "srt://127.0.0.1:%d?mode=listener&latency=120000" % port
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args(codec), url, ctx.env)
    try:
        phases_scenario(ctx, "srt-caller-%s-%s" % (codec, profile), "srt://127.0.0.1:%d?mode=caller" % port, sender.start, sender.stop, profile)
    finally:
        sender.close()


def scenario_srt_listener(ctx):
    port = free_port("udp")
    url = "srt://127.0.0.1:%d?mode=caller&latency=120000" % port
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), url, ctx.env)
    try:
        phases_scenario(ctx, "srt-listener", "srt://127.0.0.1:%d?mode=listener" % port, sender.start, sender.stop)
    finally:
        sender.close()


def scenario_udp(ctx):
    port = free_port("udp")
    url = "udp://127.0.0.1:%d?pkt_size=1316" % port
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), url, ctx.env)
    try:
        phases_scenario(ctx, "udp-mpegts", "udp://@127.0.0.1:%d" % port, sender.start, sender.stop)
    finally:
        sender.close()


def make_jpeg(ctx):
    path = os.path.join(ctx.work, "red.jpg")
    subprocess.run([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "color=c=red:size=640x360", "-frames:v", "1", "-pix_fmt", "yuvj420p", "-c:v", "mjpeg", "-huffman", "default", "-q:v", "3", "-f", "image2", path], check=True, env=ctx.env)
    with open(path, "rb") as handle:
        return handle.read()


def scenario_rtsp(ctx):
    port = free_port("tcp")
    server = RtspServer(port, make_jpeg(ctx))
    try:
        phases_scenario(ctx, "rtsp-tcp-mjpeg", "rtsp://127.0.0.1:%d/live" % port, server.start, server.stop)
    finally:
        server.stop()


def rtsp_auth_case(ctx, name, scheme, qop=False, credentials="right"):
    if scheme == "digest" and not digest_vector_holds():
        ctx.record(name, False, {"problems": ["the digest calculation of the test server does not match the RFC 2617 example"]})
        return
    port = free_port("tcp")
    user = "operator"
    password = new_secret("Pw")
    server = RtspServer(port, make_jpeg(ctx), auth=RtspAuth(scheme, user, password, qop))
    if credentials == "right":
        given = password
        url = "rtsp://%s:%s@127.0.0.1:%d/live" % (user, given, port)
    elif credentials == "wrong":
        given = new_secret("Bad")
        url = "rtsp://%s:%s@127.0.0.1:%d/live" % (user, given, port)
    else:
        given = None
        url = "rtsp://127.0.0.1:%d/live" % port
    secrets = (given,) if given else ()

    def peer_check(run, problems, details):
        outcomes = server.outcomes()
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
            if accepted != ["DESCRIBE", "PLAY", "SETUP"]:
                problems.append("the server accepted %s" % accepted)
        else:
            if accepted:
                problems.append("the server accepted %s" % accepted)
            if challenged < 2:
                problems.append("the server answered 401 only %d times" % challenged)
            if credentials == "wrong" and answered_wrong < 1:
                problems.append("the client never answered the challenge with the wrong credentials")
            if credentials == "missing" and answered_wrong != 0:
                problems.append("the client sent credentials that were not in the address")

    if credentials == "right":
        once_scenario(ctx, name, url, server.start, server.stop, secrets=secrets, peer_check=peer_check)
    else:
        blocked_scenario(ctx, name, url, server.start, server.stop, attempts=3, expect_text="401" if credentials == "wrong" else None, secrets=secrets, peer_check=peer_check)
    server.stop()


def srt_pass_case(ctx, name, mode, passphrase_ok):
    if not srt_encryption_available(ctx):
        ctx.skip(name, "the ffmpeg of this run cannot make an encrypted SRT connection")
        return
    port = free_port("udp")
    good = new_secret("Good")
    given = good if passphrase_ok else new_secret("Bad")
    log_path = os.path.join(ctx.work, name + "-peer.log")
    open(log_path, "wb").close()
    if mode == "caller":
        peer_url = "srt://127.0.0.1:%d?mode=listener&latency=120000&passphrase=%s" % (port, good)
        url = "srt://127.0.0.1:%d?mode=caller&passphrase=%s" % (port, given)
        program_secret = given
    else:
        peer_url = "srt://127.0.0.1:%d?mode=caller&latency=120000&passphrase=%s" % (port, given)
        url = "srt://127.0.0.1:%d?mode=listener&passphrase=%s" % (port, good)
        program_secret = good
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), peer_url, ctx.env, log_path=log_path, loglevel="warning")

    def peer_check(run, problems, details):
        with open(log_path, "r", errors="replace") as handle:
            said = [line.strip() for line in handle if line.strip()]
        details["senderStarts"] = sender.starts
        details["senderSaid"] = said[-1][:160] if said else ""
        if not passphrase_ok and mode == "listener" and sender.starts < 3:
            problems.append("the sender tried only %d times" % sender.starts)

    try:
        if passphrase_ok:
            once_scenario(ctx, name, url, sender.start, sender.stop, secrets=(program_secret,), peer_check=peer_check)
        elif mode == "caller":
            blocked_scenario(ctx, name, url, sender.start, sender.stop, attempts=3, expect_text="refused at once", secrets=(program_secret,), peer_check=peer_check)
        else:
            blocked_scenario(ctx, name, url, sender.start, sender.stop, attempts=0, hold=12.0, secrets=(program_secret,), peer_check=peer_check)
    finally:
        sender.close()


def scenario_no_server_rtsp(ctx):
    name = "no-server-rtsp"
    port = free_port("tcp")
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, "balanced@rtsp://127.0.0.1:%d/live" % port, out_json, ctx.env, 120)
    try:
        code = run.finish(150)
    finally:
        run.kill()
    report = load_json(out_json)
    failures = failure_lines(run)
    stamps = [stamp_of(line) for line in failures]
    gaps = [round(b - a, 2) for a, b in zip(stamps, stamps[1:]) if a is not None and b is not None]
    details["attempts"] = len(failures)
    details["gapsSeconds"] = gaps
    if code != 1:
        problems.append("exit code %s, expected 1 (no picture)" % code)
    if report is None:
        problems.append("no result file")
    else:
        live = report.get("live", {})
        details["state"] = live.get("state")
        details["picturesShown"] = live.get("uploaded")
        if live.get("state") not in ("searching", "connecting"):
            problems.append("state %s" % live.get("state"))
        if live.get("uploaded", 1) != 0:
            problems.append("a picture was shown")
        if not report.get("releasedWhenUnused"):
            problems.append("the input was not released")
        if report.get("threadsAfter", 0) > report.get("threadsBefore", 0):
            problems.append("threads grew from %s to %s" % (report.get("threadsBefore"), report.get("threadsAfter")))
    if failures:
        details["message"] = failure_message(failures[-1])
        if "refused" not in details["message"].lower():
            problems.append("the message does not say that the connection was refused: %s" % details["message"])
    if len(failures) < 5:
        problems.append("only %d attempts in the 45 s of the test" % len(failures))
    if gaps:
        if gaps[0] > 2.5:
            problems.append("the first retry came after %.1f s" % gaps[0])
        if any(later + 0.6 < earlier for earlier, later in zip(gaps, gaps[1:])):
            problems.append("the delay between attempts shrank: %s" % gaps)
        if max(gaps) > 12.0:
            problems.append("an attempt waited %.1f s, the limit is 10 s" % max(gaps))
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_leak_input(ctx):
    port = free_port("udp")
    passphrase = new_secret("Leak")
    streamid = new_secret("Stream")
    url = "srt://127.0.0.1:%d?mode=caller&passphrase=%s&streamid=%s" % (port, passphrase, streamid)

    def probe(run, problems, details):
        seen = [line for line in list(run.lines) if line.startswith("[srt @")]
        details["ffmpegConnectionLines"] = len(seen)
        details["passphraseOnErrorOutput"] = len([line for line in seen if passphrase in line])
        details["streamidOnErrorOutput"] = len([line for line in seen if streamid in line])
        if not seen:
            problems.append("FFmpeg wrote no connection line, so nothing could be measured")
        if details["passphraseOnErrorOutput"] or details["streamidOnErrorOutput"]:
            problems.append("FFmpeg writes the passphrase or the streamid to the error output of the program")

    blocked_scenario(ctx, "leak-srt-input", url, lambda: None, lambda: None, attempts=2, secrets=(passphrase, streamid), peer_check=probe)


def listen_refused_case(ctx, name, spec, sender_url, expect_text="switched off"):
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), sender_url, ctx.env)
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, spec, out_json, ctx.env, 120)
    try:
        sender.start()
        code = run.finish(120)
    finally:
        sender.close()
        run.kill()
    report = load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        message = report.get("message", "")
        details["message"] = message
        if expect_text not in message:
            problems.append("the message does not mention %r" % expect_text)
        if "127.0.0.1" not in message and "192.168." not in message:
            problems.append("the message does not name an address to use instead")
        if report.get("uploaded", 1) != 0:
            problems.append("a picture was shown")
    details["connectedLines"] = len([line for line in run.lines if CONNECTED_LINE in line])
    if details["connectedLines"]:
        problems.append("the input connected although the listener must be refused")
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_listen_refused_udp(ctx):
    port = free_port("udp")
    listen_refused_case(ctx, "listen-refused-udp", "reject@udp://@:%d" % port, "udp://127.0.0.1:%d?pkt_size=1316" % port)


def scenario_listen_refused_srt(ctx):
    port = free_port("udp")
    listen_refused_case(ctx, "listen-refused-srt", "reject@srt://:%d?mode=listener" % port, "srt://127.0.0.1:%d?mode=caller&latency=120000" % port)


def scenario_listen_any_udp(ctx):
    port = free_port("udp")
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), "udp://127.0.0.1:%d?pkt_size=1316" % port, ctx.env)
    try:
        once_scenario(ctx, "listen-any-udp", "udp://@:%d" % port, sender.start, sender.stop, options="once,any")
    finally:
        sender.close()


def scenario_listen_any_srt(ctx):
    port = free_port("udp")
    sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), "srt://127.0.0.1:%d?mode=caller&latency=120000" % port, ctx.env)
    try:
        once_scenario(ctx, "listen-any-srt", "srt://:%d?mode=listener" % port, sender.start, sender.stop, options="once,any")
    finally:
        sender.close()


def reject_scenario(ctx, name, source, codec_args, expect_text):
    port = free_port("udp")
    url = "udp://127.0.0.1:%d?pkt_size=1316" % port
    sender = FfmpegSender(ctx.args.ffmpeg, source, codec_args, url, ctx.env)
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    run = Run(ctx.args.binary, "reject@udp://@127.0.0.1:%d" % port, out_json, ctx.env, 120)
    try:
        sender.start()
        code = run.finish(120)
    finally:
        sender.close()
        run.kill()
    report = load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        message = report.get("message", "")
        details["message"] = message
        if expect_text not in message:
            problems.append("the message does not mention %r" % expect_text)
        if report.get("uploaded", 1) != 0:
            problems.append("a picture was shown")
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_reject_codec(ctx):
    reject_scenario(ctx, "reject-codec", "color=c=red:size=640x360:rate=25", sender_args("mpeg4"), "codec")


def scenario_reject_size(ctx):
    reject_scenario(ctx, "reject-size", "color=c=red:size=8400x64:rate=10", sender_args("mpeg2"), "picture size")


def survive_once(ctx, name, feeder, mode):
    port = free_port("udp")
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    run = Run(ctx.args.binary, "reject@udp://@127.0.0.1:%d" % port, out_json, ctx.env, 120, mode)
    stop = threading.Event()
    thread = threading.Thread(target=feeder, args=(port, stop), daemon=True)
    thread.start()
    try:
        code = run.finish(150)
    finally:
        stop.set()
        thread.join(timeout=3)
        run.kill()
    if code is None or code < 0:
        problems.append("the program was killed by signal %s" % code)
    if code not in (0, 1):
        problems.append("exit code %s" % code)
    crashed = [line for line in run.lines if "Segmentation" in line or "AddressSanitizer" in line or "terminate called" in line or "Program received signal" in line or "corrupted" in line]
    if crashed:
        problems.append(crashed[0][:160])
    if run.event("live").is_set():
        problems.append("garbage was shown as a picture")
    return run, code, problems


def show_lines(title, lines):
    print("    " + title, flush=True)
    for line in lines:
        print("    | " + line[:200], flush=True)


def survive_scenario(ctx, name, feeder):
    first_mode = "gdb-heap" if ctx.args.debugger else "plain"
    run, code, problems = survive_once(ctx, name, feeder, first_mode)
    details = {"exitCode": code, "logLines": len(run.lines), "problems": problems}
    if problems:
        details["lastLines"] = run.lines[-40:]
        show_lines("last lines of the program:", run.lines[-40:])
        if first_mode == "plain" and debugger_usable():
            for mode in ("gdb", "gdb-heap"):
                again, again_code, again_problems = survive_once(ctx, name, feeder, mode)
                trace = [line for line in again.lines if line.startswith("#") or line.startswith("Thread ") or "Program received signal" in line or "corrupted" in line or "malloc" in line or "free()" in line]
                show_lines("again under %s: exit code %s, %d problems" % (mode, again_code, len(again_problems)), trace[-120:] if trace else again.lines[-20:])
    ctx.record(name, not problems, details)


def feed_random(port, stop):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    rng = random.Random(7)
    while not stop.is_set():
        size = rng.choice([188, 376, 1316, 7 * 188, 1400, 64])
        data = bytearray(rng.getrandbits(8) for _ in range(size))
        if rng.random() < 0.7:
            for i in range(0, size - 187, 188):
                data[i] = 0x47
        sock.sendto(bytes(data), ("127.0.0.1", port))
        time.sleep(0.002)


def make_corrupt_feeder(ctx):
    path = os.path.join(ctx.work, "clean.ts")
    subprocess.run([ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=320x180:rate=25", "-t", "4"] + sender_args("mpeg2") + ["-f", "mpegts", path], check=True, env=ctx.env)
    with open(path, "rb") as handle:
        clean = handle.read()

    def feed(port, stop):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        rng = random.Random(11)
        while not stop.is_set():
            data = bytearray(clean)
            for _ in range(len(data) // 40):
                data[rng.randrange(len(data))] = rng.getrandbits(8)
            for i in range(0, len(data), 1316):
                if stop.is_set():
                    return
                sock.sendto(bytes(data[i:i + 1316]), ("127.0.0.1", port))
                time.sleep(0.004)

    return feed


def scenario_garbage(ctx):
    survive_scenario(ctx, "survive-garbage", feed_random)


def scenario_corrupt(ctx):
    survive_scenario(ctx, "survive-corruption", make_corrupt_feeder(ctx))


def scenario_profiles(ctx):
    rows = []
    for profile in ("low", "balanced", "smooth"):
        port = free_port("tcp")
        url = "srt://127.0.0.1:%d?mode=listener&latency=120000" % port
        sender = FfmpegSender(ctx.args.ffmpeg, "color=c=red:size=640x360:rate=25", sender_args("mpeg2"), url, ctx.env)
        out_json = os.path.join(ctx.work, "profile-%s.json" % profile)
        run = Run(ctx.args.binary, "%s,once@srt://127.0.0.1:%d?mode=caller" % (profile, port), out_json, ctx.env, 120)
        try:
            sender.start()
            code = run.finish(120)
        finally:
            sender.close()
            run.kill()
        report = load_json(out_json) or {}
        live = report.get("live", {})
        rows.append({"profile": profile, "exitCode": code, "firstPictureSeconds": round(live.get("secondsToFirstPicture", 0.0), 2), "latencyMs": round(live.get("latencyMs", 0.0), 1), "jitterMs": round(live.get("jitterMs", 0.0), 2), "live": live.get("live", False)})
    passed = all(row["live"] and row["exitCode"] == 0 for row in rows)
    ctx.record("profiles", passed, {"rows": rows, "problems": [] if passed else ["a profile did not reach live"]})


class HttpPeer:
    def __init__(self, ctx, kind):
        self.ctx = ctx
        self.kind = kind
        self.port = free_port("tcp")
        self.folder = os.path.join(ctx.work, "http_" + kind)
        os.makedirs(self.folder, exist_ok=True)
        self.server = None
        self.sender = None
        self.requests = []

    def source(self, extra):
        return [self.ctx.args.ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-re", "-f", "lavfi", "-i", "color=c=red:size=640x360:rate=25", "-c:v", "libopenh264", "-b:v", "800k", "-g", "25", *extra]

    def start(self):
        peer = self

        class Handler(http.server.SimpleHTTPRequestHandler):
            def __init__(self, *args, **kwargs):
                super().__init__(*args, directory=peer.folder, **kwargs)

            def log_message(self, *args):
                pass

            def do_GET(self):
                peer.requests.append(self.path)
                if peer.kind == "ts":
                    self.send_response(200)
                    self.send_header("Content-Type", "video/mp2t")
                    self.end_headers()
                    process = subprocess.Popen(peer.source(["-f", "mpegts", "pipe:1"]), env=peer.ctx.env, stdout=subprocess.PIPE)
                    try:
                        while True:
                            data = process.stdout.read1(65536)
                            if not data:
                                break
                            self.wfile.write(data)
                    except OSError:
                        pass
                    finally:
                        process.kill()
                        process.wait()
                elif peer.kind == "page":
                    body = b"<!DOCTYPE html><html><body>a page, not a stream</body></html>"
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                else:
                    super().do_GET()

        if self.kind == "hls":
            self.sender = subprocess.Popen(self.source(["-f", "hls", "-hls_time", "2", "-hls_list_size", "5", "-hls_flags", "delete_segments", os.path.join(self.folder, "live.m3u8")]), env=self.ctx.env)
            deadline = time.time() + 40
            while time.time() < deadline and not os.path.exists(os.path.join(self.folder, "live3.ts")):
                time.sleep(0.2)
        if self.kind == "local":
            with open(os.path.join(self.folder, "live.m3u8"), "w", encoding="ascii") as handle:
                handle.write("#EXTM3U\n#EXT-X-TARGETDURATION:4\n#EXTINF:4,\nfile:///etc/hostname.ts\n")
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", self.port), Handler)
        self.server.daemon_threads = True
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def stop(self):
        if self.server is not None:
            self.server.shutdown()
            self.server.server_close()
            self.server = None
        if self.sender is not None:
            self.sender.kill()
            self.sender.wait()
            self.sender = None


def scenario_http(ctx, kind, path):
    peer = HttpPeer(ctx, kind)
    once_scenario(ctx, "http-" + kind, "http://127.0.0.1:%d/%s" % (peer.port, path), peer.start, peer.stop)


def scenario_http_blocked(ctx, kind, path, text):
    peer = HttpPeer(ctx, kind)
    blocked_scenario(ctx, "http-" + kind, "http://127.0.0.1:%d/%s" % (peer.port, path), peer.start, peer.stop, attempts=1, expect_text=text)


def scenario_rtspt(ctx):
    port = free_port("tcp")
    server = RtspServer(port, make_jpeg(ctx))
    once_scenario(ctx, "rtspt", "rtspt://127.0.0.1:%d/live" % port, server.start, server.stop)


SCENARIOS = {
    "srt-caller": scenario_srt_caller,
    "srt-listener": scenario_srt_listener,
    "udp": scenario_udp,
    "rtsp": scenario_rtsp,
    "srt-h264": lambda ctx: scenario_srt_caller(ctx, "h264"),
    "srt-low": lambda ctx: scenario_srt_caller(ctx, "mpeg2", "low"),
    "srt-smooth": lambda ctx: scenario_srt_caller(ctx, "mpeg2", "smooth"),
    "reject-codec": scenario_reject_codec,
    "reject-size": scenario_reject_size,
    "garbage": scenario_garbage,
    "corruption": scenario_corrupt,
    "profiles": scenario_profiles,
    "rtsp-basic": lambda ctx: rtsp_auth_case(ctx, "rtsp-basic", "basic"),
    "rtsp-digest": lambda ctx: rtsp_auth_case(ctx, "rtsp-digest", "digest"),
    "rtsp-digest-qop": lambda ctx: rtsp_auth_case(ctx, "rtsp-digest-qop", "digest", qop=True),
    "rtsp-basic-wrong": lambda ctx: rtsp_auth_case(ctx, "rtsp-basic-wrong", "basic", credentials="wrong"),
    "rtsp-digest-wrong": lambda ctx: rtsp_auth_case(ctx, "rtsp-digest-wrong", "digest", credentials="wrong"),
    "rtsp-no-credentials": lambda ctx: rtsp_auth_case(ctx, "rtsp-no-credentials", "basic", credentials="missing"),
    "srt-pass-caller": lambda ctx: srt_pass_case(ctx, "srt-pass-caller", "caller", True),
    "srt-pass-caller-wrong": lambda ctx: srt_pass_case(ctx, "srt-pass-caller-wrong", "caller", False),
    "srt-pass-listener": lambda ctx: srt_pass_case(ctx, "srt-pass-listener", "listener", True),
    "srt-pass-listener-wrong": lambda ctx: srt_pass_case(ctx, "srt-pass-listener-wrong", "listener", False),
    "no-server-rtsp": scenario_no_server_rtsp,
    "leak-srt-input": scenario_leak_input,
    "listen-refused-udp": scenario_listen_refused_udp,
    "listen-refused-srt": scenario_listen_refused_srt,
    "listen-any-udp": scenario_listen_any_udp,
    "listen-any-srt": scenario_listen_any_srt,
    "rtspt": scenario_rtspt,
    "http-ts": lambda ctx: scenario_http(ctx, "ts", "live/name.live.ts"),
    "http-hls": lambda ctx: scenario_http(ctx, "hls", "live.m3u8"),
    "http-page": lambda ctx: scenario_http_blocked(ctx, "page", "watch?v=abc", "no HLS or MPEG-TS"),
    "http-local-file": lambda ctx: scenario_http_blocked(ctx, "local", "live.m3u8", ""),
}

DEFAULT = ["srt-caller", "srt-listener", "udp", "rtsp", "reject-codec", "reject-size", "garbage", "corruption", "profiles", "rtsp-basic", "rtsp-digest", "rtsp-digest-qop", "rtsp-basic-wrong", "rtsp-digest-wrong", "rtsp-no-credentials", "srt-pass-caller", "srt-pass-caller-wrong", "srt-pass-listener", "srt-pass-listener-wrong", "no-server-rtsp", "leak-srt-input", "listen-refused-udp", "listen-refused-srt", "listen-any-udp", "listen-any-srt", "rtspt", "http-ts", "http-hls", "http-page", "http-local-file"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default="build/NyrexVJ")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--scenario", action="append")
    parser.add_argument("--out")
    parser.add_argument("--work")
    parser.add_argument("--debugger", action="store_true")
    args = parser.parse_args()
    if not os.path.exists(args.binary):
        print("the program was not found: %s" % args.binary, file=sys.stderr)
        return 2
    args.binary = os.path.abspath(args.binary)
    cleanup = args.work is None
    args.work = args.work or tempfile.mkdtemp(prefix="nvj-stream-")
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
