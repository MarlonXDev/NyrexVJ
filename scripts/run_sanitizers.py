import argparse
import os
import re
import resource
import stat
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_selftests as selftests

smoke = selftests.smoke
ROOT = os.path.dirname(HERE)
SCHEMA = "nyrexvj-sanitizer-run"
SUPPRESSIONS = os.path.join(ROOT, "tests", "sanitizers", "tsan.supp")
STACK_BYTES = 64 * 1024 * 1024
SHOWN_REPORTS = 25
SHOWN_FRAMES = 6
SHOWN_LINES = 28
RAW_REPORTS = 12
RAW_LINES = 90
OUTPUT_LINES = 400
CELL_LETTERS = 120
KINDS = {"address": "AddressSanitizer and UndefinedBehaviorSanitizer", "thread": "ThreadSanitizer"}
TEST_LIMIT = 5400
SHORTEST_STRESS = 5
LONGEST_STRESS = 3600
PROGRAM = {
    "stress": [("stress", ["--resolution", "0", "--stress"], 900)],
    "interface": [("interface", selftests.LONG_RUN + ["--interface-uitest"], 6000)],
    "media": [
        ("record", ["--record-selftest"], 1500),
        ("offline", ["--offline-selftest"], 2100),
        ("output", ["--output-selftest"], 900),
    ],
}
TWO_PROGRAMS = 8
SCRIPTS = {
    "media": [
        ("stream-output", "test_stream_output.py", 4200),
        ("stream-input", "test_stream_input.py", 1800),
    ],
    "network": [("two-programs-%d" % (number + 1), "test_netsync_two_instances.py", 600) for number in range(TWO_PROGRAMS)] + [("standby", "test_failover_two_instances.py", 900)],
}
WITH_FFMPEG = ("test_stream_output.py", "test_stream_input.py")
PARTS = ["tests"] + sorted(set(PROGRAM) | set(SCRIPTS))
CRASH_TESTS = ("nvj_crash_report_tests", "nvj_crash_restart_tests")
LEFT_BEHIND = (
    ("thread leak", r"tests/test_record\.cpp", "testHangingTarget"),
    ("Direct leak", r"tests/plugins/\w+_plugin\.c", "create"),
)
NOISE = re.compile(r"ALSA lib|GLFW error|amfrt|\bAMF\b")
CRASHES = ("SEGFAULT", "Subprocess aborted", "ILLEGAL", "NUMERICAL", "OTHER_FAULT", "BAD_COMMAND", "Not Run", "Timeout")
ON_PURPOSE_FILES = (
    "tests/plugins/broken_plugin.c",
    "tests/plugins/effect_plugin.c",
    "tests/plugins/sync_plugin.c",
    "tests/plugins/typed_plugin.c",
    "tests/test_crash_report.cpp",
    "tests/test_redact_reports.cpp",
)
ON_PURPOSE_TITLES = re.compile(r"^(SEGV|ABRT|FPE|(load|store) (of|to) null pointer)")

FRAME = re.compile(r"^\s*#\d+\s+(?:0x[0-9a-fA-F]+\s+in\s+)?(.+)$")
PLACE = re.compile(r"\s((?:[A-Za-z]:)?[^\s:()]+):(\d+)(?::\d+)?(?=\s|$)")
MODULE = re.compile(r"\s\(([^()\s]*?([^/()\s]+))\+0x[0-9a-fA-F]+\)")
OWN = re.compile(r"(?:^|/)((?:src|tests|plugins)/(?:[\w.-]+/)*[\w.-]+\.(?:c|cc|cpp|h|hpp|m|mm))$")
FOREIGN = re.compile(r"/_deps/|/third_party/|^/usr/|libsanitizer|sysdeps|-src/|/gcc/")
RUNTIME = re.compile(r"libsanitizer|^/usr/include/|/c\+\+/|sysdeps|^(?:\.\./)?(?:nptl|csu|stdlib|posix|string|malloc)/")
RUNTIME_MODULES = ("libasan", "libubsan", "libtsan", "liblsan", "libstdc++", "libc.so")
MEMORY = re.compile(r"^==(?:[^=]*==)?\d+==ERROR: (?:Address|Thread)Sanitizer: (.+)$")
THREADS = re.compile(r"^WARNING: ThreadSanitizer: (.+?)(?: \(pid=\d+\))?$")
UNDEFINED = re.compile(r"^(\S+):(\d+):(\d+): runtime error: (.+)$")
LEAK = re.compile(r"^((?:Direct|Indirect) leak) of (\d+) byte\(s\) in (\d+) object\(s\) allocated from:$")
FATAL = re.compile(r"^(?:==.*==)?(?:(?:FATAL|ERROR): )?(?:Address|Thread|Leak|UndefinedBehavior)Sanitizer:? ((?:CHECK failed|unexpected memory mapping|failed to allocate|cannot|can't|can not allocate).*)$")
END = re.compile(r"^(SUMMARY: |={18,}$|==(?:[^=]*==)?\d+==ABORTING)")
ORIGIN = re.compile(r"created (?:by|at)|^\s*Location is|is located in")
CTEST_NAME = re.compile(r"^\d+/\d+ Testing: (\S+)$")
CTEST_FAILED = re.compile(r"^\s+\d+ - (\S+) \(([^()]+)\)(?:\s.*)?$")
ENDED = re.compile(r"^FAIL (.+ ends normally) \((-?\d+)\)$")
HIDDEN = re.compile(r"^(\d+) (?:race|mutex|thread|signal|deadlock):(\S+)$")


