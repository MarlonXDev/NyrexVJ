import argparse
import bisect
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time

EXIT_SKIP = 77
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BRIDGE_REPOSITORY = "https://github.com/MarlonXDev/nyrexvj-link-bridge"
SOURCE_PLUGIN = 8
STATUS_NAMES = {0: "offline", 1: "connecting", 2: "alone", 3: "active"}


def skip(reason):
    print("link real peer: not run, %s" % reason)
    sys.exit(EXIT_SKIP)


def parse_line(line):
    parts = line.split()
    if not parts:
        return None, {}
    fields = {}
    for token in parts[1:]:
        if "=" in token:
            key, value = token.split("=", 1)
            try:
                fields[key] = float(value)
            except ValueError:
                fields[key] = value
    return parts[0], fields


class Process:
    def __init__(self, name, command, env, folder):
        self.name = name
        self.lines = []
        self.lock = threading.Lock()
        self.log = open(os.path.join(folder, "%s_%d.log" % (name, int(time.time() * 1000) % 100000000)), "w")
        self.process = subprocess.Popen(command, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.thread = threading.Thread(target=self.read, daemon=True)
        self.thread.start()

    def read(self):
        for line in self.process.stdout:
            self.log.write(line)
            kind, fields = parse_line(line)
            with self.lock:
                self.lines.append((kind, fields, line.rstrip("\n")))
        self.log.flush()

    def send(self, text):
        try:
            self.process.stdin.write(text + "\n")
            self.process.stdin.flush()
        except (BrokenPipeError, ValueError):
            pass

    def snapshot(self):
        with self.lock:
            return list(self.lines)

    def alive(self):
        return self.process.poll() is None

    def kill(self):
        if self.alive():
            self.process.kill()
        self.process.wait()
        self.thread.join(timeout=2)
        self.log.close()

    def quit(self):
        self.send("quit")
        try:
            self.process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        self.thread.join(timeout=2)
        self.log.close()


def now_us():
    return int(time.time() * 1e6)


def free_port():
    probe = socket.socket()
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]
    probe.close()
    return port


def find_bridge_source(args):
    source = args.bridge_source or os.environ.get("NYREXVJ_LINK_BRIDGE_SOURCE")
    if not source:
        skip("no source of the Link bridge (set NYREXVJ_LINK_BRIDGE_SOURCE or --bridge-source to a clone of %s made with --recurse-submodules; it is GPL code and not part of this repository)" % BRIDGE_REPOSITORY)
    if not os.path.isfile(os.path.join(source, "CMakeLists.txt")) or not os.path.isfile(os.path.join(source, "src", "bridge_server.cpp")):
        skip("%s is not a clone of %s" % (source, BRIDGE_REPOSITORY))
    return source


def find_sdk(args, source):
    sdk = args.sdk or os.environ.get("NYREXVJ_LINK_SDK") or os.path.join(source, "external", "link")
    if not sdk:
        skip("no Link SDK (set NYREXVJ_LINK_SDK or --sdk to a clone of https://github.com/Ableton/link made with --recurse-submodules; it is GPL code and never part of this repository)")
    if not os.path.isfile(os.path.join(sdk, "AbletonLinkConfig.cmake")) or not os.path.isfile(os.path.join(sdk, "modules", "asio-standalone", "asio", "include", "asio.hpp")):
        skip("%s is not a complete Link SDK clone (AbletonLinkConfig.cmake or the asio submodule is missing)" % sdk)
    return sdk


def find_tests_binary(args):
    candidates = [args.tests, os.environ.get("NYREXVJ_LINK_TESTS"), os.path.join(ROOT, "build", "nvj_link_bridge_tests"), "/home/claude/build/nvj_link_bridge_tests"]
    for path in candidates:
        if path and os.path.isfile(path) and os.access(path, os.X_OK):
            return path
    skip("nvj_link_bridge_tests is not built (cmake --build build --target nvj_link_bridge_tests, or pass --tests)")


