import contextlib
import io
import os
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stagelinq_anonymise as a

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIXTURES = os.path.join(ROOT, "tests", "data", "stagelinq", "synthetic")
SCRIPT = os.path.join(ROOT, "scripts", "stagelinq_anonymise.py")
HOWDY = "DISCOVERER_HOWDY_"
TOKEN_A = bytes([0x5A, 0x17, 0x43, 0x2B, 0x6E, 0x09, 0x71, 0x3C, 0x24, 0x58, 0x66, 0x0D, 0x35, 0x7A, 0x12, 0x4F])
TOKEN_B = bytes([0xC1, 0x6C, 0x0F, 0x52, 0x38, 0x7D, 0x14, 0x60, 0x4A, 0x03, 0x29, 0x75, 0x5E, 0x11, 0x68, 0x37])
MAC_PLAYER = bytes([0x00, 0x1D, 0xC1, 0x12, 0x34, 0x56])
MAC_PC = bytes([0x3C, 0x52, 0x82, 0xAA, 0xBB, 0xCC])
IP_PLAYER = bytes([169, 254, 17, 42])
IP_BROADCAST = bytes([255, 255, 255, 255])


def string16(text, terminator=False):
    body = text.encode("utf-16-be") + (b"\x00\x00" if terminator else b"")
    return struct.pack(">I", len(body)) + body


def make_frame(token=TOKEN_A, name="Prime Go", ctype=HOWDY, software="JP11", version="2.0.0", port=51111, terminator=False, trailing=b""):
    data = b"airD" + token
    for text in (name, ctype, software, version):
        data += string16(text, terminator)
    return data + struct.pack(">H", port) + trailing


def parse_frame(data):
    assert data[:4] == b"airD"
    position = 20
    fields = []
    for _ in range(4):
        length = struct.unpack(">I", data[position:position + 4])[0]
        position += 4
        fields.append(data[position:position + length].decode("utf-16-be").rstrip("\x00"))
        position += length
    return {
        "token": data[4:20],
        "name": fields[0],
        "type": fields[1],
        "software": fields[2],
        "version": fields[3],
        "port": struct.unpack(">H", data[position:position + 2])[0],
        "rest": data[position + 2:],
    }


