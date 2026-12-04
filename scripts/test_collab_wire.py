#!/usr/bin/env python3
import argparse
import hashlib
import hmac
import json
import os
import queue
import random
import select
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

PROTOCOL_VERSION = 1
MAX_FRAME = 2 * 1024 * 1024
TAG_BYTES = 16


class Closed(Exception):
    pass


class Timeout(Exception):
    pass


class BadTag(Exception):
    pass


def local_address():
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        probe.connect(("192.0.2.1", 9))
        address = probe.getsockname()[0]
        return None if address.startswith("127.") else address
    except OSError:
        return None
    finally:
        probe.close()


def hmac_sha256(key, data):
    return hmac.new(key, data, hashlib.sha256).digest()


def parse_invite(text):
    prefix, user, key = text.split("-")
    if prefix != "nvjc1" or len(user) != 8 or len(key) != 64:
        raise ValueError("not an invitation")
    return user, bytes.fromhex(key)


def binding(label, user, client_nonce, host_nonce):
    return ("%s|%s|%s|%s" % (label, user, client_nonce, host_nonce)).encode("ascii")


def auth_proof(key, user, client_nonce, host_nonce):
    return hmac_sha256(key, binding("nvj-collab-auth", user, client_nonce, host_nonce))


def session_key(key, user, client_nonce, host_nonce):
    return hmac_sha256(key, binding("nvj-collab-session", user, client_nonce, host_nonce))


def tag_for(key, direction, counter, body):
    return hmac_sha256(key, direction + struct.pack(">Q", counter) + body)[:TAG_BYTES]


class Serve:
    def __init__(self, binary, remote=False, port=0):
        command = [binary, "--seconds", "300", "--port", str(port)]
        if remote:
            command.append("--remote")
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.lines = queue.Queue()
        self.history = []
        self.reader = threading.Thread(target=self.read_lines, daemon=True)
        self.reader.start()
        ready = self.wait_line(lambda item: item.get("ready"), 15.0)
        self.port = ready["port"]
        self.session = ready["session"]
        self.remote = ready["remote"]
        self.users = {}
        for name, entry in ready["users"].items():
            user, key = parse_invite(entry["invite"])
            self.users[name] = {"id": user, "key": key, "invite": entry["invite"], "role": entry["role"]}
        self.invites = [entry["invite"] for entry in ready["users"].values()]

    def read_lines(self):
        for line in self.process.stdout:
            line = line.strip()
            try:
                item = json.loads(line)
            except ValueError:
                item = {"raw": line}
            self.history.append(item)
            self.lines.put(item)

    def wait_line(self, match, timeout):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                item = self.lines.get(timeout=max(0.01, end - time.monotonic()))
            except queue.Empty:
                break
            if match(item):
                return item
        raise Timeout("no matching line from the host program")

    def stats(self):
        self.process.stdin.write("stats\n")
        self.process.stdin.flush()
        return self.wait_line(lambda item: "stats" in item, 5.0)

    def events(self, kind=None):
        return [item for item in self.history if "event" in item and (kind is None or item["event"] == kind)]

    def alive(self):
        return self.process.poll() is None

    def stop(self):
        try:
            self.process.stdin.write("quit\n")
            self.process.stdin.flush()
        except (OSError, ValueError):
            pass
        try:
            self.process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait(timeout=5)


