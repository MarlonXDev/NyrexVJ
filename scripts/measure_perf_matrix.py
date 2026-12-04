import argparse
import datetime
import json
import os
import platform
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

SCENARIOS = ["baseline", "layer-transition", "effects", "effect-blend", "feedback", "feedback-time"]
SCENARIO_TITLES = {
    "baseline": "Four layers, no effect",
    "layer-transition": "Four layers, all change clip every 2 s with a transition of 1 s",
    "effects": "Four layers, two effects each, normal blend",
    "effect-blend": "Four layers, the same two effects each, with blend modes and opacity",
    "feedback": "Four layers with Trails, Hue Feedback and Time Echo, frame based fade",
    "feedback-time": "The same, Trails and Hue Feedback fade by time",
}
DEFAULT_FPS = [60, 120, 144]
DEFAULT_HEIGHTS = [1080, 2160]
SOFTWARE_CLASSES = ("software-gl", "virtual-gpu")
FNV_OFFSET = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK64 = 0xFFFFFFFFFFFFFFFF
COMPARE_SCENES = [("Plasma", "Trails"), ("Plasma", "Hue Feedback"), ("Bars", "Trails"), ("Tunnel", "Hue Feedback")]


def fnv64(data):
    value = FNV_OFFSET
    for byte in data:
        value ^= byte
        value = (value * FNV_PRIME) & MASK64
    return value


def hex64(value):
    return "0x%016x" % value


def split_command(text):
    if not text:
        return []
    return shlex.split(text, posix=(os.name != "nt"))


def cell_name(scenario, fps, height):
    return "cell_%s_%dfps_%dp.json" % (scenario.replace("-", "_"), fps, height)


def soak_spec(seconds, fps, scenario, height):
    return "%s,%d,%s,%d" % (("%g" % seconds), fps, scenario, height)


def build_cell_command(binary, launcher, seconds, fps, scenario, height, out_path):
    command = list(launcher) + list(binary if isinstance(binary, list) else [binary])
    command += ["--fresh", "--no-update-check", "--no-welcome", "--no-plugins", "--soak", soak_spec(seconds, fps, scenario, height), "--bench-out", out_path]
    return command


def matrix_cells(scenarios, fps_list, heights):
    return [(scenario, fps, height) for height in heights for fps in fps_list for scenario in scenarios]


def run_one(command, data_dir, timeout, env_extra=None):
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = data_dir
    if env_extra:
        env.update(env_extra)
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout, env=env)
    except OSError as error:
        return {"state": "failed", "error": "could not start: %s" % error}
    except subprocess.TimeoutExpired:
        return {"state": "failed", "error": "timed out after %d s" % timeout}
    return {"state": "ran", "exit": done.returncode, "tail": (done.stdout + done.stderr)[-600:]}


def run_matrix(args):
    os.makedirs(args.out, exist_ok=True)
    launcher = split_command(args.launcher)
    binary = split_command(args.binary)
    cells = matrix_cells(args.scenarios, args.fps, args.heights)
    summary = {"requested": len(cells), "cells": []}
    for index, (scenario, fps, height) in enumerate(cells, 1):
        out_path = os.path.join(args.out, cell_name(scenario, fps, height))
        if os.path.exists(out_path):
            os.remove(out_path)
        command = build_cell_command(binary, launcher, args.seconds, fps, scenario, height, out_path)
        print("[%d/%d] %s at %d fps, %dp" % (index, len(cells), scenario, fps, height), flush=True)
        if args.dry_run:
            print("  " + " ".join(command))
            continue
        data_dir = tempfile.mkdtemp(prefix="nyrexvj_perf_")
        try:
            outcome = run_one(command, data_dir, args.seconds + args.startup_timeout)
        finally:
            shutil.rmtree(data_dir, ignore_errors=True)
        outcome.update({"scenario": scenario, "fps": fps, "height": height, "file": os.path.basename(out_path), "wrote": os.path.exists(out_path)})
        summary["cells"].append(outcome)
        if not outcome["wrote"]:
            last_line = (outcome.get("tail", "").strip().splitlines() or ["the program wrote no file"])[-1]
            print("  no result: %s" % outcome.get("error", last_line), flush=True)
    if not args.dry_run:
        with open(os.path.join(args.out, "run.json"), "w", encoding="utf-8") as handle:
            json.dump(summary, handle, indent=2)
    return 0


