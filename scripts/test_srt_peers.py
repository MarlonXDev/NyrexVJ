#!/usr/bin/env python3
import argparse
import collections
import ctypes
import heapq
import json
import os
import random
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import test_stream_input as base

EXIT_MISSING = 77

SRTO_RENDEZVOUS = 12
SRTO_RCVSYN = 2
SRTO_REUSEADDR = 15
SRTO_LATENCY = 23
SRTO_PASSPHRASE = 26
SRTO_PBKEYLEN = 27
SRTO_KMSTATE = 28
SRTO_PEERVERSION = 35
SRTO_CONNTIMEO = 36
SRTO_PAYLOADSIZE = 49
SRTO_TRANSTYPE = 50
SRTO_ENFORCEDENCRYPTION = 53

REJECT_NAMES = {0: "unknown", 1: "system", 2: "peer", 3: "resource", 4: "rogue", 5: "backlog", 6: "ipe", 7: "close", 8: "version", 9: "rdvcookie", 10: "badsecret", 11: "unsecure", 12: "messageapi", 13: "congestion", 14: "filter", 15: "group", 16: "timeout"}
KM_NAMES = {0: "unsecured", 1: "securing", 2: "secured", 3: "nosecret", 4: "badsecret"}
BADSECRET = 10
UNSECURE = 11
KM_SECURED = 2

LIBRARY_NAMES = ["libsrt-gnutls.so.1.5", "libsrt-openssl.so.1.5", "libsrt.so.1.5", "libsrt.so.1", "libsrt.so", "libsrt.dylib", "srt.dll"]


def load_library():
    names = list(LIBRARY_NAMES)
    if os.environ.get("NVJ_LIBSRT"):
        names.insert(0, os.environ["NVJ_LIBSRT"])
    for name in names:
        try:
            return ctypes.CDLL(name), name
        except OSError:
            continue
    return None, None


class Srt:
    def __init__(self, library, name):
        self.lib = library
        self.name = name
        lib = library
        lib.srt_startup.restype = ctypes.c_int
        lib.srt_cleanup.restype = ctypes.c_int
        lib.srt_create_socket.restype = ctypes.c_int
        lib.srt_setsockflag.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_void_p, ctypes.c_int]
        lib.srt_getsockflag.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_void_p, ctypes.POINTER(ctypes.c_int)]
        lib.srt_bind.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int]
        lib.srt_listen.argtypes = [ctypes.c_int, ctypes.c_int]
        lib.srt_accept.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.POINTER(ctypes.c_int)]
        lib.srt_connect.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int]
        lib.srt_sendmsg2.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_void_p]
        lib.srt_close.argtypes = [ctypes.c_int]
        lib.srt_getrejectreason.argtypes = [ctypes.c_int]
        lib.srt_getlasterror_str.restype = ctypes.c_char_p
        lib.srt_bstats.argtypes = [ctypes.c_int, ctypes.c_void_p, ctypes.c_int]
        lib.srt_getversion.restype = ctypes.c_uint32
        lib.srt_setloglevel.argtypes = [ctypes.c_int]
        lib.srt_startup()
        lib.srt_setloglevel(2)

    def version(self):
        value = self.lib.srt_getversion()
        return "%d.%d.%d" % (value >> 16, (value >> 8) & 255, value & 255)

    def address(self, port):
        return struct.pack("=H", socket.AF_INET) + struct.pack(">H", port) + socket.inet_aton("127.0.0.1") + b"\0" * 8

    def create(self):
        return self.lib.srt_create_socket()

    def set_int(self, sock, option, value):
        data = ctypes.c_int(value)
        return self.lib.srt_setsockflag(sock, option, ctypes.byref(data), ctypes.sizeof(data))

    def set_bool(self, sock, option, value):
        data = ctypes.c_bool(value)
        return self.lib.srt_setsockflag(sock, option, ctypes.byref(data), ctypes.sizeof(data))

    def set_text(self, sock, option, text):
        raw = text.encode("utf-8")
        return self.lib.srt_setsockflag(sock, option, raw, len(raw))

    def get_int(self, sock, option):
        data = ctypes.c_int(0)
        size = ctypes.c_int(ctypes.sizeof(data))
        if self.lib.srt_getsockflag(sock, option, ctypes.byref(data), ctypes.byref(size)) != 0:
            return None
        return data.value

    def error_text(self):
        return (self.lib.srt_getlasterror_str() or b"").decode("utf-8", "replace")

    def stats(self, sock):
        buffer = ctypes.create_string_buffer(2048)
        if self.lib.srt_bstats(sock, buffer, 0) != 0:
            return {}
        fields = struct.unpack_from("<qqq7i4xq3i", buffer.raw)
        names = ["msTimeStamp", "pktSentTotal", "pktRecvTotal", "pktSndLossTotal", "pktRcvLossTotal", "pktRetransTotal", "pktSentACKTotal", "pktRecvACKTotal", "pktSentNAKTotal", "pktRecvNAKTotal", "usSndDurationTotal", "pktSndDropTotal", "pktRcvDropTotal", "pktRcvUndecryptTotal"]
        return dict(zip(names, fields))