class Guest:
    def __init__(self, port, source=None, target=None, timeout=5.0):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if source:
            self.sock.bind((source, 0))
        self.sock.settimeout(timeout)
        self.sock.connect((target or "127.0.0.1", port))
        self.buffer = bytearray()
        self.key = None
        self.sent = 0
        self.received = 0
        self.nonce = os.urandom(16).hex()
        self.session = None

    def close(self, reset=False):
        try:
            if reset:
                self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.sock.close()
        except OSError:
            pass

    def raw(self, data):
        try:
            self.sock.sendall(data)
        except OSError as error:
            raise Closed("send failed: %s" % error)

    def frame(self, payload):
        self.raw(struct.pack(">I", len(payload)) + payload)

    def plain(self, message):
        self.frame(b"\x00" + json.dumps(message).encode("utf-8"))

    def sealed(self, message, body=None, counter=None):
        body = body if body is not None else json.dumps(message).encode("utf-8")
        number = self.sent if counter is None else counter
        tag = tag_for(self.key, b"C", number, body)
        if counter is None:
            self.sent += 1
        self.frame(b"\x01" + body + tag)

    def fill(self, deadline):
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise Timeout("no data")
        self.sock.settimeout(remaining)
        try:
            chunk = self.sock.recv(65536)
        except socket.timeout:
            raise Timeout("no data")
        except OSError as error:
            raise Closed("connection error: %s" % error)
        if not chunk:
            raise Closed("end of stream")
        self.buffer += chunk

    def read_payload(self, timeout=5.0):
        deadline = time.monotonic() + timeout
        while len(self.buffer) < 4:
            self.fill(deadline)
        length = struct.unpack(">I", bytes(self.buffer[:4]))[0]
        while len(self.buffer) < 4 + length:
            self.fill(deadline)
        payload = bytes(self.buffer[4:4 + length])
        del self.buffer[:4 + length]
        return payload

    def read(self, timeout=5.0):
        payload = self.read_payload(timeout)
        if not payload:
            raise BadTag("empty frame")
        if payload[0] == 0:
            return "plain", json.loads(payload[1:].decode("utf-8"))
        if payload[0] != 1 or self.key is None:
            raise BadTag("unknown frame kind")
        body = payload[1:-TAG_BYTES]
        tag = payload[-TAG_BYTES:]
        expected = tag_for(self.key, b"H", self.received, body)
        if not hmac.compare_digest(tag, expected):
            raise BadTag("the tag of a frame from the host is wrong")
        self.received += 1
        return "sealed", json.loads(body.decode("utf-8"))

    def read_type(self, wanted, timeout=5.0):
        deadline = time.monotonic() + timeout
        while True:
            kind, message = self.read(max(0.01, deadline - time.monotonic()))
            if message.get("t") == wanted:
                return message

    def eof(self, timeout=5.0):
        deadline = time.monotonic() + timeout
        try:
            while True:
                self.fill(deadline)
                self.buffer.clear()
        except Closed:
            return True
        except Timeout:
            return False

    def hello(self, user, version=PROTOCOL_VERSION, minimum=PROTOCOL_VERSION, resume=None):
        message = {"t": "hello", "v": version, "minV": minimum, "user": user, "cn": self.nonce}
        if resume:
            message["resume"] = resume
        self.plain(message)

    def login(self, entry, wrong_key=None, resume=None, proof=None):
        self.hello(entry["id"], resume=resume)
        kind, challenge = self.read()
        if challenge.get("t") != "challenge":
            return kind, challenge
        host_nonce = challenge["hn"]
        self.session = challenge["session"]
        key = wrong_key or entry["key"]
        self.key = session_key(key, entry["id"], self.nonce, host_nonce)
        self.plain({"t": "auth", "v": PROTOCOL_VERSION, "proof": proof if proof is not None else auth_proof(key, entry["id"], self.nonce, host_nonce).hex()})
        kind, message = self.read()
        return kind, message


class Report:
    def __init__(self):
        self.items = []
        self.failed = 0

    def check(self, name, ok, detail=""):
        ok = bool(ok)
        self.items.append({"name": name, "passed": ok, "detail": detail})
        if not ok:
            self.failed += 1
        print(("passed  " if ok else "FAILED  ") + name + ((" (" + detail + ")") if detail else ""), flush=True)
        return ok


def op_set(path, value):
    return {"p": path, "k": "s", "v": value}


def submit(guest, ident, ops, policy="force"):
    guest.sealed({"t": "submit", "v": PROTOCOL_VERSION, "id": ident, "pol": policy, "ops": ops})


