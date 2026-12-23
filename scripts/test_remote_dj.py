#!/usr/bin/env python3
import argparse
import array
import http.server
import json
import math
import os
import random
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
import wave

BPM = 128.0
RATE = 48000
SECRET = "Geheim%d" % random.randint(100000, 999999)


def free_port(kind):
    probe = socket.socket(socket.AF_INET, kind)
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]
    probe.close()
    return port


def write_track(path):
    noise = random.Random(5)
    beat = int(RATE * 60.0 / BPM)
    samples = array.array("h")
    for i in range(beat):
        t = i / RATE
        value = 0.8 * math.sin(2.0 * math.pi * (50.0 * t + 2.1 * (1.0 - math.exp(-t / 0.03)))) * math.exp(-t / 0.12)
        late = t - 30.0 / BPM
        if late >= 0.0:
            value += 0.2 * noise.uniform(-1.0, 1.0) * math.exp(-late / 0.02)
        level = int(max(-1.0, min(1.0, value)) * 32000)
        samples.extend((level, level))
    with wave.open(path, "wb") as track:
        track.setnchannels(2)
        track.setsampwidth(2)
        track.setframerate(RATE)
        track.writeframes(samples.tobytes() * 16)


class Dj:
    def __init__(self, ffmpeg, track):
        self.port = free_port(socket.SOCK_STREAM)
        self.command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-re", "-stream_loop", "-1", "-i", track, "-re", "-f", "lavfi", "-i", "testsrc=size=320x180:rate=15", "-map", "1:v", "-map", "0:a", "-c:v", "mpeg2video", "-g", "15", "-b:v", "600k", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-f", "mpegts", "-"]
        self.address = "http://dj:%s@127.0.0.1:%d/live.ts" % (SECRET, self.port)
        self.server = None
        self.feeds = []

    def start(self):
        dj = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *arguments):
                pass

            def do_GET(self):
                self.send_response(200)
                self.send_header("Content-Type", "video/mp2t")
                self.end_headers()
                feed = subprocess.Popen(dj.command, stdout=subprocess.PIPE)
                dj.feeds.append(feed)
                try:
                    while True:
                        data = feed.stdout.read1(65536)
                        if not data:
                            break
                        self.wfile.write(data)
                except OSError:
                    pass
                feed.kill()
                feed.wait()

        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", self.port), Handler)
        self.server.daemon_threads = True
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def stop(self):
        if self.server is not None:
            self.server.shutdown()
            self.server.server_close()
            self.server = None
        for feed in self.feeds:
            if feed.poll() is None:
                feed.kill()
        self.feeds = []


