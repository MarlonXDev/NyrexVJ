import contextlib
import io
import json
import os
import random
import re
import shlex
import signal
import stat
import struct
import sys
import tempfile
import time
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import smoke_run as s
import test_release_gate as gate_tests

STUB = '''import json
import os
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, "modes.json"), encoding="utf-8") as handle:
    MODES = json.load(handle)
ARGS = sys.argv[1:]
DATA = os.environ["NYREXVJ_DATA_DIR"]
os.makedirs(DATA, exist_ok=True)
LOG = open(os.path.join(DATA, "nyrexvj.log"), "w", encoding="utf-8", newline=MODES.get("log_newline"))
CRASH = os.path.join(DATA, "recovery", "crash-report.txt")


def say(text):
    LOG.write("[   0.100] " + text + "\\n")
    LOG.flush()


def value(option):
    return ARGS[ARGS.index(option) + 1]


def die():
    LOG.close()
    if os.name == "nt":
        os._exit(-1073741819)
    os.kill(os.getpid(), signal.SIGSEGV)
    time.sleep(10)
    os._exit(1)


def crash(with_report=True):
    if with_report:
        os.makedirs(os.path.dirname(CRASH), exist_ok=True)
        with open(CRASH, "w", encoding="utf-8", newline=MODES.get("log_newline")) as handle:
            handle.write("NyrexVJ 0.0.0-stub\\nreason: invalid memory access (SIGSEGV)\\ncode: 11\\ntime: 1\\n")
    die()


def hang():
    child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(600)"])
    with open(os.path.join(DATA, "child.pid"), "w", encoding="utf-8") as handle:
        handle.write(str(child.pid))
    time.sleep(600)


def copy(name, target):
    shutil.copy(os.path.join(HERE, name), target)


say("NyrexVJ 0.0.0-stub")
say("OpenGL 4.5 (Core Profile) Mesa stub")
say("Renderer " + MODES.get("renderer", "llvmpipe (stub)"))

if "--check-shaders" in ARGS:
    stage = "check-shaders"
elif "--soak" in ARGS:
    stage = "soak"
elif "--crash-test" in ARGS:
    stage = "crash-control"
else:
    stage = "frames-screenshot"
mode = MODES.get(stage, "ok")
if stage == "frames-screenshot" and os.path.exists(CRASH):
    mode = MODES.get("recovery", mode)

if mode == "nocontext":
    say("GLFW error 65543: stub has no display")
    say("Could not create a window with an OpenGL 3.3 core context")
    sys.exit(1)
if mode == "crash":
    if stage == "soak":
        copy("soak_unfinished.json", value("--bench-out"))
    crash()
if mode == "hang":
    hang()
if mode == "fail":
    say("stub failure")
    sys.exit(int(MODES.get("fail_code", 1)))

if stage == "check-shaders":
    if mode == "shader-failures":
        say("Shader failures: 2")
        sys.exit(1)
    if mode == "ok":
        say("All shaders compiled")
    sys.exit(0)

if stage == "soak":
    target = value("--bench-out")
    if mode == "ok":
        copy("soak.json", target)
    elif mode == "unfinished":
        copy("soak_unfinished.json", target)
    elif mode == "truncated":
        with open(os.path.join(HERE, "soak.json"), encoding="utf-8") as handle:
            text = handle.read()
        with open(target, "w", encoding="utf-8") as handle:
            handle.write(text[: len(text) // 3])
    elif mode == "garbage":
        with open(target, "w", encoding="utf-8") as handle:
            handle.write("this is not json")
    elif mode == "list":
        with open(target, "w", encoding="utf-8") as handle:
            handle.write("[1, 2]")
    elif mode == "failed-run":
        copy("soak.json", target)
        sys.exit(2)
    sys.exit(0)

if stage == "crash-control":
    if mode == "ok":
        crash()
    if mode == "crash-without-report":
        crash(False)
    sys.exit(0)

target = value("--screenshot")
if mode == "ok":
    copy("shot.png", target)
    say("Screenshot saved to " + target)
elif mode == "black":
    copy("black.png", target)
    say("Screenshot saved to " + target)
elif mode == "corrupt":
    with open(target, "wb") as handle:
        handle.write(b"garbage that is not a picture")
elif mode == "empty":
    open(target, "wb").close()
elif mode == "failed-screenshot":
    say("Screenshot failed")
    sys.exit(1)
sys.exit(0)
'''


