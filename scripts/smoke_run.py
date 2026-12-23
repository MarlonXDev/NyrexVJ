import argparse
import datetime
import importlib.util
import json
import os
import platform
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
GATES = os.path.join(ROOT, "tests", "hardware", "gates.json")
SCHEMA = "nyrexvj-smoke-report"
SCHEMA_VERSION = 1
COMMON = ["--fresh", "--no-update-check", "--no-welcome"]
NO_CONTEXT_MARKERS = ("Could not create a window", "GLFW initialisation failed")
SOFTWARE_MARKERS = ("llvmpipe", "softpipe", "swrast", "lavapipe", "software rasterizer", "basic render", "swiftshader", "gdi generic")
VIRTUAL_MARKERS = ("virgl", "vmware", "svga3d", "virtualbox", "vboxvideo", "parallels", "qxl", "microsoft hyper-v")
BLACK_MEAN_LUMA = 2.0
BLACK_LIT_FRACTION = 0.001
LIT_LEVEL = 16
MAX_PIXELS = 40000000
TAIL_CHARS = 1500
EXIT_PASSED = 0
EXIT_FAILED = 1
EXIT_USAGE = 2
EXIT_NO_CONTEXT = 3
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
DEPTHS = {0: (8, 16), 2: (8, 16), 3: (8,), 4: (8, 16), 6: (8, 16)}


class PngError(Exception):
    pass


def paeth(left, up, corner):
    estimate = left + up - corner
    near_left = abs(estimate - left)
    near_up = abs(estimate - up)
    near_corner = abs(estimate - corner)
    if near_left <= near_up and near_left <= near_corner:
        return left
    if near_up <= near_corner:
        return up
    return corner


def unfilter(raw, height, stride, bpp):
    rows = []
    previous = bytearray(stride)
    pos = 0
    for _ in range(height):
        kind = raw[pos]
        line = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += stride + 1
        if kind == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif kind == 2:
            for i in range(stride):
                line[i] = (line[i] + previous[i]) & 255
        elif kind == 3:
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + previous[i]) >> 1)) & 255
        elif kind == 4:
            for i in range(stride):
                if i >= bpp:
                    line[i] = (line[i] + paeth(line[i - bpp], previous[i], previous[i - bpp])) & 255
                else:
                    line[i] = (line[i] + previous[i]) & 255
        elif kind != 0:
            raise PngError("a row uses the unknown filter type %d" % kind)
        rows.append(line)
        previous = line
    return rows


def decode_png(data):
    if data[:8] != PNG_SIGNATURE:
        raise PngError("the file is not a PNG picture")
    pos = 8
    header = None
    palette = b""
    pieces = []
    ended = False
    while pos + 12 <= len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        end = pos + 8 + length
        if end + 4 > len(data):
            raise PngError("a chunk is cut off")
        body = data[pos + 8:end]
        if zlib.crc32(kind + body) & 0xFFFFFFFF != struct.unpack(">I", data[end:end + 4])[0]:
            raise PngError("a chunk is damaged (wrong checksum)")
        pos = end + 4
        if kind == b"IHDR":
            if length != 13:
                raise PngError("the header has the wrong size")
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = body
        elif kind == b"IDAT":
            pieces.append(body)
        elif kind == b"IEND":
            ended = True
            break
    if header is None:
        raise PngError("the picture has no header")
    if not ended:
        raise PngError("the picture is cut off (no end chunk)")
    width, height, depth, ctype, compression, filtering, interlace = header
    if width <= 0 or height <= 0 or width * height > MAX_PIXELS:
        raise PngError("the picture size %dx%d is not usable" % (width, height))
    if compression != 0 or filtering != 0:
        raise PngError("the compression or filter method is unknown")
    if interlace != 0:
        raise PngError("interlaced pictures are not supported")
    if ctype not in DEPTHS or depth not in DEPTHS[ctype]:
        raise PngError("colour type %d with %d bits is not supported" % (ctype, depth))
    bpp = CHANNELS[ctype] * depth // 8
    stride = width * bpp
    expected = (stride + 1) * height
    try:
        raw = zlib.decompressobj().decompress(b"".join(pieces), expected + 1)
    except zlib.error as error:
        raise PngError("the picture data is damaged (%s)" % error)
    if len(raw) < expected:
        raise PngError("the picture data is cut off")
    if len(raw) > expected:
        raise PngError("the picture has more data than its size says")
    return {"width": width, "height": height, "depth": depth, "color_type": ctype, "palette": palette, "rows": unfilter(raw, height, stride, bpp)}


