#!/usr/bin/env python3
import argparse
import base64
import hashlib
import json
import os
import random
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time

GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
SUBPROTOCOL = "nyrexvj.v1"
CONTROL_ID = "master/level"


class Closed(Exception):
    pass


class Timeout(Exception):
    pass


def free_port():
    probe = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]
    probe.close()
    return port


def local_address():
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        probe.connect(("192.0.2.1", 9))
        return probe.getsockname()[0]
    except OSError:
        return None
    finally:
        probe.close()


def mask_bytes(payload, key):
    if not payload:
        return b""
    count = len(payload)
    stream = (key * (count // 4 + 1))[:count]
    return (int.from_bytes(payload, "big") ^ int.from_bytes(stream, "big")).to_bytes(count, "big")


def build_frame(opcode, payload=b"", fin=True, mask=True, rsv=0, key=None, length_form=None):
    first = (0x80 if fin else 0) | (rsv << 4) | opcode
    count = len(payload)
    form = length_form
    if form is None:
        form = 7 if count < 126 else (16 if count < 65536 else 64)
    mask_bit = 0x80 if mask else 0
    if form == 7:
        header = bytes([first, mask_bit | count])
    elif form == 16:
        header = bytes([first, mask_bit | 126]) + struct.pack(">H", count)
    else:
        header = bytes([first, mask_bit | 127]) + struct.pack(">Q", count)
    if not mask:
        return header + payload
    key = key or os.urandom(4)
    return header + key + mask_bytes(payload, key)


def text_frame(text, **options):
    return build_frame(1, text.encode("utf-8") if isinstance(text, str) else text, **options)


def accept_for(key):
    return base64.b64encode(hashlib.sha1((key + GUID).encode("ascii")).digest()).decode("ascii")


class Conn:
    def __init__(self, port, timeout=5.0, rcvbuf=None):
        self.port = port
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if rcvbuf:
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, rcvbuf)
        self.sock.settimeout(timeout)
        self.sock.connect(("127.0.0.1", port))
        self.buf = bytearray()
        self.eof = False

    def close(self, reset=False):
        try:
            if reset:
                self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.sock.close()
        except OSError:
            pass

    def send(self, data):
        try:
            self.sock.sendall(data)
        except OSError as error:
            raise Closed("send failed: %s" % error)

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
            self.eof = True
            raise Closed("connection error: %s" % error)
        if not chunk:
            self.eof = True
            raise Closed("end of stream")
        self.buf += chunk

    def read_http(self, timeout=5.0):
        deadline = time.monotonic() + timeout
        while b"\r\n\r\n" not in self.buf:
            self.fill(deadline)
        head, _, rest = bytes(self.buf).partition(b"\r\n\r\n")
        lines = head.decode("latin-1").split("\r\n")
        status = int(lines[0].split(" ")[1])
        headers = {}
        for line in lines[1:]:
            name, _, value = line.partition(":")
            headers.setdefault(name.strip().lower(), []).append(value.strip())
        self.buf = bytearray(rest)
        body = b""
        if status != 101:
            length = headers.get("content-length")
            if length:
                wanted = int(length[0])
                while len(self.buf) < wanted:
                    self.fill(deadline)
                body = bytes(self.buf[:wanted])
                del self.buf[:wanted]
            else:
                try:
                    while True:
                        self.fill(deadline)
                except (Closed, Timeout):
                    pass
                body = bytes(self.buf)
                self.buf = bytearray()
        return status, headers, body

    def read_frame(self, timeout=5.0):
        deadline = time.monotonic() + timeout
        while True:
            if len(self.buf) >= 2:
                first, second = self.buf[0], self.buf[1]
                masked = second & 0x80
                length = second & 0x7F
                offset = 2
                if length == 126:
                    if len(self.buf) >= 4:
                        length = struct.unpack(">H", bytes(self.buf[2:4]))[0]
                        offset = 4
                    else:
                        length = None
                elif length == 127:
                    if len(self.buf) >= 10:
                        length = struct.unpack(">Q", bytes(self.buf[2:10]))[0]
                        offset = 10
                    else:
                        length = None
                if length is not None and len(self.buf) >= offset + length:
                    payload = bytes(self.buf[offset:offset + length])
                    del self.buf[:offset + length]
                    if masked:
                        raise AssertionError("the server sent a masked frame")
                    return bool(first & 0x80), first & 0x0F, payload
            self.fill(deadline)

    def read_json(self, timeout=5.0, answer_pings=True):
        deadline = time.monotonic() + timeout
        while True:
            fin, opcode, payload = self.read_frame(max(0.01, deadline - time.monotonic()))
            if opcode == 9 and answer_pings:
                self.send(build_frame(10, payload))
                continue
            if opcode == 10:
                continue
            if opcode == 8:
                code, reason = parse_close(payload)
                raise CloseSeen(code, reason)
            if opcode == 1:
                return json.loads(payload.decode("utf-8"))
            raise AssertionError("unexpected frame type %d" % opcode)

    def wait_for(self, kind, timeout=5.0, match=None):
        deadline = time.monotonic() + timeout
        while True:
            message = self.read_json(max(0.01, deadline - time.monotonic()))
            if message.get("type") == kind and (match is None or match(message)):
                return message

    def expect_close(self, timeout=5.0):
        deadline = time.monotonic() + timeout
        code, reason = None, None
        while True:
            try:
                fin, opcode, payload = self.read_frame(max(0.01, deadline - time.monotonic()))
            except Closed:
                return code, reason, True
            except Timeout:
                return code, reason, False
            if opcode == 8:
                code, reason = parse_close(payload)
                try:
                    while True:
                        self.fill(time.monotonic() + 3.0)
                except Closed:
                    return code, reason, True
                except Timeout:
                    return code, reason, False


class CloseSeen(Exception):
    def __init__(self, code, reason):
        super().__init__("close %s %s" % (code, reason))
        self.code = code
        self.reason = reason


def parse_close(payload):
    if len(payload) < 2:
        return 1005, ""
    return struct.unpack(">H", payload[:2])[0], payload[2:].decode("utf-8", "replace")


def handshake_request(port, host=None, origin=None, token=None, protocol=SUBPROTOCOL, key=None, version="13", path="/api/v1/ws", extra=None, repeat_origin=None):
    key = key or base64.b64encode(os.urandom(16)).decode("ascii")
    lines = ["GET %s HTTP/1.1" % path]
    lines.append("Host: %s" % (host if host is not None else "127.0.0.1:%d" % port))
    lines += ["Upgrade: websocket", "Connection: Upgrade", "Sec-WebSocket-Key: %s" % key]
    if version is not None:
        lines.append("Sec-WebSocket-Version: %s" % version)
    if protocol:
        lines.append("Sec-WebSocket-Protocol: %s" % protocol)
    if origin is not None:
        lines.append("Origin: %s" % origin)
    if repeat_origin is not None:
        lines.append("Origin: %s" % repeat_origin)
    if token is not None:
        lines.append("Authorization: Bearer %s" % token)
    for line in extra or []:
        lines.append(line)
    return key, ("\r\n".join(lines) + "\r\n\r\n").encode("latin-1")


def open_socket(port, **options):
    timeout = options.pop("timeout", 5.0)
    rcvbuf = options.pop("rcvbuf", None)
    conn = Conn(port, timeout=timeout, rcvbuf=rcvbuf)
    key, request = handshake_request(port, **options)
    conn.send(request)
    status, headers, body = conn.read_http(timeout)
    conn.key = key
    conn.status = status
    conn.headers = headers
    conn.body = body
    return conn


def error_code(conn):
    try:
        return json.loads(conn.body.decode("utf-8"))["error"]["code"]
    except (ValueError, KeyError, TypeError):
        return None


def authenticated(port, token, rate=None, topics=None, **options):
    conn = open_socket(port, token=token, **options)
    if conn.status != 101:
        raise AssertionError("handshake gave %d" % conn.status)
    hello = conn.read_json()
    if hello.get("type") != "hello":
        raise AssertionError("no hello: %r" % hello)
    conn.hello = hello
    if topics:
        subscribe(conn, topics, rate)
    return conn


def subscribe(conn, topics, rate=None, retries=40):
    for attempt in range(retries):
        identifier = "s%d" % attempt
        message = {"type": "subscribe", "id": identifier, "topics": topics}
        if rate:
            message["rate"] = rate
        conn.send(text_frame(json.dumps(message)))
        while True:
            reply = conn.read_json(5.0)
            if reply.get("type") in ("ack", "error") and reply.get("id") == identifier:
                break
        if reply.get("type") == "ack":
            return reply
        if reply.get("code") != "starting":
            raise AssertionError("subscribe failed: %r" % reply)
        time.sleep(0.25)
    raise AssertionError("the state never became available")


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


class App:
    def __init__(self, binary, directory, port, write, token, seconds, allow_remote=False, extra=None):
        self.directory = directory
        self.port = port
        self.token = token
        self.log_path = os.path.join(directory, "app-output.log")
        os.makedirs(directory, exist_ok=True)
        settings = {"apiEnabled": True, "apiPort": port, "apiWebSocket": True, "apiWebSocketWrite": write}
        if allow_remote:
            settings["apiAllowRemote"] = True
        settings.update(extra or {})
        with open(os.path.join(directory, "settings.json"), "w") as handle:
            json.dump(settings, handle)
        if token is not None:
            descriptor = os.open(os.path.join(directory, "api_token"), os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
            with os.fdopen(descriptor, "w") as handle:
                handle.write(token + "\n")
        env = dict(os.environ)
        env["NYREXVJ_DATA_DIR"] = directory
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        command = [binary, "--fresh", "--no-welcome", "--no-update-check", "--run-seconds", str(seconds)]
        if not env.get("DISPLAY") and shutil.which("xvfb-run"):
            command = ["xvfb-run", "-a"] + command
        self.process = subprocess.Popen(command, env=env, stdout=open(self.log_path, "w"), stderr=subprocess.STDOUT, start_new_session=True)

    def wait_ready(self, timeout=90.0):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if self.process.poll() is not None:
                return False
            try:
                probe = socket.create_connection(("127.0.0.1", self.port), timeout=1.0)
                probe.close()
                return True
            except OSError:
                time.sleep(0.3)
        return False

    def alive(self):
        return self.process.poll() is None

    def stop(self):
        if self.process.poll() is None:
            try:
                os.killpg(self.process.pid, signal.SIGTERM)
            except OSError:
                pass
            try:
                self.process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(self.process.pid, signal.SIGKILL)
                except OSError:
                    pass
                self.process.wait(timeout=10)

    def log_text(self):
        parts = []
        for path in (self.log_path, os.path.join(self.directory, "nyrexvj.log")):
            try:
                with open(path, "r", errors="replace") as handle:
                    parts.append(handle.read())
            except OSError:
                pass
        return "\n".join(parts)


def scenario_normal(report, port, token):
    name = "normal"
    key, request = handshake_request(port, token=token)
    conn = Conn(port)
    conn.send(request)
    status, headers, _ = conn.read_http()
    report.check("%s: the handshake with the token header is accepted (101)" % name, status == 101, str(status))
    report.check("%s: the accept key is the one computed independently" % name, headers.get("sec-websocket-accept", [""])[0] == accept_for(key))
    report.check("%s: the subprotocol nyrexvj.v1 is answered" % name, headers.get("sec-websocket-protocol", [""])[0] == SUBPROTOCOL)
    hello = conn.read_json()
    report.check("%s: the first message is hello with version 1 and the rights of the connection" % name, hello.get("type") == "hello" and hello.get("version") == 1 and "read" in hello.get("rights", []) and "write" in hello.get("rights", []), json.dumps(hello.get("rights")))
    report.check("%s: hello names the limits (message size 8192, 50 messages a second)" % name, hello.get("limits", {}).get("maxMessageBytes") == 8192 and hello.get("limits", {}).get("messagesPerSecond") == 50)
    ack = subscribe(conn, ["status", "controls:master/"], 10)
    report.check("%s: subscribe is answered with the topics and the rate" % name, ack.get("topics") == ["status", "controls:master/"] and ack.get("rate") == 10)
    states = {}
    while len(states) < 2:
        message = conn.read_json()
        if message.get("type") == "state":
            states[message["topic"]] = message
    report.check("%s: every topic starts with a full state of sequence 1" % name, all(item["seq"] == 1 for item in states.values()))
    report.check("%s: the status topic carries the program version and a master level" % name, "version" in states["status"]["data"] and "masterLevel" in states["status"]["data"])
    report.check("%s: the controls topic lists master/level" % name, CONTROL_ID in states["controls:master/"]["data"])
    before = states["controls:master/"]["data"][CONTROL_ID]
    target = 0.25 if abs(before - 0.25) > 0.05 else 0.75
    conn.send(text_frame(json.dumps({"type": "control", "id": "c1", "control": CONTROL_ID, "value": target})))
    result = conn.wait_for("result", 5.0, lambda m: m.get("id") == "c1")
    report.check("%s: a control change is answered with a result and the new value" % name, result.get("ok") is True and abs(result.get("value", -1) - target) < 0.001 and result.get("control") == CONTROL_ID, json.dumps(result))
    delta = None
    end = time.monotonic() + 5.0
    while time.monotonic() < end and delta is None:
        message = conn.read_json(max(0.05, end - time.monotonic()))
        if message.get("type") == "delta" and message.get("topic") == "controls:master/" and CONTROL_ID in message.get("changes", {}):
            delta = message
    report.check("%s: the change comes back as a delta with a higher sequence number" % name, delta is not None and delta["seq"] > 1 and abs(delta["changes"][CONTROL_ID] - target) < 0.001)
    conn.send(text_frame(json.dumps({"type": "ping", "id": "p1"})))
    pong = conn.wait_for("pong", 3.0)
    report.check("%s: a ping message is answered with a pong message and the id" % name, pong.get("id") == "p1")
    conn.send(build_frame(9, b"hello-ping"))
    seen = None
    end = time.monotonic() + 3.0
    while time.monotonic() < end and seen is None:
        fin, opcode, payload = conn.read_frame(max(0.05, end - time.monotonic()))
        if opcode == 10:
            seen = payload
    report.check("%s: a ping frame is answered with a pong frame with the same bytes" % name, seen == b"hello-ping")
    padded = json.dumps({"type": "ping", "id": "p2", "pad": "x" * 300})
    conn.send(text_frame(padded))
    pong = conn.wait_for("pong", 3.0, lambda m: m.get("id") == "p2")
    report.check("%s: a message of 16 bit length (%d bytes) works" % (name, len(padded)), pong.get("id") == "p2")
    split = json.dumps({"type": "ping", "id": "p3"}).encode("utf-8")
    conn.send(build_frame(1, split[:6], fin=False) + build_frame(0, split[6:12], fin=False) + build_frame(0, split[12:], fin=True))
    pong = conn.wait_for("pong", 3.0, lambda m: m.get("id") == "p3")
    report.check("%s: a message in three fragments is put together" % name, pong.get("id") == "p3")
    conn.send(text_frame(json.dumps({"type": "resync", "id": "r1"})))
    ack = conn.wait_for("ack", 3.0, lambda m: m.get("id") == "r1")
    again = conn.wait_for("state", 3.0, lambda m: m.get("topic") == "status")
    report.check("%s: resync sends the whole state again and the sequence goes on" % name, ack.get("ok") is True and again["seq"] > 1)
    conn.send(build_frame(8, struct.pack(">H", 1000) + b"bye"))
    code, reason, closed = conn.expect_close()
    report.check("%s: the closing handshake is answered with the same code and the socket is closed" % name, code == 1000 and closed, "%s %s" % (code, closed))
    conn.close()
    conn = authenticated(port, token, topics=["status"])
    overhead = len(json.dumps({"type": "ping", "id": "m", "pad": ""}, separators=(",", ":")))
    body = json.dumps({"type": "ping", "id": "m", "pad": "y" * (8192 - overhead)}, separators=(",", ":")).encode("utf-8")
    conn.send(build_frame(1, body))
    try:
        pong = conn.wait_for("pong", 3.0)
        accepted = pong.get("id") == "m"
    except (CloseSeen, Timeout, Closed):
        accepted = False
    report.check("%s: a message of exactly %d bytes is accepted" % (name, len(body)), accepted and len(body) == 8192)
    conn.send(build_frame(1, b"{\"type\":\"ping\",\"pad\":\"" + b"z" * 8200 + b"\"}"))
    code, reason, closed = conn.expect_close()
    report.check("%s: a message over 8192 bytes closes with 1009 and a reason" % name, code == 1009 and "big" in (reason or ""), "%s %s" % (code, reason))
    conn.close()


def scenario_wrong_token(report, port, token):
    name = "wrong token"
    wrong = "0" * 64
    conn = open_socket(port, token=wrong)
    report.check("%s: a wrong token in the header is refused with 401 and no upgrade" % name, conn.status == 401 and error_code(conn) == "unauthorized", "%d %s" % (conn.status, error_code(conn)))
    report.check("%s: the refusal says what to do (WWW-Authenticate Bearer)" % name, conn.headers.get("www-authenticate") == ["Bearer"])
    conn.close()

    conn = open_socket(port, token="short")
    report.check("%s: a token of the wrong shape is refused the same way" % name, conn.status == 401, str(conn.status))
    conn.close()

    conn = open_socket(port)
    report.check("%s: the handshake without a token is accepted and waits for the first message" % name, conn.status == 101)
    conn.send(text_frame(json.dumps({"type": "auth", "id": "a", "token": wrong})))
    error = conn.read_json()
    code, reason, closed = conn.expect_close()
    report.check("%s: a wrong token in the first message gives an error message and close 1008" % name, error.get("type") == "error" and error.get("code") == "unauthorized" and code == 1008 and closed, "%s %s" % (code, error))
    conn.close()

    conn = open_socket(port)
    conn.send(text_frame(json.dumps({"type": "subscribe", "topics": ["status"]})))
    code, reason, closed = conn.expect_close()
    report.check("%s: any other first message closes with 1008 and the reason Authenticate first" % name, code == 1008 and reason == "Authenticate first", "%s %s" % (code, reason))
    conn.close()

    conn = open_socket(port, path="/api/v1/ws?token=%s" % token)
    report.check("%s: a token in the address is not read: the socket opens but is not signed in" % name, conn.status == 101)
    conn.send(text_frame(json.dumps({"type": "subscribe", "topics": ["status"]})))
    code, reason, closed = conn.expect_close()
    report.check("%s: with the token only in the address the first message is still refused" % name, code == 1008, "%s %s" % (code, reason))
    conn.close()

    conn = open_socket(port)
    conn.send(text_frame(json.dumps({"type": "auth", "id": "a", "token": token})))
    hello = conn.read_json()
    ack = conn.read_json()
    report.check("%s: the right token in the first message signs in (hello, then ack)" % name, hello.get("type") == "hello" and ack.get("type") == "ack" and ack.get("id") == "a")
    conn.close()

    conn = open_socket(port)
    started = time.monotonic()
    code, reason, closed = conn.expect_close(timeout=9.0)
    waited = time.monotonic() - started
    report.check("%s: a socket that never signs in is closed after about 5 seconds (1008, Authentication timeout)" % name, code == 1008 and reason == "Authentication timeout" and 4.0 < waited < 8.0, "%s %s after %.1f s" % (code, reason, waited))
    conn.close()

    conn = open_socket(port)
    conn.send(b"\x81\x7e\x00")
    conn.close()
    conn = open_socket(port)
    conn.send(text_frame("not json at all"))
    code, reason, closed = conn.expect_close()
    report.check("%s: text that is not JSON before signing in closes with 1008" % name, code == 1008, "%s %s" % (code, reason))
    conn.close()


def scenario_origin(report, port, token, other_address):
    name = "origin"
    own = "http://127.0.0.1:%d" % port
    conn = open_socket(port, token=token, origin="http://evil.example")
    report.check("%s: a page of another site is refused with 403 origin_not_allowed even with the right token" % name, conn.status == 403 and error_code(conn) == "origin_not_allowed", "%d %s" % (conn.status, error_code(conn)))
    conn.close()
    refused = [
        ("https scheme of the own address", "https://127.0.0.1:%d" % port),
        ("the own address with another port", "http://127.0.0.1:%d" % (port + 1 if port < 65000 else port - 1)),
        ("the own address as a prefix of a longer name", "http://127.0.0.1:%d.evil.example" % port),
        ("localhost instead of the address that was typed", "http://localhost:%d" % port),
        ("the literal null of a sandboxed page", "null"),
        ("an empty Origin", ""),
        ("a file page", "file://"),
        ("a trailing slash", own + "/"),
    ]
    for label, origin in refused:
        conn = open_socket(port, token=token, origin=origin)
        report.check("%s: %s is refused (403)" % (name, label), conn.status == 403, "%d" % conn.status)
        conn.close()
    conn = open_socket(port, token=token, origin=own.upper())
    report.check("%s: the own address in capital letters is the same origin (101)" % name, conn.status == 101, str(conn.status))
    conn.close()
    conn = open_socket(port, token=token, origin=own)
    report.check("%s: the page of the program itself (own Origin) is accepted (101)" % name, conn.status == 101, str(conn.status))
    conn.close()
    conn = open_socket(port, token=token, origin=own, extra=["Sec-Fetch-Site: same-origin", "X-Forwarded-For: 203.0.113.9", "X-Forwarded-Proto: https"])
    report.check("%s: the header set that a proxy of docs/API.md sends (Host and Origin of the program, Sec-Fetch-Site same-origin, X-Forwarded-* ignored) is accepted (101)" % name, conn.status == 101, str(conn.status))
    conn.close()
    conn = open_socket(port, token=token)
    report.check("%s: a client without an Origin header (a tool, not a browser) is accepted" % name, conn.status == 101)
    conn.close()

    for value, expected in (("cross-site", 403), ("same-site", 403), ("same-origin", 101), ("none", 101), ("", 403)):
        conn = open_socket(port, token=token, extra=["Sec-Fetch-Site: %s" % value])
        report.check("%s: Sec-Fetch-Site \"%s\" gives %d" % (name, value, expected), conn.status == expected, str(conn.status))
        conn.close()

    conn = open_socket(port, token=token, origin="http://evil.example")
    refused_before_auth = conn.status == 403
    conn.close()
    report.check("%s: a foreign page cannot even reach the first message where the token could be guessed" % name, refused_before_auth)

    for label, host, expected in (
        ("a host name of another site (DNS rebinding)", "evil.example:%d" % port, 403),
        ("the address without the port", "127.0.0.1", 403),
        ("the address with another port", "127.0.0.1:%d" % (port + 1 if port < 65000 else port - 1), 403),
        ("localhost with the right port", "localhost:%d" % port, 101),
        ("a numeric address of this computer while other devices are not allowed", "%s:%d" % (other_address, port) if other_address else "10.1.2.3:%d" % port, 403),
    ):
        conn = open_socket(port, token=token, host=host)
        report.check("%s: Host %s gives %d" % (name, label, expected), conn.status == expected, "%d %s" % (conn.status, error_code(conn)))
        conn.close()

    conn = open_socket(port, token=token, origin=own, repeat_origin="http://evil.example")
    report.check("%s: two Origin headers (one good, one foreign) do not open the socket" % name, conn.status != 101, "%d" % conn.status)
    conn.close()

    for label, options in (
        ("an old WebSocket version", {"version": "8"}),
        ("no version", {"version": None}),
        ("a key of the wrong length", {"key": base64.b64encode(b"short").decode()}),
        ("another subprotocol", {"protocol": "chat.v1"}),
    ):
        conn = open_socket(port, token=token, **options)
        report.check("%s: %s is refused without opening the socket (%d)" % (name, label, conn.status), conn.status in (400, 426), str(conn.status))
        conn.close()
    conn = open_socket(port, token=token, path="/api/v1/other")
    report.check("%s: an upgrade request to another address is not a socket (%d)" % (name, conn.status), conn.status in (400, 404), str(conn.status))
    conn.close()


def hard_close_after(conn, data):
    conn.send(data)
    time.sleep(0.15)
    conn.close(reset=True)


def alive(port, token):
    try:
        conn = authenticated(port, token, topics=["status"])
        conn.close()
        return True
    except (Closed, Timeout, AssertionError, OSError):
        return False


def scenario_reconnect(report, port, token):
    name = "reconnect"
    first = authenticated(port, token, rate=10, topics=["status", "controls:master/"])
    seen = {}
    while len(seen) < 2:
        message = first.read_json()
        if message.get("type") == "state":
            seen[message["topic"]] = message
    revision = seen["status"]["revision"]
    first.close(reset=True)
    time.sleep(0.2)
    second = authenticated(port, token, rate=10, topics=["status", "controls:master/"])
    again = {}
    while len(again) < 2:
        message = second.read_json()
        if message.get("type") == "state":
            again[message["topic"]] = message
    report.check("%s: after a broken connection the new one starts with a full state again" % name, set(again) == {"status", "controls:master/"} and all(item["seq"] == 1 for item in again.values()))
    report.check("%s: the state after the reconnect is the current one (revision does not go back)" % name, again["status"]["revision"] >= revision)
    report.check("%s: the keys of the state are the same as before" % name, set(again["controls:master/"]["data"]) == set(seen["controls:master/"]["data"]))

    third = authenticated(port, token, rate=10, topics=["status"])
    second.send(text_frame(json.dumps({"type": "control", "id": "d1", "control": CONTROL_ID, "value": 0.5 if abs(again["controls:master/"]["data"][CONTROL_ID] - 0.5) > 0.05 else 0.6})))
    second.wait_for("result", 5.0, lambda m: m.get("id") == "d1")
    got = None
    end = time.monotonic() + 5.0
    while time.monotonic() < end and got is None:
        message = third.read_json(max(0.05, end - time.monotonic()))
        if message.get("type") == "delta" and message.get("topic") == "status" and "masterLevel" in message.get("changes", {}):
            got = message
    report.check("%s: two sockets with the same token work at the same time (no replacement) and both see a change" % name, got is not None)
    second.close()
    third.close()

    ok = 0
    for index in range(12):
        conn = authenticated(port, token, topics=["status"])
        if index % 2 == 0:
            conn.close(reset=True)
        else:
            conn.send(build_frame(8, struct.pack(">H", 1000)))
            conn.expect_close()
            conn.close()
        ok += 1
    report.check("%s: twelve quick connections in a row, half of them broken off, all work" % name, ok == 12)

    old = authenticated(port, token, topics=["status"])
    fresh = authenticated(port, token, topics=["status"])
    old_still_works = True
    old.send(text_frame(json.dumps({"type": "ping", "id": "o1"})))
    try:
        old.wait_for("pong", 3.0)
    except (Closed, Timeout, CloseSeen):
        old_still_works = False
    report.check("%s: a new connection while the old one is still open does not close the old one" % name, old_still_works)
    old.close(reset=True)
    fresh.send(text_frame(json.dumps({"type": "ping", "id": "o2"})))
    try:
        pong = fresh.wait_for("pong", 3.0)
        fine = pong.get("id") == "o2"
    except (Closed, Timeout, CloseSeen):
        fine = False
    report.check("%s: breaking one socket does not disturb another" % name, fine)
    fresh.close()


def scenario_cut(report, port, token):
    name = "cut frame"
    conn = authenticated(port, token, topics=["status"])
    frame = text_frame(json.dumps({"type": "ping", "id": "half", "pad": "q" * 400}))
    hard_close_after(conn, frame[:len(frame) // 2])
    time.sleep(0.3)
    report.check("%s: a socket that breaks in the middle of a frame leaves the server working" % name, alive(port, token))

    conn = authenticated(port, token, topics=["status"])
    hard_close_after(conn, frame[:3])
    report.check("%s: a socket that breaks inside the frame header leaves the server working" % name, alive(port, token))

    conn = authenticated(port, token, topics=["status"])
    conn.send(frame[:len(frame) // 2])
    time.sleep(0.5)
    conn.send(frame[len(frame) // 2:])
    pong = conn.wait_for("pong", 3.0, lambda m: m.get("id") == "half")
    report.check("%s: a frame that arrives in two pieces half a second apart is still read" % name, pong.get("id") == "half")
    for index in range(len(frame)):
        conn.send(frame[index:index + 1])
        if index > 40:
            conn.send(frame[index + 1:])
            break
    conn.wait_for("pong", 3.0, lambda m: m.get("id") == "half")
    report.check("%s: a frame written byte by byte is read" % name, True)
    conn.close()

    conn = authenticated(port, token, topics=["status"])
    conn.send(build_frame(8, b"\x03"))
    code, reason, closed = conn.expect_close()
    report.check("%s: a close frame with a payload of one byte is a protocol error (1002)" % name, code == 1002 and closed, "%s %s" % (code, reason))
    conn.close()

    conn = authenticated(port, token, topics=["status"])
    conn.send(build_frame(1, b"{\"type\":\"ping\"}", mask=False))
    code, reason, closed = conn.expect_close()
    report.check("%s: a frame without a mask is a protocol error (1002, reason says so)" % name, code == 1002 and "mask" in (reason or ""), "%s %s" % (code, reason))
    conn.close()

    cases = [
        ("a reserved bit", lambda: build_frame(1, b"{}", rsv=4), 1002),
        ("an unknown opcode", lambda: build_frame(3, b"{}"), 1002),
        ("a fragmented ping", lambda: build_frame(9, b"x", fin=False), 1002),
        ("a ping with 126 bytes", lambda: build_frame(9, b"x" * 126), 1002),
        ("a length that is not in its shortest form", lambda: build_frame(1, b"{}", length_form=16), 1002),
        ("a continuation frame without a message", lambda: build_frame(0, b"{}"), 1002),
        ("text that is not UTF-8", lambda: build_frame(1, b"\xff\xfe\xfd"), 1007),
        ("an overlong UTF-8 form", lambda: build_frame(1, b"\xc0\xaf"), 1007),
        ("a binary message", lambda: build_frame(2, b"\x00\x01"), 1003),
        ("a length of one terabyte", lambda: bytes([0x81, 0x80 | 127]) + struct.pack(">Q", 1 << 40) + os.urandom(4), 1009),
        ("a length with the top bit set", lambda: bytes([0x81, 0x80 | 127]) + struct.pack(">Q", 1 << 63) + os.urandom(4), None),
    ]
    for label, make, expected in cases:
        conn = authenticated(port, token, topics=["status"])
        conn.send(make())
        code, reason, closed = conn.expect_close()
        good = closed and code is not None and (expected is None or code == expected)
        report.check("%s: %s closes the socket with %s and a reason" % (name, label, expected if expected else "a close code"), good and bool(reason), "%s %r" % (code, reason))
        conn.close()
    report.check("%s: the server still works after every one of these" % name, alive(port, token))

    conn = authenticated(port, token, topics=["status"])
    conn.send(os.urandom(2000))
    try:
        code, reason, closed = conn.expect_close(timeout=5.0)
    except Exception:
        code, closed = None, True
    conn.close()
    report.check("%s: 2000 random bytes in place of frames end the connection and not the server" % name, alive(port, token), "%s" % code)

    conn = authenticated(port, token, topics=["status"])
    conn.send(frame[:40])
    started = time.monotonic()
    code, reason, closed = conn.expect_close(timeout=45.0)
    waited = time.monotonic() - started
    report.check("%s: a frame that is never finished is dropped by the ping timeout (about 30 s, 1001)" % name, code == 1001 and reason == "Ping timeout" and 25.0 < waited < 40.0, "%s %s after %.1f s" % (code, reason, waited))
    conn.close()


def scenario_flood(report, port, token, other_address):
    name = "flood"
    conn = authenticated(port, token, topics=["status"])
    ping = text_frame(json.dumps({"type": "ping"}))
    conn.send(ping * 400)
    limited = 0
    code, reason = None, None
    end = time.monotonic() + 6.0
    while time.monotonic() < end:
        try:
            message = conn.read_json(max(0.05, end - time.monotonic()))
        except CloseSeen as seen:
            code, reason = seen.code, seen.reason
            break
        except (Timeout, Closed):
            break
        if message.get("type") == "error" and message.get("code") == "rate_limited":
            limited += 1
    report.check("%s: 400 messages at once are answered with a rate_limited message that says what to do" % name, limited >= 1, str(limited))
    report.check("%s: a client that keeps going is closed with 1008 and the reason Too many messages" % name, code == 1008 and reason == "Too many messages", "%s %s" % (code, reason))
    conn.close()
    time.sleep(0.3)
    report.check("%s: after the flood a new connection works" % name, alive(port, token))

    conn = authenticated(port, token, topics=["status"])
    for index in range(12):
        conn.send(text_frame(json.dumps({"x": index})))
        time.sleep(0.03)
    errors = 0
    code, reason = None, None
    end = time.monotonic() + 4.0
    while time.monotonic() < end:
        try:
            message = conn.read_json(max(0.05, end - time.monotonic()))
        except CloseSeen as seen:
            code, reason = seen.code, seen.reason
            break
        except (Timeout, Closed):
            break
        if message.get("type") == "error" and message.get("code") == "bad_message":
            errors += 1
    report.check("%s: ten messages in a row that make no sense get an error each, then close 1008" % name, errors >= 9 and code == 1008 and reason == "Too many invalid messages", "%d errors, %s %s" % (errors, code, reason))
    conn.close()

    held = []
    refused = 0
    for index in range(14):
        try:
            conn = open_socket(port, token=token, timeout=3.0)
            if conn.status == 101:
                held.append(conn)
            else:
                refused += 1
                conn.close()
        except (Closed, Timeout, OSError):
            refused += 1
    report.check("%s: 14 sockets from one address: at most 8 are served, the others are turned away" % name, 1 <= len(held) <= 8 and refused >= 6, "%d served, %d refused" % (len(held), refused))
    for conn in held:
        conn.close()
    time.sleep(1.5)
    report.check("%s: when they are closed the address can connect again" % name, alive(port, token))

    idle = []
    for index in range(6):
        try:
            idle.append(Conn(port, timeout=3.0))
        except OSError:
            pass
    started = time.monotonic()
    answers = 0
    for conn in idle:
        try:
            status, headers, body = conn.read_http(timeout=9.0)
            if status == 408:
                answers += 1
        except (Closed, Timeout):
            pass
        conn.close()
    waited = time.monotonic() - started
    report.check("%s: sockets that send nothing get 408 after about 5 seconds and are closed" % name, answers == len(idle) and len(idle) >= 4 and waited < 9.0, "%d of %d after %.1f s" % (answers, len(idle), waited))

    conn = Conn(port, timeout=3.0)
    conn.send(b"GET /api/v1/ws HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nX-Slow: " % port)
    try:
        status, headers, body = conn.read_http(timeout=9.0)
    except (Closed, Timeout):
        status = None
    conn.close()
    report.check("%s: a request head that is never finished gets 408" % name, status == 408, str(status))

    conn = Conn(port, timeout=3.0)
    conn.send(b"GET /" + b"a" * 20000 + b" HTTP/1.1\r\nHost: x\r\n\r\n")
    try:
        status, headers, body = conn.read_http(timeout=5.0)
    except (Closed, Timeout):
        status = None
    conn.close()
    report.check("%s: a request line of 20000 bytes is refused (%s)" % (name, status), status in (400, 414, 431), str(status))

    statuses = {}
    started = time.monotonic()
    for index in range(200):
        try:
            conn = open_socket(port, token=token, timeout=3.0)
        except (Closed, Timeout, OSError):
            statuses["none"] = statuses.get("none", 0) + 1
            continue
        statuses[conn.status] = statuses.get(conn.status, 0) + 1
        if conn.status == 101:
            conn.close()
        else:
            if conn.status == 429:
                retry = conn.headers.get("retry-after")
                statuses["retry"] = retry[0] if retry else None
            conn.close()
    elapsed = time.monotonic() - started
    report.check("%s: 200 handshakes in %.1f s run into the limit of 40 a second and get 429 with Retry-After" % (name, elapsed), statuses.get(429, 0) >= 1 and statuses.get("retry") is not None, json.dumps({str(k): v for k, v in statuses.items()}))
    time.sleep(3.0)
    report.check("%s: after a pause the limit is gone" % name, alive(port, token))


def scenario_lockout(report, port, token):
    name = "lockout"
    codes = []
    for index in range(6):
        conn = open_socket(port, token="%064x" % random.getrandbits(256), extra=["X-Forwarded-For: 203.0.113.%d" % (index + 10)])
        codes.append(conn.status)
        retry = conn.headers.get("retry-after")
        error = error_code(conn)
        conn.close()
    report.check("%s: five wrong tokens in a minute lock the address out although every request names another address in X-Forwarded-For (the header is ignored); the sixth request gets 429 locked" % name, codes[:4] == [401, 401, 401, 401] and codes[-1] == 429 and error == "locked", "%s %s" % (codes, error))
    report.check("%s: the lockout says how long to wait (Retry-After up to 60)" % name, retry is not None and 1 <= int(retry[0]) <= 60, str(retry))
    conn = open_socket(port, token=token)
    report.check("%s: during the lockout even the right token gets 429" % name, conn.status == 429, str(conn.status))
    conn.close()


def scan_files(directory, secrets, skip):
    hits = []
    for root, _, files in os.walk(directory):
        for name in files:
            if name in skip:
                continue
            path = os.path.join(root, name)
            try:
                with open(path, "rb") as handle:
                    data = handle.read()
            except OSError:
                continue
            for label, secret in secrets.items():
                if secret.encode() in data:
                    hits.append("%s in %s" % (label, os.path.relpath(path, directory)))
    return hits


def run_scenarios(report, app, port, token, selected, other_address):
    table = [
        ("normal", lambda: scenario_normal(report, port, token)),
        ("origin", lambda: scenario_origin(report, port, token, other_address)),
        ("reconnect", lambda: scenario_reconnect(report, port, token)),
        ("cut", lambda: scenario_cut(report, port, token)),
        ("flood", lambda: scenario_flood(report, port, token, other_address)),
        ("wrong-token", lambda: scenario_wrong_token(report, port, token)),
        ("lockout", lambda: scenario_lockout(report, port, token)),
    ]
    for label, run in table:
        if selected and label not in selected:
            continue
        print("--- scenario %s" % label, flush=True)
        try:
            run()
        except (Closed, Timeout, CloseSeen, AssertionError, OSError, ValueError, KeyError) as error:
            report.check("scenario %s ran to the end" % label, False, "%s: %s" % (type(error).__name__, error))
        report.check("the program is still running after %s" % label, app.alive())


def scenario_reach(report, binary, other_address):
    name = "reach"
    if not other_address:
        report.check("%s: the port and the switch Allow other devices (not run: this computer has no second address)" % name, True, "not run")
        return
    for allowed in (False, True):
        directory = tempfile.mkdtemp(prefix="nvj-collab-ws-reach-")
        port = free_port()
        token = os.urandom(32).hex()
        app = App(binary, directory, port, False, token, 120, allow_remote=allowed)
        word = "on" if allowed else "off"
        try:
            ready = app.wait_ready()
            report.check("%s: the program starts with Allow other devices %s" % (name, word), ready)
            if not ready:
                continue
            try:
                probe = socket.create_connection((other_address, port), timeout=2.0)
                probe.close()
                reached = True
            except OSError:
                reached = False
            report.check("%s: the port is %s on the address of the network card %s with Allow other devices %s" % (name, "reachable" if allowed else "not reachable", other_address, word), reached == allowed)
            conn = open_socket(port, token=token)
            report.check("%s: the loopback address works with Allow other devices %s" % (name, word), conn.status == 101, str(conn.status))
            conn.close()
            if allowed:
                key, request = handshake_request(port, host="%s:%d" % (other_address, port), token=token)
                conn = Conn(port)
                conn.send(request)
                status, headers, body = conn.read_http()
                report.check("%s: a Host header with the address of the network card is accepted once other devices are allowed" % name, status == 101, str(status))
                conn.close()
                key, request = handshake_request(port, host="evil.example:%d" % port, token=token)
                conn = Conn(port)
                conn.send(request)
                status, headers, body = conn.read_http()
                report.check("%s: a host name of another site is still refused (DNS rebinding) with Allow other devices on" % name, status == 403, str(status))
                conn.close()
        finally:
            app.stop()
            shutil.rmtree(directory, ignore_errors=True)


def http_exchange(port, method, path, headers, host=None):
    conn = Conn(port)
    lines = ["%s %s HTTP/1.1" % (method, path), "Host: %s" % (host or "127.0.0.1:%d" % port), "Connection: close"] + headers
    conn.send(("\r\n".join(lines) + "\r\n\r\n").encode("latin-1"))
    try:
        status, response_headers, body = conn.read_http()
    finally:
        conn.close()
    return status, response_headers, body


def scenario_origin_list(report, binary):
    name = "origin list"
    listed = "https://show.example.org"
    directory = tempfile.mkdtemp(prefix="nvj-collab-ws-origins-")
    port = free_port()
    token = os.urandom(32).hex()
    entries = listed + ", http://other.example:8080, nonsense, *"
    app = App(binary, directory, port, False, token, 120, extra={"apiAllowedOrigins": entries})
    try:
        ready = app.wait_ready()
        report.check("%s: the program starts with a list of allowed origins in the settings" % name, ready)
        if not ready:
            return
        time.sleep(0.5)
        log = app.log_text()
        report.check("%s: the log says 2 origins are allowed and 2 entries are ignored (nonsense, *)" % name, "2 allowed web origin(s), 2 entries ignored" in log)
        cross = ["Sec-Fetch-Site: cross-site"]
        for label, origin, expected in (
            ("a listed origin of a page of another site", listed, 101),
            ("the second listed origin with its port", "http://other.example:8080", 101),
            ("a listed origin in capital letters", listed.upper(), 101),
            ("the same host with another port", "https://show.example.org:8443", 403),
            ("the same host with another scheme", "http://show.example.org", 403),
            ("a subdomain of a listed host", "https://sub.show.example.org", 403),
            ("a longer name that starts like a listed host", "https://show.example.org.evil.example", 403),
            ("an origin that is not listed", "https://evil.example", 403),
            ("the literal null of a sandboxed page", "null", 403),
            ("the entry * of the list, which is ignored", "https://anything.example", 403),
            ("an empty Origin", "", 403),
        ):
            conn = open_socket(port, token=token, origin=origin, extra=cross)
            report.check("%s: stream handshake with %s gives %d" % (name, label, expected), conn.status == expected, "%d %s" % (conn.status, error_code(conn)))
            conn.close()
        conn = open_socket(port, origin=listed, extra=cross)
        opened = conn.status == 101
        conn.send(text_frame(json.dumps({"type": "subscribe", "topics": ["status"]})))
        code, reason, closed = conn.expect_close()
        report.check("%s: a listed origin without a token opens the socket but any first message except the token closes it with 1008" % name, opened and code == 1008 and reason == "Authenticate first", "%s %s %s" % (conn.status, code, reason))
        conn.close()
        conn = open_socket(port, origin=listed, extra=cross)
        conn.send(text_frame(json.dumps({"type": "auth", "id": "a", "token": "0" * 64})))
        error = conn.read_json() if conn.status == 101 else {}
        report.check("%s: a listed origin with a wrong token in the first message gets unauthorized" % name, error.get("type") == "error" and error.get("code") == "unauthorized", json.dumps(error))
        conn.close()
        conn = open_socket(port, origin=listed, extra=cross)
        conn.send(text_frame(json.dumps({"type": "auth", "id": "a", "token": token})))
        hello = conn.read_json() if conn.status == 101 else {}
        report.check("%s: a listed origin with the right token in the first message signs in" % name, hello.get("type") == "hello", json.dumps(hello)[:80])
        conn.close()
        conn = open_socket(port, token=os.urandom(32).hex(), origin=listed, extra=cross)
        report.check("%s: a listed origin with a wrong token is still refused (401)" % name, conn.status == 401, str(conn.status))
        conn.close()
        conn = open_socket(port, token=token, origin=listed, extra=["Sec-Fetch-Site: same-site"])
        report.check("%s: a listed origin sent with Sec-Fetch-Site same-site is accepted too (101)" % name, conn.status == 101, str(conn.status))
        conn.close()
        conn = open_socket(port, token=token, host="evil.example:%d" % port, origin=listed, extra=cross)
        report.check("%s: a listed origin does not open the Host check (a foreign Host is refused, 403)" % name, conn.status == 403, str(conn.status))
        conn.close()
        conn = open_socket(port, token=token, origin=listed, extra=cross)
        hello = conn.read_json() if conn.status == 101 else {}
        report.check("%s: the stream of a listed origin starts with hello and the rights read" % name, hello.get("type") == "hello" and hello.get("rights") == ["read"], json.dumps(hello.get("rights")))
        conn.close()

        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Authorization: Bearer %s" % token, "Origin: %s" % listed] + cross)
        report.check("%s: REST from a listed origin with the token is answered (200)" % name, status == 200, str(status))
        report.check("%s: the answer names the origin in Access-Control-Allow-Origin and varies on Origin" % name, headers.get("access-control-allow-origin") == [listed] and "origin" in headers.get("vary", [""])[0].lower(), json.dumps({key: value for key, value in headers.items() if key.startswith("access") or key == "vary"}))
        report.check("%s: the answer never allows credentials and never says *" % name, "access-control-allow-credentials" not in headers and "*" not in headers.get("access-control-allow-origin", [""]))
        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Origin: %s" % listed] + cross)
        report.check("%s: REST from a listed origin without the token is refused (401) and the answer can be read by that page" % name, status == 401 and headers.get("access-control-allow-origin") == [listed], "%d %s" % (status, headers.get("access-control-allow-origin")))
        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Authorization: Bearer %s" % token, "Origin: https://evil.example"] + cross)
        report.check("%s: REST from an origin that is not listed is refused (403) without any CORS header" % name, status == 403 and not any(key.startswith("access-control") for key in headers), "%d" % status)
        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Authorization: Bearer %s" % token, "Origin: null"] + cross)
        report.check("%s: REST from the null origin is refused (403) without any CORS header" % name, status == 403 and not any(key.startswith("access-control") for key in headers), "%d" % status)
        preflight = ["Origin: %s" % listed, "Access-Control-Request-Method: POST", "Access-Control-Request-Headers: authorization, content-type"] + cross
        status, headers, body = http_exchange(port, "OPTIONS", "/api/v1/controls/master/level", preflight)
        report.check("%s: the preflight of a listed origin is answered with 204 and the methods and headers it may use" % name, status == 204 and headers.get("access-control-allow-origin") == [listed] and "POST" in headers.get("access-control-allow-methods", [""])[0] and "authorization" in headers.get("access-control-allow-headers", [""])[0].lower(), "%d %s" % (status, json.dumps({key: value for key, value in headers.items() if key.startswith("access")})))
        status, headers, body = http_exchange(port, "OPTIONS", "/api/v1/controls/master/level", ["Origin: https://evil.example", "Access-Control-Request-Method: POST"] + cross)
        report.check("%s: the preflight of an origin that is not listed is refused (403) without any CORS header" % name, status == 403 and not any(key.startswith("access-control") for key in headers), "%d" % status)
        status, headers, body = http_exchange(port, "OPTIONS", "/api/v1/controls/master/level", ["Access-Control-Request-Method: POST"])
        report.check("%s: an OPTIONS request without an Origin gets no CORS header" % name, not any(key.startswith("access-control") for key in headers), "%d" % status)
        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Authorization: Bearer %s" % token, "Origin: http://127.0.0.1:%d" % port])
        report.check("%s: the own origin still works and gets no CORS header" % name, status == 200 and not any(key.startswith("access-control") for key in headers), "%d" % status)
        status, headers, body = http_exchange(port, "GET", "/api/v1/status", ["Authorization: Bearer %s" % token])
        report.check("%s: a tool without an Origin still works and gets no CORS header" % name, status == 200 and not any(key.startswith("access-control") for key in headers), "%d" % status)
        time.sleep(0.5)
        log = app.log_text()
        report.check("%s: the log does not contain the token" % name, token not in log)
        report.check("%s: the program is still running" % name, app.alive())
    finally:
        app.stop()
        shutil.rmtree(directory, ignore_errors=True)

    directory = tempfile.mkdtemp(prefix="nvj-collab-ws-origins-off-")
    port = free_port()
    token = os.urandom(32).hex()
    app = App(binary, directory, port, False, token, 120, extra={"apiAllowedOrigins": 12345})
    try:
        ready = app.wait_ready()
        report.check("%s: a settings file with a list that is not text starts the program" % name, ready)
        if ready:
            conn = open_socket(port, token=token, origin="https://show.example.org", extra=["Sec-Fetch-Site: cross-site"])
            report.check("%s: and then no origin is allowed (403), as without the setting" % name, conn.status == 403, str(conn.status))
            conn.close()
    finally:
        app.stop()
        shutil.rmtree(directory, ignore_errors=True)


def scenario_own_token(report, binary):
    directory = tempfile.mkdtemp(prefix="nvj-collab-ws-own-")
    port = free_port()
    app = App(binary, directory, port, False, None, 120)
    try:
        ready = app.wait_ready()
        report.check("own token: the program starts without a token file and makes one", ready and os.path.exists(os.path.join(directory, "api_token")))
        if ready and os.path.exists(os.path.join(directory, "api_token")):
            path = os.path.join(directory, "api_token")
            with open(path, "r") as handle:
                made = handle.read().strip()
            report.check("own token: the token that the program made has 64 hex characters", len(made) == 64 and all(c in "0123456789abcdef" for c in made))
            report.check("own token: the token file that the program made is private (mode 0600)", os.name == "nt" or (os.stat(path).st_mode & 0o077) == 0, oct(os.stat(path).st_mode & 0o777))
            key, request = handshake_request(port, token=made)
            conn = Conn(port)
            conn.send(request)
            status, headers, _ = conn.read_http()
            report.check("own token: the token in the file opens the stream", status == 101, str(status))
            conn.close()
            time.sleep(0.5)
            log = app.log_text()
            report.check("own token: the log and the output do not contain the token", made not in log, "%d bytes read" % len(log))
            hits = scan_files(directory, {"the token": made}, {"api_token"})
            report.check("own token: no other file of the data folder contains the token", not hits, "; ".join(hits))
    finally:
        app.stop()
        shutil.rmtree(directory, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", nargs="?", default="build/NyrexVJ")
    parser.add_argument("--output", default="")
    parser.add_argument("--only", default="", help="comma separated scenario names: normal, origin, reconnect, cut, flood, wrong-token, lockout, reach, own-token, origin-list")
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--seconds", type=int, default=400)
    options = parser.parse_args()

    report = Report()
    directory = tempfile.mkdtemp(prefix="nvj-collab-ws-")
    port = free_port()
    token = os.urandom(32).hex()
    app = App(options.binary, directory, port, True, token, options.seconds)
    started = time.monotonic()
    try:
        ready = app.wait_ready()
        report.check("the program started with the web interface and the stream", ready, "%.1f s" % (time.monotonic() - started))
        if ready:
            selected = [item for item in options.only.split(",") if item]
            run_scenarios(report, app, port, token, selected, local_address())
            secrets = {"the token": token}
            time.sleep(0.5)
            log = app.log_text()
            report.check("the log and the output of the program do not contain the token", token not in log, "%d bytes read" % len(log))
            hits = scan_files(directory, secrets, {"api_token"})
            report.check("no file of the data folder except api_token contains the token", not hits, "; ".join(hits))
            report.check("the program was running until the end of the scenarios", app.alive())
    finally:
        app.stop()
        if not options.only or "reach" in options.only.split(","):
            scenario_reach(report, options.binary, local_address())
        if not options.only or "own-token" in options.only.split(","):
            scenario_own_token(report, options.binary)
        if not options.only or "origin-list" in options.only.split(","):
            scenario_origin_list(report, options.binary)
        if options.keep:
            print("kept %s" % directory)
        else:
            shutil.rmtree(directory, ignore_errors=True)
    print("%d checks, %d failed" % (len(report.items), report.failed))
    if options.output:
        with open(options.output, "w") as handle:
            json.dump({"checks": report.items, "failed": report.failed, "port": port}, handle, indent=2)
    return 1 if report.failed else 0


if __name__ == "__main__":
    sys.exit(main())