PNG = s.PNG_SIGNATURE


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)


def reference_paeth(left, up, corner):
    p = left + up - corner
    pa = abs(p - left)
    pb = abs(p - up)
    pc = abs(p - corner)
    if pa <= pb and pa <= pc:
        return left
    if pb <= pc:
        return up
    return corner


def encode_png(width, height, color_type, depth, pixels, filters=(0,), palette=b"", interlace=0, header_depth=None):
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color_type]
    bpp = channels * depth // 8
    stride = width * bpp
    body = bytearray()
    previous = bytes(stride)
    for y in range(height):
        row = bytes(pixels[y * stride:(y + 1) * stride])
        kind = filters[y % len(filters)]
        out = bytearray(stride)
        for i in range(stride):
            left = row[i - bpp] if i >= bpp else 0
            up = previous[i]
            corner = previous[i - bpp] if i >= bpp else 0
            prediction = [0, left, up, (left + up) >> 1, reference_paeth(left, up, corner)][kind]
            out[i] = (row[i] - prediction) & 255
        body.append(kind)
        body += out
        previous = row
    header = struct.pack(">IIBBBBB", width, height, header_depth or depth, color_type, 0, 0, interlace)
    data = PNG + chunk(b"IHDR", header)
    if palette:
        data += chunk(b"PLTE", palette)
    return data + chunk(b"IDAT", zlib.compress(bytes(body))) + chunk(b"IEND", b"")


def flat_png(width, height, value, lit=0):
    pixels = bytearray([value] * (width * height * 3))
    for i in range(lit):
        pixels[i * 3:i * 3 + 3] = b"\xff\xff\xff"
    return encode_png(width, height, 2, 8, pixels)


def gradient_png(width=64, height=48):
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            pixels += bytes([20 + x * 2 % 200, 30 + y * 3 % 150, 60])
    return encode_png(width, height, 2, 8, pixels, filters=(0, 1, 2, 3, 4))