def ip_checksum(data):
    if len(data) % 2:
        data += b"\x00"
    total = sum(struct.unpack(">%dH" % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return (~total) & 0xFFFF


def make_ethernet(payload, source_mac=MAC_PLAYER, destination_mac=b"\xff" * 6, source_ip=IP_PLAYER, destination_ip=IP_BROADCAST, source_port=50000, destination_port=51337, with_checksum=True, padding=0):
    udp_length = 8 + len(payload)
    udp = struct.pack(">HHHH", source_port, destination_port, udp_length, 0) + payload
    header = struct.pack(">BBHHHBBH", 0x45, 0, 20 + udp_length, 1, 0, 64, 17, 0) + source_ip + destination_ip
    header = header[:10] + struct.pack(">H", ip_checksum(header)) + header[12:]
    if with_checksum:
        pseudo = source_ip + destination_ip + b"\x00\x11" + struct.pack(">H", udp_length)
        value = ip_checksum(pseudo + udp) or 0xFFFF
        udp = udp[:6] + struct.pack(">H", value) + udp[8:]
    return destination_mac + source_mac + b"\x08\x00" + header + udp + b"\x00" * padding


def checksums_valid(frame):
    header = frame[14:34]
    if ip_checksum(header) != 0:
        return False
    udp = frame[34:]
    length = struct.unpack(">H", udp[4:6])[0]
    if struct.unpack(">H", udp[6:8])[0] == 0:
        return True
    pseudo = header[12:20] + b"\x00\x11" + struct.pack(">H", length)
    return ip_checksum(pseudo + udp[:length]) == 0


def to_text(data, extra=()):
    lines = ["@" + line for line in extra]
    lines += [" ".join("%02x" % b for b in data[i:i + 16]) for i in range(0, len(data), 16)]
    return "\n".join(lines) + "\n"


def bytes_of(text):
    expectations, data = a.parse_text(text)
    return data


def run(argv):
    out = io.StringIO()
    err = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = a.main(argv)
    return code, out.getvalue(), err.getvalue()


class PayloadTests(unittest.TestCase):
    def test_length_and_structure_stay(self):
        original = make_frame()
        result = a.anonymise_datagram(original, a.Mapper())
        self.assertEqual(len(result), len(original))
        before = parse_frame(original)
        after = parse_frame(result)
        self.assertEqual((after["type"], after["software"], after["version"], after["port"]), (before["type"], before["software"], before["version"], before["port"]))
        self.assertNotEqual(after["token"], before["token"])
        self.assertNotEqual(after["name"], before["name"])
        self.assertEqual(len(after["name"]), len(before["name"]))

    def test_original_token_and_name_are_gone(self):
        original = make_frame(name="Marlons Prime 4")
        result = a.anonymise_datagram(original, a.Mapper())
        self.assertNotIn(TOKEN_A, result)
        self.assertNotIn("Marlons".encode("utf-16-be"), result)
        self.assertNotIn("Prime".encode("utf-16-be"), result)

    def test_top_bit_of_the_token_is_kept(self):
        mapper = a.Mapper()
        low = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_A), mapper))["token"]
        high = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_B), mapper))["token"]
        self.assertEqual(low[0] & 0x80, 0)
        self.assertEqual(high[0] & 0x80, 0x80)

    def test_same_token_same_placeholder_and_other_token_another(self):
        mapper = a.Mapper()
        first = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_A, name="One"), mapper))
        again = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_A, name="One"), mapper))
        other = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_B, name="Two"), mapper))
        self.assertEqual(first["token"], again["token"])
        self.assertNotEqual(first["token"], other["token"])
        self.assertEqual(first["name"], again["name"])
        self.assertNotEqual(first["name"], other["name"])

    def test_two_tokens_with_one_name_keep_one_name(self):
        mapper = a.Mapper()
        first = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_A, name="Prime Go"), mapper))
        second = parse_frame(a.anonymise_datagram(make_frame(token=TOKEN_B, name="Prime Go"), mapper))
        self.assertEqual(first["name"], second["name"])
        self.assertNotEqual(first["token"], second["token"])

    def test_one_token_with_two_names_keeps_two_names(self):
        mapper = a.Mapper()
        first = parse_frame(a.anonymise_datagram(make_frame(name="Kind A"), mapper))
        second = parse_frame(a.anonymise_datagram(make_frame(name="Kind B"), mapper))
        self.assertEqual(first["token"], second["token"])
        self.assertNotEqual(first["name"], second["name"])

    def test_name_lengths_in_code_units(self):
        for name in ("", "X", "ab", "Prime Go", "DJ Müller 日本 \U0001F3A7", "N" * 128):
            original = make_frame(name=name)
            result = a.anonymise_datagram(original, a.Mapper())
            self.assertEqual(len(result), len(original), name)
            self.assertEqual(len(parse_frame(result)["name"].encode("utf-16-be")), len(name.encode("utf-16-be")), name)
            if name:
                self.assertNotEqual(parse_frame(result)["name"], name)

    def test_terminator_characters_stay(self):
        original = make_frame(terminator=True)
        result = a.anonymise_datagram(original, a.Mapper())
        self.assertEqual(len(result), len(original))
        self.assertEqual(result[20:24], original[20:24])
        self.assertEqual(result[20:24], struct.pack(">I", 18))
        self.assertEqual(result[40:42], b"\x00\x00")
        self.assertEqual(parse_frame(result)["name"], "Device 1")

    def test_trailing_bytes_stay_and_are_counted(self):
        mapper = a.Mapper()
        result = a.anonymise_datagram(make_frame(trailing=b"\x00\x11\x22"), mapper)
        self.assertEqual(parse_frame(result)["rest"], b"\x00\x11\x22")
        self.assertEqual(mapper.trailing, 3)

    def test_addresses_in_software_strings_are_masked(self):
        mapper = a.Mapper()
        result = a.anonymise_datagram(make_frame(software="Deck aa:bb:cc:dd:ee:ff", version="192.168.1.20"), mapper)
        fields = parse_frame(result)
        self.assertEqual(fields["software"], "Deck xx:xx:xx:xx:xx:xx")
        self.assertEqual(fields["version"], "xxx.xxx.x.xx")
        self.assertEqual(len(result), len(make_frame(software="Deck aa:bb:cc:dd:ee:ff", version="192.168.1.20")))
        self.assertEqual(mapper.masked, 2)

    def test_version_numbers_stay(self):
        for version in ("2.0.0", "4.1.0.12", "8.8.8.8", "1.2.3"):
            result = parse_frame(a.anonymise_datagram(make_frame(version=version), a.Mapper()))
            self.assertEqual(result["version"], version)

    def test_first_index_changes_the_placeholders(self):
        one = parse_frame(a.anonymise_datagram(make_frame(), a.Mapper(1)))
        five = parse_frame(a.anonymise_datagram(make_frame(), a.Mapper(5)))
        self.assertNotEqual(one["token"], five["token"])
        self.assertNotEqual(one["name"], five["name"])

    def test_same_input_same_output(self):
        first = a.anonymise_datagram(make_frame(), a.Mapper())
        second = a.anonymise_datagram(make_frame(), a.Mapper())
        self.assertEqual(first, second)

    def test_running_it_twice_changes_nothing(self):
        once = a.anonymise_datagram(make_frame(), a.Mapper())
        twice = a.anonymise_datagram(once, a.Mapper())
        self.assertEqual(once, twice)