def load_cells(directory):
    cells = []
    for name in sorted(os.listdir(directory)):
        if not name.startswith("cell_") or not name.endswith(".json"):
            continue
        try:
            with open(os.path.join(directory, name), encoding="utf-8") as handle:
                data = json.load(handle)
        except (OSError, ValueError):
            cells.append({"file": name, "broken": True})
            continue
        data["file"] = name
        cells.append(data)
    return cells


def number(value):
    return value if isinstance(value, (int, float)) and not isinstance(value, bool) else None


def percentiles(block):
    block = block if isinstance(block, dict) else {}
    return {key: number(block.get(key)) for key in ("p50", "p95", "p99", "max")}


def picture_of(data):
    block = data.get("picture")
    if not isinstance(block, dict):
        return None
    probe = block.get("probe") if isinstance(block.get("probe"), dict) else {}
    cost = probe.get("costMs") if isinstance(probe.get("costMs"), dict) else {}
    return {
        "enabled": block.get("enabled"),
        "collected": number(probe.get("collected")),
        "blackAlarms": number(block.get("blackAlarms")),
        "freezeAlarms": number(block.get("freezeAlarms")),
        "watchdogAlarms": number(block.get("watchdogAlarms")),
        "longestBlackSeconds": number(block.get("longestBlackSeconds")),
        "longestFreezeSeconds": number(block.get("longestFreezeSeconds")),
        "costP99Ms": number(cost.get("p99")),
        "ok": data.get("pictureOk") if isinstance(data.get("pictureOk"), bool) else None,
    }


def describe_cell(data):
    if data.get("broken"):
        return {"file": data["file"], "usable": False, "reason": "the file is not valid JSON"}
    cell = data.get("cell") if isinstance(data.get("cell"), dict) else None
    graphics = (data.get("conditions") or {}).get("graphics") or {}
    if cell is None or not data.get("finished"):
        return {"file": data["file"], "usable": False, "reason": "the run did not finish or has no cell block"}
    if not cell.get("countedFrames"):
        return {"file": data["file"], "usable": False, "reason": "no frame was counted (the run ended before the warm-up of %s frames was over, or it was too slow)" % data.get("warmupFrames", 60)}
    gpu_timer = cell.get("gpuTimer") or {}
    fps = data.get("targetFps")
    period = 1000.0 / fps if isinstance(fps, (int, float)) and fps > 0 else None
    work = percentiles(cell.get("workMs"))
    gpu = percentiles(cell.get("gpuMs")) if gpu_timer.get("available") else {key: None for key in ("p50", "p95", "p99", "max")}
    return {
        "file": data["file"],
        "usable": True,
        "scenario": data.get("scenario"),
        "fps": fps,
        "resolution": data.get("resolution"),
        "achievedFps": number(data.get("achievedFps")),
        "counted": cell.get("countedFrames"),
        "work": work,
        "gpu": gpu,
        "gpuTimer": bool(gpu_timer.get("available")),
        "periodMs": period,
        "p99FitsPeriod": (work["p99"] is not None and period is not None and work["p99"] <= period),
        "overBudgetFraction": number(data.get("overBudgetFraction")),
        "missedFrames": data.get("missedFrames"),
        "inTransition": percentiles(cell.get("workMsInTransition")) if "workMsInTransition" in cell else None,
        "outsideTransition": percentiles(cell.get("workMsOutsideTransition")) if "workMsOutsideTransition" in cell else None,
        "gpuInTransition": percentiles(cell.get("gpuMsInTransition")) if "gpuMsInTransition" in cell else None,
        "gpuOutsideTransition": percentiles(cell.get("gpuMsOutsideTransition")) if "gpuMsOutsideTransition" in cell else None,
        "graphics": graphics,
        "passed": data.get("passed"),
        "picture": picture_of(data),
    }