def own_path(path):
    if not path or FOREIGN.search(path):
        return ""
    found = OWN.search(path)
    return found.group(1) if found else ""


def frame_of(line):
    found = FRAME.match(line)
    if not found:
        return None
    rest = re.sub(r"\s+\(BuildId: [0-9a-f]+\)", "", found.group(1))
    place = None
    for place in PLACE.finditer(" " + rest):
        pass
    path = place.group(1) if place else ""
    number = place.group(2) if place else ""
    name = (" " + rest)[: place.start()] if place else rest
    module = MODULE.search(" " + rest)
    if module and not place:
        name = (" " + rest)[: module.start()]
    name = name.replace("<null>", "").strip()
    if path in ("<null>", ""):
        path = ""
    return {"name": name or (module.group(2) if module else "?"), "path": path, "line": number, "module": module.group(2) if module else "", "own": own_path(path)}


def place_of(frame):
    if frame["own"]:
        return "%s:%s" % (frame["own"], frame["line"])
    if frame["path"]:
        return "%s:%s" % (os.path.basename(frame["path"]), frame["line"])
    return frame["module"]


def in_runtime(frame):
    return frame["name"] == "_start" or bool(RUNTIME.search(frame["path"])) or (not frame["path"] and frame["module"].startswith(RUNTIME_MODULES))


class Report:
    def __init__(self, family, title, source, path="", position=""):
        self.family = family
        self.title = title
        self.source = source
        self.path = path
        self.position = position
        self.sections = [{"head": "", "frames": []}]
        self.raw = []

    def keep(self, line):
        if len(self.raw) < RAW_LINES:
            self.raw.append(line)

    def add(self, line):
        self.keep(line)
        frame = frame_of(line)
        if frame is not None:
            self.sections[-1]["frames"].append(frame)
            return True
        if line.strip() and not line.startswith("=="):
            self.sections.append({"head": line.strip(), "frames": []})
        return False

    def stacks(self):
        return [section for section in self.sections if section["frames"]]

    def judged_stacks(self):
        stacks = self.stacks()
        if self.title.startswith("thread leak"):
            return stacks
        return [section for section in stacks if not ORIGIN.search(section["head"])]

    def first_place(self):
        for section in self.judged_stacks():
            for frame in section["frames"]:
                if not in_runtime(frame):
                    return frame
        return None

    def own(self):
        if self.family in ("undefined", "leaks"):
            first = self.first_place()
            return bool(own_path(self.path)) or (first is not None and bool(first["own"]))
        return any(frame["own"] for section in self.judged_stacks() for frame in section["frames"])

    def reached_from(self):
        for section in self.judged_stacks():
            for frame in section["frames"]:
                if frame["own"]:
                    return "%s  %s" % (frame["name"], place_of(frame))
        return ""

    def left_behind(self):
        frames = [frame for section in self.stacks() for frame in section["frames"]]
        return any(self.title.startswith(title) and re.fullmatch(path, frame["own"]) and re.search(r"\b%s\b" % name, frame["name"]) for title, path, name in LEFT_BEHIND for frame in frames)

    def on_purpose(self):
        if "leak" in self.title:
            return self.left_behind()
        places = [own_path(self.path)] + [frame["own"] for section in self.judged_stacks()[:1] for frame in section["frames"]]
        first = next((place for place in places if place), "")
        return first in ON_PURPOSE_FILES and bool(ON_PURPOSE_TITLES.search(self.title))

    def key(self):
        parts = [self.family, re.sub(r"0x[0-9a-fA-F]+|\d+(?:\.\d+)?(?:e[+-]?\d+)?", "N", self.title)]
        if self.path:
            return tuple(parts + ["%s:%s" % (own_path(self.path) or self.path, self.position)])
        for section in self.judged_stacks()[:2]:
            frames = [frame for frame in section["frames"] if frame["own"]] or [frame for frame in section["frames"] if not in_runtime(frame)] or section["frames"]
            parts.append("%s %s" % (frames[0]["name"], place_of(frames[0])))
        return tuple(parts)

    def lines(self):
        shown = []
        if self.path:
            shown.append("%s:%s" % (own_path(self.path) or self.path, self.position))
        for section in self.stacks():
            if section["head"]:
                shown.append(re.sub(r" at 0x[0-9a-fA-F]+| \(tid=\d+, \w+\)| \(BuildId: [0-9a-f]+\)", "", section["head"]))
            frames = [frame for frame in section["frames"] if not in_runtime(frame)] or section["frames"]
            for frame in frames[:SHOWN_FRAMES]:
                shown.append("    %s  %s" % (frame["name"], place_of(frame)))
            if len(frames) > SHOWN_FRAMES:
                shown.append("    and %d more" % (len(frames) - SHOWN_FRAMES))
        return shown[:SHOWN_LINES]