def scenario_normal(report, binary):
    name = "normal"
    serve = Serve(binary)
    try:
        ada, bo = serve.users["ada"], serve.users["bo"]
        guest = Guest(serve.port)
        kind, welcome = guest.login(ada)
        report.check("%s: an editor signs in with an HMAC proof it computed itself and gets a sealed welcome" % name, kind == "sealed" and welcome.get("t") == "welcome" and welcome.get("role") == "editor", json.dumps(welcome)[:120])
        report.check("%s: welcome carries the session, the site and the whole project" % name, welcome.get("session") == serve.session and welcome.get("site", 0) >= 2 and welcome.get("mode") == "snapshot" and "decks" in welcome.get("doc", {}))
        viewer = Guest(serve.port)
        kind, viewer_welcome = viewer.login(bo)
        report.check("%s: a viewer signs in and is told its role" % name, viewer_welcome.get("t") == "welcome" and viewer_welcome.get("role") == "viewer")
        submit(guest, 1, [op_set("decks/0/layers/0/opacity", 0.4)])
        result = guest.read_type("result")
        report.check("%s: an edit of the editor is applied (it replaced the old value) and answered with its id and the new sequence number" % name, result.get("id") == 1 and result.get("r") == ["overwrote"] and result.get("seq") == 1, json.dumps(result))
        change = viewer.read_type("change")
        entry = change["e"]
        report.check("%s: the viewer receives the change with the same operation (sequence 1)" % name, entry["q"] == 1 and entry["o"][0]["p"] == "decks/0/layers/0/opacity" and entry["o"][0]["v"] == 0.4)
        submit(viewer, 7, [op_set("decks/0/layers/0/opacity", 0.9)])
        refused = viewer.read_type("result")
        report.check("%s: an edit of the viewer is refused with the reason role and a sentence a person can read" % name, refused.get("err") == "role" and "watch" in refused.get("why", [""])[0], json.dumps(refused))
        guest.sealed({"t": "ping", "v": PROTOCOL_VERSION})
        pong = guest.read_type("pong")
        report.check("%s: a ping is answered with a pong" % name, pong.get("t") == "pong")
        guest.sealed({"t": "presence", "v": PROTOCOL_VERSION, "focus": "decks/0", "editing": True})
        roster = viewer.read_type("roster", 5.0)
        report.check("%s: presence of the editor reaches the viewer in the roster" % name, any(member.get("f") == "decks/0" and member.get("e") is True for member in roster.get("members", [])))
        guest.sealed({"t": "resync", "v": PROTOCOL_VERSION})
        snapshot = guest.read_type("snapshot")
        report.check("%s: resync sends the whole project again and it contains the edit" % name, snapshot["doc"]["decks"]["0"]["layers"][0]["opacity"] == 0.4 and snapshot.get("seq") == 1)
        info = serve.stats()
        report.check("%s: the host agrees: one edit applied, one refused, no authentication failure" % name, info["stats"]["opsApplied"] == 1 and info["stats"]["opsRefused"] >= 1 and info["stats"]["authFailures"] == 0, json.dumps(info["stats"]))
        report.check("%s: the document of the host holds the value of the edit" % name, info["doc"]["decks"]["0"]["layers"][0]["opacity"] == 0.4)
        guest.sealed({"t": "bye", "v": PROTOCOL_VERSION})
        report.check("%s: a bye closes the connection from the host side" % name, guest.eof())
        guest.close()
        viewer.close()
    finally:
        serve.stop()


