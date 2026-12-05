#!/usr/bin/env python3
import argparse
import json
import os
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import test_collab_wire as wire
import test_collab_ws as web

SKIPPED = 77
REFUSAL = b"HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"


def proxy_rule(allowed_origin, backend_port):
    def rule(data):
        head, separator, rest = data.partition(b"\r\n\r\n")
        lines = head.decode("latin-1").split("\r\n")
        out = [lines[0]]
        origin_seen = False
        for line in lines[1:]:
            name, _, value = line.partition(":")
            lowered = name.strip().lower()
            if lowered == "origin":
                origin_seen = True
                if value.strip() != allowed_origin:
                    return None
                out.append("Origin: http://127.0.0.1:%d" % backend_port)
            elif lowered == "host":
                out.append("Host: 127.0.0.1:%d" % backend_port)
            else:
                out.append(line)
        if not origin_seen:
            out.append("Origin: http://127.0.0.1:%d" % backend_port)
        return "\r\n".join(out).encode("latin-1") + separator + rest
    return rule


class Forwarder:
    def __init__(self, target_port, context=None):
        self.target_port = target_port
        self.context = context
        self.rule = None
        self.listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listener.bind(("127.0.0.1", 0))
        self.listener.listen(32)
        self.listener.settimeout(0.2)
        self.port = self.listener.getsockname()[1]
        self.from_client = bytearray()
        self.from_backend = bytearray()
        self.handshake_failures = 0
        self.refused = 0
        self.connections = 0
        self.lock = threading.Lock()
        self.sockets = []
        self.stopping = threading.Event()
        self.thread = threading.Thread(target=self.accept_loop, daemon=True)
        self.thread.start()

    def accept_loop(self):
        while not self.stopping.is_set():
            try:
                client, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            with self.lock:
                self.connections += 1
                self.sockets.append(client)
            threading.Thread(target=self.serve_one, args=(client,), daemon=True).start()

    def read_head(self, client):
        data = b""
        while b"\r\n\r\n" not in data:
            chunk = client.recv(65536)
            if not chunk or len(data) > 65536:
                return None
            data += chunk
        return data

    def serve_one(self, client):
        backend = None
        try:
            client.settimeout(5.0)
            if self.context is not None:
                try:
                    client = self.context.wrap_socket(client, server_side=True)
                except (ssl.SSLError, OSError):
                    with self.lock:
                        self.handshake_failures += 1
                    return
            first = b""
            if self.rule is not None:
                data = self.read_head(client)
                if data is None:
                    return
                first = self.rule(data)
                if first is None:
                    with self.lock:
                        self.refused += 1
                    client.sendall(REFUSAL)
                    return
            client.settimeout(None)
            backend = socket.create_connection(("127.0.0.1", self.target_port), timeout=5.0)
            backend.settimeout(None)
            if first:
                with self.lock:
                    self.from_client.extend(first)
                backend.sendall(first)
            self.relay(client, backend)
        except (OSError, ssl.SSLError, ValueError, AttributeError):
            pass
        finally:
            for item in (client, backend):
                try:
                    if item is not None:
                        item.close()
                except (OSError, ValueError, AttributeError):
                    pass

    def relay(self, client, backend):
        def pump(source, sink, store):
            try:
                while True:
                    chunk = source.recv(65536)
                    if not chunk:
                        break
                    with self.lock:
                        store.extend(chunk)
                    sink.sendall(chunk)
            except (OSError, ValueError, AttributeError):
                pass
            finally:
                for item in (source, sink):
                    try:
                        item.shutdown(socket.SHUT_RDWR)
                    except (OSError, ValueError, AttributeError):
                        pass
        first = threading.Thread(target=pump, args=(client, backend, self.from_client), daemon=True)
        second = threading.Thread(target=pump, args=(backend, client, self.from_backend), daemon=True)
        first.start()
        second.start()
        first.join()
        second.join()

    def snapshot(self):
        with self.lock:
            return bytes(self.from_client), bytes(self.from_backend)

    def stop(self):
        self.stopping.set()
        try:
            self.listener.close()
        except OSError:
            pass
        with self.lock:
            sockets = list(self.sockets)
        for item in sockets:
            try:
                item.shutdown(socket.SHUT_RDWR)
            except (OSError, ValueError):
                pass
            try:
                item.close()
            except OSError:
                pass