class LinkLayerTests(unittest.TestCase):
    def test_ethernet_frame(self):
        original = make_ethernet(make_frame())
        result = a.anonymise_datagram(original, a.Mapper())
        self.assertEqual(len(result), len(original))
        self.assertEqual(result[0:6], b"\xff" * 6)
        self.assertEqual(result[6:12], bytes([0x02, 0, 0, 0, 0, 1]))
        self.assertEqual(result[26:30], bytes([192, 0, 2, 1]))
        self.assertEqual(result[30:34], IP_BROADCAST)
        self.assertNotIn(MAC_PLAYER, result)
        self.assertNotIn(IP_PLAYER, result)
        self.assertTrue(checksums_valid(result))
        self.assertEqual(result[34:38], original[34:38])
        self.assertEqual(parse_frame(result[42:])["port"], 51111)
        self.assertNotIn(TOKEN_A, result)

    def test_same_addresses_get_the_same_placeholders(self):
        mapper = a.Mapper()
        first = a.anonymise_datagram(make_ethernet(make_frame()), mapper)
        second = a.anonymise_datagram(make_ethernet(make_frame(), destination_mac=MAC_PC, destination_ip=bytes([169, 254, 9, 9])), mapper)
        self.assertEqual(first[6:12], second[6:12])
        self.assertEqual(first[26:30], second[26:30])
        self.assertNotEqual(second[0:6], second[6:12])
        self.assertNotEqual(second[30:34], second[26:30])
        self.assertNotIn(MAC_PC, second)
        self.assertNotIn(bytes([169, 254, 9, 9]), second)
        self.assertTrue(checksums_valid(second))

    def test_zero_udp_checksum_stays_zero(self):
        result = a.anonymise_datagram(make_ethernet(make_frame(), with_checksum=False), a.Mapper())
        self.assertEqual(result[40:42], b"\x00\x00")
        self.assertTrue(checksums_valid(result))

    def test_ethernet_padding_is_zeroed(self):
        original = bytearray(make_ethernet(make_frame(), padding=6))
        original[-6:] = b"\x13\x37\x13\x37\x13\x37"
        result = a.anonymise_datagram(bytes(original), a.Mapper())
        self.assertEqual(len(result), len(original))
        self.assertEqual(result[-6:], b"\x00" * 6)

    def test_ipv4_packet_without_ethernet(self):
        original = make_ethernet(make_frame())[14:]
        result = a.anonymise_datagram(original, a.Mapper())
        self.assertEqual(len(result), len(original))
        self.assertNotIn(IP_PLAYER, result)
        self.assertEqual(ip_checksum(result[:20]), 0)

    def test_the_port_may_be_the_source(self):
        result = a.anonymise_datagram(make_ethernet(make_frame(), source_port=51337, destination_port=40000), a.Mapper())
        self.assertTrue(checksums_valid(result))

    def test_refused_packets(self):
        good = make_ethernet(make_frame())
        cases = {
            "other ports": make_ethernet(make_frame(), source_port=1000, destination_port=2000),
            "not udp": good[:23] + b"\x06" + good[24:],
            "options": good[:14] + b"\x46" + good[15:],
            "fragment": good[:20] + b"\x20\x00" + good[22:],
            "udp length": good[:38] + struct.pack(">H", 30) + good[40:],
            "cut": good[:-10],
            "vlan": good[:12] + b"\x81\x00" + good[14:],
        }
        for label, data in cases.items():
            with self.assertRaises(a.Refused, msg=label):
                a.anonymise_datagram(data, a.Mapper())


