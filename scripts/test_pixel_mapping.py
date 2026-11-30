import argparse
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request


def free_port(kind):
    probe = socket.socket(socket.AF_INET, kind)
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]
    probe.close()
    return port


class Receiver:
    def __init__(self):
        self.port = free_port(socket.SOCK_DGRAM)
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.bind(("127.0.0.1", self.port))
        self.socket.settimeout(0.05)
        self.packets = []
        self.lock = threading.Lock()
        self.running = True
        self.thread = threading.Thread(target=self.loop, daemon=True)
        self.thread.start()

    def loop(self):
        while self.running:
            try:
                data, _ = self.socket.recvfrom(4096)
            except socket.timeout:
                continue
            except OSError:
                return
            with self.lock:
                self.packets.append((time.monotonic(), data))

    def snapshot(self):
        with self.lock:
            return list(self.packets)

    def clear(self):
        with self.lock:
            self.packets = []

    def close(self):
        self.running = False
        self.thread.join(timeout=1.0)
        self.socket.close()


def parse(data):
    if len(data) < 18 or data[:8] != b"Art-Net\0":
        return None
    length = (data[16] << 8) | data[17]
    return {
        "opcode": data[8] | (data[9] << 8),
        "version": (data[10] << 8) | data[11],
        "sequence": data[12],
        "universe": data[14] | ((data[15] & 0x7F) << 8),
        "length": length,
        "data": data[18:18 + length],
        "size": len(data),
    }


def strip_file(port, count=10, universe=3, extra=None):
    document = {
        "version": 1,
        "host": "127.0.0.1",
        "port": port,
        "rate": 30,
        "fixtures": [{"name": "Strip", "kind": "strip", "columns": count, "universe": universe, "channel": 1, "x": 0.0, "y": 0.0, "w": 1.0, "h": 1.0}],
    }
    if extra:
        document.update(extra)
    return json.dumps(document)


class Instance:
    def __init__(self, binary, base, name, mode, file_text, run_seconds=150):
        self.binary = binary
        self.directory = os.path.join(base, name)
        self.api_port = free_port(socket.SOCK_STREAM)
        self.mode = mode
        self.file_text = file_text
        self.run_seconds = run_seconds
        self.process = None
        self.log_path = os.path.join(base, name + ".log")
        self.token = ""

    def start(self):
        os.makedirs(self.directory, exist_ok=True)
        settings = {"apiEnabled": True, "apiPort": self.api_port}
        if self.mode != "off":
            settings["pixelMapMode"] = self.mode
        with open(os.path.join(self.directory, "settings.json"), "w") as handle:
            json.dump(settings, handle)
        if self.file_text is not None:
            with open(os.path.join(self.directory, "pixelmap.json"), "w", encoding="utf-8") as handle:
                handle.write(self.file_text)
        env = dict(os.environ)
        env["NYREXVJ_DATA_DIR"] = self.directory
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        command = [self.binary, "--fresh", "--no-welcome", "--no-update-check", "--audio-demo", "--run-seconds", str(self.run_seconds)]
        self.process = subprocess.Popen(command, env=env, stdout=open(self.log_path, "w"), stderr=subprocess.STDOUT)
        token_path = os.path.join(self.directory, "api_token")
        deadline = time.monotonic() + 60.0
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                return False
            if os.path.exists(token_path):
                with open(token_path) as handle:
                    self.token = handle.read().strip()
                if self.token and self.request("GET", "/api/v1/status")[0] == 200:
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

    def put(self, control, value):
        return self.request("PUT", "/api/v1/controls/" + control, {"value": value})

    def alive(self):
        return self.process is not None and self.process.poll() is None

    def wait_exit(self, seconds):
        try:
            self.process.wait(timeout=seconds)
            return True
        except subprocess.TimeoutExpired:
            return False

    def read_log(self):
        with open(self.log_path, errors="replace") as handle:
            return handle.read()

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()


