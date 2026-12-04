import argparse
import hashlib
import json
import math
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import wave

import x11_server

EXIT_SKIP = 77
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BRIDGE_DIR = os.path.join(ROOT, "integrations", "mixxx")
SHIM_SOURCE = os.path.join(ROOT, "tests", "mixxx", "real", "portmidi_shim.c")
DRIVER_MAPPING = os.path.join(ROOT, "tests", "mixxx", "real", "NyrexVJ-TestDriver.midi.xml")
DEVICES = "NyrexVJ Bridge;NyrexVJ Test Driver"
TRACK_BPM = {1: 120, 2: 128}
RATE_RANGE_GUESS = 0.08


def skip(reason):
    print("mixxx real session: not run, %s" % reason)
    sys.exit(EXIT_SKIP)


def find_tool(*names):
    for name in names:
        path = shutil.which(name)
        if path:
            return path
    return None


def prerequisites(args):
    if not sys.platform.startswith("linux"):
        skip("only Linux is supported (the MIDI port is replaced by a shared library)")
    binary = args.mixxx or os.environ.get("NVJ_MIXXX_BIN") or shutil.which("mixxx")
    if not binary or not os.path.isfile(binary):
        skip("no Mixxx binary (set NVJ_MIXXX_BIN or put mixxx on the PATH)")
    compiler = find_tool("cc", "gcc", "clang")
    if not compiler:
        skip("no C compiler for the MIDI port stand-in")
    for tool in ("ffmpeg", "xdotool"):
        if not shutil.which(tool):
            skip("%s is missing" % tool)
    if not x11_server.available():
        skip("Xvfb is missing")
    for path in (SHIM_SOURCE, DRIVER_MAPPING, os.path.join(BRIDGE_DIR, "NyrexVJ-Bridge.midi.xml"), os.path.join(BRIDGE_DIR, "NyrexVJ-Bridge-scripts.js")):
        if not os.path.isfile(path):
            skip("%s is missing" % path)
    return binary, compiler


def build_shim(compiler, folder):
    os.makedirs(folder, exist_ok=True)
    target = os.path.join(folder, "libportmidi.so.0")
    done = subprocess.run([compiler, "-O2", "-fPIC", "-shared", "-o", target, SHIM_SOURCE, "-Wl,-soname,libportmidi.so.0"], capture_output=True, text=True)
    if done.returncode != 0:
        skip("the MIDI port stand-in did not build: %s" % done.stderr.strip()[:200])
    return folder