def scenario_wrong_token(report, binary):
    name = "wrong invitation"
    serve = Serve(binary)
    try:
        ada = serve.users["ada"]
        guest = Guest(serve.port)
        kind, answer = guest.login(ada, wrong_key=os.urandom(32))
        report.check("%s: a wrong key is refused with reject auth and a readable text" % name, answer.get("t") == "reject" and answer.get("code") == "auth" and "wrong" in answer.get("text", ""), json.dumps(answer))
        report.check("%s: the refusal names the versions the host speaks" % name, answer.get("min") == 1 and answer.get("max") == 1)
        report.check("%s: the host closes the connection after the refusal" % name, guest.eof())
        guest.close()
        unknown = {"id": "deadbeef", "key": os.urandom(32)}
        guest = Guest(serve.port)
        kind, other = guest.login(unknown)
        report.check("%s: an unknown person gets exactly the same answer as a wrong key" % name, other.get("code") == answer.get("code") and other.get("text") == answer.get("text"))
        guest.close()
        guest = Guest(serve.port)
        guest.hello(ada["id"], version=99, minimum=99)
        reply = guest.read_type("reject")
        report.check("%s: a version the host does not speak is refused with the versions it knows" % name, reply.get("code") == "version" and reply.get("min") == 1 and reply.get("max") == 1, json.dumps(reply))
        guest.close()
        kind, good = Guest(serve.port).login(ada)
        report.check("%s: two wrong attempts do not stop the right key" % name, good.get("t") == "welcome")
    finally:
        serve.stop()

    serve = Serve(binary)
    try:
        ada = serve.users["ada"]
        for label, proof in (("a proof that is not hex", "zz" * 32), ("a proof of the wrong length", "ab" * 16), ("an empty proof", ""), ("a proof that is a number", 5)):
            guest = Guest(serve.port)
            guest.hello(ada["id"])
            guest.read_type("challenge")
            guest.plain({"t": "auth", "v": 1, "proof": proof})
            try:
                kind, reply = guest.read()
            except (Closed, Timeout):
                reply = {}
            report.check("%s: %s is refused with reject auth" % (name, label), reply.get("code") == "auth", json.dumps(reply))
            guest.close()
    finally:
        serve.stop()

    serve = Serve(binary)
    try:
        ada = serve.users["ada"]
        codes = []
        for index in range(7):
            guest = Guest(serve.port)
            kind, reply = guest.login(ada, wrong_key=os.urandom(32))
            codes.append(reply.get("code"))
            guest.close()
        report.check("%s: after five wrong attempts from one address the sixth is answered with locked" % name, codes[:5] == ["auth"] * 5 and codes[5] == "locked", json.dumps(codes))
        guest = Guest(serve.port)
        guest.hello(ada["id"])
        try:
            kind, reply = guest.read()
        except (Closed, Timeout, BadTag):
            reply = {}
        report.check("%s: during the lockout even a valid hello is refused (locked) before a challenge is sent" % name, reply.get("code") == "locked", json.dumps(reply)[:100])
        guest.close()
        kinds = [item["event"] for item in serve.events()]
        report.check("%s: the host listed the failures and the lockout in its events" % name, kinds.count("AuthFailed") >= 5 and "Locked" in kinds, json.dumps({kind: kinds.count(kind) for kind in set(kinds)}))
        text = json.dumps(serve.history[1:])
        report.check("%s: no key of an invitation appears in what the host program printed after it started" % name, not any(serve.users[who]["key"].hex() in text for who in serve.users))
    finally:
        serve.stop()


def scenario_origin(report, binary):
    name = "web page"
    serve = Serve(binary)
    try:
        for label, data in (
            ("a plain HTTP request", b"GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n"),
            ("a WebSocket handshake with a foreign Origin", b"GET /api/v1/ws HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\nOrigin: http://evil.example\r\n\r\n"),
            ("a form post", b"POST / HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n\r\nhello"),
        ):
            guest = Guest(serve.port)
            guest.raw(data)
            answered = bytearray()
            try:
                guest.sock.settimeout(3.0)
                while True:
                    chunk = guest.sock.recv(4096)
                    if not chunk:
                        break
                    answered += chunk
            except socket.timeout:
                pass
            except OSError:
                pass
            report.check("%s: %s gets no answer at all and the connection is closed" % (name, label), len(answered) == 0 and b"HTTP" not in answered, "%d bytes" % len(answered))
            guest.close()
        info = serve.stats()
        report.check("%s: the host still works and counted no session" % name, serve.alive() and info["stats"]["accepted"] == 0)
    finally:
        serve.stop()