def make_stub(directory, modes, shot=None, black=None):
    os.makedirs(directory, exist_ok=True)
    with open(os.path.join(directory, "stub.py"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write(STUB)
    with open(os.path.join(directory, "modes.json"), "w", encoding="utf-8") as handle:
        json.dump(modes, handle)
    soak = gate_tests.report("software-gl", seconds=10.0, fps=60)
    with open(os.path.join(directory, "soak.json"), "w", encoding="utf-8") as handle:
        json.dump(soak, handle)
    soak["finished"] = False
    with open(os.path.join(directory, "soak_unfinished.json"), "w", encoding="utf-8") as handle:
        json.dump(soak, handle)
    with open(os.path.join(directory, "shot.png"), "wb") as handle:
        handle.write(shot or gradient_png())
    with open(os.path.join(directory, "black.png"), "wb") as handle:
        handle.write(black or flat_png(64, 48, 0))
    if os.name == "nt":
        launcher = os.path.join(directory, "NyrexVJ.cmd")
        with open(launcher, "w", encoding="ascii", newline="\r\n") as handle:
            handle.write('@"%s" "%s" %%*\n' % (sys.executable, os.path.join(directory, "stub.py")))
    else:
        launcher = os.path.join(directory, "NyrexVJ")
        with open(launcher, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("#!/bin/sh\nexec %s %s \"$@\"\n" % (shlex.quote(sys.executable), shlex.quote(os.path.join(directory, "stub.py"))))
        os.chmod(launcher, os.stat(launcher).st_mode | stat.S_IXUSR)
    return launcher


class Png(unittest.TestCase):
    def test_every_filter_type_gives_the_original_pixels(self):
        generator = random.Random(5)
        for color_type, depth in ((2, 8), (6, 8), (0, 8), (4, 8), (2, 16), (0, 16)):
            channels = {0: 1, 2: 3, 4: 2, 6: 4}[color_type]
            stride = 7 * channels * depth // 8
            pixels = bytes(generator.randrange(256) for _ in range(stride * 9))
            for kind in range(5):
                data = encode_png(7, 9, color_type, depth, pixels, filters=(kind,))
                image = s.decode_png(data)
                self.assertEqual(b"".join(bytes(row) for row in image["rows"]), pixels, (color_type, depth, kind))
            mixed = s.decode_png(encode_png(7, 9, color_type, depth, pixels, filters=(4, 3, 2, 1, 0)))
            self.assertEqual(b"".join(bytes(row) for row in mixed["rows"]), pixels)

    def test_a_palette_picture_is_read(self):
        palette = bytes([0, 0, 0, 255, 255, 255, 200, 100, 50])
        pixels = bytes([0, 1, 2, 1] * 4)
        stats = s.image_stats(s.decode_png(encode_png(4, 4, 3, 8, pixels, palette=palette)))
        self.assertEqual(stats["max_luma"], 255)
        self.assertGreater(stats["mean_luma"], 100)
        self.assertFalse(stats["black"])

    def test_brightness_of_known_pictures(self):
        grey = s.image_stats(s.decode_png(flat_png(10, 10, 100)))
        self.assertEqual(grey["mean_luma"], 100.0)
        self.assertEqual(grey["lit_fraction"], 1.0)
        gray16 = s.image_stats(s.decode_png(encode_png(4, 4, 0, 16, bytes([200, 7] * 16))))
        self.assertEqual(gray16["mean_luma"], 200.0)
        alpha = s.image_stats(s.decode_png(encode_png(4, 4, 6, 8, bytes([40, 40, 40, 0] * 16))))
        self.assertEqual(alpha["mean_luma"], 40.0)

    def test_black_needs_a_dark_mean_and_almost_no_lit_pixels(self):
        self.assertTrue(s.image_stats(s.decode_png(flat_png(100, 100, 0)))["black"])
        self.assertTrue(s.image_stats(s.decode_png(flat_png(100, 100, 1)))["black"])
        self.assertTrue(s.image_stats(s.decode_png(flat_png(100, 100, 0, lit=5)))["black"])
        self.assertFalse(s.image_stats(s.decode_png(flat_png(100, 100, 0, lit=20)))["black"])
        self.assertFalse(s.image_stats(s.decode_png(flat_png(100, 100, 30)))["black"])
        self.assertFalse(s.image_stats(s.decode_png(gradient_png()))["black"])

    def test_damaged_pictures_are_refused_with_a_reason(self):
        good = flat_png(20, 20, 50)
        cases = {
            "not a PNG": b"GIF89a" + good[6:],
            "cut off": good[: len(good) // 2],
            "no end chunk": good[:-12],
            "damaged": good[:40] + bytes([good[40] ^ 255]) + good[41:],
            "empty": b"",
        }
        for name, data in cases.items():
            with self.assertRaises(s.PngError, msg=name):
                s.decode_png(data)
        with self.assertRaises(s.PngError):
            s.decode_png(encode_png(4, 4, 2, 8, bytes(48), interlace=1))
        with self.assertRaises(s.PngError):
            s.decode_png(encode_png(4, 4, 0, 8, bytes(16), header_depth=4))
        with self.assertRaises(s.PngError):
            s.decode_png(encode_png(0, 4, 2, 8, b""))

    def test_a_picture_with_too_little_data_is_refused(self):
        header = struct.pack(">IIBBBBB", 10, 10, 8, 2, 0, 0, 0)
        short = PNG + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(50))) + chunk(b"IEND", b"")
        with self.assertRaises(s.PngError):
            s.decode_png(short)
        long = PNG + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(5000))) + chunk(b"IEND", b"")
        with self.assertRaises(s.PngError):
            s.decode_png(long)