def reports_in(text, source=""):
    found = []
    current = None
    hidden = {}
    for line in text.splitlines():
        line = line.rstrip()
        test = CTEST_NAME.match(line)
        if test:
            source = test.group(1)
            current = None
            continue
        matched = HIDDEN.match(line)
        if matched:
            hidden[matched.group(2)] = hidden.get(matched.group(2), 0) + int(matched.group(1))
            continue
        memory = MEMORY.match(line)
        threads = THREADS.match(line)
        undefined = UNDEFINED.match(line)
        leak = LEAK.match(line)
        fatal = FATAL.match(line)
        if memory:
            title = re.split(r" on (?:unknown )?(?:address|0x)|: memory ranges| \(pc | in thread ", memory.group(1))[0]
            current = Report("memory", title.strip(), source)
        elif threads:
            current = Report("threads", threads.group(1), source)
        elif undefined:
            current = Report("undefined", undefined.group(4), source, undefined.group(1), ":".join(undefined.group(2, 3)))
        elif leak:
            current = Report("leaks", leak.group(1), source)
        elif fatal:
            current = Report("stopped", fatal.group(1), source)
        elif current is None:
            continue
        elif END.match(line):
            current = None
            continue
        elif current.family in ("undefined", "leaks"):
            if not current.add(line):
                current = None
            continue
        else:
            current.add(line)
            continue
        current.keep(line)
        found.append(current)
    if any(report.title == "Direct leak" for report in found):
        found = [report for report in found if report.title != "Indirect leak"]
    return found, hidden


def grouped(reports):
    groups = {}
    for report in reports:
        own = report.family == "stopped" or report.own()
        entry = groups.setdefault(report.key(), {"family": report.family, "title": report.title, "own": own, "on_purpose": report.on_purpose(), "count": 0, "from": [], "reached": [], "lines": report.lines(), "raw": report.raw})
        entry["count"] += 1
        reached = "" if own else report.reached_from()
        if reached and reached not in entry["reached"]:
            entry["reached"].append(reached)
        if report.source and report.source not in entry["from"]:
            entry["from"].append(report.source)
    return sorted(groups.values(), key=lambda entry: (entry["on_purpose"], not entry["own"], entry["family"], -entry["count"], entry["title"]))


def source_of(name):
    parts = name.split(".")
    return parts[1] if len(parts) > 2 and parts[-1].isdigit() else parts[0]


def read_folder(files):
    reports = []
    hidden = {}
    for folder, _, names in sorted(os.walk(files)):
        for name in sorted(names):
            in_reports = os.path.basename(folder) == "reports"
            if not in_reports and not name.endswith((".output.txt", ".stderr.txt")):
                continue
            text = smoke.read_text(os.path.join(folder, name), 200000000) or ""
            found, count = reports_in(text, source_of(name))
            reports += found
            for library, times in count.items():
                hidden[library] = hidden.get(library, 0) + times
    return grouped(reports), hidden


