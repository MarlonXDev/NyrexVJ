import os
import subprocess
import sys
import tempfile

SIZE = "128x72"
RATE = 25
SOURCE = ["-f", "lavfi", "-i", "testsrc2=size=%s:rate=%d:duration=1" % (SIZE, RATE), "-pix_fmt", "yuv420p10le"]
MASTERING = "master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,50):max-cll=900,300"


class Bits:
    def __init__(self):
        self.value = 0
        self.count = 0

    def put(self, value, width):
        if value < 0 or value >= (1 << width):
            raise ValueError("value does not fit")
        self.value = (self.value << width) | value
        self.count += width

    def bytes(self):
        pad = (-self.count) % 8
        return (self.value << pad).to_bytes((self.count + pad) // 8, "big")


def hdr10plus_payload():
    bits = Bits()
    bits.put(1, 2)
    bits.put(400, 27)
    bits.put(0, 1)
    for value in (52000, 41000, 36000):
        bits.put(value, 17)
    bits.put(21000, 17)
    percentiles = ((1, 150), (50, 9000), (99, 43000))
    bits.put(len(percentiles), 4)
    for percentage, percentile in percentiles:
        bits.put(percentage, 7)
        bits.put(percentile, 17)
    bits.put(0, 10)
    bits.put(0, 1)
    bits.put(0, 1)
    bits.put(0, 1)
    return bytes([0xB5, 0x00, 0x3C, 0x00, 0x01, 0x04, 0x01]) + bits.bytes()


def escape(payload):
    out = bytearray()
    zeros = 0
    for byte in payload:
        if zeros >= 2 and byte <= 3:
            out.append(3)
            zeros = 0
        out.append(byte)
        zeros = zeros + 1 if byte == 0 else 0
    return bytes(out)


def sei_unit():
    payload = hdr10plus_payload()
    body = bytes([4, len(payload)]) + payload + bytes([0x80])
    return b"\x00\x00\x00\x01" + bytes([0x4E, 0x01]) + escape(body)


def split_units(stream):
    starts = []
    index = 0
    while True:
        found = stream.find(b"\x00\x00\x01", index)
        if found < 0:
            break
        starts.append(found)
        index = found + 3
    units = []
    for number, start in enumerate(starts):
        end = starts[number + 1] if number + 1 < len(starts) else len(stream)
        begin = start - 1 if start > 0 and stream[start - 1] == 0 else start
        chunk = stream[begin:end]
        if number + 1 < len(starts):
            while chunk.endswith(b"\x00"):
                chunk = chunk[:-1]
        units.append(chunk)
    return units


def unit_type(unit):
    offset = 4 if unit.startswith(b"\x00\x00\x00\x01") else 3
    return (unit[offset] >> 1) & 0x3F, unit[offset + 2] >> 7


def inject(stream):
    units = split_units(stream)
    sei = sei_unit()
    out = bytearray()
    inserted = 0
    for unit in units:
        kind, first_slice = unit_type(unit)
        if kind < 32 and first_slice:
            out += sei
            inserted += 1
        out += unit
    return bytes(out), inserted


def run(arguments):
    subprocess.run(arguments, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def encode(path, params):
    run(["ffmpeg", "-y", "-loglevel", "error"] + SOURCE + ["-c:v", "libx265", "-x265-params", params + ":repeat-headers=1:log-level=error", "-tag:v", "hvc1", path])


def main(folder):
    os.makedirs(folder, exist_ok=True)
    encode(os.path.join(folder, "test_color_sdr2020.mp4"), "colorprim=bt2020:transfer=bt2020-10:colormatrix=bt2020nc:range=limited")
    encode(os.path.join(folder, "test_color_odd.mp4"), "colorprim=film:transfer=smpte428:colormatrix=smpte240m:range=limited")
    with tempfile.TemporaryDirectory() as scratch:
        raw = os.path.join(scratch, "plain.hevc")
        run(["ffmpeg", "-y", "-loglevel", "error"] + SOURCE + ["-c:v", "libx265", "-x265-params", "colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:range=limited:bframes=0:" + MASTERING + ":repeat-headers=1:log-level=error", "-f", "hevc", raw])
        with open(raw, "rb") as handle:
            data, inserted = inject(handle.read())
        injected = os.path.join(scratch, "injected.hevc")
        with open(injected, "wb") as handle:
            handle.write(data)
        run(["ffmpeg", "-y", "-loglevel", "error", "-f", "hevc", "-framerate", str(RATE), "-i", injected, "-c", "copy", "-tag:v", "hvc1", os.path.join(folder, "test_hdr10plus_synthetic.mp4")])
    print("wrote 3 clips, %d HDR10+ messages inserted" % inserted)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "tests/data")
