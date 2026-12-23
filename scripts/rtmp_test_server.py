#!/usr/bin/env python3
import os
import socket
import struct
import threading
import time


def amf_string(text):
    data = text.encode("utf-8")
    return b"\x02" + struct.pack(">H", len(data)) + data


def amf_number(value):
    return b"\x00" + struct.pack(">d", float(value))


def amf_object(fields):
    out = b"\x03"
    for key, value in fields.items():
        name = key.encode("utf-8")
        out += struct.pack(">H", len(name)) + name
        out += amf_number(value) if isinstance(value, (int, float)) else amf_string(value)
    return out + b"\x00\x00\x09"


def amf_read(data, at=0, limit=16):
    values = []
    while at < len(data) and len(values) < limit:
        kind = data[at]
        at += 1
        if kind == 0:
            values.append(struct.unpack(">d", data[at:at + 8])[0])
            at += 8
        elif kind == 1:
            values.append(bool(data[at]))
            at += 1
        elif kind == 2:
            length = struct.unpack(">H", data[at:at + 2])[0]
            values.append(data[at + 2:at + 2 + length].decode("utf-8", errors="replace"))
            at += 2 + length
        elif kind in (3, 8):
            if kind == 8:
                at += 4
            fields = {}
            while at + 3 <= len(data):
                length = struct.unpack(">H", data[at:at + 2])[0]
                at += 2
                if length == 0 and data[at] == 9:
                    at += 1
                    break
                name = data[at:at + length].decode("utf-8", errors="replace")
                at += length
                inner, at = amf_read(data, at, 1)
                fields[name] = inner[0] if inner else None
            values.append(fields)
        elif kind == 5:
            values.append(None)
        else:
            break
    return values, at


class Closed(Exception):
    pass


