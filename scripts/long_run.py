import argparse
import datetime
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import smoke_run as smoke

SCHEMA = "nyrexvj-long-run"
SCHEMA_VERSION = 1
MIN_PART_SECONDS = 20
SILENCE_SECONDS = 300
EXTRA_SECONDS = 300
POLL_SECONDS = 1.0
EXIT_PASSED = 0
EXIT_FAILED = 1
EXIT_USAGE = 2
PARTS = {
    "looks": "factory looks, two decks, changing render quality",
    "media": "videos, pictures and models of the given folder start and stop",
    "stress": "the whole program: decks, effects, resolution, recording, stream, shows, minimise",
}
DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tests", "data")
TEST_FILES = ["test_alpha.png", "test_h264.mp4", "test_hap.mov", "test_odd_size.avi", "models/morph_cube.glb", "models/skin_arm.glb"]
H264 = [["-c:v", "libopenh264", "-b:v", "12M"], ["-c:v", "libx264", "-preset", "veryfast"], ["-c:v", "mpeg4", "-q:v", "3"]]
MADE_FILES = [
    ("made_1080p60.mp4", ["-f", "lavfi", "-i", "testsrc2=size=1920x1080:rate=60:duration=12"], H264, ["-pix_fmt", "yuv420p"]),
    ("made_sound_720p.mp4", ["-f", "lavfi", "-i", "mandelbrot=size=1280x720:rate=30", "-f", "lavfi", "-i", "sine=frequency=110:sample_rate=48000", "-t", "10"], H264, ["-pix_fmt", "yuv420p", "-c:a", "aac"]),
    ("made_hap.mov", ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=8"], [["-c:v", "hap"], ["-c:v", "mjpeg", "-q:v", "3"]], []),
    ("made_5k.jpg", ["-f", "lavfi", "-i", "testsrc2=size=5120x2880:rate=1"], [["-q:v", "2"]], ["-frames:v", "1", "-update", "1"]),
    ("made_tall.png", ["-f", "lavfi", "-i", "gradients=size=2160x3840:rate=1:duration=1"], [["-c:v", "png"]], ["-frames:v", "1", "-update", "1"]),
]


def plan(total_seconds, media):
    shares = [("looks", 0.25), ("media", 0.25), ("stress", 0.5)] if media else [("looks", 0.4), ("stress", 0.6)]
    return [(name, max(MIN_PART_SECONDS, int(total_seconds * share))) for name, share in shares]


def make_media(ffmpeg, folder, say):
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    for name in TEST_FILES:
        source = os.path.join(DATA, name)
        if os.path.isfile(source):
            shutil.copyfile(source, os.path.join(folder, os.path.basename(name)))
    made = 0
    for name, source, encoders, rest in MADE_FILES:
        target = os.path.join(folder, name)
        for encoder in encoders:
            command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-nostdin", "-y"] + source + encoder + rest + [target]
            try:
                done = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, timeout=600)
            except (OSError, subprocess.TimeoutExpired):
                continue
            if done.returncode == 0 and os.path.isfile(target) and os.path.getsize(target) > 0:
                made += 1
                break
        else:
            if os.path.exists(target):
                os.remove(target)
            say("%s could not be made with %s" % (name, ffmpeg))
    return made


def arguments_for(name, seconds, media, seed, report):
    if name == "stress":
        return ["--stress", "%d,%d" % (seconds, seed), "--bench-out", report]
    extra = ["--soak", str(seconds), "--bench-out", report]
    return extra + ["--soak-media", media] if name == "media" else extra


def read_json(path):
    try:
        with open(path, encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return None


def resident_megabytes(pid):
    try:
        with open("/proc/%d/status" % pid, encoding="utf-8") as handle:
            found = re.search(r"^VmRSS:\s+(\d+) kB", handle.read(), re.MULTILINE)
            return round(int(found.group(1)) / 1024.0, 1) if found else None
    except OSError:
        return None


def last_sign_of_life(paths):
    stamps = []
    for path in paths:
        try:
            stamps.append(os.stat(path).st_mtime)
        except OSError:
            pass
    return max(stamps) if stamps else 0.0


def start(command, env, folder, output):
    options = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == "nt" else {"start_new_session": True}
    return subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT, env=env, cwd=folder, **options)


def watch(process, seconds, signs, silence, say):
    began = time.monotonic()
    wall = time.time()
    memory = []
    next_word = began + 60.0
    while process.poll() is None:
        time.sleep(POLL_SECONDS)
        now = time.monotonic()
        resident = resident_megabytes(process.pid)
        if resident is not None:
            memory.append(resident)
        if time.time() - max(wall, last_sign_of_life(signs)) > silence:
            smoke.kill_tree(process)
            process.wait()
            return "no sign of life for %d seconds, the program was ended" % silence, memory
        if now - began > seconds + EXTRA_SECONDS:
            smoke.kill_tree(process)
            process.wait()
            return "still running %d seconds after its planned end, the program was ended" % EXTRA_SECONDS, memory
        if now >= next_word:
            next_word += 60.0
            say("  %d of %d minutes%s" % (int((now - began) / 60.0), int(seconds / 60.0 + 0.5), ", %.0f MB of memory" % resident if resident is not None else ""))
    return "", memory