class Suite:
    def __init__(self, binary):
        self.binary = binary
        self.base = tempfile.mkdtemp(prefix="nvj-pixels-")
        self.results = []

    def check(self, name, ok, detail=""):
        self.results.append({"name": name, "passed": bool(ok), "detail": str(detail)})
        print(("PASS " if ok else "FAIL ") + name + (" (" + str(detail) + ")" if detail != "" else ""))
        return ok

    def run(self, name, mode, file_builder, body, run_seconds=150):
        receiver = Receiver()
        instance = Instance(self.binary, self.base, name, mode, file_builder(receiver.port) if file_builder else None, run_seconds)
        try:
            started = instance.start()
            self.check(name + ": the program starts and the web interface answers", started, "")
            if started:
                body(instance, receiver)
                if instance.alive():
                    self.check(name + ": the program is still running at the end", True, "")
        finally:
            instance.stop()
            receiver.close()
        return instance


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", nargs="?", default="build/NyrexVJ")
    parser.add_argument("--output", default="")
    options = parser.parse_args()
    suite = Suite(options.binary)

    def quiet(label):
        def body(instance, receiver):
            time.sleep(4.0)
            suite.check(label + ": no Art-Net packet arrives", len(receiver.snapshot()) == 0, len(receiver.snapshot()))
            path = os.path.join(instance.directory, "pixelmap.json")
            with open(path, encoding="utf-8") as handle:
                unchanged = handle.read() == instance.file_text
            suite.check(label + ": the layout file is not rewritten without an edit", unchanged, "")
            suite.check(label + ": the program makes no .damaged copy", not os.path.exists(path + ".damaged"), "")

        return body

    suite.run("off", "off", strip_file, quiet("off"))
    suite.run("offline", "offline", strip_file, quiet("offline test"))

    def live(instance, receiver):
        deadline = time.monotonic() + 15.0
        while time.monotonic() < deadline and not receiver.snapshot():
            time.sleep(0.1)
        packets = [parse(data) for _, data in receiver.snapshot()]
        suite.check("live: packets arrive", len(packets) > 0, len(packets))
        if not packets:
            return
        first = packets[0]
        suite.check("live: the packet is a well formed ArtDmx", first is not None and first["opcode"] == 0x5000 and first["version"] == 14 and first["size"] == 530 and first["length"] == 512, first and (first["opcode"], first["size"]))
        suite.check("live: the universe is the patched one", all(p is not None and p["universe"] == 3 for p in packets), sorted({p["universe"] for p in packets if p}))
        sequences = [p["sequence"] for p in packets if p]
        suite.check("live: the sequence counts up and skips zero", all(s != 0 for s in sequences) and all((b - a) % 255 == 1 or (a == 255 and b == 1) for a, b in zip(sequences, sequences[1:])), sequences[:6])
        suite.check("live: nothing beyond the 10 pixels is written", all(not any(p["data"][30:]) for p in packets if p), "")

        instance.put("master/level", 1.0)
        time.sleep(2.0)
        receiver.clear()
        time.sleep(3.0)
        window = [parse(data) for _, data in receiver.snapshot()]
        lit = any(any(p["data"][:30]) for p in window if p)
        suite.check("live: with the master level up the strip receives light", lit, "%d packets in 3 s" % len(window))

        instance.put("master/level", 0.0)
        time.sleep(2.0)
        receiver.clear()
        time.sleep(2.0)
        dark = [parse(data) for _, data in receiver.snapshot()]
        suite.check("live: with the master level at zero every packet is black", len(dark) > 0 and all(p is not None and not any(p["data"]) for p in dark), len(dark))
        suite.check("live: a picture that stays black is not resent every frame", len(dark) <= 4, "%d packets in 2 s" % len(dark))
        suite.check("live: the one second refresh keeps coming", len(dark) >= 1, "%d packets in 2 s" % len(dark))

        instance.put("master/level", 1.0)
        time.sleep(1.5)
        receiver.clear()
        suite.check("live: the program ends by itself", instance.wait_exit(150.0), "")
        tail = [parse(data) for _, data in receiver.snapshot()]
        suite.check("live: leaving sends black frames last", len(tail) >= 2 and not any(tail[-1]["data"]) and not any(tail[-2]["data"]), len(tail))
        suite.check("live: the log reports no pixel mapping fault", "pixel mapping file could not be read" not in instance.read_log(), "")

    suite.run("live", "live", strip_file, live, run_seconds=45)

    def damaged(instance, receiver):
        time.sleep(4.0)
        suite.check("damaged: nothing is sent without a usable layout", len(receiver.snapshot()) == 0, len(receiver.snapshot()))
        path = os.path.join(instance.directory, "pixelmap.json.damaged")
        suite.check("damaged: the broken file is kept as pixelmap.json.damaged", os.path.exists(path), "")
        suite.check("damaged: the log says so", "pixelmap.json.damaged" in instance.read_log(), "")

    suite.run("damaged", "live", lambda port: "{ this is not json", damaged)

    def future(instance, receiver):
        time.sleep(4.0)
        suite.check("future version: a newer file is refused and nothing is sent", len(receiver.snapshot()) == 0, len(receiver.snapshot()))

    suite.run("future-version", "live", lambda port: strip_file(port, extra={"version": 3}), future)

    def out_of_range(instance, receiver):
        time.sleep(4.0)
        suite.check("out of range: a universe past the limit is refused as a whole", len(receiver.snapshot()) == 0, len(receiver.snapshot()))

    suite.run("out-of-range", "live", lambda port: strip_file(port, universe=40000), out_of_range)

    def crowded_file(port):
        document = {
            "version": 1,
            "host": "127.0.0.1",
            "port": port,
            "rate": 44,
            "fixtures": [
                {"name": "A", "kind": "strip", "columns": 4096, "universe": 0},
                {"name": "B", "kind": "strip", "columns": 4096, "universe": 100},
                {"name": "C", "kind": "strip", "columns": 100, "universe": 500},
            ],
        }
        return json.dumps(document)

    def crowded(instance, receiver):
        instance.put("master/level", 1.0)
        time.sleep(6.0)
        receiver.clear()
        time.sleep(3.0)
        window = [parse(data) for _, data in receiver.snapshot()]
        universes = sorted({p["universe"] for p in window if p})
        expected = sorted(set(range(0, 25)) | set(range(100, 125)))
        suite.check("crowded: only the two fitting fixtures are sent, the third is refused", universes == expected, "%d universes" % len(universes))
        suite.check("crowded: the packet rate stays inside the budget", len(window) / 3.0 <= 1500 * 1.1, "%.0f packets per second" % (len(window) / 3.0))

    suite.run("crowded", "live", crowded_file, crowded)

    passed = sum(1 for item in suite.results if item["passed"])
    print("%d of %d checks passed" % (passed, len(suite.results)))
    if options.output:
        with open(options.output, "w") as handle:
            json.dump({"checks": suite.results, "passed": passed == len(suite.results)}, handle, indent=2)
    shutil.rmtree(suite.base, ignore_errors=True)
    return 0 if passed == len(suite.results) else 1


if __name__ == "__main__":
    sys.exit(main())