class Chain:
    def __init__(self, options, backend_port, context, public_name):
        self.public_name = public_name
        if options.proxy_port:
            self.terminator = None
            self.proxy_port = options.proxy_port
        else:
            self.terminator = Forwarder(backend_port, context=context)
            self.proxy_port = self.terminator.port
        self.tap = Forwarder(self.proxy_port)
        self.port = self.tap.port
        if options.public_origin:
            self.origin = options.public_origin
            self.host = options.public_origin.split("://", 1)[1]
        else:
            self.host = "%s:%d" % (public_name, self.port)
            self.origin = "https://" + self.host

    def use_http_rule(self, backend_port):
        if self.terminator is not None:
            self.terminator.rule = proxy_rule(self.origin, backend_port)

    def ciphertext(self):
        return self.tap.snapshot()

    def plaintext(self):
        if self.terminator is None:
            return None
        return self.terminator.snapshot()

    def stop(self):
        self.tap.stop()
        if self.terminator is not None:
            self.terminator.stop()


def make_certificate(directory):
    key = os.path.join(directory, "proxy.key")
    cert = os.path.join(directory, "proxy.pem")
    subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes", "-keyout", key, "-out", cert, "-days", "2", "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost,IP:127.0.0.1"], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    return cert, key


def server_context(cert, key):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert, key)
    return context


def client_context(cafile=None):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    if cafile:
        context.load_verify_locations(cafile)
    return context


def tls_socket(port, context, hostname, timeout=5.0):
    raw = socket.create_connection(("127.0.0.1", port), timeout=timeout)
    try:
        return context.wrap_socket(raw, server_hostname=hostname)
    except (OSError, ssl.SSLError):
        raw.close()
        raise


class TlsGuest(wire.Guest):
    def __init__(self, port, context, hostname, timeout=5.0):
        self.sock = tls_socket(port, context, hostname, timeout)
        self.buffer = bytearray()
        self.key = None
        self.sent = 0
        self.received = 0
        self.nonce = os.urandom(16).hex()
        self.session = None


class TlsConn(web.Conn):
    def __init__(self, port, context, hostname, timeout=5.0):
        self.port = port
        self.sock = tls_socket(port, context, hostname, timeout)
        self.buf = bytearray()
        self.eof = False


def refused_by_certificate(port, context, hostname):
    try:
        sock = tls_socket(port, context, hostname)
    except ssl.SSLCertVerificationError as error:
        return True, str(error.verify_message or error)[:80]
    except (ssl.SSLError, OSError) as error:
        return True, "%s: %s" % (type(error).__name__, error)
    sock.close()
    return False, "connected"


def missing_prerequisites(options, parts):
    missing = []
    if not hasattr(ssl, "SSLContext") or not hasattr(ssl, "TLSVersion"):
        missing.append("the ssl module of Python 3.7 or later")
    if not options.proxy_port and shutil.which("openssl") is None:
        missing.append("the openssl program (it makes the certificate of the stand-in proxy)")
    if options.proxy_port and not options.cafile:
        missing.append("--cafile with the certificate that the proxy on --proxy-port presents")
    if options.proxy_port and not options.backend_port:
        missing.append("--backend-port with the port that the proxy forwards to")
    if "collab" in parts and not os.path.isfile(options.collab_binary):
        missing.append("the collaboration test host %s (build the target nvj_collab_serve)" % options.collab_binary)
    if "web" in parts:
        if not os.path.isfile(options.app_binary):
            missing.append("the program %s (build the target NyrexVJ)" % options.app_binary)
        if not os.environ.get("DISPLAY") and shutil.which("xvfb-run") is None:
            missing.append("a display or xvfb-run to start the program")
    try:
        probe = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        probe.bind(("127.0.0.1", 0))
        probe.close()
    except OSError:
        missing.append("a loopback address that can be bound")
    return missing


def contains(data, *needles):
    return any(needle in data for needle in needles)


