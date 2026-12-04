import argparse
import json
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

EXIT_NOT_RUN = 77
WATCH = "black-seconds=1.5,freeze-seconds=2,stall-seconds=0.6,grace-seconds=0.5"
COMMON = ["--fresh", "--no-update-check", "--no-welcome", "--no-plugins"]


def split_command(text):
    if not text:
        return []
    return shlex.split(text, posix=(os.name != "nt"))


def run_case(binary, launcher, work, name, spec, watch, fault, timeout):
    data_dir = os.path.join(work, name + "-data")
    tmp_dir = os.path.join(work, name + "-tmp")
    os.makedirs(data_dir, exist_ok=True)
    os.makedirs(tmp_dir, exist_ok=True)
    out_path = os.path.join(work, name + ".json")
    command = list(launcher) + [binary] + COMMON + ["--soak", spec, "--bench-out", out_path]
    if watch is not None:
        command += ["--soak-watch", watch]
    if fault:
        command += ["--soak-fault", fault]
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = data_dir
    env["TMPDIR"] = tmp_dir
    env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
    started = time.time()
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout, env=env)
    except (OSError, subprocess.TimeoutExpired) as error:
        return {"name": name, "ran": False, "error": str(error), "seconds": time.time() - started}
    report = None
    if os.path.exists(out_path):
        try:
            with open(out_path, "r", encoding="utf-8") as handle:
                report = json.load(handle)
        except (OSError, ValueError):
            report = None
    return {"name": name, "ran": True, "exit": done.returncode, "report": report, "tail": (done.stdout + done.stderr)[-400:], "seconds": time.time() - started}


def within(value, low, high):
    return low <= value <= high


def checks_for(result, expect):
    problems = []
    if not result.get("ran"):
        return ["did not run: %s" % result.get("error")]
    if "exit" in expect and result["exit"] != expect["exit"]:
        problems.append("exit code %s, expected %s" % (result["exit"], expect["exit"]))
    report = result.get("report")
    if expect.get("no_report"):
        return problems
    if report is None:
        return problems + ["no report was written"]
    picture = report.get("picture")
    if not isinstance(picture, dict):
        return problems + ["the report has no picture block"]
    if "pictureOk" not in report or report["pictureOk"] != picture.get("ok"):
        problems.append("pictureOk and picture.ok differ or are missing")
    for key, wanted in expect.get("equals", {}).items():
        if picture.get(key) != wanted:
            problems.append("picture.%s is %r, expected %r" % (key, picture.get(key), wanted))
    for key, (low, high) in expect.get("range", {}).items():
        value = picture.get(key)
        if not isinstance(value, (int, float)) or not within(value, low, high):
            problems.append("picture.%s is %r, expected %s to %s" % (key, value, low, high))
    for key in expect.get("present", []):
        if key not in picture:
            problems.append("picture.%s is missing" % key)
    if "passed" in expect and report.get("passed") != expect["passed"]:
        problems.append("passed is %r, expected %r" % (report.get("passed"), expect["passed"]))
    for kind, cause in expect.get("events", []):
        found = any(e.get("kind") == kind and (cause is None or e.get("cause") == cause) for e in picture.get("events", []))
        if not found:
            problems.append("no %s event with cause %s" % (kind, cause))
    return problems