class Program:
    def __init__(self, binary, base, dj_address, world_port):
        self.binary = binary
        self.directory = os.path.join(base, "data")
        self.log_path = os.path.join(base, "log.txt")
        self.port = free_port(socket.SOCK_STREAM)
        self.settings = {
            "apiEnabled": True,
            "apiPort": self.port,
            "streamInputEnabled": True,
            "streamInputs": [dj_address, "", "", ""],
            "audioDevice": "live:1",
            "audioSyncBpm": True,
            "streamOut": {"url": "srt://127.0.0.1:%d" % world_port, "width": 640, "height": 360, "fps": 30, "bitrate": 1200, "sound": "1"},
        }
        self.process = None
        self.token = ""

    def start(self, seconds):
        os.makedirs(self.directory, exist_ok=True)
        with open(os.path.join(self.directory, "settings.json"), "w", encoding="utf-8") as handle:
            json.dump(self.settings, handle)
        env = dict(os.environ, NYREXVJ_DATA_DIR=self.directory)
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        self.process = subprocess.Popen([self.binary, "--no-welcome", "--no-update-check", "--run-seconds", str(seconds)], env=env, stdout=open(self.log_path, "w"), stderr=subprocess.STDOUT)
        deadline = time.monotonic() + 90.0
        while time.monotonic() < deadline and self.process.poll() is None:
            try:
                with open(os.path.join(self.directory, "api_token"), encoding="utf-8") as handle:
                    self.token = handle.read().strip()
            except OSError:
                pass
            if self.token and self.status():
                return True
            time.sleep(0.25)
        return False

    def request(self, method, path, body=None):
        data = json.dumps(body).encode() if body is not None else None
        request = urllib.request.Request("http://127.0.0.1:%d%s" % (self.port, path), data=data, method=method, headers={"Authorization": "Bearer " + self.token, "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=5.0) as reply:
                return json.loads(reply.read().decode() or "{}")
        except (urllib.error.URLError, OSError, ValueError):
            return None

    def status(self):
        return self.request("GET", "/api/v1/status")

    def press(self, control):
        return self.request("PUT", "/api/v1/controls/" + control, {"value": 1.0}) is not None

    def wait(self, reached, seconds):
        deadline = time.monotonic() + seconds
        last = None
        while time.monotonic() < deadline:
            last = self.status() or last
            if last is not None and reached(last):
                return True, last
            time.sleep(0.25)
        return False, last

    def log(self):
        with open(self.log_path, encoding="utf-8", errors="replace") as handle:
            return handle.read()

    def saved(self):
        with open(os.path.join(self.directory, "settings.json"), encoding="utf-8") as handle:
            return json.load(handle)

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()


def listen_as_world(ffmpeg, port, seconds):
    command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-i", "srt://127.0.0.1:%d?mode=listener" % port, "-map", "0:a", "-t", str(seconds), "-ac", "1", "-ar", "8000", "-f", "s16le", "-"]
    return subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def beat_strength(data):
    samples = array.array("h")
    samples.frombytes(data[: len(data) // 2 * 2])
    window = 80
    levels = [math.sqrt(sum(s * s for s in samples[i:i + window]) / window) / 32768.0 for i in range(0, len(samples) - window, window)]
    if len(levels) < 200:
        return 0.0, 0.0, 0.0
    mean = sum(levels) / len(levels)
    centred = [level - mean for level in levels]

    def likeness(seconds):
        lag = int(round(seconds * 100.0))
        pairs = [(centred[i], centred[i + lag]) for i in range(len(centred) - lag)]
        return sum(a * b for a, b in pairs) / max(sum(a * a for a, _ in pairs), 1.0e-12)

    return mean, likeness(60.0 / BPM * 8.0), likeness(60.0 / BPM * 8.35)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", nargs="?", default="build/NyrexVJ")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--output", default="")
    options = parser.parse_args()
    results = []

    def check(name, passed, detail=""):
        results.append({"name": name, "passed": bool(passed), "detail": str(detail)})
        print(("PASS " if passed else "FAIL ") + name + (" (%s)" % detail if detail != "" else ""), flush=True)
        return passed

    base = tempfile.mkdtemp(prefix="nvj-remote-dj-")
    track = os.path.join(base, "track.wav")
    write_track(track)
    dj = Dj(options.ffmpeg, track)
    world_port = free_port(socket.SOCK_DGRAM)
    program = Program(os.path.abspath(options.binary), base, dj.address, world_port)
    world = None
    try:
        dj.start()
        if check("the program starts", program.start(420)):
            heard, status = program.wait(lambda s: s["audioActive"], 90.0)
            check("the stream of the DJ is heard without a layer that shows it", heard, status and status.get("audioActive"))
            follows, status = program.wait(lambda s: abs(s["bpm"] - BPM) < 1.0, 90.0)
            check("the tempo of the show follows the DJ", follows, status and status.get("bpm"))
            world = listen_as_world(options.ffmpeg, world_port, 12)
            time.sleep(1.0)
            check("the network output starts", program.press("stream/start"))
            try:
                data = world.communicate(timeout=90)[0]
            except subprocess.TimeoutExpired:
                world.kill()
                data = world.communicate()[0]
            level, on_beat, beside = beat_strength(data)
            check("the world hears the music of the DJ", level > 0.02 and on_beat > 0.6 and on_beat > beside + 0.3, "%.1f s, level %.3f, on the beat %.2f, beside it %.2f" % (len(data) / 16000.0, level, on_beat, beside))
            program.press("stream/stop")
            dj.stop()
            silent, status = program.wait(lambda s: not s["audioActive"], 30.0)
            check("a lost stream is silence", silent, status and status.get("audioActive"))
            dj.start()
            back, status = program.wait(lambda s: s["audioActive"], 60.0)
            check("the sound comes back by itself", back, status and status.get("audioActive"))
        program.stop()
        log = program.log()
        check("the log says that the sound is used", "Stream input sound is used" in log)
        check("the password of the address is not in the log", SECRET not in log)
        check("the choice is saved", program.saved().get("audioDevice") == "live:1", program.saved().get("audioDevice"))
        check("the password is not in the settings", SECRET not in json.dumps(program.saved()))
        if not all(item["passed"] for item in results):
            print("\n".join("    | " + line[:200] for line in log.splitlines()[-40:]), flush=True)
    finally:
        program.stop()
        dj.stop()
        if world is not None and world.poll() is None:
            world.kill()
            world.wait()
        shutil.rmtree(base, ignore_errors=True)
    failed = [item["name"] for item in results if not item["passed"]]
    if options.output:
        with open(options.output, "w", encoding="utf-8") as handle:
            json.dump(results, handle, indent=2)
            handle.write("\n")
    print("%d of %d checks passed" % (len(results) - len(failed), len(results)), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