def validation_of(rows):
    for row in rows:
        if row.get("usable"):
            return (row["graphics"] or {}).get("validationClass", "unknown")
    return "unknown"


def fmt(value, digits=2):
    return "n/a" if value is None else ("%.*f" % (digits, value))


def delta_text(row, baseline):
    mine = row["work"]["p50"]
    base = baseline["work"]["p50"] if baseline else None
    if mine is None or base is None:
        return "n/a"
    return "%+.2f" % (mine - base)


def summarize(directory):
    raw = load_cells(directory)
    rows = [describe_cell(item) for item in raw]
    usable = [row for row in rows if row.get("usable")]
    first = usable[0] if usable else None
    graphics = first["graphics"] if first else {}
    validation = validation_of(rows)
    software = validation in SOFTWARE_CLASSES
    report = {
        "schema": "nyrexvj-perf-matrix",
        "schemaVersion": 1,
        "generated": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "cellsFound": len(rows),
        "cellsUsable": len(usable),
        "renderer": graphics.get("renderer"),
        "vendor": graphics.get("vendor"),
        "driver": graphics.get("driver"),
        "gpuVendor": graphics.get("gpuVendor"),
        "validationClass": validation,
        "softwareRenderer": software,
        "measuredOnHardware": bool(usable) and not software and validation == "gpu-reported",
        "host": {"system": platform.system(), "release": platform.release(), "machine": platform.machine()},
        "rows": rows,
    }
    return report


