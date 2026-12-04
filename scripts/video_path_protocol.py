#!/usr/bin/env python3
import argparse
import datetime
import json
import os
import sys

SCHEMA = "nyrexvj-video-path-protocol/1"

CARDS = {
    "rtx4080": {
        "title": "NVIDIA GeForce RTX 4080, Windows",
        "os": "windows",
        "backends": ["d3d11va", "cuda"],
    },
    "amd": {
        "title": "AMD Radeon, Windows or Linux",
        "os": "windows or linux",
        "backends": ["d3d11va", "vaapi"],
    },
    "intel": {
        "title": "Intel graphics, Windows or Linux",
        "os": "windows or linux",
        "backends": ["d3d11va", "qsv", "vaapi"],
    },
}

CODECS = {
    "h264": ["-c:v", "libx264", "-preset", "veryfast", "-pix_fmt", "yuv420p"],
    "hevc": ["-c:v", "libx265", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-x265-params", "log-level=error"],
    "av1": ["-c:v", "libsvtav1", "-preset", "8", "-pix_fmt", "yuv420p"],
}

SIZES = {1080: ("1920x1080", 2), 2160: ("3840x2160", 4)}
FRAME_RATES = [60, 120, 144]
MODES = ["hardware", "software"]
STATES = ["not run", "run", "failed", "not supported"]
PATH_KINDS = ["software", "hardware-readback", "gpu-frame", "hap-compressed"]
SECONDS = 20

ENVIRONMENT_KEYS = ["os", "card", "driver", "ffmpeg", "build", "date"]
NUMBER_KEYS = ["copiesPerPicture", "decodeMs", "uploadMs", "dropped", "late"]
RESULT_KEYS = ["pathKind", "decoder", "copyRoute", "fallbackReason", "zeroCopy", "reportText"] + NUMBER_KEYS + ["latencyMs"]


def clip_stem(codec, height, fps):
    return "%s_%dp_%d" % (codec, height, fps)


def cell_id(codec, height, fps, mode):
    return "%s-%dp-%d-%s" % (codec, height, fps, mode)


def ffmpeg_command(codec, height, fps):
    size = SIZES[height][0]
    stem = clip_stem(codec, height, fps)
    return ["ffmpeg", "-f", "lavfi", "-i", "testsrc2=size=%s:rate=%d" % (size, fps), "-t", str(SECONDS)] + CODECS[codec] + [stem + ".mp4"]


def program_command(codec, height, fps, mode, out_name):
    return [
        "NyrexVJ", "--fresh", "--no-update-check", "--no-welcome",
        "--resolution", str(SIZES[height][1]),
        "--video-mode", mode,
        "--bench-video", "%d:%s" % (SECONDS, clip_stem(codec, height, fps)),
        "--bench-out", out_name,
    ]


def build_cells():
    cells = []
    for codec in CODECS:
        for height in SIZES:
            for fps in FRAME_RATES:
                for mode in MODES:
                    name = cell_id(codec, height, fps, mode)
                    cells.append({
                        "id": name,
                        "codec": codec,
                        "height": height,
                        "fps": fps,
                        "mode": mode,
                        "clip": clip_stem(codec, height, fps),
                        "ffmpegCommand": " ".join(ffmpeg_command(codec, height, fps)),
                        "command": " ".join(program_command(codec, height, fps, mode, name + ".json")),
                        "state": "not run",
                        "reason": "",
                        "result": None,
                    })
    return cells


def build_template(card):
    info = CARDS[card]
    return {
        "schema": SCHEMA,
        "card": card,
        "title": info["title"],
        "note": "Every cell starts as not run. Change state to run only for a cell that was really measured, and fill in result from the program (video monitor, Copy video path report, bench file).",
        "environment": {key: "" for key in ENVIRONMENT_KEYS},
        "cells": build_cells(),
    }


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def check_result(name, cell, problems):
    result = cell.get("result")
    if not isinstance(result, dict):
        problems.append("%s: state is run but result is missing" % name)
        return
    for key in RESULT_KEYS:
        if key not in result:
            problems.append("%s: result has no %s" % (name, key))
    for key in NUMBER_KEYS:
        if key in result and (not is_number(result[key]) or result[key] < 0):
            problems.append("%s: %s must be a number of 0 or more" % (name, key))
    if "latencyMs" in result and result["latencyMs"] is not None and (not is_number(result["latencyMs"]) or result["latencyMs"] < 0):
        problems.append("%s: latencyMs must be null or a number of 0 or more" % name)
    kind = result.get("pathKind")
    if "pathKind" in result and kind not in PATH_KINDS:
        problems.append("%s: pathKind %r is not one of %s" % (name, kind, ", ".join(PATH_KINDS)))
    if "zeroCopy" in result and not isinstance(result["zeroCopy"], bool):
        problems.append("%s: zeroCopy must be true or false" % name)
    if result.get("zeroCopy") is True and kind != "gpu-frame":
        problems.append("%s: zeroCopy is claimed on the path %s, only gpu-frame can be zero copy" % (name, kind))
    if result.get("zeroCopy") is True and is_number(result.get("copiesPerPicture")) and result["copiesPerPicture"] >= 2:
        problems.append("%s: zeroCopy is claimed with %s copies per picture" % (name, result["copiesPerPicture"]))
    if cell.get("mode") == "software" and kind in ("hardware-readback", "gpu-frame"):
        problems.append("%s: a software run reports the path %s" % (name, kind))
    if cell.get("mode") == "hardware" and kind == "software" and not str(result.get("fallbackReason", "")).strip():
        problems.append("%s: a hardware run ended on the processor and names no fallback reason" % name)
    if "reportText" in result and not str(result["reportText"]).strip():
        problems.append("%s: reportText is empty, paste the text of Copy video path report" % name)


def check_document(document):
    problems = []
    counts = {state: 0 for state in STATES}
    if not isinstance(document, dict) or document.get("schema") != SCHEMA:
        return ["the file is not a %s file" % SCHEMA], counts
    if document.get("card") not in CARDS:
        problems.append("card must be one of %s" % ", ".join(CARDS))
    cells = document.get("cells")
    if not isinstance(cells, list) or not cells:
        problems.append("cells is missing or empty")
        return problems, counts
    seen = set()
    measured = False
    for index, cell in enumerate(cells):
        name = cell.get("id") if isinstance(cell, dict) else None
        if not name:
            problems.append("cell %d has no id" % index)
            continue
        if name in seen:
            problems.append("%s: id appears twice" % name)
        seen.add(name)
        state = cell.get("state")
        if state not in STATES:
            problems.append("%s: state %r is not one of %s" % (name, state, ", ".join(STATES)))
            continue
        counts[state] += 1
        if state == "run":
            measured = True
            check_result(name, cell, problems)
        elif state == "failed":
            measured = True
            if not str(cell.get("reason", "")).strip():
                problems.append("%s: state is failed and no reason is given" % name)
        elif state == "not supported":
            if not str(cell.get("reason", "")).strip():
                problems.append("%s: state is not supported and no reason is given" % name)
            if cell.get("result"):
                problems.append("%s: state is not supported but a result is given" % name)
        elif cell.get("result"):
            problems.append("%s: state is not run but a result is given" % name)
    if measured:
        environment = document.get("environment")
        for key in ENVIRONMENT_KEYS:
            if not isinstance(environment, dict) or not str(environment.get(key, "")).strip():
                problems.append("environment.%s is empty although cells were measured" % key)
    return problems, counts


def format_number(value, digits):
    if not is_number(value):
        return "-"
    return ("%." + str(digits) + "f") % value


def markdown_table(document):
    card = document.get("card", "")
    lines = [
        "Card: %s" % document.get("title", card),
        "",
        "| Cell | State | Path | Copies per picture | Decode ms | Upload ms | Latency ms | Dropped | Fallback reason |",
        "| --- | --- | --- | --- | --- | --- | --- | --- | --- |",
    ]
    for cell in document.get("cells", []):
        result = cell.get("result") if cell.get("state") == "run" and isinstance(cell.get("result"), dict) else {}
        reason = str(result.get("fallbackReason", cell.get("reason", ""))).replace("|", "/")
        lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            cell.get("id", ""),
            cell.get("state", ""),
            result.get("pathKind", "-"),
            format_number(result.get("copiesPerPicture"), 1),
            format_number(result.get("decodeMs"), 2),
            format_number(result.get("uploadMs"), 2),
            format_number(result.get("latencyMs"), 2),
            format_number(result.get("dropped"), 0),
            reason or "-",
        ))
    return "\n".join(lines) + "\n"