def scenario_reconnect(report, binary):
    name = "reconnect"
    serve = Serve(binary)
    try:
        ada, cy = serve.users["ada"], serve.users["cy"]
        first = Guest(serve.port)
        kind, welcome = first.login(ada)
        session = welcome["session"]
        submit(first, 1, [op_set("decks/0/layers/0/opacity", 0.1)])
        first.read_type("result")
        first.close(reset=True)
        time.sleep(0.3)
        other = Guest(serve.port)
        other.login(cy)
        submit(other, 1, [op_set("decks/0/layers/1/opacity", 0.2)])
        other.read_type("result")
        submit(other, 2, [op_set("decks/0/layers/1/speed", 1.5)])
        other.read_type("result")

        second = Guest(serve.port)
        kind, back = second.login(ada, resume={"session": session, "seq": 1})
        report.check("%s: after a broken connection the guest resumes with the session and the last sequence number and gets only what it missed" % name, back.get("mode") == "log" and [item["q"] for item in back.get("entries", [])] == [2, 3], json.dumps(back)[:160])
        second.close()

        third = Guest(serve.port)
        kind, again = third.login(ada, resume={"session": session, "seq": 3})
        report.check("%s: when nothing was missed the log is empty" % name, again.get("mode") == "log" and again.get("entries") == [])
        third.close()

        fourth = Guest(serve.port)
        kind, fresh = fourth.login(ada, resume={"session": "ffffffffffffffff", "seq": 3})
        report.check("%s: a session the host does not know gets the whole project" % name, fresh.get("mode") == "snapshot" and "doc" in fresh)
        fourth.close()

        fifth = Guest(serve.port)
        kind, ahead = fifth.login(ada, resume={"session": session, "seq": 999})
        report.check("%s: a sequence number from the future gets the whole project too" % name, ahead.get("mode") == "snapshot")

        sixth = Guest(serve.port)
        kind, replaced = sixth.login(ada)
        notice = fifth.read_type("bye", 5.0)
        report.check("%s: a second sign in with the same invitation replaces the first one, which is told why (bye replaced)" % name, replaced.get("t") == "welcome" and notice.get("why") == "replaced", json.dumps(notice))
        report.check("%s: the replaced connection is closed by the host" % name, fifth.eof())
        report.check("%s: the host listed the replacement" % name, any(item["event"] == "Replaced" for item in serve.events()))
        sixth.close()
        fifth.close()

        flap = 0
        for index in range(15):
            guest = Guest(serve.port)
            kind, reply = guest.login(ada, resume={"session": session, "seq": 3})
            if reply.get("t") == "welcome":
                flap += 1
            guest.close(reset=index % 2 == 0)
        report.check("%s: fifteen quick sign ins and breaks in a row all work (the lockout does not catch right keys)" % name, flap == 15, str(flap))
        time.sleep(0.5)
        info = serve.stats()
        report.check("%s: afterwards no connection is left over in the host" % name, info["stats"]["links"] <= 2, json.dumps(info["stats"]))
        other.close()
    finally:
        serve.stop()


def scenario_cut(report, binary):
    name = "cut frame"
    serve = Serve(binary)
    try:
        ada = serve.users["ada"]
        guest = Guest(serve.port)
        guest.raw(struct.pack(">I", 200) + b"\x00{\"t\":\"hello\"")
        time.sleep(0.2)
        guest.close(reset=True)
        guest = Guest(serve.port)
        guest.raw(b"\x00\x00")
        guest.close(reset=True)
        time.sleep(0.3)
        kind, welcome = Guest(serve.port).login(ada)
        report.check("%s: a connection that breaks in the middle of the first frame or inside its length leaves the host working" % name, welcome.get("t") == "welcome")

        guest = Guest(serve.port)
        guest.raw(struct.pack(">I", 200) + b"\x00{\"t\":\"hello\"")
        started = time.monotonic()
        closed = guest.eof(timeout=9.0)
        waited = time.monotonic() - started
        report.check("%s: a frame that is never finished is dropped after the handshake time of about 5 seconds" % name, closed and 3.5 < waited < 8.0, "%s after %.1f s" % (closed, waited))
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        body = json.dumps({"t": "ping", "v": 1}).encode("utf-8")
        tag = tag_for(guest.key, b"C", guest.sent, body)
        frame = struct.pack(">I", 1 + len(body) + TAG_BYTES) + b"\x01" + body + tag
        guest.raw(frame[:10])
        time.sleep(0.5)
        guest.raw(frame[10:])
        guest.sent += 1
        pong = guest.read_type("pong")
        report.check("%s: a sealed frame that arrives in two pieces is put together and checked" % name, pong.get("t") == "pong")
        guest.raw(frame[:7])
        started = time.monotonic()
        closed = guest.eof(timeout=25.0)
        waited = time.monotonic() - started
        report.check("%s: a guest that goes silent in the middle of a frame is dropped after the idle time (15 s)" % name, closed and 12.0 < waited < 22.0, "%s after %.1f s" % (closed, waited))
        guest.close()
        time.sleep(0.3)
        info = serve.stats()
        report.check("%s: afterwards no connection is left over" % name, info["stats"]["links"] == 0 and info["stats"]["online"] == 0, json.dumps(info["stats"]))
    finally:
        serve.stop()