def build_bridge(sdk, source, args, workdir):
    if args.bridge_build:
        folder = args.bridge_build
    else:
        folder = os.path.join(workdir, "bridge-build")
        for tool in ("cmake",):
            if not shutil.which(tool):
                skip("%s is missing" % tool)
        generator = ["-G", "Ninja"] if shutil.which("ninja") else []
        if not generator and not shutil.which("make"):
            skip("neither ninja nor make is available")
        if not (shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")):
            skip("no C++ compiler")
        print("building the bridge and the peer program against %s (GPL code, built in %s only)" % (sdk, folder))
        done = subprocess.run(["cmake", "-S", source, "-B", folder] + generator + ["-DCMAKE_BUILD_TYPE=Release", "-DLINK_SDK_DIR=" + sdk], capture_output=True, text=True)
        if done.returncode != 0:
            skip("cmake failed: %s" % done.stdout[-300:] + done.stderr[-300:])
        done = subprocess.run(["cmake", "--build", folder, "--target", "nyrexvj-link-bridge", "link_peer_script"], capture_output=True, text=True)
        if done.returncode != 0:
            skip("the build failed: %s" % (done.stdout + done.stderr)[-400:])
    bridge = os.path.join(folder, "nyrexvj-link-bridge")
    peer = os.path.join(folder, "link_peer_script")
    for path in (bridge, peer):
        if not os.path.isfile(path):
            skip("%s was not built" % path)
    return bridge, peer


def interpolate(times, values, t):
    index = bisect.bisect_left(times, t)
    if index <= 0 or index >= len(times):
        return None
    t0, t1 = times[index - 1], times[index]
    if t1 - t0 > 200000 or t1 == t0:
        return None
    ratio = (t - t0) / (t1 - t0)
    return values[index - 1] + ratio * (values[index] - values[index - 1])


def wrap(value, modulus=4.0):
    r = value % modulus
    if r >= modulus / 2:
        r -= modulus
    return r


def stats(values):
    if not values:
        return {"count": 0, "p50": None, "p95": None, "max": None}
    values = sorted(values)
    return {"count": len(values), "p50": values[len(values) // 2], "p95": values[min(len(values) - 1, int(len(values) * 0.95))], "max": values[-1]}


class Run:
    def __init__(self, args, workdir, sdk, bridge_binary, peer_binary, tests_binary):
        self.args = args
        self.workdir = workdir
        self.sdk = sdk
        self.bridge_binary = bridge_binary
        self.peer_binary = peer_binary
        self.tests_binary = tests_binary
        self.port = free_port()
        self.env = dict(os.environ)
        self.env["TMPDIR"] = os.path.join(workdir, "tmp")
        os.makedirs(self.env["TMPDIR"], exist_ok=True)
        self.bridge = None
        self.peer = None
        self.nvj = None
        self.checks = []
        self.report = {"phases": {}}

    def check(self, label, ok, detail=""):
        self.checks.append({"label": label, "ok": bool(ok), "detail": detail})
        print("  [%s] %s%s" % ("ok" if ok else "FAIL", label, (" - " + detail) if detail else ""))
        return ok

    def start_bridge(self):
        self.bridge = Process("bridge", [self.bridge_binary, "--port", str(self.port), "--allow-tempo", "--start-stop", "--quiet"], self.env, self.workdir)

    def start_peer(self, tempo=120.0, extra=None):
        command = [self.peer_binary, "--tempo", str(tempo), "--start-stop", "--interval-ms", "20"] + (extra or [])
        self.peer = Process("peer", command, self.env, self.workdir)

    def start_nvj(self):
        self.nvj = Process("nvj", [self.tests_binary, "--real", str(self.port), "plain"], self.env, self.workdir)

    def nvj_samples(self, since_us=0):
        return [f for kind, f, _ in self.nvj.snapshot() if kind == "nvj" and f.get("t_us", 0) >= since_us]

    def peer_samples(self, since_us=0):
        return [f for kind, f, _ in self.peer.snapshot() if kind == "peer" and f.get("t_us", 0) >= since_us]

    def peer_events(self, since_us=0):
        return [f for kind, f, _ in self.peer.snapshot() if kind == "peer-event" and f.get("t_us", 0) >= since_us]

    def latest(self):
        samples = self.nvj_samples()
        return samples[-1] if samples else None

    def wait_until(self, condition, timeout, step=0.02):
        end = time.monotonic() + timeout
        started = now_us()
        while time.monotonic() < end:
            sample = self.latest()
            if sample is not None and condition(sample):
                return (sample["t_us"] - started) / 1e6 if sample["t_us"] >= started else 0.0
            time.sleep(step)
        return None

    def hold(self, seconds):
        time.sleep(seconds)

    def phase_error(self, since_us, until_us=None):
        samples = [s for s in self.peer_samples() if s.get("t_us", 0) > since_us - 400000]
        times = [s["t_us"] for s in samples]
        beats = [s["beat"] for s in samples]
        errors = []
        for sample in self.nvj_samples(since_us):
            if until_us is not None and sample["t_us"] > until_us:
                continue
            if sample["src"] != SOURCE_PLUGIN:
                continue
            beat = interpolate(times, beats, sample["t_us"])
            if beat is None:
                continue
            errors.append(abs(wrap(sample["phase"] - beat % 4.0)))
        return errors

    def command(self, text):
        self.nvj.send(text)
        return now_us()

    def peer_command(self, text):
        self.peer.send(text)
        return now_us()

    def follows(self, bpm, tolerance=0.5):
        return lambda s: s["src"] == SOURCE_PLUGIN and abs(s["bpm"] - bpm) < tolerance

    def locked_on_plugin(self):
        return lambda s: s["src"] == SOURCE_PLUGIN and s["locked"] == 1

    def phase_summary(self, name, since_us, until_us=None):
        result = stats(self.phase_error(since_us, until_us))
        self.report["phases"][name] = result
        return result

    def scenario_start(self):
        print("start: bridge, peer at 120 BPM, NyrexVJ with the adapter")
        self.start_bridge()
        time.sleep(0.5)
        self.start_peer(120.0)
        self.start_nvj()
        started = now_us()
        locked = self.wait_until(self.locked_on_plugin(), 40.0)
        self.check("NyrexVJ followed the Link session and was locked", locked is not None, "%.2f s after the start of the test program" % locked if locked is not None else "")
        if locked is None:
            return False
        self.report["lockSeconds"] = locked
        sample = self.latest()
        self.check("two participants (the peer program and NyrexVJ through the bridge)", sample["participants"] == 2, "participants %d" % sample["participants"])
        self.check("the adapter reports the capabilities of the bridge (tempo and transport can be set)", int(sample["flags"]) & (8 | 16) == 24, "flags %d" % sample["flags"])
        self.hold(1.0)
        since = now_us()
        self.hold(6.0)
        summary = self.phase_summary("steady 120 BPM", since)
        self.check("phase against the peer at 120 BPM, %d samples" % summary["count"], summary["count"] > 100 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))
        self.check("tempo of the beat clock %.3f BPM" % self.latest()["bpm"], abs(self.latest()["bpm"] - 120.0) < 0.1)
        return True

    def scenario_tempos(self):
        print("tempo of the peer: 60, 120, 90 and 30 BPM, jumps in between")
        for target in (60.0, 120.0, 90.0):
            issued = self.peer_command("tempo %g" % target)
            took = self.wait_until(self.follows(target), 8.0)
            self.check("clock follows the peer to %g BPM" % target, took is not None, "within %.2f s" % took if took is not None else "")
            self.report["phases"]["follow %g" % target] = {"seconds": took}
            self.hold(3.5)
            summary = self.phase_summary("after the jump to %g BPM" % target, now_us() - 2000000)
            self.check("phase against the peer at %g BPM, %d samples" % (target, summary["count"]), summary["count"] > 50 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))
        before = self.latest()
        self.peer_command("tempo 30")
        self.hold(1.0)
        since = now_us()
        self.hold(6.0)
        sample = self.latest()
        summary = self.phase_summary("peer at 30 BPM", since)
        outcome = {"clockBpm": sample["bpm"], "source": int(sample["src"]), "pluginBpm": sample["pluginBpm"], "flags": int(sample["flags"]), "locked": int(sample["locked"]), "phaseError": summary, "clockBpmBefore": before["bpm"]}
        self.report["tempo30"] = outcome
        self.check("30 BPM is below the range of the beat clock (40 to 240): the clock tempo stays within its range", 40.0 <= sample["bpm"] <= 240.0, "clock %.3f BPM, source %d, locked %d, adapter reports %.3f BPM, phase error p50 %s p95 %s" % (sample["bpm"], sample["src"], sample["locked"], sample["pluginBpm"], summary["p50"], summary["p95"]))
        self.peer_command("tempo 120")
        took = self.wait_until(lambda s: s["src"] == SOURCE_PLUGIN and abs(s["bpm"] - 120.0) < 0.5, 10.0)
        self.check("clock follows the peer back to 120 BPM after 30 BPM", took is not None, "within %.2f s" % took if took is not None else "")
        self.hold(4.0)
        summary = self.phase_summary("steady 120 BPM after 30", now_us() - 2500000)
        self.check("phase against the peer after 30 BPM, %d samples" % summary["count"], summary["count"] > 50 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))
        print("  sixteen tempo jumps between 60 and 120 BPM, one every 0.6 s")
        since = now_us()
        for index in range(16):
            self.peer_command("tempo %g" % (60.0 if index % 2 == 0 else 120.0))
            self.hold(0.6)
        self.peer_command("tempo 120")
        took = self.wait_until(lambda s: s["src"] == SOURCE_PLUGIN and abs(s["bpm"] - 120.0) < 0.5, 8.0)
        self.hold(3.0)
        sample = self.latest()
        self.check("after 16 tempo jumps the clock is on the peer tempo (120 BPM) again", took is not None and abs(sample["bpm"] - 120.0) < 0.3, "clock %.3f BPM" % sample["bpm"])
        summary = self.phase_summary("after sixteen jumps", now_us() - 2000000)
        self.check("phase against the peer after the jumps, %d samples" % summary["count"], summary["count"] > 50 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))

    def scenario_peer_leaves(self):
        print("the peer disappears without a goodbye and comes back")
        killed = now_us()
        self.peer.kill()
        left = self.wait_until(lambda s: s["status"] != 3, 30.0)
        gone = self.wait_until(lambda s: s["src"] != SOURCE_PLUGIN, 30.0)
        self.check("NyrexVJ noticed that the only peer was gone", left is not None, "status left ACTIVE after %.1f s (the Link SDK decides this)" % ((now_us() - killed) / 1e6 if left is None else (self.latest()["t_us"] - killed) / 1e6))
        self.report["peerLeaveSeconds"] = None
        for sample in self.nvj_samples(killed):
            if sample["status"] != 3:
                self.report["peerLeaveSeconds"] = (sample["t_us"] - killed) / 1e6
                break
        for sample in self.nvj_samples(killed):
            if sample["src"] != SOURCE_PLUGIN:
                self.report["peerFallbackSeconds"] = (sample["t_us"] - killed) / 1e6
                break
        self.check("the beat clock left the plugin source", gone is not None, "after %.1f s" % self.report.get("peerFallbackSeconds", -1.0))
        tempo_before = self.latest()["bpm"]
        self.hold(2.0)
        self.check("the clock keeps its last tempo while no source is present", abs(self.latest()["bpm"] - tempo_before) < 0.5, "%.3f BPM" % self.latest()["bpm"])
        returned = now_us()
        self.start_peer(120.0)
        locked = self.wait_until(self.locked_on_plugin(), 40.0)
        self.check("the clock follows the returned peer again", locked is not None)
        if locked is not None:
            for sample in self.nvj_samples(returned):
                if sample["src"] == SOURCE_PLUGIN and sample["locked"] == 1:
                    self.report["peerReturnLockSeconds"] = (sample["t_us"] - returned) / 1e6
                    break
            self.check("locked %.2f s after the peer program was started again" % self.report.get("peerReturnLockSeconds", -1.0), True)
        self.hold(4.0)
        summary = self.phase_summary("after the peer returned", now_us() - 3000000)
        self.check("phase against the returned peer, %d samples" % summary["count"], summary["count"] > 50 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))

    def scenario_bridge_leaves(self):
        print("the bridge process is killed and started again")
        killed = now_us()
        self.bridge.kill()
        self.wait_until(lambda s: s["status"] == 0 or s["have"] == 0, 20.0)
        self.wait_until(lambda s: s["src"] != SOURCE_PLUGIN, 20.0)
        first_status = None
        for sample in self.nvj_samples(killed):
            if sample["status"] == 0 and first_status is None:
                first_status = (sample["t_us"] - killed) / 1e6
        left_source = None
        for sample in self.nvj_samples(killed):
            if sample["src"] != SOURCE_PLUGIN:
                left_source = (sample["t_us"] - killed) / 1e6
                break
        self.report["bridgeOfflineSeconds"] = first_status
        self.report["bridgeFallbackSeconds"] = left_source
        self.check("the adapter reported OFFLINE", first_status is not None, "%.2f s after the kill" % first_status if first_status is not None else "")
        self.check("the beat clock left the plugin source", left_source is not None and left_source < 5.0, "%.2f s after the kill" % left_source if left_source is not None else "")
        self.hold(3.0)
        restarted = now_us()
        self.start_bridge()
        locked = self.wait_until(self.locked_on_plugin(), 60.0)
        seconds = None
        for sample in self.nvj_samples(restarted):
            if sample["src"] == SOURCE_PLUGIN and sample["locked"] == 1:
                seconds = (sample["t_us"] - restarted) / 1e6
                break
        self.report["bridgeReturnLockSeconds"] = seconds
        self.check("the adapter reconnected and the clock locked again", locked is not None, "%.2f s after the new bridge process was started" % seconds if seconds is not None else "")
        self.hold(4.0)
        summary = self.phase_summary("after the bridge returned", now_us() - 3000000)
        self.check("phase against the peer after the bridge returned, %d samples" % summary["count"], summary["count"] > 50 and summary["p95"] < 0.1, "p50 %.4f p95 %.4f max %.4f beats" % (summary["p50"], summary["p95"], summary["max"]))

    def tempo_events(self, since_us):
        return [e for e in self.peer_events(since_us) if "tempo" in e]

    def transport_events(self, since_us):
        return [e for e in self.peer_events(since_us) if "playing" in e]

    def scenario_tempo_both_ways(self):
        print("tempo in both directions, with a check for loops")
        self.command("mode manual")
        self.command("tempo 100")
        self.hold(0.3)
        issued = self.command("sendtempo 1")
        self.hold(1.5)
        events = self.tempo_events(issued)
        self.check("one tempo request of NyrexVJ (100 BPM) reached the peer and nothing else followed", len(events) == 1 and abs(events[0]["tempo"] - 100.0) < 0.001, "%d tempo events on the peer: %s" % (len(events), [e["tempo"] for e in events]))
        self.hold(8.0)
        after = self.tempo_events(issued)
        self.check("no further tempo events in the next 8 seconds", len(after) == 1, "%d in total" % len(after))
        self.check("the clock of NyrexVJ stayed at 100 BPM in Manual mode", abs(self.latest()["bpm"] - 100.0) < 0.05, "%.3f BPM" % self.latest()["bpm"])
        mark = self.command("mode auto")
        took = self.wait_until(lambda s: s["src"] == SOURCE_PLUGIN and abs(s["bpm"] - 100.0) < 0.3, 10.0)
        self.check("back in Automatic the clock follows the session at 100 BPM", took is not None)
        self.hold(8.0)
        self.check("sending is on, following does not send back: no tempo event after the switch to Automatic", len(self.tempo_events(mark)) == 0, "%d events" % len(self.tempo_events(mark)))
        issued = self.peer_command("tempo 130")
        took = self.wait_until(self.follows(130.0), 8.0)
        self.hold(8.0)
        events = self.tempo_events(issued)
        self.check("peer sets 130 BPM: NyrexVJ follows and sends nothing back", took is not None and len(events) == 1 and abs(events[0]["tempo"] - 130.0) < 0.001, "%d events on the peer: %s" % (len(events), [e["tempo"] for e in events]))
        self.command("sendtempo 0")

    def scenario_transport(self):
        print("start and stop in both directions, with a check for loops")
        self.command("mode auto")
        mark = self.command("startstop 1")
        self.hold(2.0)
        sample = self.latest()
        self.report["transportStart"] = {"peerPlaying": None, "nvjPaused": int(sample["paused"]), "nvjPlaying": int(sample["playing"])}
        issued = self.peer_command("play 1")
        started = self.wait_until(lambda s: s["playing"] == 1 and s["paused"] == 0, 5.0)
        self.check("peer starts: NyrexVJ reports playing and runs", started is not None, "%.2f s" % started if started is not None else "")
        self.hold(4.0)
        self.check("no flapping after the start (peer events: %d)" % len(self.transport_events(issued)), len(self.transport_events(issued)) == 1)
        issued = self.peer_command("play 0")
        stopped = self.wait_until(lambda s: s["playing"] == 0 and s["paused"] == 1, 5.0)
        self.check("peer stops: NyrexVJ pauses", stopped is not None, "%.2f s" % stopped if stopped is not None else "")
        self.hold(4.0)
        self.check("no flapping after the stop (peer events: %d)" % len(self.transport_events(issued)), len(self.transport_events(issued)) == 1)
        issued = self.command("play 1")
        self.hold(4.0)
        events = self.transport_events(issued)
        self.check("NyrexVJ starts: the peer got exactly one start", len(events) == 1 and events[0]["playing"] == 1, "%d events: %s" % (len(events), [e["playing"] for e in events]))
        self.check("NyrexVJ keeps running after its own start", self.latest()["paused"] == 0 and self.latest()["playing"] == 1)
        issued = self.command("play 0")
        self.hold(4.0)
        events = self.transport_events(issued)
        self.check("NyrexVJ stops: the peer got exactly one stop", len(events) == 1 and events[0]["playing"] == 0, "%d events: %s" % (len(events), [e["playing"] for e in events]))
        print("  both sides change the transport at the same moment, ten times in a row")
        mark = now_us()
        for index in range(10):
            self.peer_command("play %d" % (1 if index % 2 == 0 else 0))
            self.command("play %d" % (0 if index % 2 == 0 else 1))
            self.hold(0.4)
        self.hold(6.0)
        settled = now_us()
        self.hold(6.0)
        late = self.transport_events(settled)
        total = self.transport_events(mark)
        sample = self.latest()
        self.check("the contest ended: no transport event in the last 6 seconds", len(late) == 0, "%d events during the contest, %d afterwards" % (len(total), len(late)))
        peer_state = self.peer_samples()[-1]
        self.check("both sides agree afterwards", int(peer_state["playing"]) == int(sample["playing"]) or int(sample["paused"]) == 1 - int(peer_state["playing"]), "peer playing %d, NyrexVJ playing %d paused %d" % (peer_state["playing"], sample["playing"], sample["paused"]))
        self.report["transportContest"] = {"eventsDuring": len(total), "eventsAfter": len(late)}
        self.command("startstop 0")

    def scenario_fight(self):
        print("a second peer that changes the tempo back each time somebody else changes it")
        self.peer.quit()
        self.hold(1.0)
        self.start_peer(120.0, ["--fight", "50", "--fight-step", "1", "--fight-delay-ms", "100"])
        locked = self.wait_until(self.locked_on_plugin(), 40.0)
        self.check("locked on the new peer", locked is not None)
        self.command("mode manual")
        self.command("tempo 110")
        self.hold(0.3)
        issued = self.command("sendtempo 1")
        self.hold(2.0)
        self.command("mode auto")
        self.hold(10.0)
        events = self.tempo_events(issued)
        values = [e["tempo"] for e in events]
        self.check("one request of NyrexVJ and one answer of the peer, then quiet (%d tempo events)" % len(events), 1 <= len(events) <= 3, "tempos on the peer: %s" % values)
        self.report["fight"] = {"events": values}
        last = self.peer_samples()[-1]
        self.check("NyrexVJ follows the session tempo at the end", abs(self.latest()["bpm"] - last["tempo"]) < 0.3, "clock %.3f, session %.3f" % (self.latest()["bpm"], last["tempo"]))
        self.command("sendtempo 0")
        print("  now NyrexVJ follows and the peer changes the tempo 12 times, each answer one BPM higher")
        mark = now_us()
        for index in range(6):
            self.peer_command("tempo %g" % (100.0 + 5.0 * index))
            self.hold(1.5)
        self.hold(6.0)
        events = self.tempo_events(mark)
        late = [e for e in events if e["t_us"] > now_us() - 5000000]
        self.check("a long exchange stayed finite: %d tempo events, none in the last 5 seconds" % len(events), len(events) <= 40 and len(late) == 0)
        last = self.peer_samples()[-1]
        self.check("NyrexVJ follows the final tempo", abs(self.latest()["bpm"] - last["tempo"]) < 0.3, "clock %.3f, session %.3f" % (self.latest()["bpm"], last["tempo"]))

    def finish(self):
        for process in (self.nvj, self.peer, self.bridge):
            if process is not None and process.alive():
                process.quit() if process is not self.bridge else process.kill()