def markdown(report):
    lines = ["# NyrexVJ performance matrix", ""]
    lines.append("Cells found: %d, usable: %d." % (report["cellsFound"], report["cellsUsable"]))
    lines.append("")
    if report["cellsUsable"] == 0:
        lines.append("**No usable cell.** Nothing was measured; there are no numbers to show.")
        lines.append("")
    else:
        lines.append("- Renderer: %s" % (report["renderer"] or "unknown"))
        lines.append("- Vendor: %s" % (report["vendor"] or "unknown"))
        lines.append("- Driver (OpenGL version string): %s" % (report["driver"] or "unknown"))
        lines.append("- Class: %s" % report["validationClass"])
        lines.append("")
        if report["softwareRenderer"]:
            lines.append("> **Software renderer, not a GPU.** The numbers below show that the measuring program runs. They say nothing about a graphics card, a driver, 4K at 144 Hz or any real show.")
            lines.append("")
        elif not report["measuredOnHardware"]:
            lines.append("> The renderer could not be classified as a graphics card, treat the numbers with care.")
            lines.append("")
        else:
            lines.append("> The renderer reports itself as a graphics card. The program takes the name from the driver; it cannot check it. GPU times come from GL timer queries around the render call.")
            lines.append("")
    usable = [row for row in report["rows"] if row.get("usable")]
    heights = sorted({row["resolution"] for row in usable if row.get("resolution")})
    for resolution in heights:
        lines.append("## %s" % resolution)
        lines.append("")
        lines.append("| Scenario | Target fps | Achieved fps | Frames | Work p50 ms | p95 | p99 | GPU p50 ms | p95 | p99 | p99 fits the frame | Missed frames | p50 minus baseline |")
        lines.append("| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: |")
        group = [row for row in usable if row["resolution"] == resolution]
        group.sort(key=lambda row: (row["fps"] or 0, SCENARIOS.index(row["scenario"]) if row["scenario"] in SCENARIOS else 99))
        for row in group:
            baseline = next((other for other in group if other["scenario"] == "baseline" and other["fps"] == row["fps"]), None)
            lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
                row["scenario"], row["fps"], fmt(row["achievedFps"], 1), row["counted"], fmt(row["work"]["p50"]), fmt(row["work"]["p95"]), fmt(row["work"]["p99"]),
                fmt(row["gpu"]["p50"]), fmt(row["gpu"]["p95"]), fmt(row["gpu"]["p99"]), "yes" if row["p99FitsPeriod"] else "no", row["missedFrames"],
                "n/a" if row["scenario"] == "baseline" else delta_text(row, baseline)))
        lines.append("")
        transitions = [row for row in group if row["scenario"] == "layer-transition" and row["inTransition"]]
        if transitions:
            lines.append("Layer transition, work time while a transition runs against the time between transitions:")
            lines.append("")
            lines.append("| Target fps | In transition p50 / p95 / p99 ms | Outside p50 / p95 / p99 ms | GPU in transition p50 / p95 ms | GPU outside p50 / p95 ms |")
            lines.append("| ---: | --- | --- | --- | --- |")
            for row in transitions:
                inside = row["inTransition"]
                outside = row["outsideTransition"] or {}
                gpu_in = row["gpuInTransition"] or {}
                gpu_out = row["gpuOutsideTransition"] or {}
                lines.append("| %s | %s / %s / %s | %s / %s / %s | %s / %s | %s / %s |" % (
                    row["fps"], fmt(inside["p50"]), fmt(inside["p95"]), fmt(inside["p99"]), fmt(outside.get("p50")), fmt(outside.get("p95")), fmt(outside.get("p99")),
                    fmt(gpu_in.get("p50")), fmt(gpu_in.get("p95")), fmt(gpu_out.get("p50")), fmt(gpu_out.get("p95"))))
            lines.append("")
    watched = [row for row in usable if row.get("picture")]
    if watched:
        lines.append("## Picture watch")
        lines.append("")
        lines.append("Alarms for a black or frozen picture, per cell. A cell with an alarm is not a clean run, whatever its frame times say.")
        lines.append("")
        lines.append("| Scenario | Target fps | Resolution | Probes | Black alarms | Freeze alarms | Watchdog alarms | Longest black s | Longest freeze s | Watch cost p99 ms | Program verdict |")
        lines.append("| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |")
        for row in sorted(watched, key=lambda item: (str(item["resolution"]), item["fps"] or 0, SCENARIOS.index(item["scenario"]) if item["scenario"] in SCENARIOS else 99)):
            block = row["picture"]
            verdict = "not reported" if block["ok"] is None else ("ok" if block["ok"] else "picture problem")
            if block["enabled"] is False:
                verdict = "watch was off"
            lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
                row["scenario"], row["fps"], row["resolution"], fmt(block["collected"], 0), fmt(block["blackAlarms"], 0), fmt(block["freezeAlarms"], 0), fmt(block["watchdogAlarms"], 0),
                fmt(block["longestBlackSeconds"]), fmt(block["longestFreezeSeconds"]), fmt(block["costP99Ms"], 3), verdict))
        lines.append("")
        if len(watched) < len(usable):
            lines.append("%d usable cell%s carried no picture watch data (a program before the watch) and %s not listed." % (len(usable) - len(watched), "" if len(usable) - len(watched) == 1 else "s", "is" if len(usable) - len(watched) == 1 else "are"))
            lines.append("")
    unusable = [row for row in report["rows"] if not row.get("usable")]
    if unusable:
        lines.append("## Cells without a result")
        lines.append("")
        for row in unusable:
            lines.append("- %s: %s" % (row["file"], row["reason"]))
        lines.append("")
    lines.append("## What these numbers are")
    lines.append("")
    lines.append("- Work time is the wall clock of one frame (update, render and a wait until the card is done), measured per frame and put into a histogram with a relative error of 1 percent. The first 60 frames are not counted.")
    lines.append("- GPU time is a GL_TIME_ELAPSED query around the render call. When the driver gives no result the columns say n/a.")
    lines.append("- A show is judged by the maintainer; this table sets no limit.")
    lines.append("")
    return "\n".join(lines)


