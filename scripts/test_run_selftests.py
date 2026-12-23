import contextlib
import importlib.util
import io
import json
import os
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("run_selftests", os.path.join(HERE, "run_selftests.py"))
run_selftests = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run_selftests)

PROGRAM = """#!%s
import os, sys
data = os.environ["NYREXVJ_DATA_DIR"]
with open(os.path.join(data, "nyrexvj.log"), "w") as handle:
    handle.write("[   0.1] Renderer llvmpipe\\n")
if "--live-selftest" in sys.argv:
    print("live self test the picture: FAILED (black)")
    print("3 checks, 1 failed")
    sys.exit(1)
if "--api-selftest" in sys.argv:
    os.makedirs(os.path.join(data, "recovery"))
    with open(os.path.join(data, "recovery", "crash-report.txt"), "w") as handle:
        handle.write("NyrexVJ 1.2.3\\nreason: unhandled exception\\ncode: 5\\nframe: NyrexVJ.exe+0x10\\n")
    sys.exit(3)
print("4 checks, 0 failed")
"""


@unittest.skipIf(os.name == "nt", "the stand-in program is a script")
class RunSelftests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.binary = os.path.join(self.folder.name, "program")
        with open(self.binary, "w", encoding="utf-8") as handle:
            handle.write(PROGRAM % sys.executable)
        os.chmod(self.binary, os.stat(self.binary).st_mode | stat.S_IXUSR)

    def run_with(self, *names):
        shown = io.StringIO()
        summary = os.path.join(self.folder.name, "summary.md")
        arguments = ["--binary", self.binary, "--work", os.path.join(self.folder.name, "work"), "--summary", summary]
        for name in names:
            arguments += ["--only", name]
        with contextlib.redirect_stdout(shown):
            code = run_selftests.main(arguments)
        with open(summary, encoding="utf-8") as handle:
            table = handle.read()
        with open(os.path.join(self.folder.name, "work", "files", "selftests.json"), encoding="utf-8") as handle:
            report = json.load(handle)
        return code, shown.getvalue(), table, report

    def test_a_green_run(self):
        code, shown, table, report = self.run_with("routing", "output")
        self.assertEqual(code, 0)
        self.assertIn("2 of 2 self tests passed", shown)
        self.assertIn("| routing | passed |", table)
        self.assertIn("Renderer: llvmpipe", table)
        self.assertTrue(all(result["passed"] for result in report["results"]))

    def test_it_goes_on_after_a_failure_and_shows_why(self):
        code, shown, table, report = self.run_with("live", "api", "output")
        self.assertEqual(code, 1)
        self.assertEqual([result["passed"] for result in report["results"]], [False, False, True])
        self.assertIn("live self test the picture: FAILED (black)", shown)
        self.assertIn("frame: NyrexVJ.exe+0x10", shown)
        self.assertIn("1 of 3 self tests passed", shown)
        self.assertIn("| api | failed |", table)
        self.assertTrue(os.path.isfile(os.path.join(self.folder.name, "work", "files", "api.crash-report.txt")))

    def test_lines_without_a_failure_are_not_shown(self):
        self.assertEqual(run_selftests.failed_lines("a: passed (nothing failed)\n0 failed\n  \"failed\": 0,\nb FAILED\nb FAILED\n"), ["b FAILED"])

    def test_every_self_test_has_its_own_name_and_a_limit(self):
        entries = [entry for part in run_selftests.PARTS.values() for entry in part]
        self.assertEqual(len(entries), len({name for name, _, _ in entries}))
        self.assertTrue(all(0 < limit <= 4500 for _, _, limit in entries))
        for part in run_selftests.PARTS.values():
            for _, arguments, _ in part:
                self.assertTrue(arguments)

    def test_the_program_knows_every_option(self):
        with open(os.path.join(os.path.dirname(HERE), "src", "main.cpp"), encoding="utf-8") as handle:
            source = handle.read()
        for part in run_selftests.PARTS.values():
            for _, arguments, _ in part:
                for argument in arguments:
                    if argument.startswith("--"):
                        self.assertIn("\"%s\"" % argument, source)


if __name__ == "__main__":
    unittest.main()
