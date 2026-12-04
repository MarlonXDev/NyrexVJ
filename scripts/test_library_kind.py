import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

KIND_COUNT = 12
BAD_VALUES = ["12", "13", "99", "-1", "-12", "abc", "11x", "1.5", "0x3", "+3", " 3", "3 ", "", "99999999999999999999"]


def run_app(binary, data_dir, extra, timeout):
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = data_dir
    env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
    command = [binary, "--fresh", "--no-update-check", "--no-welcome"] + extra
    try:
        done = subprocess.run(command, env=env, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return 124, "timeout"
    return done.returncode, (done.stdout or "") + (done.stderr or "")


class Suite:
    def __init__(self, binary, with_window):
        self.binary = binary
        self.with_window = with_window
        self.results = []
        self.base = tempfile.mkdtemp(prefix="nvj-library-kind-")
        self.counter = 0

    def folder(self):
        self.counter += 1
        path = os.path.join(self.base, "case%d" % self.counter)
        os.makedirs(path)
        return path

    def record(self, name, passed, detail):
        self.results.append({"name": name, "passed": bool(passed), "detail": detail})
        print("%s: %s (%s)" % ("PASS" if passed else "FAIL", name, detail))

    def case_bad_values(self):
        for value in BAD_VALUES:
            folder = self.folder()
            code, output = run_app(self.binary, folder, ["--frames", "5", "--library-kind", value], 60)
            stopped = code == 2 and "Invalid start option" in output and "--library-kind" in output
            no_window = "Library starts on kind" not in output and not os.path.exists(os.path.join(folder, "layout_v8.ini"))
            self.record("--library-kind \"%s\" is refused with exit 2 and a log line" % value, stopped and no_window, "exit %d" % code)

    def case_missing_value(self):
        folder = self.folder()
        code, output = run_app(self.binary, folder, ["--frames", "5", "--library-kind"], 60)
        stopped = code == 2 and "Invalid start option" in output and "--library-kind" in output
        self.record("--library-kind without a value is refused with exit 2", stopped, "exit %d" % code)
        folder = self.folder()
        code, output = run_app(self.binary, folder, ["--library-kind", "--frames", "5"], 60)
        stopped = code == 2 and "Invalid start option" in output
        self.record("--library-kind followed by another option is refused with exit 2", stopped, "exit %d" % code)

    def case_log_names_the_range(self):
        folder = self.folder()
        code, output = run_app(self.binary, folder, ["--frames", "5", "--library-kind", "12"], 60)
        text = "0 to %d" % (KIND_COUNT - 1)
        log = os.path.join(folder, "nyrexvj.log")
        in_file = os.path.isfile(log) and text in open(log, encoding="utf-8", errors="replace").read()
        self.record("the refusal names the allowed range and is written to the log file", code == 2 and text in output and in_file, "range text \"%s\"" % text)

    def case_good_values(self):
        for kind in range(KIND_COUNT):
            folder = self.folder()
            code, output = run_app(self.binary, folder, ["--audio-demo", "--frames", "30", "--library-kind", str(kind)], 180)
            marker = "Library starts on kind %d" % kind
            self.record("--library-kind %d starts the library on that kind" % kind, code == 0 and marker in output, "exit %d" % code)

    def run(self):
        self.case_bad_values()
        self.case_missing_value()
        self.case_log_names_the_range()
        if self.with_window:
            self.case_good_values()
        else:
            print("SKIP: valid kinds 0 to %d need a window, run with --with-window under a display" % (KIND_COUNT - 1))

    def finish(self, output):
        failed = [r for r in self.results if not r["passed"]]
        report = {"checks": self.results, "failed": len(failed), "passed": not failed and bool(self.results), "validKindsRun": self.with_window}
        if output:
            with open(output, "w", encoding="utf-8", newline="\n") as handle:
                json.dump(report, handle, indent=2)
                handle.write("\n")
        shutil.rmtree(self.base, ignore_errors=True)
        print("%d checks, %d failed" % (len(self.results), len(failed)))
        return 0 if report["passed"] else 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary")
    parser.add_argument("--output", default="")
    parser.add_argument("--with-window", action="store_true")
    args = parser.parse_args()
    suite = Suite(os.path.abspath(args.binary), args.with_window)
    suite.run()
    return suite.finish(args.output)


if __name__ == "__main__":
    sys.exit(main())