class Helpers(unittest.TestCase):
    def test_renderer_classes_follow_the_program(self):
        self.assertEqual(s.classify_renderer("llvmpipe (LLVM 20.1.2, 256 bits)"), "software-gl")
        self.assertEqual(s.classify_renderer("Microsoft Basic Render Driver"), "software-gl")
        self.assertEqual(s.classify_renderer("virgl (stub)"), "virtual-gpu")
        self.assertEqual(s.classify_renderer("NVIDIA GeForce RTX 4080/PCIe/SSE2"), "gpu-reported")

    def test_the_renderer_is_read_from_the_log(self):
        text = "[   0.001] NyrexVJ 1.0\n[   0.286] Renderer llvmpipe (LLVM 20.1.2, 256 bits)\n"
        self.assertEqual(s.renderer_from_log(text), "llvmpipe (LLVM 20.1.2, 256 bits)")
        self.assertEqual(s.renderer_from_log(""), "")
        self.assertEqual(s.renderer_from_log(None), "")

    def test_exits_are_described(self):
        self.assertEqual(s.describe_exit(0), "exit code 0")
        self.assertEqual(s.describe_exit(None), "no exit code")
        if os.name != "nt":
            self.assertEqual(s.describe_exit(-11), "killed by SIGSEGV")
            self.assertTrue(s.is_abnormal_exit(-11))
        self.assertFalse(s.is_abnormal_exit(1))
        self.assertFalse(s.is_abnormal_exit(None))

    def test_a_windows_exception_code_is_a_crash_whichever_way_it_is_reported(self):
        for code in (3221225477, -1073741819, 0xC0000409, 0xC000001D, 3):
            self.assertTrue(s.is_abnormal_exit(code, windows=True), code)
        for code in (0, 1, 2, 255, 0x40010005):
            self.assertFalse(s.is_abnormal_exit(code, windows=True), code)
        self.assertEqual(s.describe_exit(3221225477, windows=True), "exit code 0xC0000005")
        self.assertEqual(s.describe_exit(-1073741819, windows=True), "exit code 0xC0000005")
        self.assertEqual(s.describe_exit(1, windows=True), "exit code 1")
        self.assertEqual(s.describe_exit(3, windows=False), "exit code 3")
        self.assertIn("signal", s.describe_exit(3, windows=True))
        self.assertFalse(s.is_abnormal_exit(3, windows=False))
        self.assertTrue(s.is_abnormal_exit(-11, windows=False))
        self.assertFalse(s.is_abnormal_exit(3221225477, windows=False))
        self.assertEqual(s.describe_exit(-11, windows=False), "killed by SIGSEGV")

    def test_the_crash_exit_code_of_the_stand_in_fits_a_c_int(self):
        found = re.findall(r"os\._exit\((-?\d+)\)", STUB)
        self.assertEqual(len(found), 2)
        for text in found:
            self.assertTrue(-2 ** 31 <= int(text) < 2 ** 31, text)
        self.assertIn(0xC0000005, [int(text) & 0xFFFFFFFF for text in found])

    def test_text_with_windows_line_endings_is_read_without_the_carriage_return(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "nyrexvj.log")
            with open(path, "wb") as handle:
                handle.write(b"[   0.1] Renderer llvmpipe (x)\r\n[   0.2] GLFW error 65543: no display\r\n")
            text = s.read_text(path)
        self.assertNotIn("\r", text)
        self.assertEqual(s.renderer_from_log(text), "llvmpipe (x)")
        self.assertEqual(re.findall(r"GLFW error [^\r\n]*", "GLFW error 1: a\r\nGLFW error 2: b\r"), ["GLFW error 1: a", "GLFW error 2: b"])