def luma_of_row(row, image, table):
    samples = row[0::2] if image["depth"] == 16 else row
    ctype = image["color_type"]
    if ctype == 0:
        return list(samples)
    if ctype == 4:
        return list(samples[0::2])
    if ctype == 3:
        return [table[index] for index in samples]
    step = 3 if ctype == 2 else 4
    return [(2126 * r + 7152 * g + 722 * b) // 10000 for r, g, b in zip(samples[0::step], samples[1::step], samples[2::step])]


def image_stats(image):
    palette = image["palette"]
    table = []
    for index in range(256):
        entry = palette[index * 3:index * 3 + 3]
        table.append((2126 * entry[0] + 7152 * entry[1] + 722 * entry[2]) // 10000 if len(entry) == 3 else 0)
    total = 0
    lit = 0
    brightest = 0
    for row in image["rows"]:
        luma = luma_of_row(row, image, table)
        total += sum(luma)
        lit += sum(map(LIT_LEVEL.__le__, luma))
        brightest = max(brightest, max(luma))
    pixels = image["width"] * image["height"]
    mean = total / pixels
    fraction = lit / pixels
    return {
        "width": image["width"],
        "height": image["height"],
        "mean_luma": round(mean, 3),
        "max_luma": brightest,
        "lit_fraction": round(fraction, 6),
        "black": mean < BLACK_MEAN_LUMA and fraction < BLACK_LIT_FRACTION,
    }


def read_png_stats(path):
    with open(path, "rb") as handle:
        return image_stats(decode_png(handle.read()))


def load_release_gate():
    spec = importlib.util.spec_from_file_location("nyrexvj_release_gate", os.path.join(HERE, "release_gate.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def read_text(path, limit=8000000):
    try:
        with open(path, "rb") as handle:
            return handle.read(limit).decode("utf-8", "replace").replace("\r\n", "\n")
    except OSError:
        return None


def write_json(path, value):
    target = os.path.abspath(path)
    folder = os.path.dirname(target)
    os.makedirs(folder, exist_ok=True)
    temporary = target + ".part"
    with open(temporary, "w", encoding="utf-8", newline="\n") as handle:
        json.dump(value, handle, indent=2)
        handle.write("\n")
    os.replace(temporary, target)


def kill_tree(process):
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass
    try:
        process.kill()
    except OSError:
        pass


def run_process(command, env, cwd, timeout, output_path):
    options = {}
    if os.name == "nt":
        options["creationflags"] = subprocess.CREATE_NEW_PROCESS_GROUP
    else:
        options["start_new_session"] = True
    started = time.monotonic()
    with open(output_path, "wb") as sink:
        try:
            process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=sink, stderr=subprocess.STDOUT, env=env, cwd=cwd, **options)
        except OSError as error:
            return {"started": False, "error": str(error), "exit_code": None, "timed_out": False, "seconds": 0.0}
        timed_out = False
        try:
            process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            kill_tree(process)
            try:
                process.wait(timeout=30)
            except subprocess.TimeoutExpired:
                pass
        if not timed_out and os.name != "nt":
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except (ProcessLookupError, PermissionError):
                pass
    return {"started": True, "error": "", "exit_code": None if timed_out else process.returncode, "timed_out": timed_out, "seconds": round(time.monotonic() - started, 2)}


WINDOWS_SIGNAL_EXIT = 3


def is_abnormal_exit(code, windows=None):
    if code is None:
        return False
    if (os.name == "nt") if windows is None else windows:
        return code >= 0xC0000000 or code < 0 or code == WINDOWS_SIGNAL_EXIT
    return code < 0


def describe_exit(code, windows=None):
    if code is None:
        return "no exit code"
    windows = (os.name == "nt") if windows is None else windows
    if not windows and code < 0:
        try:
            return "killed by %s" % signal.Signals(-code).name
        except ValueError:
            return "killed by signal %d" % -code
    if windows and (code >= 0xC0000000 or code < 0):
        return "exit code 0x%08X" % (code & 0xFFFFFFFF)
    if windows and code == WINDOWS_SIGNAL_EXIT:
        return "exit code 3 (ended by a signal of the C runtime)"
    return "exit code %d" % code


def classify_renderer(text):
    lowered = text.lower()
    if any(marker in lowered for marker in SOFTWARE_MARKERS):
        return "software-gl"
    if any(marker in lowered for marker in VIRTUAL_MARKERS):
        return "virtual-gpu"
    return "gpu-reported"


def renderer_from_log(text):
    if not text:
        return ""
    found = re.search(r"^\[\s*[\d.]+\]\s+Renderer (.+)$", text, re.MULTILINE)
    return found.group(1).strip() if found else ""


def crash_report_of(data_dir):
    path = os.path.join(data_dir, "recovery", "crash-report.txt")
    text = read_text(path, 20000)
    if text is None:
        return None
    reason = re.search(r"^reason: (.*)$", text, re.MULTILINE)
    code = re.search(r"^code: (.*)$", text, re.MULTILINE)
    return {"reason": reason.group(1).strip() if reason else "", "code": code.group(1).strip() if code else "", "text": text[:2000]}


class Context:
    def __init__(self, args, work, artifacts):
        self.args = args
        self.work = work
        self.artifacts = artifacts
        self.gate = load_release_gate()
        self.gates = self.gate.load_json(args.gates)
        self.started = time.monotonic()
        self.stages = []
        self.report = {
            "schema": SCHEMA,
            "schema_version": SCHEMA_VERSION,
            "finished": False,
            "passed": False,
            "status": "running",
            "started_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "duration_seconds": 0.0,
            "binary": args.binary,
            "platform": {"system": platform.system(), "release": platform.release(), "machine": platform.machine(), "python": platform.python_version()},
            "renderer": "",
            "renderer_class": "unknown",
            "renderer_class_source": "none",
            "no_context": False,
            "timed_out": False,
            "crash_report": False,
            "black_frame": None,
            "exit_codes": {},
            "gates": None,
            "screenshot": None,
            "crash_control": None,
            "problems": [],
            "stages": self.stages,
        }

    def save(self):
        self.report["duration_seconds"] = round(time.monotonic() - self.started, 2)
        write_json(self.args.out, self.report)


def execute(ctx, name, extra, timeout, data_dir=None, crash_mode="forbid"):
    if data_dir is None:
        data_dir = os.path.join(ctx.work, "data-" + name)
    os.makedirs(data_dir, exist_ok=True)
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = data_dir
    command = [ctx.args.binary] + COMMON + extra
    output_path = os.path.join(ctx.artifacts, name + ".output.txt")
    run = run_process(command, env, ctx.work, timeout, output_path)
    log_text = read_text(os.path.join(data_dir, "nyrexvj.log"))
    output_text = read_text(output_path) or ""
    if log_text is not None:
        with open(os.path.join(ctx.artifacts, name + ".log"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(log_text)
    crash = crash_report_of(data_dir)
    if crash is not None and crash_mode != "ignore":
        with open(os.path.join(ctx.artifacts, name + ".crash-report.txt"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(crash["text"])
    text = (log_text or "") + "\n" + output_text
    code = run["exit_code"]
    record = {
        "name": name,
        "command": command,
        "timeout_seconds": timeout,
        "skipped": False,
        "passed": False,
        "problems": [],
        "started": run["started"],
        "exit_code": code,
        "abnormal_exit": is_abnormal_exit(code),
        "timed_out": run["timed_out"],
        "seconds": run["seconds"],
        "log_found": log_text is not None,
        "no_context": any(marker in text for marker in NO_CONTEXT_MARKERS),
        "shader_failures": "Shader failures" in text,
        "glfw_errors": re.findall(r"GLFW error [^\r\n]*", text)[:5],
        "crash_report": crash if crash_mode != "ignore" else None,
        "session_file_left": os.path.exists(os.path.join(data_dir, "recovery", "session.lock")),
        "renderer": renderer_from_log(log_text),
        "output_tail": output_text[-TAIL_CHARS:],
        "data_dir": data_dir,
    }
    problems = record["problems"]
    if not run["started"]:
        problems.append("the program could not be started: %s" % run["error"])
    elif run["timed_out"]:
        problems.append("no end after %s s, the program and its child processes were killed" % timeout)
    elif crash_mode == "expect":
        if not record["abnormal_exit"]:
            problems.append("--crash-test did not end the program abnormally (%s)" % describe_exit(code))
        if crash is None:
            problems.append("--crash-test left no crash report")
    else:
        if record["abnormal_exit"]:
            problems.append("the program ended abnormally (%s)" % describe_exit(code))
        elif code != 0:
            problems.append("the program ended with %s" % describe_exit(code))
    if run["started"] and log_text is None:
        problems.append("the program wrote no nyrexvj.log into its data folder")
    if record["no_context"]:
        problems.append("no OpenGL 3.3 core context could be created, so nothing could be judged")
    if record["shader_failures"]:
        problems.append("the log reports shader failures")
    if crash is not None and crash_mode == "forbid":
        problems.append("a crash report was written (%s)" % (crash["reason"] or "no reason given"))
    return record, log_text


def finish(ctx, record):
    record["passed"] = not record["problems"]
    ctx.stages.append(record)
    report = ctx.report
    report["exit_codes"][record["name"]] = record.get("exit_code")
    report["timed_out"] = report["timed_out"] or bool(record.get("timed_out"))
    report["crash_report"] = report["crash_report"] or (record.get("crash_report") is not None and record["name"] != "crash-control")
    report["no_context"] = report["no_context"] or bool(record.get("no_context"))
    if record.get("renderer") and not report["renderer"]:
        report["renderer"] = record["renderer"]
        if report["renderer_class"] == "unknown":
            report["renderer_class"] = classify_renderer(record["renderer"])
            report["renderer_class_source"] = "log"
    outcome = "passed" if record["passed"] else "FAILED"
    ending = "timed out" if record.get("timed_out") else describe_exit(record.get("exit_code"))
    print("%-18s %s (%s, %.1f s)" % (record["name"], outcome, ending, record.get("seconds", 0.0)))
    for problem in record["problems"]:
        print("                   - %s" % problem)
    ctx.save()
    return record


def skip(ctx, name, reason):
    ctx.stages.append({"name": name, "skipped": True, "passed": False, "problems": [], "reason": reason})
    print("%-18s skipped (%s)" % (name, reason))
    ctx.save()


def stage_shaders(ctx):
    record, log_text = execute(ctx, "check-shaders", ["--check-shaders"], ctx.args.shaders_timeout)
    if not record["problems"] and "All shaders compiled" not in (log_text or ""):
        record["problems"].append("the log does not say that all shaders compiled")
    return finish(ctx, record)


def load_report(record, path):
    text = read_text(path)
    if text is None:
        record["problems"].append("no soak report was written")
        return None
    try:
        report = json.loads(text)
    except ValueError as error:
        record["problems"].append("the soak report is cut off or not valid JSON (%s)" % error)
        return None
    if not isinstance(report, dict):
        record["problems"].append("the soak report is not a JSON object")
        return None
    return report


def stage_soak(ctx):
    path = os.path.join(ctx.artifacts, "soak.json")
    record, log_text = execute(ctx, "soak", ["--soak", "%g" % ctx.args.soak_seconds, "--bench-out", path], ctx.args.soak_timeout)
    report = load_report(record, path)
    results = None
    if report is not None:
        try:
            results = [item.as_dict() for item in ctx.gate.evaluate(report, ctx.gates, ctx.args.profile, record["exit_code"])]
        except (KeyError, TypeError, AttributeError, ValueError) as error:
            record["problems"].append("the release gate could not judge the report (%s)" % error)
    if results is None:
        ctx.report["gates"] = {"profile": ctx.args.profile, "passed": False, "results": []}
    else:
        failing = [item for item in results if item["status"] == "fail"]
        cut_off = any(item["gate"] == "G-FINISHED" for item in failing)
        shown = [item for item in failing if not cut_off or item["gate"] in ("G-FINISHED", "G-EXIT", "G-CLASS")]
        for item in shown:
            record["problems"].append("gate %s failed: %s" % (item["gate"], item["text"]))
        if len(shown) < len(failing):
            record["problems"].append("%d more gates fail because the report is incomplete, see gates.results" % (len(failing) - len(shown)))
        ctx.report["gates"] = {"profile": ctx.args.profile, "passed": not any(item["status"] == "fail" for item in results), "results": results}
        graphics = (report.get("conditions") or {}).get("graphics") or {}
        if isinstance(graphics.get("validationClass"), str) and graphics["validationClass"]:
            ctx.report["renderer_class"] = graphics["validationClass"]
            ctx.report["renderer_class_source"] = "soak-report"
        if isinstance(graphics.get("renderer"), str) and graphics["renderer"]:
            ctx.report["renderer"] = graphics["renderer"]
        record["frames"] = report.get("frames")
        record["achieved_fps"] = report.get("achievedFps")
    record["gates_passed"] = ctx.report["gates"]["passed"]
    return finish(ctx, record)


def judge_screenshot(ctx, record, path):
    info = {"path": path, "found": os.path.isfile(path)}
    if not info["found"]:
        record["problems"].append("no screenshot was written")
        return info
    if os.path.getsize(path) == 0:
        record["problems"].append("the screenshot file is empty")
        return info
    try:
        info.update(read_png_stats(path))
    except (PngError, OSError, struct.error) as error:
        record["problems"].append("the screenshot cannot be read: %s" % error)
        return info
    if info["black"]:
        ctx.report["black_frame"] = True
        if ctx.args.allow_black:
            info["black_allowed"] = True
        else:
            record["problems"].append("the screenshot is black (mean brightness %.2f of 255, %.4f of the pixels lit)" % (info["mean_luma"], info["lit_fraction"]))
    elif ctx.report["black_frame"] is None:
        ctx.report["black_frame"] = False
    return info


def stage_frames(ctx):
    path = os.path.join(ctx.artifacts, "screenshot.png")
    record, log_text = execute(ctx, "frames-screenshot", ["--frames", str(ctx.args.frames), "--screenshot", path], ctx.args.frames_timeout)
    if "Screenshot failed" in (log_text or ""):
        record["problems"].append("the program says the screenshot failed")
    record["screenshot"] = judge_screenshot(ctx, record, path)
    ctx.report["screenshot"] = record["screenshot"]
    return finish(ctx, record)


def stage_crash_control(ctx):
    crashed, log_text = execute(ctx, "crash-control", ["--crash-test"], ctx.args.crash_timeout, crash_mode="expect")
    finish(ctx, crashed)
    path = os.path.join(ctx.artifacts, "recovery-screenshot.png")
    recovered, log_text = execute(ctx, "crash-recovery", ["--frames", str(ctx.args.frames), "--screenshot", path], ctx.args.frames_timeout, data_dir=crashed["data_dir"], crash_mode="ignore")
    recovered["screenshot"] = judge_screenshot(ctx, recovered, path)
    finish(ctx, recovered)
    ctx.report["crash_control"] = {"crash_detected": crashed["passed"], "recovered": recovered["passed"]}


def conclude(ctx):
    report = ctx.report
    ran = [stage for stage in ctx.stages if not stage.get("skipped")]
    failed = [stage for stage in ran if not stage["passed"]]
    for stage in failed:
        for problem in stage["problems"]:
            report["problems"].append("%s: %s" % (stage["name"], problem))
    if report["no_context"]:
        report["status"] = "no-context"
    elif failed or not ran:
        report["status"] = "failed"
    else:
        report["status"] = "passed"
    report["passed"] = report["status"] == "passed"
    report["finished"] = True
    ctx.save()
    return {"passed": EXIT_PASSED, "failed": EXIT_FAILED, "no-context": EXIT_NO_CONTEXT}[report["status"]]


def markdown(report):
    banners = {
        "software-gl": "Software OpenGL only. Automated evidence, **not** a validation on a real graphics card or projector.",
        "virtual-gpu": "A virtual GPU. Automated evidence, **not** a validation on a real graphics card or projector.",
        "gpu-reported": "A renderer that is not a known software or virtual one was reported. Hardware evidence still needs a recorded manual test.",
    }
    lines = ["### Smoke run: %s" % report["status"], ""]
    if report["no_context"]:
        lines += ["> No OpenGL 3.3 core context could be created on this machine, so the program could not be judged. This says nothing about the program on a machine with a graphics driver.", ""]
    else:
        lines += ["> %s" % banners.get(report["renderer_class"], "The renderer is unknown."), ""]
    lines += ["Renderer `%s`, class `%s`" % (report["renderer"] or "unknown", report["renderer_class"]), "", "| Stage | Result | Exit | Seconds | Detail |", "| --- | --- | --- | --- | --- |"]
    for stage in report["stages"]:
        if stage.get("skipped"):
            lines.append("| %s | skipped | | | %s |" % (stage["name"], stage["reason"]))
            continue
        ending = "timed out" if stage.get("timed_out") else describe_exit(stage.get("exit_code"))
        detail = "; ".join(stage["problems"]).replace("|", "/") if stage["problems"] else ""
        lines.append("| %s | %s | %s | %.1f | %s |" % (stage["name"], "passed" if stage["passed"] else "failed", ending, stage.get("seconds", 0.0), detail))
    return "\n".join(lines) + "\n"


def parse_arguments(argv):
    parser = argparse.ArgumentParser(description="Starts NyrexVJ the way a user would and checks that it comes up, renders, draws something and ends cleanly")
    parser.add_argument("--binary", required=True)
    parser.add_argument("--out", default="nyrexvj-smoke-report.json")
    parser.add_argument("--work", default="")
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--gates", default=GATES)
    parser.add_argument("--profile", choices=["smoke", "soak", "hardware-release"], default="smoke")
    parser.add_argument("--soak-seconds", type=float, default=10.0)
    parser.add_argument("--frames", type=int, default=30)
    parser.add_argument("--shaders-timeout", type=float, default=300.0)
    parser.add_argument("--soak-timeout", type=float, default=0.0)
    parser.add_argument("--frames-timeout", type=float, default=240.0)
    parser.add_argument("--crash-timeout", type=float, default=120.0)
    parser.add_argument("--allow-black", action="store_true")
    parser.add_argument("--crash-control", action="store_true")
    parser.add_argument("--summary", default="")
    args = parser.parse_args(argv)
    if args.soak_seconds < 5.0 or args.soak_seconds > 3600.0:
        parser.error("--soak-seconds must be between 5 and 3600")
    if args.frames < 1:
        parser.error("--frames must be at least 1")
    for name in ("shaders_timeout", "frames_timeout", "crash_timeout"):
        if getattr(args, name) <= 0:
            parser.error("the timeouts must be above zero")
    if args.soak_timeout <= 0:
        args.soak_timeout = args.soak_seconds + 240.0
    return args


def main(argv=None):
    args = parse_arguments(argv if argv is not None else sys.argv[1:])
    if not os.path.isfile(args.binary):
        print("the program file does not exist: %s" % args.binary)
        return EXIT_USAGE
    args.binary = os.path.abspath(args.binary)
    args.out = os.path.abspath(args.out)
    try:
        work = os.path.abspath(args.work) if args.work else tempfile.mkdtemp(prefix="nyrexvj-smoke-")
        os.makedirs(work, exist_ok=True)
        artifacts = os.path.join(work, "artifacts")
        os.makedirs(artifacts, exist_ok=True)
        ctx = Context(args, work, artifacts)
    except (OSError, ValueError) as error:
        print("cannot prepare the run: %s" % error)
        return EXIT_USAGE
    ctx.save()
    first = stage_shaders(ctx)
    if first["no_context"]:
        for name in ("soak", "frames-screenshot") + (("crash-control", "crash-recovery") if args.crash_control else ()):
            skip(ctx, name, "no OpenGL context")
    else:
        stage_soak(ctx)
        stage_frames(ctx)
        if args.crash_control:
            stage_crash_control(ctx)
    code = conclude(ctx)
    report = ctx.report
    print("smoke run: %s, renderer class %s, %.1f s, report %s" % (report["status"].upper(), report["renderer_class"], report["duration_seconds"], args.out))
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(markdown(report))
    if not args.work and not args.keep and code == EXIT_PASSED:
        shutil.rmtree(work, ignore_errors=True)
    elif code != EXIT_PASSED or args.work or args.keep:
        print("the files of the run are in %s" % work)
    return code


if __name__ == "__main__":
    sys.exit(main())