def options_for(kind, reports, name, program):
    common = "log_path=%s:log_exe_name=1" % os.path.join(reports, name)
    signals = "handle_segv=2:handle_sigbus=2:handle_sigfpe=2:handle_sigill=2" if program else "handle_segv=1"
    if kind == "thread":
        return {"TSAN_OPTIONS": "%s:suppressions=%s:%s:history_size=4:second_deadlock_stack=1:print_suppressions=1:allocator_may_return_null=1" % (common, SUPPRESSIONS, signals)}
    leaks = 0 if program else 1
    return {
        "ASAN_OPTIONS": "%s:halt_on_error=0:detect_leaks=%d:%s:detect_stack_use_after_return=1:strict_string_checks=1:detect_odr_violation=1:quarantine_size_mb=64:allocator_may_return_null=1" % (common, leaks, signals),
        "UBSAN_OPTIONS": "print_stacktrace=1:log_path=%s:log_exe_name=1" % os.path.join(reports, name + "-later"),
    }


def failed_tests(output):
    listed = output.split("The following tests FAILED:")
    if len(listed) < 2:
        return []
    return [(found.group(1), found.group(2)) for found in (CTEST_FAILED.match(line) for line in listed[-1].splitlines()) if found]


def show(title, lines):
    print("::group::%s" % title)
    for line in lines:
        print("| " + line)
    print("::endgroup::", flush=True)


def show_failed_tests(log, names):
    source = ""
    outputs = {}
    for line in log.splitlines():
        found = CTEST_NAME.match(line)
        source = found.group(1) if found else source
        outputs.setdefault(source, []).append(line)
    for name in names:
        lines = [line for line in outputs.get(name, []) if line.strip()]
        if lines:
            show("%s failed" % name, lines[-OUTPUT_LINES:])


def show_raw(groups):
    for entry in [entry for entry in groups if not entry["on_purpose"]][:RAW_REPORTS]:
        show("%s: %s" % (entry["family"], entry["title"]), entry["raw"])


def result_of(name, run, problems, attention, limit):
    if not run["started"]:
        problems.insert(0, "could not be started: %s" % run["error"])
    elif run["timed_out"]:
        problems.insert(0, "no end after %d s" % limit)
    elif smoke.is_abnormal_exit(run["exit_code"]):
        problems.insert(0, smoke.describe_exit(run["exit_code"]))
    elif run["exit_code"] != 0 and not problems and not attention:
        attention.append(smoke.describe_exit(run["exit_code"]))
    return {"name": name, "seconds": run["seconds"], "exit_code": run["exit_code"], "problems": problems, "attention": attention}


