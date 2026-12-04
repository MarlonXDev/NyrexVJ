import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = "nvj_video_measure"
CLIP_DIR = os.path.join(ROOT, "tests", "data")
POOR_SHARE_NOTE = 0.2
TIERS = ("fast", "balanced", "fine")
MODES = ("flow", "person", "both")
SYNTHETIC_NOTICE = "The clips in tests/data are synthetic. This run says nothing about real camera video."


def tool_candidates(explicit):
    suffix = ".exe" if os.name == "nt" else ""
    names = []
    if explicit:
        names.append(explicit)
    environment = os.environ.get("NYREXVJ_VIDEO_MEASURE")
    if environment:
        names.append(environment)
    for base in (ROOT, os.path.dirname(ROOT)):
        for folder in ("build", os.path.join("build", "Release"), os.path.join("build", "RelWithDebInfo")):
            names.append(os.path.join(base, folder, TOOL + suffix))
    return names


def find_tool(explicit=None):
    for candidate in tool_candidates(explicit):
        if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
            return candidate
    return shutil.which(TOOL)


def parse_rate(text):
    if not text:
        return 0.0
    try:
        if "/" in text:
            numerator, denominator = text.split("/", 1)
            denominator = float(denominator)
            return float(numerator) / denominator if denominator else 0.0
        return float(text)
    except ValueError:
        return 0.0


def parse_probe(text):
    data = json.loads(text)
    streams = data.get("streams") or []
    if not streams:
        raise RuntimeError("the file has no video stream")
    stream = streams[0]
    rate = parse_rate(stream.get("avg_frame_rate")) or parse_rate(stream.get("r_frame_rate"))
    duration = 0.0
    for source in (stream.get("duration"), (data.get("format") or {}).get("duration")):
        try:
            duration = float(source)
            break
        except (TypeError, ValueError):
            continue
    return {"width": int(stream.get("width") or 0), "height": int(stream.get("height") or 0), "fps": rate, "duration": duration}


def probe_video(ffprobe, path):
    command = [ffprobe, "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,avg_frame_rate,r_frame_rate,duration:format=duration", "-of", "json", path]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError("ffprobe could not read the file: %s" % result.stderr.strip())
    return parse_probe(result.stdout)


def parse_size(text):
    parts = text.split()
    if len(parts) != 2:
        raise RuntimeError("the measuring tool gave no analysis size: %r" % text)
    width, height = int(parts[0]), int(parts[1])
    if width <= 0 or height <= 0:
        raise RuntimeError("the measuring tool gave an empty analysis size")
    return width, height


def analysis_size(tool, width, height, mode, tier):
    if width <= 0 or height <= 0:
        raise ValueError("the picture has no size")
    command = [tool, "--mode", mode, "--tier", tier, "--size", str(width), str(height)]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError("the measuring tool refused the size: %s" % result.stderr.strip())
    return parse_size(result.stdout)


def decode_command(ffmpeg, path, width, height, seconds, passthrough):
    command = [ffmpeg, "-v", "error", "-nostdin", "-i", path]
    if seconds and seconds > 0:
        command += ["-t", "%.3f" % seconds]
    command += ["-an", "-sn", "-vf", "scale=%d:%d:flags=area" % (width, height), "-pix_fmt", "rgb24"]
    command += passthrough
    command += ["-f", "rawvideo", "-"]
    return command