class Session:
    def __init__(self, server, client):
        self.server = server
        self.client = client
        self.chunk_in = 128
        self.streams = {}
        self.app = None
        self.key = None
        self.accepted = False
        self.started = time.time()
        self.video = []
        self.audio = []
        self.codec_headers = 0
        self.audio_headers = 0
        self.received = 0
        self.drop = False

    def recv_exact(self, count):
        out = b""
        while len(out) < count:
            if self.drop or not self.server.running:
                raise Closed()
            while self.server.paused.is_set() and self.server.running and not self.drop:
                time.sleep(0.02)
            want = min(count - len(out), 65536)
            if self.server.bytes_per_second:
                want = min(want, 4096)
            try:
                part = self.client.recv(want)
            except socket.timeout:
                continue
            except OSError:
                raise Closed()
            if not part:
                raise Closed()
            out += part
            self.received += len(part)
            if self.server.bytes_per_second:
                time.sleep(len(part) / float(self.server.bytes_per_second))
        return out

    def send_message(self, chunk_stream, kind, payload, stream_id=0):
        head = bytes([chunk_stream & 0x3F]) + b"\x00\x00\x00" + struct.pack(">I", len(payload))[1:] + bytes([kind]) + struct.pack("<I", stream_id)
        out = head
        for start in range(0, len(payload), 128):
            if start:
                out += bytes([0xC0 | (chunk_stream & 0x3F)])
            out += payload[start:start + 128]
        try:
            self.client.sendall(out)
        except OSError:
            raise Closed()

    def status(self, level, code, text):
        body = amf_string("onStatus") + amf_number(0) + b"\x05" + amf_object({"level": level, "code": code, "description": text})
        self.send_message(5, 20, body, 1)

    def handshake(self):
        first = self.recv_exact(1537)
        reply = os.urandom(1536)
        self.client.sendall(b"\x03" + reply + first[1:])
        self.recv_exact(1536)

    def read_message(self):
        while True:
            first = self.recv_exact(1)[0]
            form = first >> 6
            number = first & 0x3F
            if number == 0:
                number = 64 + self.recv_exact(1)[0]
            elif number == 1:
                low = self.recv_exact(2)
                number = 64 + low[0] + low[1] * 256
            state = self.streams.setdefault(number, {"time": 0, "delta": 0, "length": 0, "kind": 0, "stream": 0, "data": b"", "extended": False})
            if form <= 2:
                stamp = int.from_bytes(self.recv_exact(3), "big")
                if form <= 1:
                    state["length"] = int.from_bytes(self.recv_exact(3), "big")
                    state["kind"] = self.recv_exact(1)[0]
                if form == 0:
                    state["stream"] = int.from_bytes(self.recv_exact(4), "little")
                state["extended"] = stamp == 0xFFFFFF
                if state["extended"]:
                    stamp = int.from_bytes(self.recv_exact(4), "big")
                if form == 0:
                    state["time"] = stamp
                    state["delta"] = 0
                else:
                    state["delta"] = stamp
                    state["time"] += stamp
            else:
                if state["extended"]:
                    self.recv_exact(4)
                if not state["data"]:
                    state["time"] += state["delta"]
            missing = state["length"] - len(state["data"])
            state["data"] += self.recv_exact(min(missing, self.chunk_in))
            if len(state["data"]) >= state["length"]:
                data = state["data"]
                state["data"] = b""
                return state["kind"], state["time"], data

    def command(self, data):
        values, _ = amf_read(data)
        if not values:
            return
        name = values[0]
        number = values[1] if len(values) > 1 and isinstance(values[1], float) else 0
        if name == "connect":
            fields = values[2] if len(values) > 2 and isinstance(values[2], dict) else {}
            self.app = fields.get("app")
            if self.server.mode == "refuse_app":
                body = amf_string("_error") + amf_number(number) + b"\x05" + amf_object({"level": "error", "code": "NetConnection.Connect.Rejected", "description": "no such application"})
                self.send_message(3, 20, body)
                raise Closed()
            self.send_message(2, 5, struct.pack(">I", 2500000))
            self.send_message(2, 6, struct.pack(">IB", 2500000, 2))
            self.send_message(3, 20, amf_string("_result") + amf_number(number) + amf_object({"fmsVer": "FMS/3,0,1,123", "capabilities": 31}) + amf_object({"level": "status", "code": "NetConnection.Connect.Success", "description": "Connection succeeded."}))
        elif name == "createStream":
            self.send_message(3, 20, amf_string("_result") + amf_number(number) + b"\x05" + amf_number(1))
        elif name in ("releaseStream", "FCPublish"):
            self.send_message(3, 20, amf_string("_result") + amf_number(number) + b"\x05" + b"\x06")
        elif name == "publish":
            self.key = values[3] if len(values) > 3 else None
            right = self.server.key is None or self.key == self.server.key
            if self.server.mode == "busy":
                self.status("error", "NetStream.Publish.BadName", "already publishing")
                time.sleep(0.2)
                raise Closed()
            if not right and self.server.mode == "refuse":
                self.status("error", "NetStream.Publish.BadName", "wrong stream key " + str(self.key))
                time.sleep(0.2)
                raise Closed()
            self.accepted = right
            self.status("status", "NetStream.Publish.Start", "publishing")

    def media(self, kind, stamp, data):
        if not self.accepted:
            raise Closed()
        if kind == 9 and len(data) > 5:
            key = data[0] >> 4 == 1
            if data[0] & 0x0F == 7 and data[1] == 0:
                self.codec_headers += 1
                return
            self.video.append((time.time(), stamp, key, len(data)))
        elif kind == 8 and len(data) > 1:
            if data[0] >> 4 == 10 and data[1] == 0:
                self.audio_headers += 1
                return
            self.audio.append((time.time(), stamp, len(data)))

    def run(self):
        try:
            self.handshake()
            while True:
                kind, stamp, data = self.read_message()
                if kind == 1:
                    self.chunk_in = struct.unpack(">I", data[:4])[0] & 0x7FFFFFFF
                elif kind == 20:
                    self.command(data)
                elif kind in (8, 9):
                    self.media(kind, stamp, data)
        except (Closed, OSError, struct.error, IndexError):
            pass
        finally:
            try:
                self.client.close()
            except OSError:
                pass


class RtmpServer:
    def __init__(self, port, key=None, mode="refuse", bytes_per_second=0, tls=None):
        self.port = port
        self.key = key
        self.mode = mode
        self.bytes_per_second = bytes_per_second
        self.tls = tls
        self.running = False
        self.listener = None
        self.thread = None
        self.sessions = []
        self.tls_failures = 0
        self.paused = threading.Event()
        self.lock = threading.Lock()

    def start(self):
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        if self.bytes_per_second:
            listener.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 16384)
        listener.bind(("127.0.0.1", self.port))
        listener.listen(8)
        listener.settimeout(0.2)
        self.listener = listener
        self.running = True
        self.thread = threading.Thread(target=self.accept, daemon=True)
        self.thread.start()

    def accept(self):
        listener = self.listener
        while self.running:
            try:
                client, _ = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            client.settimeout(5.0 if self.tls else 0.2)
            if self.tls:
                try:
                    client = self.tls.wrap_socket(client, server_side=True)
                    client.settimeout(0.2)
                except OSError:
                    self.tls_failures += 1
                    client.close()
                    continue
            session = Session(self, client)
            with self.lock:
                self.sessions.append(session)
            threading.Thread(target=session.run, daemon=True).start()

    def stop(self):
        self.running = False
        self.paused.clear()
        if self.listener is not None:
            self.listener.close()
            self.listener = None
        if self.thread is not None:
            self.thread.join(timeout=3)
        for session in self.all():
            session.drop = True

    def all(self):
        with self.lock:
            return list(self.sessions)
