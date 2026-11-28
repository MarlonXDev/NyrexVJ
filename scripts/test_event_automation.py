import argparse
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request


def free_port(kind):
    probe = socket.socket(socket.AF_INET, kind)
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]
    probe.close()
    return port


def osc_message(address, value):
    def pad(data):
        return data + b"\0" * (4 - len(data) % 4)

    return pad(address.encode()) + pad(b",f") + struct.pack(">f", value)


def rule_graph(compare_value=0.5, action_value=0.25, target="master/level", watched="macro/1"):
    return {
        "version": 1,
        "nodes": [
            {"id": 1, "type": "event", "kind": "target", "target": watched, "source": "any", "interval": 0.05},
            {"id": 2, "type": "compare", "in": [1], "op": "greater", "constant": compare_value},
            {"id": 3, "type": "action", "in": [2], "target": target, "mode": "value", "value": action_value, "when": "any"},
        ],
    }


def loop_graph():
    return {
        "version": 1,
        "nodes": [
            {"id": 1, "type": "event", "kind": "beat", "interval": 0.05},
            {"id": 2, "type": "compare", "in": [3], "op": "greater", "constant": 0.1},
            {"id": 3, "type": "delay", "in": [2], "unit": "seconds", "amount": 0.1},
            {"id": 4, "type": "action", "in": [3], "target": "master/level", "mode": "value", "value": 0.25, "when": "any"},
        ],
    }


class Instance:
    def __init__(self, binary, base, name, mode, events_text):
        self.binary = binary
        self.directory = os.path.join(base, name)
        self.api_port = free_port(socket.SOCK_STREAM)
        self.osc_port = free_port(socket.SOCK_DGRAM)
        self.mode = mode
        self.events_text = events_text
        self.process = None
        self.log_path = os.path.join(base, name + ".log")
        self.token = ""
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    def start(self):
        os.makedirs(self.directory, exist_ok=True)
        settings = {"apiEnabled": True, "apiPort": self.api_port, "oscEnabled": True, "oscPort": self.osc_port}
        if self.mode != "off":
            settings["eventMode"] = self.mode
        with open(os.path.join(self.directory, "settings.json"), "w") as handle:
            json.dump(settings, handle)
        if self.events_text is not None:
            with open(os.path.join(self.directory, "events.json"), "w", encoding="utf-8") as handle:
                handle.write(self.events_text)
        env = dict(os.environ)
        env["NYREXVJ_DATA_DIR"] = self.directory
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        command = [self.binary, "--fresh", "--no-welcome", "--no-update-check", "--audio-demo", "--run-seconds", "150"]
        self.process = subprocess.Popen(command, env=env, stdout=open(self.log_path, "w"), stderr=subprocess.STDOUT)
        token_path = os.path.join(self.directory, "api_token")
        deadline = time.monotonic() + 60.0
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                return False
            if os.path.exists(token_path):
                with open(token_path) as handle:
                    self.token = handle.read().strip()
                if self.token and self.get("/api/v1/status")[0] == 200:
                    return True
            time.sleep(0.25)
        return False

    def request(self, method, path, body=None, timeout=5.0):
        data = json.dumps(body).encode() if body is not None else None
        headers = {"Authorization": "Bearer " + self.token}
        if data is not None:
            headers["Content-Type"] = "application/json"
        request = urllib.request.Request("http://127.0.0.1:%d%s" % (self.api_port, path), data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request, timeout=timeout) as reply:
                text = reply.read().decode()
                return reply.status, (json.loads(text) if text else {})
        except urllib.error.HTTPError as error:
            return error.code, {}
        except (urllib.error.URLError, OSError, ValueError):
            return 0, {}

    def get(self, path, timeout=5.0):
        return self.request("GET", path, None, timeout)

    def put(self, control, value):
        return self.request("PUT", "/api/v1/controls/" + control, {"value": value})

    def value(self, control):
        status, body = self.get("/api/v1/controls/" + control)
        if status != 200:
            return None
        found = body.get("value")
        if found is None and isinstance(body.get("control"), dict):
            found = body["control"].get("value")
        return float(found) if isinstance(found, (int, float)) else None

    def osc(self, control, value):
        self.udp.sendto(osc_message("/nyrex/" + control, value), ("127.0.0.1", self.osc_port))

    def wait_for(self, control, wanted, seconds, tolerance=0.01):
        deadline = time.monotonic() + seconds
        last = None
        while time.monotonic() < deadline:
            last = self.value(control)
            if last is not None and abs(last - wanted) <= tolerance:
                return True, last
            time.sleep(0.1)
        return False, last

    def stays_at(self, control, wanted, seconds, tolerance=0.01):
        deadline = time.monotonic() + seconds
        last = None
        while time.monotonic() < deadline:
            last = self.value(control)
            if last is None or abs(last - wanted) > tolerance:
                return False, last
            time.sleep(0.1)
        return True, last

    def alive(self):
        return self.process is not None and self.process.poll() is None

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.udp.close()