class TsSource:
    def __init__(self, ffmpeg, env, size="640x360"):
        command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-re", "-f", "lavfi", "-i", "color=c=red:size=%s:rate=25" % size] + base.sender_args("mpeg2") + ["-f", "mpegts", "pipe:1"]
        self.process = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.chunks = collections.deque(maxlen=4000)
        self.condition = threading.Condition()
        self.alive = True
        self.thread = threading.Thread(target=self.pump, daemon=True)
        self.thread.start()

    def pump(self):
        while self.alive:
            data = self.process.stdout.read(1316)
            if not data:
                break
            with self.condition:
                self.chunks.append(data)
                self.condition.notify_all()

    def take(self, wait):
        with self.condition:
            if not self.chunks:
                self.condition.wait(wait)
            return self.chunks.popleft() if self.chunks else None

    def drain(self):
        with self.condition:
            self.chunks.clear()

    def close(self):
        self.alive = False
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        self.thread.join(timeout=2)


class SrtPeer:
    def __init__(self, srt, source, role, port, passphrase=None, key_bytes=None, latency_ms=120, connect_ms=1500):
        self.srt = srt
        self.source = source
        self.role = role
        self.port = port
        self.passphrase = passphrase
        self.key_bytes = key_bytes
        self.latency_ms = latency_ms
        self.connect_ms = connect_ms
        self.running = False
        self.thread = None
        self.listener = None
        self.current = None
        self.attempts = []
        self.connections = 0
        self.key_state = None
        self.key_length = None
        self.peer_version = None
        self.last_stats = {}
        self.sent_chunks = 0
        self.send_errors = []
        self.broken_after = []
        self.lock = threading.Lock()

    def prepare(self):
        sock = self.srt.create()
        self.srt.set_int(sock, SRTO_TRANSTYPE, 0)
        self.srt.set_int(sock, SRTO_LATENCY, self.latency_ms)
        self.srt.set_int(sock, SRTO_PAYLOADSIZE, 1316)
        self.srt.set_int(sock, SRTO_CONNTIMEO, self.connect_ms)
        if self.passphrase:
            self.srt.set_text(sock, SRTO_PASSPHRASE, self.passphrase)
            if self.key_bytes:
                self.srt.set_int(sock, SRTO_PBKEYLEN, self.key_bytes)
        return sock

    def start(self):
        self.running = True
        self.thread = threading.Thread(target=self.listen_loop if self.role == "listener" else self.call_loop, daemon=True)
        self.thread.start()

    def stop(self):
        self.running = False
        with self.lock:
            if self.current is not None:
                self.last_stats = self.srt.stats(self.current) or self.last_stats
            for sock in (self.current, self.listener):
                if sock is not None:
                    self.srt.lib.srt_close(sock)
            self.current = None
            self.listener = None
        if self.thread is not None:
            self.thread.join(timeout=5)

    def feed(self, sock):
        self.source.drain()
        self.key_state = self.srt.get_int(sock, SRTO_KMSTATE)
        self.key_length = self.srt.get_int(sock, SRTO_PBKEYLEN)
        version = self.srt.get_int(sock, SRTO_PEERVERSION)
        if version:
            self.peer_version = "%d.%d.%d" % (version >> 16, (version >> 8) & 255, version & 255)
        self.connections += 1
        started = time.time()
        while self.running:
            data = self.source.take(0.2)
            if data is None:
                continue
            if self.srt.lib.srt_sendmsg2(sock, data, len(data), None) < 0:
                self.send_errors.append(self.srt.error_text())
                self.broken_after.append(round(time.time() - started, 1))
                break
            self.sent_chunks += 1
            if self.sent_chunks % 50 == 0:
                self.last_stats = self.srt.stats(sock) or self.last_stats

    def listen_loop(self):
        sock = self.prepare()
        self.srt.set_bool(sock, SRTO_REUSEADDR, True)
        self.srt.set_bool(sock, SRTO_RCVSYN, False)
        address = self.srt.address(self.port)
        if self.srt.lib.srt_bind(sock, address, len(address)) != 0 or self.srt.lib.srt_listen(sock, 4) != 0:
            self.attempts.append({"at": time.time(), "error": self.srt.error_text()})
            self.srt.lib.srt_close(sock)
            return
        with self.lock:
            self.listener = sock
        while self.running:
            size = ctypes.c_int(16)
            peer = ctypes.create_string_buffer(16)
            accepted = self.srt.lib.srt_accept(sock, peer, ctypes.byref(size))
            if accepted < 0:
                time.sleep(0.02)
                continue
            with self.lock:
                self.current = accepted
            self.feed(accepted)
            with self.lock:
                if self.current is not None:
                    self.srt.lib.srt_close(self.current)
                self.current = None

    def call_loop(self):
        address = self.srt.address(self.port)
        while self.running:
            sock = self.prepare()
            with self.lock:
                self.current = sock
            began = time.time()
            if self.srt.lib.srt_connect(sock, address, len(address)) == 0:
                self.attempts.append({"at": began, "seconds": round(time.time() - began, 3), "connected": True})
                self.feed(sock)
            else:
                reason = self.srt.lib.srt_getrejectreason(sock)
                self.attempts.append({"at": began, "seconds": round(time.time() - began, 3), "connected": False, "reject": REJECT_NAMES.get(reason, str(reason)), "rejectCode": reason, "error": self.srt.error_text()})
                time.sleep(0.25)
            with self.lock:
                if self.current is not None:
                    self.srt.lib.srt_close(self.current)
                self.current = None

    def refusals(self):
        return [item for item in self.attempts if item.get("connected") is False]

    def summary(self):
        reasons = collections.Counter(item["reject"] for item in self.refusals() if "reject" in item)
        data = {"role": self.role, "peerLibsrt": self.peer_version, "connections": self.connections, "chunksSent": self.sent_chunks, "keyState": KM_NAMES.get(self.key_state, self.key_state), "keyBytes": self.key_length}
        if reasons:
            data["rejectReasons"] = dict(reasons)
        if self.send_errors:
            data["sendErrors"] = self.send_errors[:3]
        for name in ("pktSentTotal", "pktSndLossTotal", "pktRetransTotal", "pktSndDropTotal"):
            if name in self.last_stats:
                data[name] = self.last_stats[name]
        return data