def expect_dropped(guest, timeout=5.0):
    answers = []
    try:
        while True:
            answers.append(guest.read(timeout))
    except (Closed, BadTag):
        return answers, True
    except Timeout:
        return answers, False


def scenario_garbage(report, binary):
    name = "garbage"
    serve = Serve(binary)
    try:
        ada = serve.users["ada"]
        cases = [
            ("a frame length of 4 GB", struct.pack(">I", 0xFFFFFFFF) + b"x" * 16),
            ("a frame length of 3 MiB", struct.pack(">I", 3 * 1024 * 1024) + b"x" * 64),
            ("a frame length just over the limit", struct.pack(">I", MAX_FRAME + 1024 + 1) + b"x" * 64),
            ("an empty frame", struct.pack(">I", 0)),
            ("a frame of an unknown kind", struct.pack(">I", 5) + b"\x07abcd"),
            ("a plain frame with text that is not JSON", struct.pack(">I", 10) + b"\x00not json!!"),
            ("a plain frame that is a JSON number", struct.pack(">I", 3) + b"\x001\x00"),
            ("a message type that is too long", None),
            ("a sealed frame before any sign in", struct.pack(">I", 30) + b"\x01" + b"a" * 29),
            ("a hello with a bad user id", None),
            ("a hello with a bad nonce", None),
            ("two hello messages", None),
        ]
        for label, data in cases:
            guest = Guest(serve.port)
            if label == "a hello with a bad user id":
                guest.plain({"t": "hello", "v": 1, "minV": 1, "user": "not-valid", "cn": guest.nonce})
            elif label == "a message type that is too long":
                guest.plain({"t": "x" * 40})
            elif label == "a hello with a bad nonce":
                guest.plain({"t": "hello", "v": 1, "minV": 1, "user": ada["id"], "cn": "zz"})
            elif label == "two hello messages":
                guest.hello(ada["id"])
                guest.read_type("challenge")
                guest.hello(ada["id"])
            else:
                guest.raw(data)
            answers, closed = expect_dropped(guest)
            report.check("%s: %s ends the connection" % (name, label), closed, json.dumps([item[1] for item in answers])[:120])
            guest.close()
        report.check("%s: the host still works after all of them" % name, serve.alive() and Guest(serve.port).login(ada)[1].get("t") == "welcome")

        guest = Guest(serve.port)
        guest.raw(os.urandom(6000))
        answers, closed = expect_dropped(guest)
        report.check("%s: 6000 random bytes end the connection" % name, closed)
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        guest.sealed(None, body=b"{\"t\":\"ping\",\"v\":1}", counter=5)
        answers, closed = expect_dropped(guest)
        names = [item[1].get("t") for item in answers]
        report.check("%s: a sealed frame with a wrong counter is refused and the guest is told (bye frame) before it is dropped" % name, closed and names[-1:] == ["bye"], json.dumps(names))
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        body = b"{\"t\":\"ping\",\"v\":1}"
        guest.sealed(None, body=body)
        guest.read_type("pong")
        guest.sealed(None, body=body, counter=0)
        answers, closed = expect_dropped(guest)
        report.check("%s: a frame that is sent a second time with its old counter is refused (replay)" % name, closed and [item[1].get("t") for item in answers][-1:] == ["bye"])
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        body = b"{\"t\":\"ping\",\"v\":1}"
        tag = bytearray(tag_for(guest.key, b"C", 0, body))
        tag[3] ^= 1
        guest.frame(b"\x01" + body + bytes(tag))
        answers, closed = expect_dropped(guest)
        report.check("%s: one flipped bit in the tag is enough to refuse a frame" % name, closed and [item[1].get("t") for item in answers][-1:] == ["bye"])
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        guest.sealed(None, body=b"{\"t\":\"ping\",\"v\":1}", counter=None)
        guest.read_type("pong")
        reflected = guest.key
        body = b"{\"t\":\"pong\",\"v\":1}"
        guest.frame(b"\x01" + body + tag_for(reflected, b"H", 0, body))
        answers, closed = expect_dropped(guest)
        report.check("%s: a frame tagged as if it came from the host is refused (no reflection)" % name, closed)
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        for index in range(30):
            guest.sealed({"t": "whatever%d" % index, "v": 1})
        answers, closed = expect_dropped(guest)
        names = [item[1].get("t") for item in answers]
        report.check("%s: more than 20 unknown messages end the connection with a bye frame" % name, closed and "bye" in names, json.dumps(names)[:100])
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        for label, ops in (("a path outside the project", [op_set("secret/area", 1)]), ("a value that is far too long", [op_set("decks/0/name", "x" * 5000)]), ("a path that is too deep", [op_set("/".join(["a"] * 30), 1)]), ("no operation at all", [])):
            if not ops:
                guest.sealed({"t": "submit", "v": 1, "id": 3, "pol": "force", "ops": []})
                answers, closed = expect_dropped(guest, timeout=2.0)
                report.check("%s: %s ends the connection" % (name, label), closed)
                guest.close()
                guest = Guest(serve.port)
                guest.login(ada)
                continue
            submit(guest, 2, ops)
            result = guest.read_type("result")
            report.check("%s: %s is refused (invalid) and the connection stays" % (name, label), result.get("r") == ["invalid"] and result.get("why", [""])[0] != "", json.dumps(result)[:160])
        guest.close()
        info = serve.stats()
        report.check("%s: the host counted the damaged messages" % name, info["stats"]["malformed"] >= 8, json.dumps(info["stats"]))
    finally:
        serve.stop()