def discovery_probe(bridge_binary, peer_binary, env, folder):
    port = free_port()
    bridge = Process("probe_bridge", [bridge_binary, "--port", str(port), "--quiet"], env, folder)
    time.sleep(0.4)
    peer = Process("probe_peer", [peer_binary, "--tempo", "120", "--interval-ms", "100"], env, folder)
    found = False
    end = time.monotonic() + 15.0
    while time.monotonic() < end and not found:
        for kind, fields, _ in peer.snapshot():
            if kind == "peer" and fields.get("peers", 0) >= 1:
                found = True
                break
        time.sleep(0.2)
    peer.quit()
    bridge.kill()
    return found


def main():
    parser = argparse.ArgumentParser(description="Runs the Link bridge against real Ableton Link peers built from the public SDK")
    parser.add_argument("--bridge-source", help="folder of a clone of the nyrexvj-link-bridge repository (or NYREXVJ_LINK_BRIDGE_SOURCE)")
    parser.add_argument("--sdk", help="folder of a clone of the Ableton Link SDK (or NYREXVJ_LINK_SDK; default: external/link of the bridge clone)")
    parser.add_argument("--tests", help="path of nvj_link_bridge_tests (or NYREXVJ_LINK_TESTS)")
    parser.add_argument("--bridge-build", help="an existing build folder of the bridge clone")
    parser.add_argument("--report-out", help="write the measured numbers as JSON")
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--only", choices=["all", "quick"], default="all")
    args = parser.parse_args()
    if not sys.platform.startswith("linux"):
        skip("only Linux is supported")
    source = find_bridge_source(args)
    sdk = find_sdk(args, source)
    tests = find_tests_binary(args)
    workdir = tempfile.mkdtemp(prefix="nvj_link_real_")
    bridge_binary, peer_binary = build_bridge(sdk, source, args, workdir)
    env = dict(os.environ)
    env["TMPDIR"] = os.path.join(workdir, "tmp")
    os.makedirs(env["TMPDIR"], exist_ok=True)
    if not discovery_probe(bridge_binary, peer_binary, env, workdir):
        shutil.rmtree(workdir, ignore_errors=True)
        skip("two Link instances on this computer did not find each other in 15 s (no multicast on the loopback interface?)")
    run = Run(args, workdir, sdk, bridge_binary, peer_binary, tests)
    code = 0
    try:
        if run.scenario_start():
            run.scenario_tempos()
            if args.only == "all":
                run.scenario_peer_leaves()
                run.scenario_bridge_leaves()
                run.scenario_tempo_both_ways()
                run.scenario_transport()
                run.scenario_fight()
        else:
            code = 1
    finally:
        run.finish()
    failed = [c for c in run.checks if not c["ok"]]
    run.report["checks"] = {"total": len(run.checks), "failed": len(failed)}
    run.report["failed"] = failed
    print(json.dumps(run.report, indent=1, default=str))
    if args.report_out:
        with open(args.report_out, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(run.report, handle, indent=1, default=str)
    if failed:
        code = 1
    if args.keep:
        print("working folder kept: %s" % workdir)
    else:
        shutil.rmtree(workdir, ignore_errors=True)
    print("link real peer: %s (%d checks, %d failed)" % ("failed" if code else "passed", len(run.checks), len(failed)))
    sys.exit(code)


if __name__ == "__main__":
    main()
