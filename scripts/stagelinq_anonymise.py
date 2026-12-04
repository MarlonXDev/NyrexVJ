import argparse
import os
import re
import struct
import sys

MAGIC = b"airD"
PORT = 51337
TOKEN_SIZE = 16
MAX_STRING = 256
MAX_FRAME = 1500
KNOWN_KEYS = ("result", "announcement", "token", "deviceName", "connectionType", "softwareName", "softwareVersion", "servicePort", "tracker")
MAC_TEXT = re.compile(r"(?<![0-9A-Fa-f:-])[0-9A-Fa-f]{2}(?:[:-][0-9A-Fa-f]{2}){5}(?![0-9A-Fa-f:-])")
IPV4_TEXT = re.compile(r"(?<![0-9.])(?:\d{1,3}\.){3}\d{1,3}(?![0-9.])")
HEX_GROUP = re.compile(r"[0-9a-fA-F]+")


class Refused(Exception):
    pass


def sanitise(text):
    out = []
    for ch in text:
        code = ord(ch)
        out.append("?" if (code < 0x20 or code == 0x7F or 0x80 <= code < 0xA0) else ch)
    return "".join(out)


def private_ipv4(text):
    parts = [int(part) for part in text.split(".")]
    if any(part > 255 for part in parts):
        return False
    a, b = parts[0], parts[1]
    return a == 10 or a == 127 or (a == 172 and 16 <= b <= 31) or (a == 192 and b == 168) or (a == 169 and b == 254)


def mask_text(text):
    text = MAC_TEXT.sub(lambda match: re.sub(r"[0-9A-Fa-f]", "x", match.group(0)), text)
    return IPV4_TEXT.sub(lambda match: re.sub(r"\d", "x", match.group(0)) if private_ipv4(match.group(0)) else match.group(0), text)