def scenario_flood(report, binary, other_address):
    name = "flood"
    serve = Serve(binary, remote=other_address is not None)
    try:
        ada, bo = serve.users["ada"], serve.users["bo"]
        idle = []
        for index in range(60):
            try:
                idle.append(Guest(serve.port, timeout=2.0))
            except OSError:
                break
        time.sleep(1.0)
        info = serve.stats()
        report.check("%s: 60 connections that send nothing: the host keeps at most 4 of them (per address) and has not run out of room (links %d)" % (name, info["stats"]["links"]), info["stats"]["links"] <= 4, json.dumps(info["stats"]))
        report.check("%s: the host counted the turned away connections" % name, info["stats"]["rejected"] >= 20 or info["stats"]["netRefused"] > 0 or info["stats"]["netDropped"] > 0, json.dumps(info["stats"]))
        report.check("%s: the host listed that it turned connections away (once, not 50 times)" % name, 1 <= len([item for item in serve.events("Rejected") if item.get("detail") == "connections"]) <= 3, str(len(serve.events("Rejected"))))
        if other_address:
            guest = Guest(serve.port, source=other_address, target=other_address)
            kind, welcome = guest.login(ada)
            report.check("%s: during the flood a guest from another address still signs in" % name, welcome.get("t") == "welcome", json.dumps(welcome)[:100])
            guest.close()
        else:
            report.check("%s: a guest from another address still signs in during the flood (not run: this computer has no second address)" % name, True, "not run")
        for guest in idle:
            guest.close()
        time.sleep(1.0)
        guest = Guest(serve.port)
        kind, welcome = guest.login(ada)
        report.check("%s: when the flood stops the address can sign in again" % name, welcome.get("t") == "welcome", json.dumps(welcome)[:100])
        guest.close()

        started = time.monotonic()
        refused = 0
        accepted = 0
        for index in range(300):
            try:
                guest = Guest(serve.port, timeout=2.0)
                guest.hello(ada["id"])
                guest.close(reset=True)
                accepted += 1
            except (OSError, Closed):
                refused += 1
        elapsed = time.monotonic() - started
        time.sleep(1.0)
        info = serve.stats()
        report.check("%s: 300 half finished sign ins in %.1f s do not stop the host (links now %d)" % (name, elapsed, info["stats"]["links"]), serve.alive() and info["stats"]["links"] <= 4, json.dumps(info["stats"]))

        guest = Guest(serve.port)
        kind, welcome = guest.login(ada)
        results = []
        for index in range(1200):
            submit(guest, index + 10, [op_set("decks/0/layers/0/speed", 1.0 + (index % 7) / 10.0)])
        deadline = time.monotonic() + 15.0
        try:
            while len(results) < 1200 and time.monotonic() < deadline:
                message = guest.read_type("result", max(0.05, deadline - time.monotonic()))
                results.append(message)
        except (Timeout, Closed):
            pass
        limited = [item for item in results if item.get("err") == "rate"]
        report.check("%s: 1200 edits in a burst: the first ones are answered, the rest get err rate and the words Too many edits" % name, len(limited) >= 100 and "Too many edits" in limited[0].get("why", [""])[0], "%d answered, %d limited" % (len(results), len(limited)))
        guest.sealed({"t": "ping", "v": 1})
        pong = guest.read_type("pong", 5.0)
        report.check("%s: the guest is not dropped for it and can go on" % name, pong.get("t") == "pong")
        other = Guest(serve.port)
        kind, welcome = other.login(bo)
        report.check("%s: another person is not disturbed by the flood of the first" % name, welcome.get("t") == "welcome")
        other.close()
        guest.close()

        guest = Guest(serve.port)
        guest.login(ada)
        guest.sealed({"t": "pad", "v": 1, "x": "y" * (MAX_FRAME - 200)})
        answers, closed = expect_dropped(guest, timeout=6.0)
        report.check("%s: a frame of nearly 2 MiB with a message nobody knows does not hurt the host (guest dropped: %s, answers: %d)" % (name, closed, len(answers)), serve.alive())
        guest.close()
        report.check("%s: the host is alive at the end of the flood scenarios" % name, serve.alive() and Guest(serve.port).login(ada)[1].get("t") in ("welcome", "reject"))
    finally:
        serve.stop()