class RefusalTests(unittest.TestCase):
    def refuses(self, data):
        with self.assertRaises(a.Refused):
            a.anonymise_datagram(data, a.Mapper())

    def test_data_that_is_not_an_announcement(self):
        self.refuses(b"airX" + bytes(40))
        self.refuses(b"Qspt1WmJOL\x28" + bytes(30))
        self.refuses(b"")
        self.refuses(b"/ping\x00\x00\x00,i\x00\x00\x00\x00\x00\x01")

    def test_frames_the_parser_would_refuse(self):
        good = make_frame()
        self.refuses(b"airD")
        self.refuses(good[:20])
        self.refuses(good[:30])
        self.refuses(good[:-1])
        odd = bytearray(good)
        odd[23] = 7
        self.refuses(bytes(odd))
        huge = bytearray(good)
        huge[20:24] = b"\xff\xff\xff\xfe"
        self.refuses(bytes(huge))
        self.refuses(make_frame(name="x" * 129))
        self.refuses(good + bytes(1500))
        surrogate = b"airD" + TOKEN_A + struct.pack(">I", 2) + b"\xd8\x00" + string16(HOWDY) + string16("a") + string16("b") + b"\x00\x50"
        self.refuses(surrogate)

    def test_text_that_is_not_hex(self):
        for text in ("zz 11\n", "6169 724\n", "\n# only a comment\n", ""):
            with self.assertRaises(a.Refused):
                a.anonymise_text(text, a.Mapper())