class Suite:
    def __init__(self, binary):
        self.binary = binary
        self.base = tempfile.mkdtemp(prefix="nvj-events-")
        self.results = []

    def check(self, name, ok, detail=""):
        self.results.append({"name": name, "passed": bool(ok), "detail": str(detail)})
        print(("PASS " if ok else "FAIL ") + name + (" (" + str(detail) + ")" if detail != "" else ""))
        return ok

    def run(self, name, mode, events_text, body):
        instance = Instance(self.binary, self.base, name, mode, events_text)
        try:
            started = instance.start()
            self.check(name + ": the program starts and the web interface answers", started, "")
            if started:
                body(instance)
                self.check(name + ": the program is still running at the end", instance.alive(), "")
        finally:
            instance.stop()
        return instance


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", nargs="?", default="build/NyrexVJ")
    parser.add_argument("--output", default="")
    options = parser.parse_args()
    suite = Suite(options.binary)
    graph = json.dumps(rule_graph())

    def live_api(instance):
        start = instance.value("master/level")
        suite.check("live: master level at the start is 1", start is not None and abs(start - 1.0) < 0.01, start)
        instance.put("macro/1", 0.9)
        ok, last = instance.wait_for("master/level", 0.25, 8.0)
        suite.check("live: a write to the watched control moves the master level through the rule", ok, last)
        instance.put("master/level", 0.8)
        time.sleep(0.3)
        instance.put("macro/1", 0.1)
        time.sleep(0.4)
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 0.8, 3.0)
        suite.check("live: after a hand move the rule leaves the control alone", ok, last)

    suite.run("live-api", "live", graph, live_api)

    def live_osc(instance):
        instance.osc("macro/1", 0.2)
        time.sleep(0.3)
        instance.osc("macro/1", 0.9)
        ok, last = instance.wait_for("master/level", 0.25, 8.0)
        suite.check("live: an OSC message starts the rule as well", ok, last)

    suite.run("live-osc", "live", graph, live_osc)

    def dry(instance):
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 1.0, 4.0)
        suite.check("dry run: the rule runs and nothing is written", ok, last)

    suite.run("dry-run", "dry", graph, dry)

    def off(instance):
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 1.0, 4.0)
        suite.check("off: the rule does nothing", ok, last)

    suite.run("off", "off", graph, off)

    def invalid(instance):
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 1.0, 4.0)
        suite.check("a graph with a loop does not run and the program carries on", ok, last)

    suite.run("loop", "live", json.dumps(loop_graph()), invalid)

    def damaged(instance):
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 1.0, 3.0)
        suite.check("a damaged events.json starts the program without rules", ok, last)
        kept = os.path.exists(os.path.join(instance.directory, "events.json.damaged"))
        suite.check("a damaged events.json is kept as events.json.damaged", kept, "")

    suite.run("damaged", "live", "{ this is not json", damaged)

    def future(instance):
        instance.put("macro/1", 0.9)
        ok, last = instance.stays_at("master/level", 1.0, 3.0)
        suite.check("a graph of a newer version is refused and nothing runs", ok, last)

    newer = rule_graph()
    newer["version"] = 2
    suite.run("future-version", "live", json.dumps(newer), future)

    mirror = json.dumps({
        "version": 1,
        "nodes": [
            {"id": 1, "type": "event", "kind": "target", "target": "macro/1", "source": "any", "interval": 0.05},
            {"id": 2, "type": "action", "in": [1], "target": "master/level", "mode": "pulse", "value": 1.0, "when": "any"},
        ],
    })

    def flood(instance, per_batch, seconds):
        slowest = 0.0
        sent = 0
        refused = 0
        begin = time.monotonic()
        while time.monotonic() - begin < seconds:
            for i in range(per_batch):
                instance.osc("macro/1", 0.9 if i % 2 == 0 else 0.2)
                sent += 1
            started = time.monotonic()
            status, _ = instance.get("/api/v1/status", timeout=10.0)
            slowest = max(slowest, time.monotonic() - started)
            if status == 429:
                refused += 1
            elif status != 200:
                slowest = 99.0
                break
            time.sleep(0.05)
        return sent, slowest, refused

    def steady(instance):
        sent, slowest, refused = flood(instance, 60, 5.0)
        suite.check("flood: the web interface keeps answering during a steady OSC flood", slowest < 3.0, "%d messages, slowest reply %.2f s" % (sent, slowest))
        for _ in range(4):
            instance.osc("macro/1", 0.6)
            time.sleep(0.15)
        ok, last = instance.wait_for("master/level", 0.6, 8.0)
        suite.check("flood: the newest value wins when a steady flood is over", ok, last)

    suite.run("flood-steady", "live", mirror, steady)

    def storm(instance):
        sent, slowest, refused = flood(instance, 4000, 6.0)
        suite.check("storm: the web interface keeps answering during an OSC storm", slowest < 5.0, "%d messages, slowest reply %.2f s, %d refused by its rate limit" % (sent, slowest, refused))
        time.sleep(2.0)
        for _ in range(4):
            instance.osc("macro/1", 0.6)
            time.sleep(0.15)
        ok, last = instance.wait_for("master/level", 0.6, 6.0)
        with open(instance.log_path, errors="replace") as handle:
            stopped = "Event automation stopped" in handle.read()
        suite.check("storm: the rules either carry on with the newest value or stop and say so in the log", ok or stopped, "master level %s, stopped in the log: %s" % (last, stopped))
        status, _ = instance.get("/api/v1/status")
        suite.check("storm: the program is fully usable afterwards", status == 200 and instance.put("master/level", 0.4)[0] == 200 and instance.value("master/level") is not None, "")

    suite.run("storm", "live", mirror, storm)

    passed = sum(1 for item in suite.results if item["passed"])
    print("%d of %d checks passed" % (passed, len(suite.results)))
    if options.output:
        with open(options.output, "w") as handle:
            json.dump({"checks": suite.results, "passed": passed == len(suite.results)}, handle, indent=2)
    shutil.rmtree(suite.base, ignore_errors=True)
    return 0 if passed == len(suite.results) else 1


if __name__ == "__main__":
    sys.exit(main())