class UdpProxy:
    def __init__(self, target_port, delay_ms=0.0, jitter_ms=0.0, loss_to_client=0.0, loss_to_server=0.0, seed=7):
        self.target = ("127.0.0.1", target_port)
        self.delay = delay_ms / 1000.0
        self.jitter = jitter_ms / 1000.0
        self.loss = {"toClient": loss_to_client / 100.0, "toServer": loss_to_server / 100.0}
        self.random = random.Random(seed)
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.bind(("127.0.0.1", 0))
        self.back = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.back.bind(("127.0.0.1", 0))
        self.port = self.front.getsockname()[1]
        self.client = None
        self.queue = []
        self.counter = 0
        self.condition = threading.Condition()
        self.alive = True
        self.count = {"toClient": [0, 0], "toServer": [0, 0]}
        self.threads = [threading.Thread(target=self.read_front, daemon=True), threading.Thread(target=self.read_back, daemon=True), threading.Thread(target=self.release, daemon=True)]
        for thread in self.threads:
            thread.start()

    def schedule(self, direction, sock, data, address):
        self.count[direction][0] += 1
        if self.random.random() < self.loss[direction]:
            self.count[direction][1] += 1
            return
        due = time.monotonic() + self.delay + (self.random.random() * self.jitter if self.jitter else 0.0)
        with self.condition:
            self.counter += 1
            heapq.heappush(self.queue, (due, self.counter, sock, data, address))
            self.condition.notify()

    def read_front(self):
        while self.alive:
            try:
                data, address = self.front.recvfrom(65536)
            except OSError:
                return
            self.client = address
            self.schedule("toServer", self.back, data, self.target)

    def read_back(self):
        while self.alive:
            try:
                data, _ = self.back.recvfrom(65536)
            except OSError:
                return
            if self.client is not None:
                self.schedule("toClient", self.front, data, self.client)

    def release(self):
        while self.alive:
            with self.condition:
                while self.alive and (not self.queue or self.queue[0][0] > time.monotonic()):
                    wait = self.queue[0][0] - time.monotonic() if self.queue else 0.5
                    self.condition.wait(max(wait, 0.0005))
                if not self.alive:
                    return
                _, _, sock, data, address = heapq.heappop(self.queue)
            try:
                sock.sendto(data, address)
            except OSError:
                pass

    def close(self):
        self.alive = False
        with self.condition:
            self.condition.notify_all()
        for sock in (self.front, self.back):
            try:
                sock.close()
            except OSError:
                pass

    def summary(self):
        out = {}
        for direction, (seen, dropped) in self.count.items():
            out[direction] = {"packets": seen, "dropped": dropped, "dropPercent": round(100.0 * dropped / seen, 1) if seen else 0.0}
        return out