def run_tool(tool, ffmpeg, path, mode, width, height, fps, tier, seconds):
    last_error = ""
    for passthrough in (["-fps_mode", "passthrough"], ["-vsync", "0"]):
        with tempfile.TemporaryFile() as decoder_errors:
            decoder = subprocess.Popen(decode_command(ffmpeg, path, width, height, seconds, passthrough), stdout=subprocess.PIPE, stderr=decoder_errors)
            measure = subprocess.Popen([tool, "--mode", mode, "--width", str(width), "--height", str(height), "--fps", "%.6f" % fps, "--tier", tier], stdin=decoder.stdout, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            decoder.stdout.close()
            output, errors = measure.communicate()
            decoder.wait()
            decoder_errors.seek(0)
            decoder_text = decoder_errors.read().decode("utf-8", "replace")
        if "Unrecognized option" in decoder_text:
            last_error = decoder_text.strip()
            continue
        if measure.returncode != 0:
            raise RuntimeError("the measuring tool failed (%d): %s" % (measure.returncode, errors.decode("utf-8", "replace").strip()))
        broken_pipe = "Broken pipe" in decoder_text or "Error writing" in decoder_text
        if decoder.returncode != 0 and decoder_text.strip() and not broken_pipe:
            raise RuntimeError("ffmpeg could not decode the file: %s" % decoder_text.strip())
        return json.loads(output.decode("utf-8"))
    raise RuntimeError("ffmpeg did not accept the decoding options: %s" % last_error)


def flow_notes(result):
    notes = []
    pairs = result.get("pairs", 0)
    if pairs <= 0:
        return ["no picture pair could be measured"]
    cuts = result["sceneCuts"]
    quality = result["quality"]
    if cuts["rescued"] > 0:
        notes.append("%d of %d scene cuts of the classic metric are fades or changes of exposure; the brightness safe check keeps them as motion" % (cuts["rescued"], cuts["classic"]))
    if cuts["brightnessSafe"] > 0:
        notes.append("%d scene cuts remain with the brightness safe check" % cuts["brightnessSafe"])
    if quality["poor"] > 0 and quality["poor"] / float(pairs) >= POOR_SHARE_NOTE:
        notes.append("%.0f %% of the pairs are rated poor; the interpolation would show artefacts there" % (100.0 * quality["poor"] / pairs))
    if quality["saturatedPairs"] > 0:
        notes.append("%d pairs have more motion than the search range of the tier (%.0f pixels at this size)" % (quality["saturatedPairs"], result["limits"]["maxShiftPixels"]))
    interval = 1000.0 / result["fps"] if result.get("fps") else 0.0
    if interval > 0.0 and result["analysisMs"]["p95"] > interval:
        notes.append("the analysis of one pair takes %.1f ms at the 95th percentile, longer than one frame (%.1f ms) on this computer" % (result["analysisMs"]["p95"], interval))
    return notes


def person_notes(result):
    notes = []
    default = result.get("default", {})
    robust = result.get("ghostRemoval", {})
    if default.get("frames", 0) <= 0:
        return ["no frame could be analysed"]
    gap = default["foregroundPercentLastQuarter"] - robust["foregroundPercentLastQuarter"]
    if gap >= 1.0:
        notes.append("in the last quarter the ghost removal marks %.1f percentage points less of the picture as foreground" % gap)
    if default["learningFrames"] >= default["frames"]:
        notes.append("the background was still being learned at the end; the video is too short for a result")
    return notes


def measure_video(tool, ffmpeg, ffprobe, path, mode, tier, fps_override, seconds):
    info = probe_video(ffprobe, path)
    fps = fps_override or info["fps"] or 30.0
    entry = {"file": os.path.basename(path), "source": info, "analysis": {"fps": fps, "tier": tier, "seconds": seconds}}
    modes = ("flow", "person") if mode == "both" else (mode,)
    for name in modes:
        width, height = analysis_size(tool, info["width"], info["height"], name, tier)
        result = run_tool(tool, ffmpeg, path, name, width, height, fps, tier, seconds)
        result["notes"] = flow_notes(result) if name == "flow" else person_notes(result)
        entry[name] = result
    return entry


def format_flow(result):
    cuts = result["sceneCuts"]
    quality = result["quality"]
    timing = result["analysisMs"]
    lines = [
        "  flow, tier %s, analysed at %dx%d: %d frames, %d pairs" % (result["tier"], result["width"], result["height"], result["frames"], result["pairs"]),
        "    scene cuts: classic %d, brightness safe %d, kept as motion %d, fade edges %d" % (cuts["classic"], cuts["brightnessSafe"], cuts["rescued"], cuts["fadeEdges"]),
        "    quality: good %d, degraded %d, poor %d, beyond search range %d" % (quality["good"], quality["degraded"], quality["poor"], quality["saturatedPairs"]),
        "    score: mean %.3f, 5th percentile %.3f, minimum %.3f, unmatched area mean %.3f (limits: good from %.2f, poor below %.2f)" % (quality["scoreMean"], quality["scoreP5"], quality["scoreMin"], quality["unmatchedMean"], result["limits"]["good"], result["limits"]["poor"]),
        "    analysis per pair: p50 %.2f ms, p95 %.2f ms, p99 %.2f ms, max %.2f ms" % (timing["p50"], timing["p95"], timing["p99"], timing["max"]),
    ]
    if result["times"]["classicCuts"]:
        lines.append("    classic cuts at s: " + ", ".join("%.2f" % value for value in result["times"]["classicCuts"][:20]))
    if result["times"]["brightnessSafeCuts"]:
        lines.append("    remaining cuts at s: " + ", ".join("%.2f" % value for value in result["times"]["brightnessSafeCuts"][:20]))
    return lines + ["    note: " + note for note in result["notes"]]


def format_person(result):
    lines = ["  person, analysed at %dx%d: %d frames" % (result["width"], result["height"], result["frames"])]
    for key, label in (("default", "default"), ("ghostRemoval", "ghost removal")):
        item = result[key]
        lines.append("    %s: foreground mean %.2f %%, last quarter %.2f %%, mask flicker mean %.3f, with person %d, learning frames %d, analysis p95 %.2f ms" % (label, item["foregroundPercentMean"], item["foregroundPercentLastQuarter"], item["maskFlickerMean"], item["framesWithPerson"], item["learningFrames"], item["analysisMs"]["p95"]))
    return lines + ["    note: " + note for note in result["notes"]]


def format_entry(entry):
    source = entry["source"]
    lines = ["%s: %dx%d, %.3f fps, %.1f s" % (entry["file"], source["width"], source["height"], source["fps"], source["duration"])]
    if "flow" in entry:
        lines += format_flow(entry["flow"])
    if "person" in entry:
        lines += format_person(entry["person"])
    return "\n".join(lines)


def selftest_expectations(entries):
    problems = []
    by_name = {entry["file"]: entry for entry in entries}
    steady = by_name.get("test_flow_30.mp4")
    cut = by_name.get("test_flow_cut.mp4")
    if steady is not None:
        flow = steady["flow"]
        if flow["sceneCuts"]["classic"] != 0 or flow["sceneCuts"]["brightnessSafe"] != 0:
            problems.append("the steady clip must have no scene cut")
        if flow["quality"]["poor"] != 0:
            problems.append("the steady clip must have no pair rated poor")
        if flow["pairs"] < 10:
            problems.append("the steady clip gave fewer than 10 pairs")
    if cut is not None:
        flow = cut["flow"]
        if flow["sceneCuts"]["classic"] < 1 or flow["sceneCuts"]["brightnessSafe"] < 1:
            problems.append("the clip with a real cut must show the cut in both metrics")
    return problems


def run_selftest(args, tool, ffmpeg, ffprobe):
    print("tool self test")
    result = subprocess.run([tool, "--selftest"], capture_output=True, text=True)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode != 0:
        return 1, []
    if not ffmpeg or not ffprobe:
        print("ffmpeg or ffprobe not found: the clips in tests/data were not measured")
        return 0, []
    clips = [os.path.join(CLIP_DIR, name) for name in ("test_flow_30.mp4", "test_flow_cut.mp4")]
    entries = []
    for clip in clips:
        if not os.path.isfile(clip):
            print("missing clip: %s" % clip)
            return 1, entries
        entry = measure_video(tool, ffmpeg, ffprobe, clip, "both", args.tier, args.fps, args.seconds)
        entries.append(entry)
        print(format_entry(entry))
    problems = selftest_expectations(entries)
    for problem in problems:
        print("FAILED: " + problem)
    print(SYNTHETIC_NOTICE)
    print("measurement script self test %s" % ("passed" if not problems else "FAILED"))
    return (0 if not problems else 1), entries


def build_parser():
    parser = argparse.ArgumentParser(description="Measures optical flow quality, scene cuts and the person mask on video files. Decodes with ffmpeg and measures with nvj_video_measure.")
    parser.add_argument("videos", nargs="*", help="video files to measure")
    parser.add_argument("--mode", choices=MODES, default="both", help="flow, person or both (default)")
    parser.add_argument("--tier", choices=TIERS, default="balanced", help="quality tier; it decides the size of the analysis picture, as in the application")
    parser.add_argument("--fps", type=float, default=0.0, help="frame rate for the time stamps; default is the rate of the file")
    parser.add_argument("--seconds", type=float, default=0.0, help="measure only the first seconds; default is the whole video")
    parser.add_argument("--tool", help="path to nvj_video_measure")
    parser.add_argument("--ffmpeg", default=None, help="path to ffmpeg")
    parser.add_argument("--ffprobe", default=None, help="path to ffprobe")
    parser.add_argument("--json", dest="json_path", help="write the results to this file")
    parser.add_argument("--selftest", action="store_true", help="check the tool and measure the synthetic clips in tests/data")
    return parser


def main(argv=None):
    args = build_parser().parse_args(argv)
    tool = find_tool(args.tool)
    ffmpeg = args.ffmpeg or shutil.which("ffmpeg")
    ffprobe = args.ffprobe or shutil.which("ffprobe")
    if not tool:
        print("nvj_video_measure was not found; build it (target nvj_video_measure) or pass --tool", file=sys.stderr)
        return 2
    entries = []
    synthetic = False
    if args.selftest:
        code, entries = run_selftest(args, tool, ffmpeg, ffprobe)
        synthetic = True
    else:
        if not args.videos:
            print("no video files given", file=sys.stderr)
            return 2
        if not ffmpeg or not ffprobe:
            print("ffmpeg and ffprobe are needed to read the videos", file=sys.stderr)
            return 2
        code = 0
        for path in args.videos:
            if not os.path.isfile(path):
                print("not a file: %s" % path, file=sys.stderr)
                code = 1
                continue
            try:
                entry = measure_video(tool, ffmpeg, ffprobe, path, args.mode, args.tier, args.fps, args.seconds)
            except (RuntimeError, ValueError, OSError, json.JSONDecodeError) as error:
                print("%s: %s" % (os.path.basename(path), error), file=sys.stderr)
                code = 1
                continue
            entries.append(entry)
            print(format_entry(entry))
    if args.json_path:
        document = {"tool": os.path.basename(tool), "syntheticClips": synthetic, "videos": entries}
        with open(args.json_path, "w", encoding="utf-8") as handle:
            json.dump(document, handle, indent=2)
            handle.write("\n")
    return code


if __name__ == "__main__":
    sys.exit(main())
