#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import queue
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import test_collab_wire as wire


class Serve(wire.Serve):
    def __init__(self, binary, folder, remote=True):
        command = [binary, "--seconds", "300", "--port", "0", "--tls", folder]
        if remote:
            command.append("--remote")
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.lines = queue.Queue()
        self.history = []
        self.reader = threading.Thread(target=self.read_lines, daemon=True)
        self.reader.start()
        ready = self.wait_line(lambda item: item.get("ready"), 20.0)
        self.port = ready["port"]
        self.session = ready["session"]
        self.remote = ready["remote"]
        self.tls = ready.get("tls", False)
        self.fingerprint = ready.get("tlsFingerprint", "")
        self.users = {}
        for name, entry in ready["users"].items():
            user, key = wire.parse_invite(entry["invite"])
            self.users[name] = {"id": user, "key": key, "invite": entry["invite"], "role": entry["role"]}


class Report(wire.Report):
    def __init__(self):
        super().__init__()
        self.notes = []

    def note(self, text):
        self.notes.append(text)
        print("note    " + text, flush=True)

    def finish(self, output):
        print("%d checks, %d failed" % (len(self.items), self.failed), flush=True)
        if output:
            with open(output, "w", encoding="utf-8") as handle:
                json.dump({"checks": self.items, "notes": self.notes, "failed": self.failed}, handle, indent=2)
        return 0 if self.failed == 0 and self.items else 1


class RecordedTls:
    def __init__(self, port, target="127.0.0.1", timeout=5.0):
        context = ssl.create_default_context()
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE
        self.raw = socket.create_connection((target, port), timeout=timeout)
        self.incoming = ssl.MemoryBIO()
        self.outgoing = ssl.MemoryBIO()
        self.tls = context.wrap_bio(self.incoming, self.outgoing, server_hostname=None)
        self.seen = bytearray()
        self.sent = bytearray()
        while True:
            try:
                self.tls.do_handshake()
                break
            except ssl.SSLWantReadError:
                self.flush()
                self.pull()
        self.flush()

    def flush(self):
        data = self.outgoing.read()
        if data:
            self.sent += data
            self.raw.sendall(data)

    def pull(self):
        data = self.raw.recv(65536)
        if not data:
            raise wire.Closed("end of stream")
        self.seen += data
        self.incoming.write(data)

    def sendall(self, data):
        self.tls.write(data)
        self.flush()

    def recv(self, size):
        while True:
            try:
                return self.tls.read(size)
            except ssl.SSLWantReadError:
                self.pull()
            except ssl.SSLZeroReturnError:
                return b""

    def settimeout(self, value):
        self.raw.settimeout(value)

    def setsockopt(self, *args):
        self.raw.setsockopt(*args)

    def close(self):
        self.raw.close()

    def fingerprint(self):
        return hashlib.sha256(self.tls.getpeercert(binary_form=True)).hexdigest()

    def version(self):
        return self.tls.version()


class TlsGuest(wire.Guest):
    def __init__(self, port, target="127.0.0.1", timeout=5.0):
        self.sock = RecordedTls(port, target, timeout)
        self.buffer = bytearray()
        self.key = None
        self.sent = 0
        self.received = 0
        self.nonce = os.urandom(16).hex()
        self.session = None


def run(report, binary):
    folder = tempfile.mkdtemp(prefix="nvj_builtin_tls_")
    serve = Serve(binary, folder)
    try:
        ada = serve.users["ada"]
        report.check("the host listens with its built-in TLS and names the fingerprint of the certificate it made", serve.tls and len(serve.fingerprint) == 64, serve.fingerprint)
        key_file = os.path.join(folder, "key.pem")
        if os.name != "nt":
            mode = os.stat(key_file).st_mode & 0o777
            report.check("the private key is readable by the owner only", mode & 0o077 == 0, oct(mode))
        guest = TlsGuest(serve.port)
        report.check("a Python TLS client completes the handshake with TLS 1.2 or 1.3", guest.sock.version() in ("TLSv1.2", "TLSv1.3"), guest.sock.version())
        report.check("the certificate the client sees has the fingerprint the host names", guest.sock.fingerprint() == serve.fingerprint, guest.sock.fingerprint())
        kind, welcome = guest.login(ada)
        report.check("an editor signs in through TLS with an HMAC proof it computed itself", kind == "sealed" and welcome.get("t") == "welcome" and welcome.get("session") == serve.session, json.dumps(welcome)[:100])
        wire.submit(guest, 1, [wire.op_set("decks/0/layers/0/opacity", 0.3)])
        result = guest.read_type("result")
        report.check("an edit through TLS is applied", result.get("r") == ["overwrote"], json.dumps(result))
        raw = bytes(guest.sock.seen) + bytes(guest.sock.sent)
        hidden = all(item.encode() not in raw for item in (serve.session, ada["id"], "welcome", "decks/0/layers/0/opacity"))
        report.check("the bytes on the wire hold neither the session, the user id, the type of a message nor the path of the edit", hidden, "%d bytes captured" % len(raw))
        guest.close()

        plain = wire.Guest(serve.port)
        kind, welcome = plain.login(serve.users["bo"])
        report.check("a program on this computer may still join without TLS", welcome.get("t") == "welcome")
        plain.close()

        other = wire.local_address()
        if other is None:
            report.note("no address other than loopback, the refusal of plain connections from other computers was not run")
        else:
            refused = wire.Guest(serve.port, target=other)
            try:
                refused.plain({"t": "hello", "v": wire.PROTOCOL_VERSION, "user": ada["id"], "nonce": "00" * 16})
            except wire.Closed:
                pass
            report.check("a plain connection to the address of the network card is closed without an answer", wire.expect_dropped(refused, 5.0))
            refused.close()
            far = TlsGuest(serve.port, target=other)
            kind, welcome = far.login(serve.users["cy"])
            report.check("a TLS connection to the address of the network card is served", welcome.get("t") == "welcome")
            far.close()
        info = serve.stats()["stats"]
        report.check("the host counts TLS sessions, plain local connections and refused plain ones", info.get("tlsSessions", 0) >= 1 and info.get("plainLocal", 0) >= 1 and (other is None or info.get("plainRefused", 0) >= 1), json.dumps({k: info.get(k) for k in ("tlsSessions", "plainLocal", "plainRefused", "tlsFailures")}))
    finally:
        serve.stop()
        shutil.rmtree(folder, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description="Checks the built-in TLS of collaboration with a client that is not part of NyrexVJ.")
    parser.add_argument("binary", nargs="?", default="build/nvj_collab_serve")
    parser.add_argument("--output", default="")
    options = parser.parse_args()
    report = Report()
    try:
        run(report, options.binary)
    except (wire.Closed, wire.Timeout, OSError, ssl.SSLError) as error:
        report.check("the run finished", False, str(error))
    return report.finish(options.output)


if __name__ == "__main__":
    sys.exit(main())