class Setup:
    def __init__(self, ctx, srt):
        self.ctx = ctx
        self.srt = srt
        self.source = None

    def ts(self):
        if self.source is None:
            self.source = TsSource(self.ctx.args.ffmpeg, self.ctx.env)
        return self.source

    def close(self):
        if self.source is not None:
            self.source.close()
            self.source = None


def peer_note(peer, problems, details):
    details["peer"] = peer.summary()


def program_lines(run, problems, details):
    if problems:
        details["programLog"] = [line[:200] for line in list(run.lines) if "Stream input" in line or "STREAM-PHASE" in line or "SRT" in line][-10:]


KEY_BREAK_TEXT = "independent TX key"


def hold_scenario(setup, name, role, passphrase=False, key_bytes=None, hold=9.0, profile="balanced"):
    ctx = setup.ctx
    port = base.free_port("udp")
    secret = base.new_secret("Hold") if passphrase else None

    def make_peer():
        return SrtPeer(setup.srt, setup.ts(), role, port, passphrase=secret, key_bytes=key_bytes)

    mode = "caller" if role == "listener" else "listener"
    url = "srt://127.0.0.1:%d?mode=%s" % (port, mode)
    if secret:
        url += "&passphrase=%s" % secret
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {"profile": profile, "encrypted": bool(secret), "keyBytes": key_bytes}
    holder = {"peer": make_peer()}
    broken = False
    run = base.Run(ctx.args.binary, "%s@%s" % (profile, url), out_json, ctx.env, 400)
    try:
        holder["peer"].start()
        if not run.wait_for("live", 120):
            problems.append("no picture arrived")
        else:
            began = time.time()
            while time.time() - began < hold:
                if run.event("lost").is_set() or run.process.poll() is not None:
                    broken = True
                    break
                time.sleep(0.1)
            if not broken:
                details["heldSeconds"] = round(time.time() - began, 1)
                holder["peer"].stop()
                details["peerBeforeStop"] = holder["peer"].summary()
                if not run.wait_for("lost", 60):
                    problems.append("the lost signal was not reported after the sender stopped")
                else:
                    holder["peer"] = make_peer()
                    holder["peer"].start()
                    if not run.wait_for("recovered", 120):
                        problems.append("the stream did not come back")
        code = run.finish(90)
    finally:
        holder["peer"].stop()
        run.kill()
    report = base.load_json(out_json)
    said = [line.split("SRT.cn: ", 1)[-1][:170] for line in list(run.lines) if KEY_BREAK_TEXT in line]
    if broken:
        if said and secret:
            details["finding"] = "the program's libsrt closed the connection while the sender was still sending: it waits for the sender to confirm a second encryption key"
            details["programLibsrtSaid"] = said[:2]
            if holder["peer"].broken_after:
                details["senderSawConnectionBrokenAfterSeconds"] = holder["peer"].broken_after[0]
        else:
            problems.append("the connection was closed for a reason this script does not know")
    elif code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        live = report.get("live", {})
        if not base.reddish(live.get("centerPixel")):
            problems.append("the picture is not red: %s" % live.get("centerPixel"))
        details.update({"codec": live.get("codec"), "size": live.get("size"), "firstPictureSeconds": round(live.get("secondsToFirstPicture", 0.0), 2)})
    if secret:
        base.check_secrets(ctx, run, (secret,), problems, details)
    details["peer"] = holder["peer"].summary()
    program_lines(run, problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_refused(setup, name, peer_pass, program_pass, expect_text, peer_role="listener"):
    ctx = setup.ctx
    port = base.free_port("udp")
    peer = SrtPeer(setup.srt, setup.ts(), peer_role, port, passphrase=peer_pass)
    secrets = tuple(item for item in (peer_pass, program_pass) if item)
    url = "srt://127.0.0.1:%d?mode=caller" % port
    if program_pass:
        url += "&passphrase=%s" % program_pass

    def check(run, problems, details):
        details["peer"] = peer.summary()
        if peer.connections:
            problems.append("the sender accepted a connection")

    base.blocked_scenario(ctx, name, url, peer.start, peer.stop, attempts=2, expect_text=expect_text, secrets=secrets, peer_check=check)


def scenario_silent(setup):
    ctx = setup.ctx
    port = base.free_port("udp")
    url = "srt://127.0.0.1:%d?mode=caller&connect_timeout=2000" % port
    base.blocked_scenario(ctx, "libsrt-nobody-listens", url, lambda: None, lambda: None, attempts=2, expect_text="No SRT sender answered in time")


def scenario_rendezvous(setup):
    ctx = setup.ctx
    name = "libsrt-rendezvous-refused"
    port = base.free_port("udp")
    own = base.free_port("udp")
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {}
    srt = setup.srt
    outcome = {}

    def rendezvous_peer():
        sock = srt.create()
        srt.set_bool(sock, SRTO_RENDEZVOUS, True)
        srt.set_int(sock, SRTO_CONNTIMEO, 400)
        srt.set_bool(sock, SRTO_REUSEADDR, True)
        local = srt.address(own)
        srt.lib.srt_bind(sock, local, len(local))
        remote = srt.address(port)
        began = time.time()
        outcome["connected"] = srt.lib.srt_connect(sock, remote, len(remote)) == 0
        outcome["seconds"] = round(time.time() - began, 1)
        srt.lib.srt_close(sock)

    peer = threading.Thread(target=rendezvous_peer, daemon=True)
    run = base.Run(ctx.args.binary, "reject@srt://127.0.0.1:%d?mode=rendezvous" % port, out_json, ctx.env, 60)
    try:
        peer.start()
        code = run.finish(60)
        peer.join(timeout=10)
    finally:
        run.kill()
    report = base.load_json(out_json)
    details["exitCode"] = code
    if code not in (0, 1):
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        message = report.get("message", "")
        details["message"] = message
        if "mode" not in message:
            problems.append("the message does not name the mode")
        if report.get("uploaded", 1) != 0:
            problems.append("a picture was shown")
    details["connectedLines"] = len([line for line in run.lines if base.CONNECTED_LINE in line])
    if details["connectedLines"]:
        problems.append("the input connected although rendezvous must be refused")
    details["rendezvousPeerConnected"] = outcome.get("connected")
    details["rendezvousPeerWaitedSeconds"] = outcome.get("seconds")
    if outcome.get("connected"):
        problems.append("the rendezvous peer connected to the program")
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenario_program_listens(setup, name, peer_pass, program_pass, expect_reason, hold=14.0):
    ctx = setup.ctx
    port = base.free_port("udp")
    peer = SrtPeer(setup.srt, setup.ts(), "caller", port, passphrase=peer_pass, connect_ms=1200)
    url = "srt://127.0.0.1:%d?mode=listener" % port
    if program_pass:
        url += "&passphrase=%s" % program_pass
    secrets = tuple(item for item in (peer_pass, program_pass) if item)

    def check(run, problems, details):
        details["peer"] = peer.summary()
        reasons = {item.get("rejectCode") for item in peer.refusals()}
        if expect_reason not in reasons:
            problems.append("the real peer never got the reject reason %s (got %s)" % (REJECT_NAMES[expect_reason], sorted(REJECT_NAMES.get(r, r) for r in reasons if r is not None)))
        if peer.connections:
            problems.append("the sender connected although the passphrases differ")

    base.blocked_scenario(ctx, name, url, peer.start, peer.stop, attempts=0, hold=hold, secrets=secrets, peer_check=check)


def scenario_proxy(setup, name, profile, loss, delay, jitter=0.0, passphrase=True):
    ctx = setup.ctx
    port = base.free_port("udp")
    secret = base.new_secret("Proxy") if passphrase else None
    peer = SrtPeer(setup.srt, setup.ts(), "listener", port, passphrase=secret)
    proxy = UdpProxy(port, delay_ms=delay, jitter_ms=jitter, loss_to_client=loss, loss_to_server=0.0)
    url = "srt://127.0.0.1:%d?mode=caller" % proxy.port
    if secret:
        url += "&passphrase=%s" % secret
    out_json = os.path.join(ctx.work, name + ".json")
    problems = []
    details = {"profile": profile, "dataLossPercent": loss, "delayEachWayMs": delay, "proxyJitterMs": jitter}
    run = base.Run(ctx.args.binary, "%s,once@%s" % (profile, url), out_json, ctx.env, 150)
    try:
        peer.start()
        code = run.finish(150)
    finally:
        peer.stop()
        proxy.close()
        run.kill()
    report = base.load_json(out_json)
    if code != 0:
        problems.append("exit code %s" % code)
    if report is None:
        problems.append("no result file")
    else:
        live = report.get("live", {})
        if not live.get("live"):
            problems.append("no picture arrived")
        if not base.reddish(live.get("centerPixel")):
            problems.append("the picture is not red: %s" % live.get("centerPixel"))
        details.update({"firstPictureSeconds": round(live.get("secondsToFirstPicture", 0.0), 2), "picturesAfterSettling": live.get("uploaded"), "pictureRate": round(live.get("fps", 0.0), 1), "streamJitterMs": round(live.get("jitterMs", 0.0), 1), "state": live.get("state")})
    details["proxy"] = proxy.summary()
    details["peer"] = peer.summary()
    if loss > 0 and details["proxy"]["toClient"]["dropped"] == 0:
        problems.append("the proxy dropped nothing")
    if secret:
        base.check_secrets(ctx, run, (secret,), problems, details)
    details["problems"] = problems
    ctx.record(name, not problems, details)


def scenarios(setup):
    table = {}
    for role in ("listener", "caller"):
        for key_bytes in (16, 24, 32):
            label = "libsrt-%s-key%d" % ("sender-listens" if role == "listener" else "sender-calls", key_bytes * 8)
            table[label] = (lambda n=label, r=role, k=key_bytes: hold_scenario(setup, n, r, True, k))
    table["libsrt-plain"] = lambda: hold_scenario(setup, "libsrt-plain", "listener")
    table["libsrt-plain-sender-calls"] = lambda: hold_scenario(setup, "libsrt-plain-sender-calls", "caller")
    table["libsrt-wrong-passphrase"] = lambda: scenario_refused(setup, "libsrt-wrong-passphrase", base.new_secret("Sender"), base.new_secret("Other"), "refused at once")
    table["libsrt-passphrase-missing"] = lambda: scenario_refused(setup, "libsrt-passphrase-missing", base.new_secret("Sender"), None, "may require a passphrase")
    table["libsrt-passphrase-unneeded"] = lambda: scenario_refused(setup, "libsrt-passphrase-unneeded", None, base.new_secret("Program"), "probably not the same")
    table["libsrt-nobody-listens"] = lambda: scenario_silent(setup)
    table["libsrt-rendezvous-refused"] = lambda: scenario_rendezvous(setup)
    table["libsrt-program-listens-wrong"] = lambda: scenario_program_listens(setup, "libsrt-program-listens-wrong", base.new_secret("Sender"), base.new_secret("Program"), BADSECRET)
    table["libsrt-program-listens-missing"] = lambda: scenario_program_listens(setup, "libsrt-program-listens-missing", None, base.new_secret("Program"), UNSECURE)
    table["libsrt-proxy-clean"] = lambda: scenario_proxy(setup, "libsrt-proxy-clean", "balanced", 0.0, 0.0)
    table["libsrt-proxy-loss5-delay20"] = lambda: scenario_proxy(setup, "libsrt-proxy-loss5-delay20", "balanced", 5.0, 20.0)
    table["libsrt-proxy-loss10-delay50"] = lambda: scenario_proxy(setup, "libsrt-proxy-loss10-delay50", "balanced", 10.0, 50.0)
    table["libsrt-proxy-loss10-delay50-jitter30"] = lambda: scenario_proxy(setup, "libsrt-proxy-loss10-delay50-jitter30", "balanced", 10.0, 50.0, jitter=30.0)
    table["libsrt-proxy-loss20-delay50"] = lambda: scenario_proxy(setup, "libsrt-proxy-loss20-delay50", "balanced", 20.0, 50.0)
    table["libsrt-proxy-smooth-loss10-delay100"] = lambda: scenario_proxy(setup, "libsrt-proxy-smooth-loss10-delay100", "smooth", 10.0, 100.0)
    table["libsrt-proxy-low-loss5-delay20"] = lambda: scenario_proxy(setup, "libsrt-proxy-low-loss5-delay20", "low", 5.0, 20.0)
    return table


DEFAULT = ["libsrt-plain", "libsrt-plain-sender-calls", "libsrt-sender-listens-key128", "libsrt-sender-listens-key192", "libsrt-sender-listens-key256", "libsrt-sender-calls-key128", "libsrt-sender-calls-key192", "libsrt-sender-calls-key256", "libsrt-wrong-passphrase", "libsrt-passphrase-missing", "libsrt-passphrase-unneeded", "libsrt-nobody-listens", "libsrt-rendezvous-refused", "libsrt-program-listens-wrong", "libsrt-program-listens-missing", "libsrt-proxy-clean", "libsrt-proxy-loss5-delay20", "libsrt-proxy-loss10-delay50", "libsrt-proxy-loss10-delay50-jitter30", "libsrt-proxy-loss20-delay50", "libsrt-proxy-smooth-loss10-delay100", "libsrt-proxy-low-loss5-delay20"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default="build/NyrexVJ")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--scenario", action="append")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--out")
    parser.add_argument("--work")
    args = parser.parse_args()
    library, library_name = load_library()
    if library is None:
        print("not run: no libsrt shared library was found (set NVJ_LIBSRT to its path)", file=sys.stderr)
        return EXIT_MISSING
    if shutil.which(args.ffmpeg) is None and not os.path.exists(args.ffmpeg):
        print("not run: ffmpeg was not found: %s" % args.ffmpeg, file=sys.stderr)
        return EXIT_MISSING
    if not os.path.exists(args.binary):
        print("the program was not found: %s" % args.binary, file=sys.stderr)
        return EXIT_MISSING
    if not sys.platform.startswith("linux"):
        print("not run: the script needs Linux (Xvfb and a Unix socket display)", file=sys.stderr)
        return EXIT_MISSING
    if shutil.which("Xvfb") is None and not os.environ.get("DISPLAY"):
        print("not run: neither a display nor Xvfb is available", file=sys.stderr)
        return EXIT_MISSING
    srt = Srt(library, library_name)
    print("libsrt: %s, version %s" % (library_name, srt.version()), flush=True)
    args.binary = os.path.abspath(args.binary)
    cleanup = args.work is None
    args.work = args.work or tempfile.mkdtemp(prefix="nvj-srt-peers-")
    os.makedirs(args.work, exist_ok=True)
    ctx = base.Context(args)
    setup = Setup(ctx, srt)
    table = scenarios(setup)
    if args.list:
        print("\n".join(sorted(table)))
        return 0
    names = args.scenario or DEFAULT
    try:
        for name in names:
            if name not in table:
                print("unknown scenario %s" % name, file=sys.stderr)
                return 2
            table[name]()
    finally:
        setup.close()
        ctx.close()
        if cleanup:
            shutil.rmtree(args.work, ignore_errors=True)
    if args.out:
        with open(args.out, "w", encoding="utf-8") as handle:
            json.dump({"libsrt": library_name, "libsrtVersion": srt.version(), "results": ctx.results}, handle, indent=2)
            handle.write("\n")
    ran = [item for item in ctx.results if not item.get("skipped")]
    failed = [item["scenario"] for item in ran if not item["passed"]]
    print("%d of %d scenarios passed" % (len(ran) - len(failed), len(ran)), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