def checksum(data):
    if len(data) % 2:
        data += b"\x00"
    total = sum(struct.unpack(">%dH" % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return (~total) & 0xFFFF


class Mapper:
    def __init__(self, first_index=1):
        self.first = first_index
        self.tokens = {}
        self.names = {}
        self.sanitised = {}
        self.macs = {}
        self.ips = {}
        self.masked = 0
        self.trailing = 0
        self.dropped_notes = 0

    def token(self, value):
        if value not in self.tokens:
            n = self.first + len(self.tokens)
            if n > 0x7FFF:
                raise Refused("more than 32767 different tokens")
            top = value[0] & 0x80
            self.tokens[value] = bytes([top | 0x10, (n >> 8) & 0x7F, n & 0x7F]) + bytes(0x20 + i for i in range(TOKEN_SIZE - 3))
        return self.tokens[value]

    def name(self, text, units):
        if units == 0:
            return text
        if text not in self.names:
            n = self.first + len(self.names)
            base = "Device %d" % n
            if units < len(base):
                base = ("D%d" % n)[:units]
            self.names[text] = base + "_" * (units - len(base))
            self.sanitised[sanitise(text)] = self.names[text]
        return self.names[text]

    def mac(self, value):
        if value == b"\xff" * 6 or value[0] & 1:
            return value
        if value not in self.macs:
            n = self.first + len(self.macs)
            self.macs[value] = bytes([0x02, 0, 0, 0, (n >> 8) & 0xFF, n & 0xFF])
        return self.macs[value]

    def ip(self, value):
        if value == b"\x00" * 4 or value == b"\xff" * 4 or 224 <= value[0] <= 239:
            return value
        if value not in self.ips:
            n = self.first + len(self.ips)
            if n > 254:
                raise Refused("more than 254 different IP addresses")
            self.ips[value] = bytes([192, 0, 2, n])
        return self.ips[value]


def read_string(data, position):
    if position + 4 > len(data):
        raise Refused("the frame ends inside a string length")
    length = struct.unpack(">I", data[position:position + 4])[0]
    if length > MAX_STRING or length % 2 or position + 4 + length > len(data):
        raise Refused("a string length is odd, above 256 or runs past the datagram, so this is not a frame the parser would take")
    return position + 4, length


def trimmed_units(raw):
    end = len(raw) // 2
    while end > 0 and raw[2 * end - 2:2 * end] == b"\x00\x00":
        end -= 1
    return end


def anonymise_payload(payload, mapper):
    if payload[:4] != MAGIC:
        raise Refused("the UDP data does not start with airD")
    if len(payload) > MAX_FRAME or len(payload) < 4 + TOKEN_SIZE:
        raise Refused("the frame is shorter than a token or longer than 1500 bytes")
    out = bytearray(payload)
    out[4:4 + TOKEN_SIZE] = mapper.token(bytes(payload[4:4 + TOKEN_SIZE]))
    position = 4 + TOKEN_SIZE
    for index in range(4):
        start, length = read_string(payload, position)
        raw = bytes(payload[start:start + length])
        end = trimmed_units(raw)
        try:
            text = raw[:2 * end].decode("utf-16-be")
        except UnicodeDecodeError:
            raise Refused("a string holds an unpaired surrogate, so this is not a frame the parser would take")
        tail = raw[2 * end:]
        if index == 0:
            replaced = mapper.name(text, len(text.encode("utf-16-be")) // 2)
        else:
            replaced = mask_text(text)
            if replaced != text:
                mapper.masked += 1
        encoded = replaced.encode("utf-16-be")
        if len(encoded) != 2 * end:
            raise Refused("internal error: a replacement changed a length")
        out[start:start + length] = encoded + tail
        position = start + length
    if position + 2 > len(payload):
        raise Refused("the frame ends before the service port")
    mapper.trailing += len(payload) - position - 2
    return bytes(out)


def anonymise_ip(data, offset, mapper, ethernet):
    if len(data) < offset + 28 or data[offset] >> 4 != 4:
        raise Refused("not an IPv4 packet with a UDP header")
    ihl = (data[offset] & 0x0F) * 4
    if ihl != 20:
        raise Refused("an IPv4 header with options is not handled")
    if data[offset + 9] != 17:
        raise Refused("the packet is not UDP")
    total = struct.unpack(">H", data[offset + 2:offset + 4])[0]
    fragment = struct.unpack(">H", data[offset + 6:offset + 8])[0]
    if fragment & 0x3FFF:
        raise Refused("the packet is fragmented")
    if offset + total > len(data):
        raise Refused("the capture is cut inside the IP packet")
    udp = offset + ihl
    source_port, destination_port, udp_length, udp_check = struct.unpack(">HHHH", data[udp:udp + 8])
    if PORT not in (source_port, destination_port):
        raise Refused("neither UDP port is 51337")
    if udp_length < 8 or total != ihl + udp_length:
        raise Refused("the UDP length does not match the IP length")
    out = bytearray(data)
    out[udp + 8:udp + udp_length] = anonymise_payload(bytes(data[udp + 8:udp + udp_length]), mapper)
    out[offset + 12:offset + 16] = mapper.ip(bytes(data[offset + 12:offset + 16]))
    out[offset + 16:offset + 20] = mapper.ip(bytes(data[offset + 16:offset + 20]))
    for index in range(offset + total, len(out)):
        out[index] = 0
    out[offset + 10:offset + 12] = b"\x00\x00"
    out[offset + 10:offset + 12] = struct.pack(">H", checksum(bytes(out[offset:offset + ihl])))
    if udp_check != 0:
        out[udp + 6:udp + 8] = b"\x00\x00"
        pseudo = bytes(out[offset + 12:offset + 20]) + b"\x00\x11" + struct.pack(">H", udp_length)
        value = checksum(pseudo + bytes(out[udp:udp + udp_length])) or 0xFFFF
        out[udp + 6:udp + 8] = struct.pack(">H", value)
    if ethernet:
        out[0:6] = mapper.mac(bytes(data[0:6]))
        out[6:12] = mapper.mac(bytes(data[6:12]))
    return bytes(out)


def anonymise_datagram(data, mapper):
    if data[:4] == MAGIC:
        result = anonymise_payload(data, mapper)
    elif len(data) >= 14 and data[12:14] == b"\x08\x00":
        result = anonymise_ip(data, 14, mapper, True)
    elif data and data[0] >> 4 == 4:
        result = anonymise_ip(data, 0, mapper, False)
    else:
        raise Refused("the data starts neither with airD nor with an Ethernet frame or an IPv4 header")
    for table in (mapper.tokens, mapper.macs):
        for original, placeholder in table.items():
            if original != placeholder and original in result:
                raise Refused("internal check failed: an original token or MAC address is still in the output")
    return result


def parse_text(text):
    expectations = []
    data = bytearray()
    for number, line in enumerate(text.splitlines(), 1):
        if line.startswith("@"):
            key, _, value = line[1:].partition(" ")
            expectations.append((key, value))
            continue
        for group in line.split("#", 1)[0].split():
            if len(group) % 2 or not HEX_GROUP.fullmatch(group):
                raise Refused("line %d is not hexadecimal bytes" % number)
            data += bytes.fromhex(group)
    if not data:
        raise Refused("no bytes found")
    return expectations, bytes(data)


def convert_expectations(expectations, mapper):
    originals = {original.hex(): placeholder.hex() for original, placeholder in mapper.tokens.items()}
    out = []
    for key, value in expectations:
        if key == "note":
            mapper.dropped_notes += 1
            continue
        if key not in KNOWN_KEYS:
            raise Refused("an @%s line is not one the tool knows, so it is not copied" % key)
        if key == "token":
            if value.lower() not in originals:
                raise Refused("the @token line does not match the token of the datagram")
            value = originals[value.lower()]
        elif key == "deviceName":
            if value != "":
                if value not in mapper.sanitised:
                    raise Refused("the @deviceName line does not match the device name of the datagram")
                value = mapper.sanitised[value]
        elif key in ("connectionType", "softwareName", "softwareVersion"):
            value = mask_text(value)
        out.append((key, value))
    return out


def render(expectations, data, label):
    lines = ["# anonymised with scripts/stagelinq_anonymise.py: token, device name, MAC and IP addresses replaced, all lengths kept"]
    if label:
        lines.append("# captured: " + label)
    lines += ["@%s %s" % pair for pair in expectations]
    for index in range(0, len(data), 16):
        lines.append(" ".join("%02x" % value for value in data[index:index + 16]))
    return "\n".join(lines) + "\n"


def anonymise_text(text, mapper, label=""):
    expectations, data = parse_text(text)
    result = anonymise_datagram(data, mapper)
    return render(convert_expectations(expectations, mapper), result, label)


def main(argv=None):
    parser = argparse.ArgumentParser(prog="stagelinq_anonymise.py", description="Replace token, device name, MAC and IP addresses in a StageLinq announcement given as hexadecimal text; all lengths stay.")
    parser.add_argument("inputs", nargs="+")
    parser.add_argument("-o", "--output")
    parser.add_argument("--out-dir")
    parser.add_argument("--first-index", type=int, default=1)
    parser.add_argument("--label", default="")
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args(argv)
    if (args.output is None) == (args.out_dir is None) or (args.output is not None and len(args.inputs) != 1):
        print("give -o with exactly one input, or --out-dir with one or more inputs", file=sys.stderr)
        return 1
    if args.first_index < 1:
        print("--first-index must be 1 or more", file=sys.stderr)
        return 1
    mapper = Mapper(args.first_index)
    outputs = []
    for path in args.inputs:
        target = args.output if args.output is not None else os.path.join(args.out_dir, os.path.basename(path))
        if os.path.realpath(target) == os.path.realpath(path):
            print("refused: %s would be overwritten by its own output" % path, file=sys.stderr)
            return 2
        if os.path.exists(target) and not args.force:
            print("refused: %s exists, use --force to replace it" % target, file=sys.stderr)
            return 2
        try:
            with open(path, "r", encoding="utf-8") as handle:
                text = handle.read()
        except (OSError, UnicodeDecodeError) as error:
            print("cannot read %s: %s" % (path, error), file=sys.stderr)
            return 1
        try:
            outputs.append((target, anonymise_text(text, mapper, args.label)))
        except Refused as error:
            print("refused: %s: %s; nothing was written" % (path, error), file=sys.stderr)
            return 2
    if args.out_dir is not None:
        os.makedirs(args.out_dir, exist_ok=True)
    for target, text in outputs:
        with open(target, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)
    print("%d file(s) written: %d token(s), %d device name(s), %d MAC and %d IP address(es) replaced, %d address-like text(s) in software strings masked, %d note line(s) dropped"
          % (len(outputs), len(mapper.tokens), len(mapper.names), len(mapper.macs), len(mapper.ips), mapper.masked, mapper.dropped_notes))
    if mapper.trailing:
        print("warning: %d byte(s) after the service port were kept as they are; look at them before you commit the file" % mapper.trailing, file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