def scenario_scope(report, binary, other_address):
    name = "reach"
    serve = Serve(binary)
    try:
        report.check("%s: the host reports that it listens for this computer only" % name, serve.remote is False)
        loopback = Guest(serve.port)
        kind, welcome = loopback.login(serve.users["ada"])
        report.check("%s: the loopback address works" % name, welcome.get("t") == "welcome")
        loopback.close()
        if other_address:
            reached = True
            try:
                probe = socket.create_connection((other_address, serve.port), timeout=2.0)
                probe.close()
            except OSError:
                reached = False
            report.check("%s: the address of the network card %s is not reachable while other computers are not allowed" % (name, other_address), not reached)
        else:
            report.check("%s: the address of a network card is not reachable (not run: no second address on this computer)" % name, True, "not run")
    finally:
        serve.stop()
    if not other_address:
        return
    serve = Serve(binary, remote=True)
    try:
        report.check("%s: with the switch on the host reports that other computers can reach it" % name, serve.remote is True)
        guest = Guest(serve.port, source=other_address, target=other_address)
        kind, welcome = guest.login(serve.users["bo"])
        report.check("%s: with the switch on the address of the network card %s works" % (name, other_address), welcome.get("t") == "welcome")
        guest.close()
        guest = Guest(serve.port)
        kind, welcome = guest.login(serve.users["ada"])
        report.check("%s: with the switch on the loopback address still works" % name, welcome.get("t") == "welcome")
        guest.close()
    finally:
        serve.stop()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", nargs="?", default="build/nvj_collab_serve")
    parser.add_argument("--output", default="")
    parser.add_argument("--only", default="")
    options = parser.parse_args()
    report = Report()
    other = local_address()
    table = [
        ("normal", lambda: scenario_normal(report, options.binary)),
        ("wrong", lambda: scenario_wrong_token(report, options.binary)),
        ("web", lambda: scenario_origin(report, options.binary)),
        ("reconnect", lambda: scenario_reconnect(report, options.binary)),
        ("reach", lambda: scenario_scope(report, options.binary, other)),
        ("garbage", lambda: scenario_garbage(report, options.binary)),
        ("flood", lambda: scenario_flood(report, options.binary, other)),
        ("cut", lambda: scenario_cut(report, options.binary)),
    ]
    selected = [item for item in options.only.split(",") if item]
    for label, run in table:
        if selected and label not in selected:
            continue
        print("--- scenario %s" % label, flush=True)
        try:
            run()
        except (Closed, Timeout, BadTag, AssertionError, OSError, ValueError, KeyError, IndexError) as error:
            report.check("scenario %s ran to the end" % label, False, "%s: %s" % (type(error).__name__, error))
    print("%d checks, %d failed" % (len(report.items), report.failed))
    if options.output:
        with open(options.output, "w") as handle:
            json.dump({"checks": report.items, "failed": report.failed, "secondAddress": other}, handle, indent=2)
    return 1 if report.failed else 0


if __name__ == "__main__":
    sys.exit(main())