def read_chunks(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG file")
    offset = 8
    chunks = []
    while offset + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[offset:offset + 8])
        body = data[offset + 8:offset + 8 + length]
        if len(body) != length:
            raise ValueError("the PNG is cut short")
        chunks.append((kind, body))
        offset += 12 + length
        if kind == b"IEND":
            break
    return chunks


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def decode_png_rgba(path):
    with open(path, "rb") as handle:
        chunks = read_chunks(handle.read())
    header = next((body for kind, body in chunks if kind == b"IHDR"), None)
    if header is None:
        raise ValueError("no IHDR chunk")
    width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", header)
    if depth != 8 or color not in (2, 6) or interlace != 0:
        raise ValueError("only 8 bit RGB and RGBA pictures without interlacing are read")
    channels = 4 if color == 6 else 3
    raw = zlib.decompress(b"".join(body for kind, body in chunks if kind == b"IDAT"))
    stride = width * channels
    if len(raw) != (stride + 1) * height:
        raise ValueError("the picture data has the wrong size")
    rows = []
    previous = bytearray(stride)
    position = 0
    for _ in range(height):
        kind = raw[position]
        line = bytearray(raw[position + 1:position + 1 + stride])
        position += stride + 1
        for i in range(stride):
            left = line[i - channels] if i >= channels else 0
            up = previous[i]
            upper_left = previous[i - channels] if i >= channels else 0
            if kind == 1:
                line[i] = (line[i] + left) & 255
            elif kind == 2:
                line[i] = (line[i] + up) & 255
            elif kind == 3:
                line[i] = (line[i] + ((left + up) >> 1)) & 255
            elif kind == 4:
                line[i] = (line[i] + paeth(left, up, upper_left)) & 255
            elif kind != 0:
                raise ValueError("unknown PNG filter")
        rows.append(bytes(line))
        previous = line
    rgba = bytearray()
    for line in rows:
        if channels == 4:
            rgba += line
        else:
            for i in range(0, stride, 3):
                rgba += line[i:i + 3] + b"\xff"
    return width, height, bytes(rgba)


def flip_rows(rgba, width, height):
    stride = width * 4
    return b"".join(rgba[row * stride:(row + 1) * stride] for row in range(height - 1, -1, -1))


def scene_command(binary, launcher, clip, effect, frames, out_path):
    command = list(launcher) + list(binary if isinstance(binary, list) else [binary])
    command += ["--fresh", "--no-update-check", "--no-welcome", "--no-plugins", "--clip", clip, "--effect", effect, "--resolution", "0", "--frames", str(frames), "--dump-output", out_path]
    return command


def picture_hash(binary, launcher, clip, effect, frames, timeout):
    work = tempfile.mkdtemp(prefix="nyrexvj_compare_")
    try:
        out_path = os.path.join(work, "picture.png")
        data_dir = os.path.join(work, "data")
        os.makedirs(data_dir)
        outcome = run_one(scene_command(binary, launcher, clip, effect, frames, out_path), data_dir, timeout)
        if outcome["state"] != "ran" or not os.path.exists(out_path):
            return {"ok": False, "error": outcome.get("error") or "no picture was written: " + outcome.get("tail", "").strip()[-200:]}
        width, height, rgba = decode_png_rgba(out_path)
        return {"ok": True, "width": width, "height": height, "hash": hex64(fnv64(rgba)), "hashFlipped": hex64(fnv64(flip_rows(rgba, width, height))), "pngBytes": os.path.getsize(out_path)}
    except (OSError, ValueError, zlib.error) as error:
        return {"ok": False, "error": str(error)}
    finally:
        shutil.rmtree(work, ignore_errors=True)


def compare(args):
    launcher = split_command(args.launcher)
    old = split_command(args.old)
    new = split_command(args.new)
    results = []
    for clip, effect in args.scenes:
        before = picture_hash(old, launcher, clip, effect, args.frames, args.timeout)
        after = picture_hash(new, launcher, clip, effect, args.frames, args.timeout)
        same = before.get("ok") and after.get("ok") and before["hash"] == after["hash"]
        results.append({"clip": clip, "effect": effect, "frames": args.frames, "old": before, "new": after, "identical": bool(same)})
        print("%s with %s, %d frames: %s (old %s, new %s)" % (clip, effect, args.frames, "identical" if same else "DIFFERENT OR NOT RUN", before.get("hash", before.get("error")), after.get("hash", after.get("error"))), flush=True)
    report = {"schema": "nyrexvj-picture-compare", "schemaVersion": 1, "old": args.old, "new": args.new, "results": results, "allIdentical": all(item["identical"] for item in results)}
    if args.out:
        with open(args.out, "w", encoding="utf-8") as handle:
            json.dump(report, handle, indent=2)
    return 0 if report["allIdentical"] else 1