class ExpectationTests(unittest.TestCase):
    def source(self, extra, name="Marlons Prime 4"):
        return to_text(make_frame(name=name), extra)

    def test_token_and_name_lines_follow_the_bytes(self):
        text = self.source(["result Frame", "token " + TOKEN_A.hex(), "deviceName Marlons Prime 4", "softwareName JP11", "tracker devices=1 frames=1"])
        result = a.anonymise_text(text, a.Mapper())
        lines = {line.split(" ", 1)[0]: line.split(" ", 1)[1] for line in result.splitlines() if line.startswith("@")}
        data = bytes_of(result)
        fields = parse_frame(data)
        self.assertEqual(lines["@token"], fields["token"].hex())
        self.assertEqual(lines["@deviceName"], fields["name"])
        self.assertEqual(lines["@softwareName"], "JP11")
        self.assertEqual(lines["@tracker"], "devices=1 frames=1")
        self.assertNotIn("Marlons", result)
        self.assertNotIn(TOKEN_A.hex(), result)

    def test_uppercase_token_is_found(self):
        text = self.source(["token " + TOKEN_A.hex().upper()])
        self.assertNotIn(TOKEN_A.hex().upper(), a.anonymise_text(text, a.Mapper()))

    def test_comments_and_notes_are_dropped(self):
        text = "# Marlons Prime 4 at home\n" + self.source(["note Marlons Prime 4 firmware 5"])
        text = "\n".join(line if line.startswith("@") else line + "  # Marlons secret" for line in text.splitlines()) + "\n"
        result = a.anonymise_text(text, a.Mapper())
        self.assertNotIn("Marlons", result)
        self.assertNotIn("secret", result)
        self.assertNotIn("@note", result)

    def test_a_name_line_that_does_not_match_is_refused(self):
        with self.assertRaises(a.Refused):
            a.anonymise_text(self.source(["deviceName Somebody Else"]), a.Mapper())

    def test_a_token_line_that_does_not_match_is_refused(self):
        with self.assertRaises(a.Refused):
            a.anonymise_text(self.source(["token " + TOKEN_B.hex()]), a.Mapper())

    def test_an_unknown_line_is_refused(self):
        with self.assertRaises(a.Refused):
            a.anonymise_text(self.source(["owner Marlon"]), a.Mapper())

    def test_a_name_with_control_characters(self):
        data = make_frame(name="a\nb")
        text = to_text(data, ["deviceName a?b"])
        result = a.anonymise_text(text, a.Mapper())
        self.assertNotIn("a?b", result)

    def test_label_is_written_as_a_comment_line(self):
        result = a.anonymise_text(self.source([]), a.Mapper(), "own Prime Go, firmware 2.0.0")
        self.assertIn("# captured: own Prime Go, firmware 2.0.0", result)


class FixtureTests(unittest.TestCase):
    def fixtures(self):
        for name in sorted(os.listdir(FIXTURES)):
            if name.endswith(".hex"):
                with open(os.path.join(FIXTURES, name), encoding="utf-8") as handle:
                    yield name, handle.read()

    def test_every_synthetic_fixture_is_anonymised_or_refused_for_a_reason(self):
        taken = 0
        refused = 0
        for name, text in self.fixtures():
            expectations, data = a.parse_text(text)
            expected = dict(expectations)["result"]
            try:
                result = a.anonymise_text(text, a.Mapper())
            except a.Refused:
                refused += 1
                self.assertIn(expected, ("Malformed", "NotStageLinq"), name)
                continue
            taken += 1
            self.assertIn(expected, ("Frame", "Other"), name)
            before = parse_frame(data)
            after = parse_frame(bytes_of(result))
            self.assertEqual(len(bytes_of(result)), len(data), name)
            self.assertEqual((after["type"], after["software"], after["version"], after["port"], after["rest"]), (before["type"], before["software"], before["version"], before["port"], before["rest"]), name)
            self.assertNotEqual(after["token"], before["token"], name)
            self.assertNotIn("@note", result)
            self.assertNotIn(before["token"].hex(), result, name)
            if expected == "Frame":
                lines = dict(line[1:].split(" ", 1) for line in result.splitlines() if line.startswith("@") and " " in line)
                self.assertEqual(lines["token"], after["token"].hex(), name)
                self.assertEqual(lines["deviceName"], a.sanitise(after["name"]), name)
        self.assertGreater(taken, 8)
        self.assertGreater(refused, 8)


class CommandLineTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.root = self.folder.name

    def write(self, name, data, extra=()):
        path = os.path.join(self.root, name)
        with open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(to_text(data, extra))
        return path

    def test_one_file(self):
        source = self.write("one.hex", make_frame(), ["result Frame"])
        target = os.path.join(self.root, "out.hex")
        code, out, err = run([source, "-o", target])
        self.assertEqual(code, 0, err)
        self.assertIn("1 file(s) written", out)
        self.assertNotIn("Prime Go", out + err)
        with open(target, encoding="utf-8") as handle:
            written = handle.read()
        self.assertEqual(len(bytes_of(written)), len(make_frame()))
        self.assertTrue(written.startswith("# anonymised with"))

    def test_several_files_share_the_placeholders(self):
        first = self.write("a.hex", make_frame(token=TOKEN_A, name="Player"))
        second = self.write("b.hex", make_frame(token=TOKEN_A, name="Player"))
        third = self.write("c.hex", make_frame(token=TOKEN_B, name="Mixer"))
        out_dir = os.path.join(self.root, "out")
        code, out, err = run([first, second, third, "--out-dir", out_dir])
        self.assertEqual(code, 0, err)
        names = {}
        for name in ("a.hex", "b.hex", "c.hex"):
            with open(os.path.join(out_dir, name), encoding="utf-8") as handle:
                names[name] = parse_frame(bytes_of(handle.read()))
        self.assertEqual(names["a.hex"]["token"], names["b.hex"]["token"])
        self.assertNotEqual(names["a.hex"]["token"], names["c.hex"]["token"])
        self.assertNotEqual(names["a.hex"]["name"], names["c.hex"]["name"])

    def test_a_refused_file_writes_nothing(self):
        good = self.write("good.hex", make_frame())
        bad = self.write("bad.hex", b"airD" + bytes(10))
        out_dir = os.path.join(self.root, "out")
        code, out, err = run([good, bad, "--out-dir", out_dir])
        self.assertEqual(code, 2)
        self.assertIn("nothing was written", err)
        self.assertFalse(os.path.exists(out_dir))

    def test_existing_output_needs_force(self):
        source = self.write("one.hex", make_frame())
        target = os.path.join(self.root, "out.hex")
        self.assertEqual(run([source, "-o", target])[0], 0)
        self.assertEqual(run([source, "-o", target])[0], 2)
        self.assertEqual(run([source, "-o", target, "--force"])[0], 0)

    def test_the_input_is_never_overwritten(self):
        source = self.write("one.hex", make_frame())
        with open(source, encoding="utf-8") as handle:
            before = handle.read()
        self.assertEqual(run([source, "-o", source, "--force"])[0], 2)
        with open(source, encoding="utf-8") as handle:
            self.assertEqual(handle.read(), before)

    def test_usage_errors(self):
        source = self.write("one.hex", make_frame())
        self.assertEqual(run([source])[0], 1)
        self.assertEqual(run([source, "-o", os.path.join(self.root, "x.hex"), "--out-dir", self.root])[0], 1)
        self.assertEqual(run([source, source, "-o", os.path.join(self.root, "x.hex")])[0], 1)
        self.assertEqual(run([source, "-o", os.path.join(self.root, "x.hex"), "--first-index", "0"])[0], 1)
        self.assertEqual(run([os.path.join(self.root, "missing.hex"), "-o", os.path.join(self.root, "x.hex")])[0], 1)

    def test_runs_as_a_script(self):
        source = self.write("one.hex", make_frame())
        target = os.path.join(self.root, "out.hex")
        finished = subprocess.run([sys.executable, "-I", SCRIPT, source, "-o", target], capture_output=True, text=True, cwd=self.root)
        self.assertEqual(finished.returncode, 0, finished.stderr)
        self.assertTrue(os.path.exists(target))

    def test_trailing_bytes_give_a_warning(self):
        source = self.write("one.hex", make_frame(trailing=b"\x01\x02"))
        code, out, err = run([source, "-o", os.path.join(self.root, "x.hex")])
        self.assertEqual(code, 0)
        self.assertIn("2 byte(s) after the service port", err)


if __name__ == "__main__":
    unittest.main()