def run_collab(report, options, directory, context, cafile, public_name):
    marker = "nvj-tls-marker-" + os.urandom(6).hex()
    plain_name = "collab plain"
    serve = wire.Serve(options.collab_binary, port=options.backend_port or 0)
    tap = Forwarder(serve.port)
    try:
        ada = serve.users["ada"]
        guest = wire.Guest(tap.port)
        kind, welcome = guest.login(ada)
        report.check("%s: sign in without TLS works (the control for what follows)" % plain_name, kind == "sealed" and welcome.get("t") == "welcome", json.dumps(welcome)[:100])
        wire.submit(guest, 1, [wire.op_set("decks/0/name", marker)])
        result = guest.read_type("result")
        report.check("%s: an edit is applied" % plain_name, result.get("id") == 1 and "err" not in result, json.dumps(result))
        guest.sealed({"t": "resync", "v": wire.PROTOCOL_VERSION})
        snapshot = guest.read_type("snapshot")
        guest.close()
        up, down = tap.snapshot()
        report.check("%s: a person who can read the wire sees the user id and the text of the edit going to the host" % plain_name, marker.encode() in up and ada["id"].encode() in up)
        report.check("%s: and the project that comes back (the protocol seals with a tag, it does not encrypt)" % plain_name, marker.encode() in down and snapshot["doc"]["decks"]["0"]["name"] == marker)
        report.check("%s: the key of the invitation itself never travels" % plain_name, ada["key"].hex().encode() not in up + down)
    finally:
        tap.stop()
        serve.stop()

    name = "collab tls"
    serve = wire.Serve(options.collab_binary, port=options.backend_port or 0)
    chain = Chain(options, serve.port, context, public_name)
    try:
        ada = serve.users["ada"]
        trusted = client_context(cafile)
        guest = TlsGuest(chain.port, trusted, public_name)
        report.check("%s: the client trusts the certificate of the proxy and the handshake gives %s" % (name, guest.sock.version()), guest.sock.version() in ("TLSv1.2", "TLSv1.3"), str(guest.sock.version()))
        kind, welcome = guest.login(ada)
        report.check("%s: sign in with the HMAC proof works through the proxy" % name, kind == "sealed" and welcome.get("t") == "welcome" and welcome.get("role") == "editor", json.dumps(welcome)[:100])
        wire.submit(guest, 1, [wire.op_set("decks/0/name", marker)])
        result = guest.read_type("result")
        report.check("%s: an edit through the proxy is applied by the host" % name, result.get("id") == 1 and "err" not in result, json.dumps(result))
        guest.sealed({"t": "resync", "v": wire.PROTOCOL_VERSION})
        snapshot = guest.read_type("snapshot")
        report.check("%s: the whole project comes back through the proxy with the edit" % name, snapshot["doc"]["decks"]["0"]["name"] == marker)
        info = serve.stats()
        report.check("%s: the host agrees: one edit applied, no authentication failure" % name, info["stats"]["opsApplied"] == 1 and info["stats"]["authFailures"] == 0, json.dumps(info["stats"]))
        guest.sealed({"t": "bye", "v": wire.PROTOCOL_VERSION})
        guest.eof()
        guest.close()
        up, down = chain.ciphertext()
        report.check("%s: something was captured between client and proxy (%d bytes up, %d down)" % (name, len(up), len(down)), len(up) > 200 and len(down) > 200)
        report.check("%s: the capture of the wire holds neither the text of the edit nor the user id nor the session id" % name, not contains(up + down, marker.encode(), ada["id"].encode(), str(serve.session).encode()))
        report.check("%s: the capture does not start like the plain protocol (no hello text)" % name, b'"hello"' not in up and b'"challenge"' not in down)
        seen = chain.plaintext()
        if seen is None:
            report.check("%s: what the proxy forwards (not run: an external proxy was given)" % name, True, "not run")
        else:
            report.check("%s: the proxy really decrypted it: the edit is in what it forwarded to the host" % name, marker.encode() in seen[0] and marker.encode() in seen[1])
    finally:
        chain.stop()
        serve.stop()

    name = "collab tls certificates"
    serve = wire.Serve(options.collab_binary, port=options.backend_port or 0)
    chain = Chain(options, serve.port, context, public_name)
    try:
        ada = serve.users["ada"]
        refused, detail = refused_by_certificate(chain.port, client_context(None), public_name)
        report.check("%s: a client that does not trust the certificate does not connect" % name, refused, detail)
        refused, detail = refused_by_certificate(chain.port, client_context(cafile), "wrong-name.example")
        report.check("%s: a client that trusts the certificate but asks for another name does not connect" % name, refused, detail)
        plain = wire.Guest(chain.port)
        plain.hello(ada["id"])
        try:
            kind, reply = plain.read(3.0)
        except (wire.Closed, wire.Timeout, wire.BadTag, ValueError, UnicodeDecodeError):
            reply = {}
        report.check("%s: a client that speaks the plain protocol to the TLS port gets no challenge" % name, reply.get("t") != "challenge", json.dumps(reply)[:80])
        plain.close()
        time.sleep(0.3)
        info = serve.stats()
        report.check("%s: the host saw none of these three attempts (no sign in, no failure, no edit)" % name, info["stats"]["authFailures"] == 0 and info["stats"]["opsApplied"] == 0 and not serve.events("AuthFailed"), json.dumps(info["stats"]))
        if chain.terminator is not None:
            report.check("%s: the proxy counted the failed handshakes (%d)" % (name, chain.terminator.handshake_failures), chain.terminator.handshake_failures >= 3)
    finally:
        chain.stop()
        serve.stop()

    name = "collab tls shared address"
    serve = wire.Serve(options.collab_binary, port=options.backend_port or 0)
    chain = Chain(options, serve.port, context, public_name)
    try:
        ada = serve.users["ada"]
        trusted = client_context(cafile)
        codes = []
        for index in range(6):
            guest = TlsGuest(chain.port, trusted, public_name)
            kind, reply = guest.login(ada, wrong_key=os.urandom(32))
            codes.append(reply.get("code"))
            guest.close()
        report.check("%s: five wrong attempts through the proxy lock the sixth out" % name, codes[:5] == ["auth"] * 5 and codes[5] == "locked", json.dumps(codes))
        guest = TlsGuest(chain.port, trusted, public_name)
        kind, reply = guest.login(ada)
        report.check("%s: a person with the right key behind the same proxy is locked out too, because the host sees one address (as written in COLLAB.md)" % name, reply.get("code") == "locked", json.dumps(reply)[:100])
        guest.close()
    finally:
        chain.stop()
        serve.stop()