def cases(seconds):
    base = "%d,30,baseline,540" % seconds
    return [
        ("normal", base, WATCH, "", {"exit": 0, "passed": True, "equals": {"ok": True, "blackAlarms": 0, "freezeAlarms": 0, "enabled": True, "available": True}, "range": {"samples": (30, 100000)}, "present": ["probe", "params", "meanLuma", "events", "injected"]}),
        ("black", base, WATCH, "black@5:6", {"exit": 0, "passed": True, "equals": {"ok": False, "blackAlarms": 1, "freezeAlarms": 0, "recoveries": 1}, "range": {"longestBlackSeconds": (5.0, 8.0), "recoverySecondsMax": (5.0, 8.0)}, "events": [("black", "picture")]}),
        ("freeze", base, WATCH, "freeze@5:6", {"exit": 0, "equals": {"ok": False, "freezeAlarms": 1, "blackAlarms": 0}, "range": {"longestFreezeSeconds": (5.0, 8.0)}, "events": [("freeze", "picture")]}),
        ("stall", base, WATCH, "stall@5:4", {"exit": 0, "equals": {"ok": False, "stalls": 1, "freezeAlarms": 1, "blackAlarms": 0}, "range": {"longestStallSeconds": (3.8, 6.0), "longestFreezeSeconds": (3.8, 6.0), "watchdogAlarms": (1, 3)}, "events": [("freeze", "stall"), ("stall", "stall")]}),
        ("blackout", base, WATCH, "blackout@5:6", {"exit": 0, "equals": {"ok": True, "blackAlarms": 0, "freezeAlarms": 0}, "range": {"intendedBlackSeconds": (3.0, 8.0)}}),
        ("fade", base, WATCH, "fade@5:8", {"exit": 0, "equals": {"ok": True, "blackAlarms": 0, "freezeAlarms": 0}, "range": {"intendedBlackSeconds": (2.0, 8.0)}}),
        ("still", base, WATCH, "still@5:6", {"exit": 0, "equals": {"ok": True, "blackAlarms": 0, "freezeAlarms": 0}}),
        ("strict-black", base, WATCH + ",strict", "black@5:6", {"exit": 2, "passed": False, "equals": {"ok": False, "strict": True, "blackAlarms": 1}}),
        ("off", "8,30,baseline,540", "off", "", {"exit": 0, "equals": {"enabled": False, "ok": True}}),
        ("bad-fault", "8,30,baseline,540", WATCH, "explode@1", {"exit": 1, "no_report": True}),
        ("bad-watch", "8,30,baseline,540", "black-seconds=abc", "", {"exit": 1, "no_report": True}),
    ]


def main():
    parser = argparse.ArgumentParser(description="Runs short soaks with injected picture faults and checks the picture block of the report")
    parser.add_argument("binary", help="path of the NyrexVJ program")
    parser.add_argument("--launcher", default=None, help="prefix command, for example 'xvfb-run -a'; default: xvfb-run -a when there is no display")
    parser.add_argument("--seconds", type=int, default=16, help="length of every soak")
    parser.add_argument("--timeout", type=int, default=240)
    parser.add_argument("--only", default="", help="comma separated case names")
    parser.add_argument("--out", default="", help="write the results as JSON")
    parser.add_argument("--work", default="", help="work folder, a temporary one by default")
    args = parser.parse_args()

    if not os.path.exists(args.binary):
        print("not run: %s does not exist" % args.binary)
        return EXIT_NOT_RUN
    launcher_text = args.launcher
    if launcher_text is None:
        has_display = bool(os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")) or os.name == "nt"
        launcher_text = "" if has_display else "xvfb-run -a"
    launcher = split_command(launcher_text)
    if launcher and shutil.which(launcher[0]) is None:
        print("not run: %s is not installed" % launcher[0])
        return EXIT_NOT_RUN

    work = args.work or tempfile.mkdtemp(prefix="soakwatch-")
    os.makedirs(work, exist_ok=True)
    wanted = set(name for name in args.only.split(",") if name)
    results = []
    failed = 0
    for name, spec, watch, fault, expect in cases(args.seconds):
        if wanted and name not in wanted:
            continue
        result = run_case(os.path.abspath(args.binary), launcher, work, name, spec, watch, fault, args.timeout)
        problems = checks_for(result, expect)
        report = result.get("report") or {}
        picture = report.get("picture") or {}
        summary = {"case": name, "fault": fault, "exit": result.get("exit"), "seconds": round(result["seconds"], 1), "problems": problems}
        for key in ("blackAlarms", "freezeAlarms", "stalls", "longestBlackSeconds", "longestFreezeSeconds", "longestStallSeconds", "intendedBlackSeconds", "recoverySecondsMax", "watchdogAlarms", "samples"):
            if key in picture:
                summary[key] = picture[key]
        results.append(summary)
        print("%-13s exit=%-4s %5.1fs %s" % (name, result.get("exit"), result["seconds"], "OK" if not problems else "FAILED"))
        for problem in problems:
            print("    - " + problem)
            failed += 1
        if problems and result.get("tail"):
            print("    log tail: " + result["tail"].replace("\n", " | ")[-300:])
    print("%d cases, %d problems" % (len(results), failed))
    if args.out:
        with open(args.out, "w", encoding="utf-8") as handle:
            json.dump({"schema": "nyrexvj-soak-watch-test", "version": 1, "cases": results, "problems": failed}, handle, indent=2)
            handle.write("\n")
    if not args.work:
        shutil.rmtree(work, ignore_errors=True)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