class Runs(unittest.TestCase):
    def run_smoke(self, modes, *extra, shot=None, black=None):
        with tempfile.TemporaryDirectory() as directory:
            stub = make_stub(os.path.join(directory, "stub"), modes, shot, black)
            out = os.path.join(directory, "report.json")
            work = os.path.join(directory, "work")
            summary = os.path.join(directory, "summary.md")
            arguments = ["--binary", stub, "--out", out, "--work", work, "--summary", summary, "--soak-seconds", "5", "--frames", "3", "--shaders-timeout", "30", "--soak-timeout", "30", "--frames-timeout", "30", "--crash-timeout", "30"] + list(extra)
            buffer = io.StringIO()
            with contextlib.redirect_stdout(buffer):
                code = s.main(arguments)
            with open(out, encoding="utf-8") as handle:
                report = json.load(handle)
            with open(summary, encoding="utf-8") as handle:
                text = handle.read()
            children = []
            for stage in report["stages"]:
                path = os.path.join(stage["data_dir"], "child.pid") if "data_dir" in stage else ""
                if path and os.path.exists(path):
                    with open(path, encoding="utf-8") as handle:
                        children.append(int(handle.read()))
            return code, report, buffer.getvalue(), text, children

    def stage(self, report, name):
        return next(item for item in report["stages"] if item["name"] == name)

    def test_a_clean_run_passes_and_names_what_it_proved(self):
        code, report, output, summary, _ = self.run_smoke({})
        self.assertEqual(code, 0, output)
        self.assertEqual(report["schema"], "nyrexvj-smoke-report")
        self.assertEqual(report["schema_version"], 1)
        self.assertTrue(report["finished"])
        self.assertTrue(report["passed"])
        self.assertEqual(report["status"], "passed")
        self.assertEqual(report["exit_codes"], {"check-shaders": 0, "soak": 0, "frames-screenshot": 0})
        self.assertFalse(report["timed_out"])
        self.assertFalse(report["crash_report"])
        self.assertFalse(report["black_frame"])
        self.assertFalse(report["no_context"])
        self.assertEqual(report["renderer_class"], "software-gl")
        self.assertEqual(report["renderer_class_source"], "soak-report")
        self.assertTrue(report["gates"]["passed"])
        self.assertEqual(report["gates"]["profile"], "smoke")
        self.assertIn("G-EXIT", [item["gate"] for item in report["gates"]["results"]])
        self.assertGreaterEqual(report["duration_seconds"], 0.0)
        self.assertEqual(report["problems"], [])
        self.assertTrue(report["screenshot"]["found"])
        self.assertFalse(report["screenshot"]["black"])
        self.assertEqual([item["passed"] for item in report["stages"]], [True, True, True])
        self.assertIn("Software OpenGL only", summary)
        self.assertIn("| soak | passed |", summary)

    def test_a_crash_in_the_soak_fails_with_the_crash_report(self):
        code, report, output, _, _ = self.run_smoke({"soak": "crash"})
        self.assertEqual(code, 1)
        self.assertEqual(report["status"], "failed")
        self.assertTrue(report["crash_report"])
        soak = self.stage(report, "soak")
        self.assertTrue(soak["abnormal_exit"])
        self.assertEqual(soak["crash_report"]["code"], "11")
        self.assertIn("invalid memory access", soak["crash_report"]["reason"])
        self.assertNotEqual(report["exit_codes"]["soak"], 0)
        failed = [item["gate"] for item in report["gates"]["results"] if item["status"] == "fail"]
        self.assertIn("G-EXIT", failed)
        self.assertIn("G-FINISHED", failed)
        self.assertFalse(report["gates"]["passed"])
        self.assertTrue(self.stage(report, "frames-screenshot")["passed"])

    def test_a_crash_while_drawing_the_frames_fails(self):
        code, report, _, _, _ = self.run_smoke({"frames-screenshot": "crash"})
        self.assertEqual(code, 1)
        self.assertTrue(report["crash_report"])
        self.assertFalse(self.stage(report, "frames-screenshot")["passed"])
        self.assertTrue(self.stage(report, "soak")["passed"])

    def test_a_hang_is_killed_with_its_children_and_reported(self):
        started = time.monotonic()
        code, report, _, _, children = self.run_smoke({"soak": "hang"}, "--soak-timeout", "3")
        self.assertLess(time.monotonic() - started, 60.0)
        self.assertEqual(code, 1)
        self.assertTrue(report["timed_out"])
        soak = self.stage(report, "soak")
        self.assertTrue(soak["timed_out"])
        self.assertIsNone(soak["exit_code"])
        self.assertIn("no end after 3", " ".join(soak["problems"]))
        self.assertFalse(report["gates"]["passed"])
        self.assertTrue(self.stage(report, "frames-screenshot")["passed"])
        if os.name != "nt":
            self.assertEqual(len(children), 1)
            deadline = time.monotonic() + 10.0
            alive = True
            while alive and time.monotonic() < deadline:
                try:
                    os.kill(children[0], 0)
                    time.sleep(0.1)
                except ProcessLookupError:
                    alive = False
            self.assertFalse(alive, "the child process of the hanging program was left running")

    def test_a_hang_in_the_shader_check_is_killed_too(self):
        code, report, _, _, _ = self.run_smoke({"check-shaders": "hang"}, "--shaders-timeout", "2")
        self.assertEqual(code, 1)
        self.assertTrue(self.stage(report, "check-shaders")["timed_out"])
        self.assertTrue(report["timed_out"])

    def test_a_black_picture_fails_unless_it_is_allowed(self):
        code, report, _, _, _ = self.run_smoke({"frames-screenshot": "black"})
        self.assertEqual(code, 1)
        self.assertTrue(report["black_frame"])
        self.assertTrue(report["screenshot"]["black"])
        self.assertIn("black", " ".join(self.stage(report, "frames-screenshot")["problems"]))
        code, report, _, _, _ = self.run_smoke({"frames-screenshot": "black"}, "--allow-black")
        self.assertEqual(code, 0)
        self.assertTrue(report["passed"])
        self.assertTrue(report["black_frame"])
        self.assertTrue(report["screenshot"]["black_allowed"])

    def test_a_missing_empty_or_damaged_picture_fails(self):
        for mode, text in (("no-picture", "no screenshot"), ("empty", "empty"), ("corrupt", "cannot be read"), ("failed-screenshot", "screenshot failed")):
            code, report, _, _, _ = self.run_smoke({"frames-screenshot": mode})
            self.assertEqual(code, 1, mode)
            self.assertIn(text, " ".join(self.stage(report, "frames-screenshot")["problems"]), mode)
            self.assertIsNone(report["black_frame"], mode)

    def test_no_context_is_its_own_result_and_skips_the_rest(self):
        code, report, _, summary, _ = self.run_smoke({"check-shaders": "nocontext"})
        self.assertEqual(code, 3)
        self.assertEqual(report["status"], "no-context")
        self.assertFalse(report["passed"])
        self.assertTrue(report["no_context"])
        self.assertTrue(report["finished"])
        self.assertEqual([item.get("skipped", False) for item in report["stages"]], [False, True, True])
        self.assertEqual(self.stage(report, "check-shaders")["glfw_errors"], ["GLFW error 65543: stub has no display"])
        self.assertIn("No OpenGL 3.3 core context", summary)
        self.assertIsNone(report["gates"])

    def test_a_log_with_windows_line_endings_gives_the_same_verdicts(self):
        code, report, _, summary, _ = self.run_smoke({"check-shaders": "nocontext", "log_newline": "\r\n"})
        self.assertEqual(code, 3)
        self.assertEqual(self.stage(report, "check-shaders")["glfw_errors"], ["GLFW error 65543: stub has no display"])
        code, report, output, _, _ = self.run_smoke({"log_newline": "\r\n"}, "--crash-control")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.stage(report, "check-shaders")["renderer"], "llvmpipe (stub)")
        control = self.stage(report, "crash-control")
        self.assertEqual(control["crash_report"]["code"], "11")
        self.assertEqual(control["crash_report"]["reason"], "invalid memory access (SIGSEGV)")
        self.assertNotIn("\r", control["crash_report"]["text"])
        self.assertEqual(report["crash_control"], {"crash_detected": True, "recovered": True})

    def test_shader_failures_fail_the_first_stage(self):
        code, report, _, _, _ = self.run_smoke({"check-shaders": "shader-failures"})
        self.assertEqual(code, 1)
        stage = self.stage(report, "check-shaders")
        self.assertTrue(stage["shader_failures"])
        self.assertEqual(stage["exit_code"], 1)
        self.assertTrue(self.stage(report, "soak")["passed"])

    def test_a_clean_exit_without_the_shader_message_fails(self):
        code, report, _, _, _ = self.run_smoke({"check-shaders": "silent"})
        self.assertEqual(code, 1)
        self.assertIn("all shaders compiled", " ".join(self.stage(report, "check-shaders")["problems"]))

    def test_a_cut_off_report_file_fails_and_says_so(self):
        code, report, _, _, _ = self.run_smoke({"soak": "truncated"})
        self.assertEqual(code, 1)
        problems = " ".join(self.stage(report, "soak")["problems"])
        self.assertIn("cut off or not valid JSON", problems)
        self.assertFalse(report["gates"]["passed"])
        self.assertEqual(report["gates"]["results"], [])

    def test_a_missing_garbage_or_wrong_report_fails(self):
        for mode, text in (("no-report", "no soak report"), ("garbage", "not valid JSON"), ("list", "not a JSON object")):
            code, report, _, _, _ = self.run_smoke({"soak": mode})
            self.assertEqual(code, 1, mode)
            self.assertIn(text, " ".join(self.stage(report, "soak")["problems"]), mode)

    def test_a_report_that_was_never_finished_fails_the_gate(self):
        code, report, _, _, _ = self.run_smoke({"soak": "unfinished"})
        self.assertEqual(code, 1)
        failed = [item["gate"] for item in report["gates"]["results"] if item["status"] == "fail"]
        self.assertEqual(failed, ["G-FINISHED"])

    def test_a_failed_soak_run_fails_even_with_a_good_report(self):
        code, report, _, _, _ = self.run_smoke({"soak": "failed-run"})
        self.assertEqual(code, 1)
        failed = [item["gate"] for item in report["gates"]["results"] if item["status"] == "fail"]
        self.assertEqual(failed, ["G-EXIT"])

    def test_a_real_renderer_is_named_but_still_needs_a_person(self):
        with tempfile.TemporaryDirectory() as directory:
            stub = make_stub(os.path.join(directory, "stub"), {"renderer": "NVIDIA GeForce RTX 4080/PCIe/SSE2"})
            gate = gate_tests.report("gpu-reported", seconds=10.0, fps=60)
            with open(os.path.join(directory, "stub", "soak.json"), "w", encoding="utf-8") as handle:
                json.dump(gate, handle)
            out = os.path.join(directory, "report.json")
            summary = os.path.join(directory, "summary.md")
            with contextlib.redirect_stdout(io.StringIO()):
                code = s.main(["--binary", stub, "--out", out, "--work", os.path.join(directory, "work"), "--summary", summary, "--soak-seconds", "5", "--frames", "3"])
            with open(out, encoding="utf-8") as handle:
                report = json.load(handle)
            with open(summary, encoding="utf-8") as handle:
                text = handle.read()
        self.assertEqual(code, 0)
        self.assertEqual(report["renderer_class"], "gpu-reported")
        self.assertIn("Hardware evidence still needs a recorded manual test", text)

    def test_the_renderer_class_falls_back_to_the_log(self):
        code, report, _, _, _ = self.run_smoke({"soak": "no-report"})
        self.assertEqual(code, 1)
        self.assertEqual(report["renderer_class"], "software-gl")
        self.assertEqual(report["renderer_class_source"], "log")
        self.assertEqual(report["renderer"], "llvmpipe (stub)")

    def test_the_crash_control_sees_the_crash_and_the_recovery(self):
        code, report, output, _, _ = self.run_smoke({}, "--crash-control")
        self.assertEqual(code, 0, output)
        self.assertEqual(report["crash_control"], {"crash_detected": True, "recovered": True})
        self.assertFalse(report["crash_report"])
        control = self.stage(report, "crash-control")
        self.assertTrue(control["abnormal_exit"])
        self.assertEqual(control["crash_report"]["code"], "11")
        self.assertEqual([item["name"] for item in report["stages"]], ["check-shaders", "soak", "frames-screenshot", "crash-control", "crash-recovery"])
        self.assertEqual(report["exit_codes"]["crash-recovery"], 0)

    def test_the_crash_control_fails_when_nothing_crashes_or_nothing_is_written(self):
        code, report, _, _, _ = self.run_smoke({"crash-control": "no-crash"}, "--crash-control")
        self.assertEqual(code, 1)
        self.assertFalse(report["crash_control"]["crash_detected"])
        problems = " ".join(self.stage(report, "crash-control")["problems"])
        self.assertIn("did not end the program abnormally", problems)
        self.assertIn("left no crash report", problems)
        if os.name != "nt":
            code, report, _, _, _ = self.run_smoke({"crash-control": "crash-without-report"}, "--crash-control")
            self.assertEqual(code, 1)
            self.assertEqual(self.stage(report, "crash-control")["problems"], ["--crash-test left no crash report"])

    def test_the_crash_control_fails_when_the_second_start_does_not_work(self):
        code, report, _, _, _ = self.run_smoke({"recovery": "black"}, "--crash-control")
        self.assertEqual(code, 1)
        self.assertEqual(report["crash_control"], {"crash_detected": True, "recovered": False})
        self.assertTrue(report["black_frame"])
        code, report, _, _, _ = self.run_smoke({"recovery": "crash"}, "--crash-control")
        self.assertEqual(code, 1)
        self.assertFalse(self.stage(report, "crash-recovery")["passed"])

    def test_a_missing_program_is_a_usage_error(self):
        with tempfile.TemporaryDirectory() as directory:
            with contextlib.redirect_stdout(io.StringIO()):
                code = s.main(["--binary", os.path.join(directory, "missing"), "--out", os.path.join(directory, "r.json")])
            self.assertEqual(code, 2)
            self.assertFalse(os.path.exists(os.path.join(directory, "r.json")))

    def test_bad_options_are_refused(self):
        for arguments in (["--soak-seconds", "4"], ["--soak-seconds", "99999"], ["--frames", "0"], ["--shaders-timeout", "0"]):
            with self.assertRaises(SystemExit) as caught:
                with contextlib.redirect_stderr(io.StringIO()):
                    s.main(["--binary", "x"] + arguments)
            self.assertEqual(caught.exception.code, 2)

    def test_a_clean_run_in_a_temporary_folder_cleans_up_after_itself(self):
        with tempfile.TemporaryDirectory() as directory:
            stub = make_stub(os.path.join(directory, "stub"), {})
            out = os.path.join(directory, "report.json")
            created = []
            real = tempfile.mkdtemp

            def tracking(*args, **kwargs):
                path = real(*args, **kwargs)
                created.append(path)
                return path

            tempfile.mkdtemp = tracking
            try:
                with contextlib.redirect_stdout(io.StringIO()):
                    code = s.main(["--binary", stub, "--out", out, "--soak-seconds", "5", "--frames", "3"])
            finally:
                tempfile.mkdtemp = real
            self.assertEqual(code, 0)
            self.assertEqual(len(created), 1)
            self.assertFalse(os.path.exists(created[0]))
            self.assertTrue(os.path.exists(out))

    def test_the_report_is_written_before_the_run_ends(self):
        with tempfile.TemporaryDirectory() as directory:
            stub = make_stub(os.path.join(directory, "stub"), {"soak": "hang"})
            out = os.path.join(directory, "report.json")
            seen = []
            real = s.write_json

            def watching(path, value):
                real(path, value)
                seen.append((value["finished"], len(value["stages"])))

            s.write_json = watching
            try:
                with contextlib.redirect_stdout(io.StringIO()):
                    s.main(["--binary", stub, "--out", out, "--work", os.path.join(directory, "work"), "--soak-seconds", "5", "--frames", "3", "--soak-timeout", "2"])
            finally:
                s.write_json = real
            self.assertEqual(seen[0], (False, 0))
            self.assertIn((False, 1), seen)
            self.assertEqual(seen[-1], (True, 3))


if __name__ == "__main__":
    unittest.main()