def command_plan(cards):
    lines = []
    lines.append("Clips (one per codec, size and frame rate, %d s each; the LGPL FFmpeg build of NyrexVJ has no encoders, use a full FFmpeg for this):" % SECONDS)
    lines.append("")
    for codec in CODECS:
        for height in SIZES:
            for fps in FRAME_RATES:
                lines.append("  " + " ".join(ffmpeg_command(codec, height, fps)))
    lines.append("")
    lines.append("Copy the .mp4 files into the media folder of the data directory, then run every cell of each card:")
    for card in cards:
        lines.append("")
        lines.append("%s (%s)" % (card, CARDS[card]["title"]))
        for codec in CODECS:
            for height in SIZES:
                for fps in FRAME_RATES:
                    for mode in MODES:
                        lines.append("  " + " ".join(program_command(codec, height, fps, mode, cell_id(codec, height, fps, mode) + ".json")))
    return "\n".join(lines) + "\n"


def read_json(path):
    with open(path, "r", encoding="utf-8") as handle:
        return json.load(handle)


def main(argv=None):
    parser = argparse.ArgumentParser(description="Measurement protocol for the video path of NyrexVJ: scenario cells, commands and a check that keeps unmeasured cells at not run.")
    sub = parser.add_subparsers(dest="action", required=True)
    plan = sub.add_parser("plan", help="print the clip and program commands of every cell")
    plan.add_argument("--card", choices=sorted(CARDS) + ["all"], default="all")
    template = sub.add_parser("template", help="write a result file in which every cell is not run")
    template.add_argument("--card", choices=sorted(CARDS), required=True)
    template.add_argument("--out", required=True)
    template.add_argument("--force", action="store_true")
    check = sub.add_parser("check", help="check a result file and print the state counts")
    check.add_argument("file")
    check.add_argument("--markdown", help="write a Markdown table of the cells to this file")
    args = parser.parse_args(argv)

    if args.action == "plan":
        cards = sorted(CARDS) if args.card == "all" else [args.card]
        sys.stdout.write(command_plan(cards))
        return 0
    if args.action == "template":
        if os.path.exists(args.out) and not args.force:
            sys.stderr.write("%s exists, use --force to replace it\n" % args.out)
            return 2
        document = build_template(args.card)
        document["created"] = datetime.date.today().isoformat()
        with open(args.out, "w", encoding="utf-8") as handle:
            json.dump(document, handle, indent=2)
            handle.write("\n")
        sys.stdout.write("wrote %s with %d cells, all not run\n" % (args.out, len(document["cells"])))
        return 0
    try:
        document = read_json(args.file)
    except (OSError, ValueError) as error:
        sys.stderr.write("cannot read %s: %s\n" % (args.file, error))
        return 2
    problems, counts = check_document(document)
    total = sum(counts.values())
    sys.stdout.write("cells: %d, run: %d, failed: %d, not supported: %d, not run: %d\n" % (total, counts["run"], counts["failed"], counts["not supported"], counts["not run"]))
    if total > 0 and counts["run"] == 0 and counts["failed"] == 0:
        sys.stdout.write("no cell was measured\n")
    for problem in problems:
        sys.stdout.write("problem: %s\n" % problem)
    if args.markdown and isinstance(document, dict):
        with open(args.markdown, "w", encoding="utf-8") as handle:
            handle.write(markdown_table(document))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