def summary_of(name, report):
    if not isinstance(report, dict):
        return {}
    if name == "stress":
        frame = report.get("frameMs", {})
        return {
            "frames": report.get("frames"),
            "p50Ms": frame.get("p50"),
            "p99Ms": frame.get("p99"),
            "maxMs": frame.get("max"),
            "stallsOver1s": report.get("stallsOver1s"),
            "caughtErrors": report.get("caughtErrors"),
            "glErrors": report.get("glErrors"),
            "actions": sum(value for value in (report.get("actions") or {}).values() if isinstance(value, int)),
        }
    work = report.get("workMs") or {}
    return {
        "frames": report.get("frames"),
        "p50Ms": work.get("p50"),
        "p99Ms": work.get("p99"),
        "maxMs": work.get("max"),
        "missedFrames": report.get("missedFrames"),
        "glErrors": report.get("glErrors"),
        "pictureOk": report.get("pictureOk"),
    }


def run_part(args, name, seconds, media, folder, env, say):
    data = os.path.join(folder, "data-" + name)
    shutil.rmtree(data, ignore_errors=True)
    os.makedirs(data)
    report_path = os.path.join(folder, name + ".json")
    if os.path.exists(report_path):
        os.remove(report_path)
    log_path = os.path.join(data, "nyrexvj.log")
    command = [args.binary] + smoke.COMMON + arguments_for(name, seconds, media, args.seed, report_path)
    say("%s: %d minutes, %s" % (name, int(seconds / 60.0 + 0.5), PARTS[name]))
    record = {"name": name, "seconds": seconds, "command": command, "problems": [], "passed": False}
    began = time.monotonic()
    own_env = dict(env)
    own_env["NYREXVJ_DATA_DIR"] = data
    with open(os.path.join(folder, name + ".output.txt"), "wb") as output:
        try:
            process = start(command, own_env, folder, output)
        except OSError as error:
            record["problems"].append("the program could not be started: %s" % error)
            return record
        stopped, memory = watch(process, seconds, [log_path, report_path], args.silence, say)
    code = process.returncode
    record["ran_seconds"] = round(time.monotonic() - began, 1)
    record["exit_code"] = code
    if memory:
        record["memory_mb"] = {"first_minute": memory[min(len(memory) - 1, 60)], "largest": max(memory), "last": memory[-1]}
    log = smoke.read_text(log_path) or ""
    record["renderer"] = smoke.renderer_from_log(log)
    if os.path.exists(log_path):
        shutil.copyfile(log_path, os.path.join(folder, name + ".log"))
    problems = record["problems"]
    if stopped:
        problems.append(stopped)
    elif smoke.is_abnormal_exit(code):
        problems.append("the program crashed (%s)" % smoke.describe_exit(code))
    crash = smoke.crash_report_of(data)
    if crash is not None:
        problems.append("a crash report was written: %s" % (crash["reason"] or "no reason given"))
        with open(os.path.join(folder, name + ".crash-report.txt"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(crash["text"])
    report = read_json(report_path)
    record["summary"] = summary_of(name, report)
    if report is None:
        problems.append("the program left no report")
    elif not report.get("passed") and not stopped:
        problems.append("the program reports a failed run, see %s.json" % name)
    if not problems and code != 0:
        problems.append("the program ended with %s" % smoke.describe_exit(code))
    record["passed"] = not problems
    if record["passed"]:
        shutil.rmtree(data, ignore_errors=True)
    return record


class Display:
    def __init__(self, say):
        self.process = None
        self.name = None
        if not sys.platform.startswith("linux") or os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
            return
        server = shutil.which("Xvfb")
        if server is None:
            return
        reader, writer = os.pipe()
        self.process = subprocess.Popen([server, "-displayfd", str(writer), "-screen", "0", "1920x1080x24", "-nolisten", "tcp"], pass_fds=[writer], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(writer)
        with os.fdopen(reader) as answer:
            number = answer.readline().strip()
        if number:
            self.name = ":" + number
            say("No display was found, a virtual one is used (%s)" % self.name)

    def close(self):
        if self.process is not None:
            self.process.terminate()
            self.process.wait()


def markdown(result):
    lines = ["### Long run", "", "%s after %.0f minutes with %s." % ("Passed" if result["passed"] else "**Failed**", result["minutes"], result["renderer"] or "an unknown renderer"), ""]
    if result["renderer_class"] == "software-gl":
        lines += ["A software renderer on a virtual display. The run checks crashes, hangs, OpenGL errors and growth of memory, threads and handles. Its frame times say nothing about a graphics card.", ""]
    lines += ["| Part | Result | Minutes | Frames | Longest frame | Memory after a minute, at most, at the end |", "| --- | --- | --- | --- | --- | --- |"]
    for part in result["parts"]:
        summary = part.get("summary", {})
        memory = part.get("memory_mb")
        longest = summary.get("maxMs")
        cells = [
            part["name"],
            "passed" if part["passed"] else "; ".join(part["problems"]).replace("|", "/"),
            "%.0f" % (part.get("ran_seconds", 0.0) / 60.0),
            str(summary.get("frames", "")),
            "%.0f ms" % longest if isinstance(longest, (int, float)) else "",
            "%(first_minute)s, %(largest)s, %(last)s MB" % memory if memory else "",
        ]
        lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def parse(argv):
    parser = argparse.ArgumentParser(description="Runs NyrexVJ for a long time without anyone at the computer and says whether it held")
    parser.add_argument("binary", help="the program, for example build/NyrexVJ or NyrexVJ.exe")
    parser.add_argument("--minutes", type=float, default=120.0, help="length of all parts together (default 120)")
    media = parser.add_mutually_exclusive_group()
    media.add_argument("--media", help="folder with videos, pictures and models for a part of the run")
    media.add_argument("--make-media", metavar="FFMPEG", help="makes test videos and pictures with this FFmpeg program and uses them together with the models of the tests")
    parser.add_argument("--out", default="long-run", help="folder for logs and reports (default long-run)")
    parser.add_argument("--seed", type=int, default=1, help="start value of the random choices of the stress part")
    parser.add_argument("--silence", type=int, default=SILENCE_SECONDS, help="seconds without a line in the log or report after which the program counts as hung")
    parser.add_argument("--summary", default="", help="file to which a short table is added")
    args = parser.parse_args(argv)
    if not args.minutes > 0:
        parser.error("--minutes has to be more than 0")
    args.binary = os.path.abspath(args.binary)
    if not os.path.isfile(args.binary):
        parser.error("the program %s does not exist" % args.binary)
    if args.media:
        args.media = os.path.abspath(args.media)
        if not os.path.isdir(args.media):
            parser.error("the folder %s does not exist" % args.media)
    if args.make_media and shutil.which(args.make_media) is None:
        parser.error("the FFmpeg program %s does not exist" % args.make_media)
    return args


def main(argv=None, say=None):
    say = say or (lambda text: print(text, flush=True))
    args = parse(argv)
    folder = os.path.abspath(args.out)
    os.makedirs(folder, exist_ok=True)
    if args.make_media:
        args.media = os.path.join(folder, "made-media")
        if make_media(args.make_media, args.media, say) == 0:
            say("FAILED. No test video or picture could be made with %s" % args.make_media)
            return EXIT_FAILED
    display = Display(say)
    env = dict(os.environ)
    if display.name:
        env["DISPLAY"] = display.name
    result = {
        "schema": SCHEMA,
        "schema_version": SCHEMA_VERSION,
        "started_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "binary": args.binary,
        "platform": {"system": platform.system(), "release": platform.release(), "machine": platform.machine()},
        "minutes": args.minutes,
        "seed": args.seed,
        "passed": False,
        "parts": [],
    }
    path = os.path.join(folder, "long-run.json")
    try:
        for name, seconds in plan(args.minutes * 60.0, args.media):
            result["parts"].append(run_part(args, name, seconds, args.media, folder, env, say))
            smoke.write_json(path, result)
    finally:
        display.close()
    result["renderer"] = next((part["renderer"] for part in result["parts"] if part.get("renderer")), "")
    result["renderer_class"] = smoke.classify_renderer(result["renderer"]) if result["renderer"] else "unknown"
    result["passed"] = all(part["passed"] for part in result["parts"])
    smoke.write_json(path, result)
    say("")
    for part in result["parts"]:
        say("%s: %s" % (part["name"], "passed" if part["passed"] else "; ".join(part["problems"])))
        for key, value in part.get("summary", {}).items():
            if value is not None:
                say("  %s: %s" % (key, round(value, 2) if isinstance(value, float) else value))
        if "memory_mb" in part:
            say("  memory in MB: %(first_minute)s after a minute, %(largest)s at most, %(last)s at the end" % part["memory_mb"])
    if result["renderer_class"] == "software-gl":
        say("This was a software renderer. The frame times say nothing about a graphics card.")
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(markdown(result))
    say("%s. Logs and reports: %s" % ("PASSED" if result["passed"] else "FAILED", folder))
    return EXIT_PASSED if result["passed"] else EXIT_FAILED


if __name__ == "__main__":
    sys.exit(main())