def run_tests(args, files, env):
    output_path = os.path.join(files, "ctest.txt")
    log_path = os.path.join(args.build, "Testing", "Temporary", "LastTest.log")
    if os.path.exists(log_path):
        os.remove(log_path)
    command = ["ctest", "--test-dir", args.build, "--output-on-failure", "--no-tests=error", "--timeout", "900", "-E", "^(%s)$" % "|".join(CRASH_TESTS)]
    if args.kind == "thread":
        command += ["-L", "^threads$"]
    run = smoke.run_process(command, env, ROOT, TEST_LIMIT, output_path)
    output = smoke.read_text(output_path) or ""
    log = smoke.read_text(log_path, 200000000) or ""
    with open(os.path.join(files, "tests.output.txt"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write(log)
    problems = []
    attention = []
    failed = failed_tests(output)
    for name, how in failed:
        (problems if how in CRASHES else attention).append("%s (%s)" % (name, how))
    found = re.search(r"^\d+% tests passed.*$", output, re.MULTILINE)
    print(found.group(0) if found else output[-2000:], flush=True)
    show_failed_tests(log, [name for name, _ in failed])
    return result_of("unit tests", run, problems, attention, TEST_LIMIT)


def not_built(name):
    return {"name": name, "seconds": 0.0, "exit_code": None, "problems": ["the program was not built"], "attention": []}


def run_program(args, files, work, name, extra, limit):
    if not os.path.isfile(args.binary):
        return not_built(name)
    sender = os.path.join(args.build, "fake_ndi.so")
    if name == "output" and os.path.isfile(sender):
        os.environ["NYREXVJ_NDI_LIB"] = sender
    else:
        os.environ.pop("NYREXVJ_NDI_LIB", None)
    if name == "stress":
        extra = extra + [str(args.stress_seconds)]
        limit += args.stress_seconds
    result = selftests.run_one(args.binary, work, name, extra, limit)
    serious = [text for text in result["problems"] if not re.match(r"the program ended with exit code \d+$", text)]
    failed = [line for line in result["failed_lines"] if not NOISE.search(line)] if result["problems"] else []
    if failed:
        show("%s: what failed" % name, failed)
    attention = [text for text in result["problems"] if text not in serious] + failed[:8]
    return {"name": name, "seconds": result["seconds"], "exit_code": result["exit_code"], "problems": serious, "attention": attention}


def run_script(args, files, work, name, script, limit):
    if not os.path.isfile(args.binary):
        return not_built(name)
    folder = os.path.join(work, name)
    os.makedirs(folder, exist_ok=True)
    stand_in = os.path.join(folder, "NyrexVJ")
    with open(stand_in, "w", encoding="utf-8", newline="\n") as handle:
        handle.write('#!/bin/sh\nexec "%s" "$@" 2>> "%s.$$.stderr.txt"\n' % (args.binary, os.path.join(files, name)))
    os.chmod(stand_in, os.stat(stand_in).st_mode | stat.S_IXUSR)
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = os.path.join(folder, "data")
    env["TMPDIR"] = folder
    output_path = os.path.join(files, name + ".output.txt")
    report = os.path.join(files, name + ".json")
    command = [sys.executable, "-B", "-u", os.path.join(HERE, script)]
    command += ["--binary", stand_in, "--ffmpeg", args.ffmpeg, "--work", folder, "--out", report] if script in WITH_FFMPEG else [stand_in, "--output", report]
    run = smoke.run_process(command, env, ROOT, limit, output_path)
    lines = [line.rstrip() for line in (smoke.read_text(output_path) or "").splitlines()]
    problems = []
    attention = []
    if run["exit_code"] != 0:
        show("%s: its output" % name, lines[-OUTPUT_LINES:])
        ended = [found for found in map(ENDED.match, lines) if found and smoke.is_abnormal_exit(int(found.group(2)))]
        problems = ["%s: %s" % (found.group(1), smoke.describe_exit(int(found.group(2)))) for found in ended]
        attention = [line.strip() for line in lines if re.search(r"\bFAILED\b|^FAIL |scenarios passed", line) and not any(found.string == line for found in ended)][:20]
    return result_of(name, run, problems, attention, limit)


def run_part(args, part, files, work):
    reports = os.path.join(files, "reports")
    os.makedirs(reports, exist_ok=True)
    os.environ.pop("NYREXVJ_DATA_DIR", None)
    results = []

    def using(name, program):
        os.environ.update(options_for(args.kind, reports, name, program))

    def note(result):
        state = "; ".join(result["problems"] + result["attention"]) or "ended normally"
        print("%-14s %.0f s: %s" % (result["name"], result["seconds"], state), flush=True)
        results.append(result)

    if part == "tests":
        using("tests", False)
        data = os.path.join(work, "data", "tests")
        os.makedirs(data, exist_ok=True)
        note(run_tests(args, files, dict(os.environ)))
        return results
    for name, extra, limit in PROGRAM.get(part, []):
        using(name, True)
        note(run_program(args, files, work, name, extra, limit))
    for name, script, limit in SCRIPTS.get(part, []):
        if args.ffmpeg or script not in WITH_FFMPEG:
            using(name, True)
            note(run_script(args, files, work, name, script, limit))
        else:
            print("%-14s not run, no FFmpeg program was given" % name, flush=True)
    return results


def markdown(kind, results, groups, hidden):
    own = [group for group in groups if group["own"] and not group["on_purpose"]]
    others = [group for group in groups if not group["own"] and not group["on_purpose"]]
    lines = ["### %s" % KINDS.get(kind, "Sanitizer reports"), ""]
    lines.append("%d different reports with our own functions (%d in total), %d different reports only inside libraries (%d in total)." % (len(own), sum(group["count"] for group in own), len(others), sum(group["count"] for group in others)))
    crashes = sum(group["count"] for group in groups if group["on_purpose"])
    if crashes:
        lines.append("%d reports come from tests that do this on purpose." % crashes)
    if hidden:
        lines.append("Hidden by tests/sanitizers/tsan.supp: " + ", ".join("%s (%d)" % (library, hidden[library]) for library in sorted(hidden)) + ".")
    if results:
        lines += ["", "| Run | Seconds | Crash, hang or not started | Failed checks without a report (often only slow) |", "| --- | --- | --- | --- |"]
        for result in results:
            cells = [" / ".join(text if len(text) <= CELL_LETTERS else text[:CELL_LETTERS] + " ..." for text in result[key]).replace("|", "/") for key in ("problems", "attention")]
            lines.append("| %s | %.0f | %s | %s |" % (result["name"], result["seconds"], cells[0], cells[1]))
    for group in own[:SHOWN_REPORTS]:
        lines += ["", "**%s: %s**, %d times%s" % (group["family"], group["title"], group["count"], ", in " + ", ".join(group["from"][:6]) if group["from"] else ""), "", "```"]
        lines += group["lines"] + ["```"]
    if len(own) > SHOWN_REPORTS:
        lines += ["", "%d more are in sanitizers.json." % (len(own) - SHOWN_REPORTS)]
    if others:
        lines += ["", "Only inside libraries:", ""]
        lines += ["- %s: %s, %d times%s" % (group["family"], group["title"], group["count"], ", reached from " + ", ".join("`%s`" % place for place in group["reached"][:6]) if group["reached"] else "") for group in others[:12]]
    return "\n".join(lines) + "\n"


def conclude(args, files, results):
    groups, hidden = read_folder(files)
    reported = {source for group in groups for source in group["from"]}
    for result in results:
        result["attention"] = [text for text in result["attention"] if text.split(" (")[0] not in reported]
    smoke.write_json(os.path.join(files, "sanitizers.json"), {"schema": SCHEMA, "kind": args.kind, "results": results, "hidden": hidden, "reports": groups})
    text = markdown(args.kind, results, groups, hidden)
    print(text, flush=True)
    show_raw(groups)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(text + "\n")
    bad = [group for group in groups if group["own"] and not group["on_purpose"]]
    broken = [result["name"] for result in results if result["problems"]]
    print("%d different reports with our own functions, %d runs crashed or did not end" % (len(bad), len(broken)))
    return 1 if bad or broken else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description="Runs the unit tests and self tests of a build with sanitizers (NYREXVJ_SANITIZE) and sums up what they report")
    parser.add_argument("--kind", choices=sorted(KINDS), default="address")
    parser.add_argument("--part", action="append", choices=PARTS, default=[])
    parser.add_argument("--build", default="build")
    parser.add_argument("--work", default="")
    parser.add_argument("--stress-seconds", type=int, default=600)
    parser.add_argument("--ffmpeg", default="", help="the FFmpeg program for the stream tests")
    parser.add_argument("--summary", default="")
    parser.add_argument("--read", default="", help="only sum up the logs in this folder")
    args = parser.parse_args(argv)
    if args.read:
        if not os.path.isdir(args.read):
            print("the folder does not exist: %s" % args.read)
            return 2
        return conclude(args, args.read, [])
    args.build = os.path.abspath(args.build)
    args.binary = os.path.join(args.build, "NyrexVJ")
    parts = args.part or PARTS
    if not os.path.isdir(args.build):
        print("the build folder does not exist: %s" % args.build)
        return 2
    if not SHORTEST_STRESS <= args.stress_seconds <= LONGEST_STRESS:
        print("--stress-seconds has to be between %d and %d" % (SHORTEST_STRESS, LONGEST_STRESS))
        return 2
    work = os.path.abspath(args.work) if args.work else tempfile.mkdtemp(prefix="nyrexvj-sanitizers-")
    files = os.path.join(work, "files")
    os.makedirs(files, exist_ok=True)
    hard = resource.getrlimit(resource.RLIMIT_STACK)[1]
    resource.setrlimit(resource.RLIMIT_STACK, (STACK_BYTES if hard == resource.RLIM_INFINITY else min(STACK_BYTES, hard), hard))
    began = time.monotonic()
    results = []
    for part in parts:
        results += run_part(args, part, files, work)
    print("all runs took %.0f minutes, the files are in %s" % ((time.monotonic() - began) / 60.0, files), flush=True)
    return conclude(args, files, results)


if __name__ == "__main__":
    sys.exit(main())