def parse_int_list(text):
    return [int(item) for item in text.split(",") if item.strip()]


def parse_name_list(text):
    names = [item.strip() for item in text.split(",") if item.strip()]
    unknown = [item for item in names if item not in SCENARIOS]
    if unknown:
        raise argparse.ArgumentTypeError("unknown scenario: " + ", ".join(unknown))
    return names


def parse_scene(text):
    if ":" not in text:
        raise argparse.ArgumentTypeError("use CLIP:EFFECT")
    clip, effect = text.split(":", 1)
    return clip, effect


def build_parser():
    parser = argparse.ArgumentParser(description="Run the NyrexVJ performance matrix on this computer, summarise it as Markdown, or compare the picture of two programs.")
    sub = parser.add_subparsers(dest="mode", required=True)

    run = sub.add_parser("run", help="run the cells of the matrix with --soak and write one JSON file per cell")
    run.add_argument("--binary", required=True, help="path of NyrexVJ")
    run.add_argument("--out", required=True, help="folder for the cell files")
    run.add_argument("--seconds", type=float, default=30.0, help="seconds per cell, at least 5 (default 30)")
    run.add_argument("--fps", type=parse_int_list, default=DEFAULT_FPS, help="target frame rates, from 30, 60, 90, 120, 144 (default 60,120,144)")
    run.add_argument("--heights", type=parse_int_list, default=DEFAULT_HEIGHTS, help="picture heights 540, 720, 1080, 1440, 2160 (default 1080,2160)")
    run.add_argument("--scenarios", type=parse_name_list, default=list(SCENARIOS), help="scenarios (default all: %s)" % ",".join(SCENARIOS))
    run.add_argument("--launcher", default="", help="a command put in front of the program, for example 'xvfb-run -a'")
    run.add_argument("--startup-timeout", type=int, default=240, help="seconds allowed for starting and closing the program on top of --seconds")
    run.add_argument("--dry-run", action="store_true", help="print the commands and run nothing")

    summary = sub.add_parser("summarize", help="write Markdown (and JSON) from the cell files of a run")
    summary.add_argument("--in", dest="source", required=True, help="the folder written by run")
    summary.add_argument("--out", default="", help="Markdown file to write (default: print)")
    summary.add_argument("--json", default="", help="also write the combined JSON here")

    cmp_ = sub.add_parser("compare", help="render the same scene with an older and a newer program and compare every pixel")
    cmp_.add_argument("--old", required=True, help="path of the older NyrexVJ")
    cmp_.add_argument("--new", required=True, help="path of the newer NyrexVJ")
    cmp_.add_argument("--scene", dest="scenes", action="append", type=parse_scene, help="CLIP:EFFECT, can be given several times (default: four scenes with Trails and Hue Feedback)")
    cmp_.add_argument("--frames", type=int, default=120)
    cmp_.add_argument("--launcher", default="")
    cmp_.add_argument("--timeout", type=int, default=240)
    cmp_.add_argument("--out", default="")
    return parser


def main(argv=None):
    args = build_parser().parse_args(argv)
    if args.mode == "run":
        if args.seconds < 5.0:
            print("--seconds must be at least 5", file=sys.stderr)
            return 2
        return run_matrix(args)
    if args.mode == "summarize":
        report = summarize(args.source)
        text = markdown(report)
        if args.out:
            with open(args.out, "w", encoding="utf-8") as handle:
                handle.write(text)
        else:
            print(text)
        if args.json:
            with open(args.json, "w", encoding="utf-8") as handle:
                json.dump(report, handle, indent=2)
        return 0 if report["cellsUsable"] > 0 else 1
    if not args.scenes:
        args.scenes = list(COMPARE_SCENES)
    return compare(args)


if __name__ == "__main__":
    sys.exit(main())