def https_request(chain, context, path, token=None, origin=None, host=None, public_name="localhost"):
    conn = TlsConn(chain.port, context, public_name)
    lines = ["GET %s HTTP/1.1" % path, "Host: %s" % (host or chain.host), "Connection: close", "Accept: application/json"]
    if token:
        lines.append("Authorization: Bearer %s" % token)
    if origin:
        lines.append("Origin: %s" % origin)
    conn.send(("\r\n".join(lines) + "\r\n\r\n").encode("latin-1"))
    try:
        status, headers, body = conn.read_http(5.0)
    except (web.Closed, web.Timeout):
        status, headers, body = 0, {}, b""
    conn.close()
    return status, headers, body


def run_web(report, options, directory, context, cafile, public_name):
    token = os.urandom(32).hex()
    port = options.backend_port or web.free_port()
    app = web.App(options.app_binary, directory, port, False, token, options.seconds)
    chain = None
    try:
        started = time.monotonic()
        ready = app.wait_ready()
        report.check("web: the program started with the web interface and the stream", ready, "%.1f s" % (time.monotonic() - started))
        if not ready:
            return
        name = "web plain"
        tap = Forwarder(port)
        try:
            conn = web.Conn(tap.port)
            key, request = web.handshake_request(port, host="127.0.0.1:%d" % port, token=token)
            conn.send(request)
            status, headers, body = conn.read_http()
            hello = conn.read_json() if status == 101 else {}
            conn.close()
            up, down = tap.snapshot()
            report.check("%s: the stream opens without TLS (the control for what follows)" % name, status == 101 and hello.get("type") == "hello", str(status))
            report.check("%s: a person who can read the wire sees the token of the interface" % name, token.encode() in up)
        finally:
            tap.stop()

        chain = Chain(options, port, context, public_name)
        chain.use_http_rule(port)
        trusted = client_context(cafile)
        name = "web tls"
        direct = web.open_socket(port, host=chain.host, token=token)
        report.check("%s: without the Host rewrite of the proxy the program refuses the public host name (403), which is why the examples set it" % name, direct.status == 403, str(direct.status))
        direct.close()

        status, headers, body = https_request(chain, trusted, "/api/v1/status", token=token, public_name=public_name)
        try:
            version = json.loads(body.decode("utf-8")).get("version") if status == 200 else None
        except ValueError:
            version = None
        report.check("%s: HTTPS GET /api/v1/status with the token is answered by the program (200 with a version)" % name, status == 200 and bool(version), "%s %s" % (status, version))
        status, headers, body = https_request(chain, trusted, "/api/v1/status", token=None, public_name=public_name)
        report.check("%s: HTTPS without a token is refused by the program (401)" % name, status == 401, str(status))
        status, headers, body = https_request(chain, trusted, "/api/v1/status", token=os.urandom(32).hex(), public_name=public_name)
        report.check("%s: HTTPS with a wrong token is refused by the program (401)" % name, status == 401, str(status))

        conn = TlsConn(chain.port, trusted, public_name)
        report.check("%s: the stream is reached with %s" % (name, conn.sock.version()), conn.sock.version() in ("TLSv1.2", "TLSv1.3"))
        key, request = web.handshake_request(port, host=chain.host, origin=chain.origin, token=token, extra=["Sec-Fetch-Site: same-origin"])
        conn.send(request)
        status, headers, body = conn.read_http()
        report.check("%s: wss:// with the token, the origin of the page and Sec-Fetch-Site same-origin gives 101" % name, status == 101, str(status))
        report.check("%s: the accept key is the one computed independently" % name, headers.get("sec-websocket-accept", [""])[0] == web.accept_for(key))
        hello = conn.read_json()
        report.check("%s: the first message is hello with the rights read only" % name, hello.get("type") == "hello" and hello.get("rights") == ["read"], json.dumps(hello.get("rights")))
        ack = web.subscribe(conn, ["status"], 10)
        state = conn.wait_for("state", 5.0)
        report.check("%s: a subscription is answered and the state arrives through the proxy" % name, ack.get("type") == "ack" and state.get("topic") == "status" and "version" in state.get("data", {}))
        conn.send(web.text_frame(json.dumps({"type": "ping", "id": "tls1"})))
        pong = conn.wait_for("pong", 3.0)
        report.check("%s: ping and pong work through the proxy" % name, pong.get("id") == "tls1")
        conn.send(web.build_frame(8, b"\x03\xe8bye"))
        code, reason, closed = conn.expect_close()
        report.check("%s: the closing handshake works through the proxy" % name, code == 1000 and closed, "%s %s" % (code, closed))
        conn.close()

        status, headers, body = https_request(chain, trusted, "/api/v1/status", token=token, origin="https://evil.example", public_name=public_name)
        report.check("%s: a page of another site (Origin https://evil.example) is refused with 403" % name, status == 403, str(status))
        conn = TlsConn(chain.port, trusted, public_name)
        key, request = web.handshake_request(port, host=chain.host, origin="https://evil.example", token=token)
        conn.send(request)
        status, headers, body = conn.read_http()
        report.check("%s: the stream handshake from a page of another site is refused with 403" % name, status == 403, str(status))
        conn.close()
        conn = TlsConn(chain.port, trusted, public_name)
        key, request = web.handshake_request(port, host=chain.host, origin=chain.origin, token=os.urandom(32).hex())
        conn.send(request)
        status, headers, body = conn.read_http()
        report.check("%s: the stream handshake with a wrong token is refused by the program (401)" % name, status == 401, str(status))
        conn.close()

        up, down = chain.ciphertext()
        report.check("%s: something was captured between client and proxy (%d bytes up, %d down)" % (name, len(up), len(down)), len(up) > 500 and len(down) > 500)
        report.check("%s: the capture of the wire holds the token neither going up nor coming down" % name, token.encode() not in up + down)
        report.check("%s: and no plain HTTP text such as Authorization or the path" % name, not contains(up, b"Authorization", b"/api/v1/ws", b"/api/v1/status", b"Sec-WebSocket-Key"))

        refused, detail = refused_by_certificate(chain.port, client_context(None), public_name)
        report.check("%s: a client that does not trust the certificate does not connect" % name, refused, detail)
        refused, detail = refused_by_certificate(chain.port, client_context(cafile), "wrong-name.example")
        report.check("%s: a client that trusts the certificate but asks for another name does not connect" % name, refused, detail)

        raw = socket.create_connection(("127.0.0.1", chain.port), timeout=5.0)
        raw.sendall(("GET /api/v1/status HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n" % chain.host).encode("latin-1"))
        raw.settimeout(5.0)
        answer = b""
        try:
            while len(answer) < 4096:
                chunk = raw.recv(4096)
                if not chunk:
                    break
                answer += chunk
        except (socket.timeout, OSError):
            pass
        raw.close()
        served = answer.startswith(b"HTTP/1.1 200") or answer.startswith(b"HTTP/1.0 200")
        report.check("%s: plain HTTP sent to the TLS port is not served" % name, not served, answer[:40].decode("latin-1", "replace"))

        seen = chain.plaintext()
        if seen is None:
            report.check("%s: what the proxy forwards (not run: an external proxy was given)" % name, True, "not run")
        else:
            toward, back = seen
            report.check("%s: the proxy really decrypted it: the token is in what it forwarded to the program" % name, token.encode() in toward)
            report.check("%s: the proxy sent the Host and Origin of the program, not the public ones" % name, ("Host: 127.0.0.1:%d" % port).encode() in toward and ("Origin: http://127.0.0.1:%d" % port).encode() in toward and chain.host.encode() not in toward and b"evil.example" not in toward)
            report.check("%s: the proxy refused the foreign origins itself (%d) and the program never saw them" % (name, chain.terminator.refused), chain.terminator.refused == 2)
            report.check("%s: the proxy counted the failed handshakes of the untrusted and the plain clients (%d)" % (name, chain.terminator.handshake_failures), chain.terminator.handshake_failures >= 3)
        time.sleep(0.5)
        log = app.log_text()
        report.check("web: the log and the output of the program do not contain the token", token not in log, "%d bytes read" % len(log))
        hits = web.scan_files(directory, {"the token": token}, {"api_token"})
        report.check("web: no file of the data folder except api_token contains the token", not hits, "; ".join(hits))
        report.check("web: the program was running until the end", app.alive())
    finally:
        if chain is not None:
            chain.stop()
        app.stop()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--collab-binary", default="build/nvj_collab_serve")
    parser.add_argument("--app-binary", default="build/NyrexVJ")
    parser.add_argument("--only", default="", help="collab, web")
    parser.add_argument("--output", default="")
    parser.add_argument("--seconds", type=int, default=400)
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--proxy-port", type=int, default=0, help="test a proxy that you started yourself on this port instead of the built in stand-in")
    parser.add_argument("--backend-port", type=int, default=0, help="the port that the proxy forwards to; the script starts the program or the test host there")
    parser.add_argument("--cafile", default="", help="the certificate (or its authority) that the proxy presents")
    parser.add_argument("--public-origin", default="", help="the origin that a page served by the proxy has, for example https://show.example.org")
    parser.add_argument("--public-name", default="localhost", help="the name in the certificate")
    options = parser.parse_args()
    parts = [item for item in options.only.split(",") if item] or ["collab", "web"]
    missing = missing_prerequisites(options, parts)
    if missing:
        print("not run (exit 77), missing:")
        for item in missing:
            print("  - %s" % item)
        return SKIPPED

    report = wire.Report()
    directory = tempfile.mkdtemp(prefix="nvj-collab-tls-")
    try:
        if options.proxy_port:
            cafile, context = options.cafile, None
            print("proxy: external, on port %d, started by you (the checks of what the proxy forwards are left out)" % options.proxy_port, flush=True)
        else:
            cert, key = make_certificate(directory)
            cafile, context = cert, server_context(cert, key)
            print("proxy: the stand-in of this script (Python ssl, Host and Origin rewritten like the nginx example in API.md); nginx, Caddy and stunnel are not involved", flush=True)
        for part in parts:
            print("--- part %s" % part, flush=True)
            try:
                if part == "collab":
                    run_collab(report, options, directory, context, cafile, options.public_name)
                elif part == "web":
                    data = os.path.join(directory, "app")
                    run_web(report, options, data, context, cafile, options.public_name)
                else:
                    report.check("part %s exists" % part, False)
            except (wire.Closed, wire.Timeout, wire.BadTag, web.Closed, web.Timeout, web.CloseSeen, AssertionError, OSError, ValueError, KeyError, IndexError, ssl.SSLError) as error:
                report.check("part %s ran to the end" % part, False, "%s: %s" % (type(error).__name__, error))
    finally:
        if options.keep:
            print("kept %s" % directory)
        else:
            shutil.rmtree(directory, ignore_errors=True)
    print("%d checks, %d failed" % (len(report.items), report.failed))
    if options.output:
        with open(options.output, "w") as handle:
            json.dump({"checks": report.items, "failed": report.failed, "proxy": "external" if options.proxy_port else "stand-in"}, handle, indent=2)
    return 1 if report.failed else 0


if __name__ == "__main__":
    sys.exit(main())
