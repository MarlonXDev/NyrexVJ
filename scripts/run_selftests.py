import argparse
import importlib.util
import os
import re
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "tests", "data")
SCHEMA = "nyrexvj-selftest-run"
LONG_RUN = ["--audio-demo", "--frames", "100000"]
SHOWN_LINES = 120
PARTS = {
    "basics": [
        ("check-shaders", ["--check-shaders"], 900),
        ("live", ["--live-selftest"], 600),
        ("api", ["--api-selftest"], 600),
        ("transport", ["--transport-selftest"], 1200),
        ("output", ["--output-selftest"], 900),
        ("routing", ["--routing-selftest", "30"], 600),
        ("record", ["--record-selftest"], 1200),
        ("video", ["--video-selftest", DATA], 900),
        ("stress", ["--stress", "240"], 900),
    ],
    "interface": [
        ("interface", LONG_RUN + ["--interface-uitest"], 4500),
    ],
    "picture": [
        ("shaders", ["--shader-selftest"], 2400),
        ("scenes", ["--scene-selftest", os.path.join(DATA, "models")], 900),
        ("offline", ["--offline-selftest"], 1500),
        ("transform", ["--transform-selftest"], 900),
        ("modal", ["--audio-demo", "--modal-selftest"], 600),
        ("shader-editor", ["--shader-editor-selftest", "30"], 900),
        ("netsync", ["--netsync-selftest"], 600),
        ("failover", ["--failover-selftest"], 600),
        ("graphics-memory", ["--gpu-diag-selftest"], 900),
    ],
}


def load_smoke_run():
    spec = importlib.util.spec_from_file_location("nyrexvj_smoke_run", os.path.join(HERE, "smoke_run.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


smoke = load_smoke_run()


def failed_lines(text):
    lines = [line.rstrip() for line in text.splitlines() if re.search(r"\bfailed\b", line, re.IGNORECASE) and not re.search(r"\b0 failed\b|\"failed\": 0|: passed", line)]
    seen = []
    for line in lines:
        if line not in seen:
            seen.append(line)
    return seen


def run_one(binary, work, name, extra, timeout):
    data_dir = os.path.join(work, "data", name)
    files = os.path.join(work, "files")
    os.makedirs(data_dir, exist_ok=True)
    os.makedirs(files, exist_ok=True)
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = data_dir
    output_path = os.path.join(files, name + ".output.txt")
    command = [binary] + smoke.COMMON + extra + ["--bench-out", os.path.join(files, name + ".json")]
    run = smoke.run_process(command, env, ROOT, timeout, output_path)
    output = smoke.read_text(output_path) or ""
    log = smoke.read_text(os.path.join(data_dir, "nyrexvj.log")) or ""
    if log:
        with open(os.path.join(files, name + ".log"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(log)
    crash = smoke.crash_report_of(data_dir)
    if crash is not None:
        with open(os.path.join(files, name + ".crash-report.txt"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(smoke.read_text(os.path.join(data_dir, "recovery", "crash-report.txt")) or "")
    code = run["exit_code"]
    problems = []
    if not run["started"]:
        problems.append("the program could not be started: %s" % run["error"])
    elif run["timed_out"]:
        problems.append("no end after %d s" % timeout)
    elif code != 0:
        problems.append("the program ended with %s" % smoke.describe_exit(code))
    if crash is not None:
        problems.append("a crash report was written (%s)" % (crash["reason"] or "no reason given"))
    if any(marker in output + log for marker in smoke.NO_CONTEXT_MARKERS):
        problems.append("no OpenGL 3.3 core context could be created")
    return {
        "name": name,
        "passed": not problems,
        "problems": problems,
        "exit_code": code,
        "seconds": run["seconds"],
        "renderer": smoke.renderer_from_log(log),
        "failed_lines": failed_lines(output + "\n" + log)[:SHOWN_LINES] if problems else [],
        "crash_report": crash["text"] if crash is not None else "",
        "tail": output.splitlines()[-SHOWN_LINES:] if problems else [],
    }


def show(result):
    print("%-16s %s (%s, %.1f s)" % (result["name"], "passed" if result["passed"] else "FAILED", smoke.describe_exit(result["exit_code"]), result["seconds"]), flush=True)
    for problem in result["problems"]:
        print("    - %s" % problem)
    for title, lines in (("failed", result["failed_lines"]), ("crash report", result["crash_report"].splitlines()), ("last lines", result["tail"])):
        if lines:
            print("    %s:" % title)
            for line in lines:
                print("      %s" % line)
    sys.stdout.flush()


def markdown(part, results):
    lines = ["### Self tests of the program: %s" % part, "", "| Self test | Result | Exit | Seconds | Detail |", "| --- | --- | --- | --- | --- |"]
    for result in results:
        lines.append("| %s | %s | %s | %.1f | %s |" % (result["name"], "passed" if result["passed"] else "failed", smoke.describe_exit(result["exit_code"]), result["seconds"], "; ".join(result["problems"]).replace("|", "/")))
    renderers = sorted({result["renderer"] for result in results if result["renderer"]})
    lines += ["", "Renderer: %s" % (", ".join(renderers) or "unknown")]
    return "\n".join(lines) + "\n"


def readable_output():
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")


def main(argv=None):
    readable_output()
    parser = argparse.ArgumentParser(description="Runs the self tests that are built into NyrexVJ one after the other, each with an empty data folder and a time limit, and goes on after a failure")
    parser.add_argument("--binary", required=True)
    parser.add_argument("--part", choices=sorted(PARTS) + ["all"], default="all")
    parser.add_argument("--only", action="append", default=[], help="run only the self test with this name, can be given more than once")
    parser.add_argument("--work", default="")
    parser.add_argument("--summary", default="")
    args = parser.parse_args(argv)
    if not os.path.isfile(args.binary):
        print("the program file does not exist: %s" % args.binary)
        return 2
    chosen = [entry for part in (sorted(PARTS) if args.part == "all" else [args.part]) for entry in PARTS[part]]
    if args.only:
        chosen = [entry for entry in chosen if entry[0] in args.only]
        if not chosen:
            print("no self test has this name")
            return 2
    work = os.path.abspath(args.work) if args.work else tempfile.mkdtemp(prefix="nyrexvj-selftests-")
    started = time.monotonic()
    results = []
    for name, extra, timeout in chosen:
        result = run_one(os.path.abspath(args.binary), work, name, extra, timeout)
        show(result)
        results.append(result)
        smoke.write_json(os.path.join(work, "files", "selftests.json"), {"schema": SCHEMA, "part": args.part, "results": results})
    failed = [result["name"] for result in results if not result["passed"]]
    print("%d of %d self tests passed in %.0f s%s" % (len(results) - len(failed), len(results), time.monotonic() - started, ", failed: " + ", ".join(failed) if failed else ""))
    print("the files are in %s" % os.path.join(work, "files"))
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(markdown(args.part, results))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