def make_track(path, bpm, seconds):
    rate = 44100
    beat = 60.0 / bpm
    samples = bytearray()
    for n in range(int(seconds * rate)):
        since = (n / rate) % beat
        value = 0.0
        if since < 0.03:
            value = 0.8 * math.exp(-since * 120.0) * math.sin(2.0 * math.pi * 900.0 * since)
        samples += struct.pack("<h", int(max(-1.0, min(1.0, value)) * 32767))
    wav = path + ".wav"
    with wave.open(wav, "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(rate)
        handle.writeframes(bytes(samples))
    done = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", wav, "-metadata", "BPM=%d" % bpm, "-metadata", "title=click %d" % bpm, "-c:a", "flac", path], capture_output=True, text=True)
    os.remove(wav)
    if done.returncode != 0 or not os.path.isfile(path):
        skip("ffmpeg could not write the test track: %s" % done.stderr.strip()[:200])


class Port:
    def __init__(self, folder):
        self.out_path = os.path.join(folder, "0.out")
        self.in_path = os.path.join(folder, "1.in")
        open(self.in_path, "ab").close()
        self.messages = []
        self.offset = 0
        self.bpm_bytes = {}
        self.deck = {}
        self.heartbeats = 0
        self.crossfader = {}

    def poll(self):
        try:
            with open(self.out_path, "rb") as handle:
                handle.seek(self.offset)
                data = handle.read()
        except FileNotFoundError:
            return
        end = data.rfind(b"\n")
        if end < 0:
            return
        self.offset += end + 1
        for line in data[: end + 1].decode().splitlines():
            parts = line.split()
            if len(parts) != 4 or parts[1] == "sysex":
                continue
            self.take(int(parts[0]), int(parts[1]), int(parts[2]), int(parts[3]))

    def take(self, ns, status, d1, d2):
        self.messages.append((ns, status, d1, d2))
        if status == 0xBF:
            if d1 == 3:
                self.heartbeats += 1
            if d1 in (1, 33):
                self.crossfader[d1] = d2
            return
        channel = status & 0x0F
        if status & 0xF0 != 0xB0 or channel > 3:
            return
        deck = self.deck.setdefault(channel + 1, {"flags": 0, "bpm": 0.0, "phase": 0.0, "volume": 0, "orientation": 0, "bytes": {}})
        if d1 in (20, 21, 22):
            deck["bytes"][d1] = d2
            if d1 == 22 and all(key in deck["bytes"] for key in (20, 21, 22)):
                deck["bpm"] = ((deck["bytes"][20] << 14) | (deck["bytes"][21] << 7) | deck["bytes"][22]) / 1000.0
        elif d1 in (23, 24):
            deck["bytes"][d1] = d2
            if d1 == 24 and 23 in deck["bytes"]:
                deck["phase"] = ((deck["bytes"][23] << 7) | deck["bytes"][24]) / 16383.0
        elif d1 == 25:
            deck["flags"] = d2
        elif d1 == 26:
            deck["volume"] = d2
        elif d1 == 27:
            deck["orientation"] = d2

    def send(self, status, d1, d2):
        with open(self.in_path, "ab") as handle:
            handle.write(("%02X %02X %02X\n" % (status, d1, d2)).encode())


class Harness:
    def __init__(self, args, binary, workdir, display):
        self.args = args
        self.binary = binary
        self.workdir = workdir
        self.display = display
        self.settings = os.path.join(workdir, "settings")
        self.home = os.path.join(workdir, "home")
        self.midi = os.path.join(workdir, "midi")
        self.shim = os.path.join(workdir, "shim")
        self.tracks = {1: os.path.join(workdir, "click_120.flac"), 2: os.path.join(workdir, "click_128.flac")}
        self.port = None
        self.process = None
        self.log = None
        self.stimuli = []
        self.segments = []
        self.checks = []
        self.version = ""
        self.rate_gain = None

    def environment(self):
        env = dict(os.environ)
        libs = [self.shim]
        extra = os.environ.get("NVJ_MIXXX_LIBS")
        if extra:
            libs.append(extra)
        if env.get("LD_LIBRARY_PATH"):
            libs.append(env["LD_LIBRARY_PATH"])
        env["LD_LIBRARY_PATH"] = os.pathsep.join(libs)
        plugins = os.environ.get("NVJ_MIXXX_QT_PLUGINS")
        if plugins:
            env["QT_PLUGIN_PATH"] = plugins
        env["DISPLAY"] = self.display
        env["HOME"] = self.home
        env["LIBGL_ALWAYS_SOFTWARE"] = "1"
        env["NVJ_PM_DIR"] = self.midi
        env["NVJ_PM_DEVICES"] = DEVICES
        env.pop("WAYLAND_DISPLAY", None)
        return env

    def prepare(self):
        for folder in (self.settings, os.path.join(self.settings, "controllers"), os.path.join(self.home, "Music"), self.midi):
            os.makedirs(folder, exist_ok=True)
        controllers = os.path.join(self.settings, "controllers")
        shutil.copy(os.path.join(BRIDGE_DIR, "NyrexVJ-Bridge.midi.xml"), controllers)
        shutil.copy(os.path.join(BRIDGE_DIR, "NyrexVJ-Bridge-scripts.js"), controllers)
        shutil.copy(DRIVER_MAPPING, controllers)
        with open(os.path.join(self.settings, "mixxx.cfg"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write("[Config]\nVersion 2.4.0\n[Controller]\nNyrexVJ_Bridge 1\nNyrexVJ_Test_Driver 1\n[ControllerPreset]\n")
            handle.write("NyrexVJ_Bridge %s\n" % os.path.join(controllers, "NyrexVJ-Bridge.midi.xml"))
            handle.write("NyrexVJ_Test_Driver %s\n" % os.path.join(controllers, "NyrexVJ-TestDriver.midi.xml"))
        for deck, bpm in TRACK_BPM.items():
            make_track(self.tracks[deck], bpm, 600)
        self.port = Port(self.midi)

    def launch(self, tag):
        command = [self.binary, "--settingsPath", self.settings]
        resources = os.environ.get("NVJ_MIXXX_RESOURCES")
        if resources:
            command += ["--resourcePath", resources]
        command += [self.tracks[1], self.tracks[2]]
        self.log = open(os.path.join(self.workdir, "mixxx_%s.log" % tag), "wb")
        self.launched = time.monotonic_ns()
        self.process = subprocess.Popen(command, env=self.environment(), stdout=self.log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        self.segments.append({"tag": tag, "launchedNs": self.launched, "endedNs": None, "firstMessageNs": None})

    def dismiss_dialogs(self):
        env = dict(os.environ)
        env["DISPLAY"] = self.display
        found = subprocess.run(["xdotool", "search", "--name", "Choose music library directory"], env=env, capture_output=True, text=True)
        for window in found.stdout.split():
            subprocess.run(["xdotool", "key", "--window", window, "Return"], env=env, capture_output=True)

    def wait_for(self, condition, timeout, label, dialogs=False):
        end = time.monotonic() + timeout
        last_dialog = 0.0
        while time.monotonic() < end:
            self.port.poll()
            if condition():
                return True
            if self.process is not None and self.process.poll() is not None:
                self.check(label + ": Mixxx exited early (code %s)" % self.process.returncode, False)
                return False
            if dialogs and time.monotonic() - last_dialog > 2.0:
                last_dialog = time.monotonic()
                self.dismiss_dialogs()
            time.sleep(0.02)
        self.check(label + " (timeout %.0f s)" % timeout, False)
        return False

    def settle(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.port.poll()
            time.sleep(0.02)
        self.port.poll()

    def check(self, label, ok, detail=""):
        self.checks.append({"label": label, "ok": bool(ok), "detail": detail})
        print("  [%s] %s%s" % ("ok" if ok else "FAIL", label, (" - " + detail) if detail else ""))
        return ok

    def stimulate(self, label, messages, expect=None):
        ns = time.monotonic_ns()
        for status, d1, d2 in messages:
            self.port.send(status, d1, d2)
        self.stimuli.append({"ns": ns, "label": label, "midi": [list(m) for m in messages], "expect": expect or {}})
        return ns

    def deck(self, number):
        return self.port.deck.get(number, {"flags": 0, "bpm": 0.0, "phase": 0.0, "volume": 0, "orientation": 0})

    def first_message_after(self, ns, predicate):
        for entry in self.port.messages:
            if entry[0] >= ns and predicate(entry):
                return entry[0]
        return None

    def start_and_wait(self, tag):
        before = len(self.port.messages)
        self.port.deck = {}
        self.launch(tag)
        ok = self.wait_for(lambda: len(self.port.messages) > before and self.port.heartbeats > 0, self.args.startup_timeout, "first heartbeat of Mixxx (%s)" % tag, dialogs=True)
        if not ok:
            return False
        first = self.port.messages[before][0]
        self.segments[-1]["firstMessageNs"] = first
        self.check("%s: Mixxx sends its first message %.1f s after the start" % (tag, (first - self.launched) / 1e9), True)
        loaded = self.wait_for(lambda: all(self.deck(n)["flags"] & 2 for n in (1, 2)), 60.0, "tracks loaded in deck 1 and 2 (%s)" % tag)
        return loaded

    def stop_mixxx(self):
        if self.process is None:
            return
        self.process.send_signal(signal.SIGTERM)
        try:
            self.process.wait(timeout=30)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        self.segments[-1]["endedNs"] = time.monotonic_ns()
        self.port.poll()
        self.log.close()
        self.process = None

    def rate_value(self, parameter):
        return int(round((parameter + 1.0) / 2.0 * 16383.0))

    def rate_messages(self, deck, parameter):
        value = self.rate_value(parameter)
        base = 0x10 if deck == 1 else 0x11
        return [(0xB0, base, value >> 7), (0xB0, base + 0x20, value & 0x7F)]

    def crossfader_messages(self, parameter):
        value = int(round((parameter + 1.0) / 2.0 * 16383.0))
        return [(0xB0, 0x12, value >> 7), (0xB0, 0x32, value & 0x7F)]

    def expected_bpm(self, deck, parameter):
        gain = self.rate_gain if self.rate_gain is not None else RATE_RANGE_GUESS
        return TRACK_BPM[deck] * (1.0 + gain * parameter)

    def play(self, deck, on, label):
        button = 0x01 if deck == 1 else 0x02
        want = 1 if on else 0
        if (self.deck(deck)["flags"] & 1) == want:
            self.check("%s: the deck already is in that state" % label, False)
            return False
        ns = self.stimulate(label, [(0xB0, button, 0x7F), (0xB0, button, 0x00)], {"deck": deck, "playing": on})
        ok = self.wait_for(lambda: (self.deck(deck)["flags"] & 1) == want, 10.0, label)
        reported = self.first_message_after(ns, lambda e: e[1] == 0xB0 + deck - 1 and e[2] == 25 and (e[3] & 1) == want)
        if ok and reported:
            self.check("%s: Mixxx reported the new state after %.0f ms" % (label, (reported - ns) / 1e6), True)
        return ok

    def set_rate(self, deck, parameter, label, learn=False, tolerance=0.02):
        self.stimulate(label, self.rate_messages(deck, parameter), {"deck": deck, "ratePosition": parameter})
        self.settle(1.2)
        measured = self.deck(deck)["bpm"]
        base = TRACK_BPM[deck]
        if learn:
            gain = (measured / base - 1.0) / parameter
            self.rate_gain = gain
            self.check("%s: tempo moved from %d to %.3f BPM, gain %+.4f per unit of the rate control" % (label, base, measured, gain), abs(abs(gain) - RATE_RANGE_GUESS) < 0.001)
        else:
            expected = self.expected_bpm(deck, parameter)
            self.check("%s: tempo %.3f BPM against %.3f from the measured gain" % (label, measured, expected), abs(measured - expected) < tolerance)
        self.stimuli[-1]["expect"]["bpm"] = measured
        return measured

    def wait_for_tempo(self, label):
        started = time.monotonic_ns()
        ok = self.wait_for(lambda: self.deck(1)["bpm"] > 0.0 and self.deck(2)["bpm"] > 0.0, 30.0, "tempo of both decks known (%s)" % label)
        if ok:
            self.check("%s: both decks report a tempo %.0f ms after the tracks counted as loaded" % (label, (time.monotonic_ns() - started) / 1e6), True)
        return ok

    def scenario(self):
        print("scenario 1: play, tempo, tempo jump, second deck, crossfader, stop, seek")
        self.wait_for_tempo("first start")
        self.check("deck 1 starts at the tempo of its tag (120)", abs(self.deck(1)["bpm"] - 120.0) < 0.002, "%.3f" % self.deck(1)["bpm"])
        self.check("deck 2 starts at the tempo of its tag (128)", abs(self.deck(2)["bpm"] - 128.0) < 0.002, "%.3f" % self.deck(2)["bpm"])
        self.check("no deck plays before the first command", self.deck(1)["flags"] & 1 == 0 and self.deck(2)["flags"] & 1 == 0)
        self.check("decks 3 and 4 report nothing loaded", all(self.deck(n)["flags"] & 2 == 0 for n in (3, 4)))
        if not self.play(1, True, "play deck 1"):
            return
        self.settle(4.0)
        self.set_rate(1, -1.0, "rate -1.0 on deck 1", learn=True)
        self.set_rate(1, -0.5, "rate -0.5 on deck 1")
        self.set_rate(1, 1.0, "tempo jump from rate -0.5 to +1.0 on deck 1")
        self.set_rate(1, 0.5, "rate +0.5 on deck 1", tolerance=0.1)
        self.set_rate(1, 0.0, "rate 0 on deck 1")
        self.play(2, True, "play deck 2")
        self.settle(3.0)
        self.set_rate(2, -0.25, "rate -0.25 on deck 2", tolerance=0.05)
        for step in range(9):
            self.stimulate("crossfader %d of 8" % step, self.crossfader_messages(-1.0 + step * 0.25), {"crossfader": -1.0 + step * 0.25})
            self.settle(0.3)
        crossfader = (self.port.crossfader.get(1, 0) << 7) | self.port.crossfader.get(33, 0)
        self.check("crossfader at the right end reported as %d of 16383" % crossfader, crossfader > 16300)
        self.stimulate("volume of deck 1 to 0", [(0xB0, 0x14, 0x00)], {"deck": 1, "volume": 0})
        self.settle(1.2)
        self.check("volume of deck 1 reported as 0", self.deck(1)["volume"] == 0, str(self.deck(1)["volume"]))
        self.stimulate("volume of deck 1 back to full", [(0xB0, 0x14, 0x7F)], {"deck": 1, "volume": 127})
        self.settle(1.2)
        self.stimulate("deck 2 becomes sync leader", [(0xB0, 0x19, 0x7F), (0xB0, 0x19, 0x00)], {"deck": 2, "syncLeader": True})
        self.settle(1.5)
        self.check("sync leader flag of deck 2 reported", self.deck(2)["flags"] & 4 != 0, str(self.deck(2)["flags"]))
        self.stimulate("seek deck 2 to the middle of the track", [(0xB0, 0x17, 0x40)], {"deck": 2, "seek": True})
        self.settle(2.0)
        self.play(1, False, "stop deck 1")
        self.settle(2.0)

    def restart_scenario(self):
        print("scenario 2: Mixxx closed and started again")
        self.stop_mixxx()
        stopped = time.monotonic_ns()
        self.settle(4.0)
        self.check("no message while Mixxx is closed", not any(entry[0] > stopped + 500_000_000 for entry in self.port.messages))
        if not self.start_and_wait("restart"):
            return
        self.wait_for_tempo("restart")
        self.check("the second start reports the tempo of deck 1 again (120)", abs(self.deck(1)["bpm"] - 120.0) < 0.5, "%.3f" % self.deck(1)["bpm"])
        self.play(1, True, "play deck 1 after the restart")
        self.settle(4.0)
        self.play(1, False, "stop deck 1 after the restart")
        self.settle(1.5)

    def analysis(self):
        origin = self.segments[0]["firstMessageNs"]
        report = {"messages": len(self.port.messages)}
        report["intervals"] = {}
        beats = {}
        for index, entry in enumerate(self.port.messages):
            if entry[1] == 0xBF and entry[2] == 3:
                beats.setdefault("heartbeat", []).append(entry[0])
            if entry[1] & 0xF0 == 0xB0 and entry[2] == 24:
                beats.setdefault("phase %d" % ((entry[1] & 0x0F) + 1), []).append(entry[0])
        for key, times in beats.items():
            gaps = [(b - a) / 1e6 for a, b in zip(times, times[1:]) if (b - a) < 3.0e9]
            if len(gaps) > 4:
                gaps.sort()
                report["intervals"][key] = {"count": len(gaps), "p50": gaps[len(gaps) // 2], "p95": gaps[int(len(gaps) * 0.95)], "max": gaps[-1], "min": gaps[0]}
        report["segments"] = [{"tag": s["tag"], "startupSeconds": (s["firstMessageNs"] - s["launchedNs"]) / 1e9 if s["firstMessageNs"] else None} for s in self.segments]
        report["gapBetweenRunsSeconds"] = None
        if len(self.segments) > 1 and self.segments[0]["endedNs"] and self.segments[1]["firstMessageNs"]:
            report["gapBetweenRunsSeconds"] = (self.segments[1]["firstMessageNs"] - self.segments[0]["endedNs"]) / 1e9
        report["phaseAgainstTempo"] = self.phase_against_tempo()
        report["rateGain"] = self.rate_gain
        report["checks"] = {"total": len(self.checks), "failed": len([c for c in self.checks if not c["ok"]])}
        report["origin"] = origin
        return report

    def phase_against_tempo(self):
        samples = {}
        bytes_state = {}
        deck_bpm = {}
        last_flags = {}
        for ns, status, d1, d2 in self.port.messages:
            if status & 0xF0 != 0xB0 or status == 0xBF:
                continue
            deck = (status & 0x0F) + 1
            state = bytes_state.setdefault(deck, {})
            if d1 in (20, 21, 22, 23):
                state[d1] = d2
                if d1 == 22 and len(state) >= 3 and all(k in state for k in (20, 21, 22)):
                    deck_bpm[deck] = ((state[20] << 14) | (state[21] << 7) | state[22]) / 1000.0
            elif d1 == 25:
                last_flags[deck] = d2
            elif d1 == 24 and 23 in state:
                phase = ((state[23] << 7) | d2) / 16383.0
                if last_flags.get(deck, 0) & 1 and deck in deck_bpm:
                    samples.setdefault(deck, []).append((ns, phase, deck_bpm[deck]))
        errors = []
        for deck, rows in samples.items():
            for (t0, p0, b0), (t1, p1, b1) in zip(rows, rows[1:]):
                dt = (t1 - t0) / 1e9
                if dt <= 0.0 or dt > 0.2 or abs(b1 - b0) > 0.001:
                    continue
                expected = b1 * dt / 60.0
                delta = (p1 - p0) % 1.0
                if delta > 0.5:
                    delta -= 1.0
                errors.append(delta - expected)
        if not errors:
            return None
        errors.sort()
        absolute = sorted(abs(e) for e in errors)
        return {"count": len(errors), "medianAbs": absolute[len(absolute) // 2], "p95Abs": absolute[int(len(absolute) * 0.95)], "maxAbs": absolute[-1], "unit": "beats between two consecutive phase messages"}

    def session_json(self):
        origin = self.segments[0]["firstMessageNs"]
        rows = [[round((ns - origin) / 1e6, 3), status, d1, d2] for ns, status, d1, d2 in self.port.messages]
        stimuli = [{"ms": round((s["ns"] - origin) / 1e6, 3), "label": s["label"], "expect": s["expect"]} for s in self.stimuli]
        segments = [{"tag": s["tag"], "startMs": round((s["firstMessageNs"] - origin) / 1e6, 3) if s["firstMessageNs"] else None, "endMs": round((s["endedNs"] - origin) / 1e6, 3) if s["endedNs"] else None} for s in self.segments]
        return {
            "kind": "recording of a real Mixxx",
            "mixxx": self.version,
            "mixxxBinarySha256": hashlib.sha256(open(self.binary, "rb").read()).hexdigest(),
            "transport": "text file written by a stand-in for libportmidi; no operating system MIDI port was involved",
            "audio": "Mixxx ran without a sound device",
            "protocol": 1,
            "tracks": {"1": "120 BPM tag, generated clicks", "2": "128 BPM tag, generated clicks"},
            "rateGain": self.rate_gain,
            "messageFields": ["ms", "status", "data1", "data2"],
            "messages": rows,
            "stimuli": stimuli,
            "segments": segments,
        }

    def read_version(self):
        for name in sorted(os.listdir(self.workdir)):
            if name.startswith("mixxx_") and name.endswith(".log"):
                with open(os.path.join(self.workdir, name), "r", errors="replace") as handle:
                    match = re.search(r'current version "([^"]+)"', handle.read())
                    if match:
                        return match.group(1)
        return ""


def main():
    parser = argparse.ArgumentParser(description="Runs the NyrexVJ Mixxx script in a real Mixxx and records what it sends")
    parser.add_argument("--mixxx", help="path of the Mixxx binary (or NVJ_MIXXX_BIN)")
    parser.add_argument("--session-out", help="write the recording as JSON")
    parser.add_argument("--report-out", help="write the measured numbers as JSON")
    parser.add_argument("--keep", action="store_true", help="keep the working folder")
    parser.add_argument("--startup-timeout", type=float, default=150.0)
    parser.add_argument("--no-restart", action="store_true")
    args = parser.parse_args()
    binary, compiler = prerequisites(args)
    workdir = tempfile.mkdtemp(prefix="nvj_mixxx_real_")
    server, display = x11_server.start_server(1280, 800)
    if server is None:
        shutil.rmtree(workdir, ignore_errors=True)
        skip("no X server could be started")
    harness = Harness(args, binary, workdir, display)
    code = 0
    try:
        build_shim(compiler, harness.shim)
        harness.prepare()
        print("mixxx real session in %s" % workdir)
        if not harness.start_and_wait("first"):
            code = 1
        else:
            harness.scenario()
            if not args.no_restart:
                harness.restart_scenario()
    finally:
        if harness.process is not None:
            harness.stop_mixxx()
        x11_server.stop_server(server)
    harness.version = harness.read_version()
    if harness.segments and harness.segments[0]["firstMessageNs"]:
        report = harness.analysis()
        report["mixxxVersion"] = harness.version
        report["failedChecks"] = [c for c in harness.checks if not c["ok"]]
        print(json.dumps({k: v for k, v in report.items() if k not in ("origin",)}, indent=2))
        if args.session_out:
            with open(args.session_out, "w", encoding="utf-8", newline="\n") as handle:
                json.dump(harness.session_json(), handle, separators=(",", ":"))
        if args.report_out:
            with open(args.report_out, "w", encoding="utf-8", newline="\n") as handle:
                json.dump(report, handle, indent=2)
        if report["checks"]["failed"]:
            code = 1
    else:
        code = 1
    if args.keep:
        print("working folder kept: %s" % workdir)
    else:
        shutil.rmtree(workdir, ignore_errors=True)
    print("mixxx real session: %s" % ("failed" if code else "passed"))
    sys.exit(code)


if __name__ == "__main__":
    main()
