import contextlib
import io
import json
import os
import stat
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import long_run

STUB = '''import json
import os
import signal
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, "modes.json"), encoding="utf-8") as handle:
    MODES = json.load(handle)
ARGS = sys.argv[1:]
DATA = os.environ["NYREXVJ_DATA_DIR"]


def value(option):
    return ARGS[ARGS.index(option) + 1]


part = "stress" if "--stress" in ARGS else "media" if "--soak-media" in ARGS else "looks"
mode = MODES.get(part, "ok")
log = open(os.path.join(DATA, "nyrexvj.log"), "w", encoding="utf-8")
log.write("[   0.100] NyrexVJ 0.0.0-stub\\n[   0.100] Renderer llvmpipe (stub)\\n")
log.flush()
with open(os.path.join(HERE, "calls.txt"), "a", encoding="utf-8") as calls:
    calls.write(json.dumps(ARGS) + "\\n")
if mode == "crash":
    os.makedirs(os.path.join(DATA, "recovery"), exist_ok=True)
    with open(os.path.join(DATA, "recovery", "crash-report.txt"), "w", encoding="utf-8") as handle:
        handle.write("NyrexVJ 0.0.0-stub\\nreason: invalid memory access\\ncode: 11\\n")
    if os.name == "nt":
        os._exit(-1073741819)
    os.kill(os.getpid(), signal.SIGKILL)
if mode == "hang":
    time.sleep(600)
if mode == "silent":
    sys.exit(0)
report = {"passed": mode != "failed", "frames": 100, "glErrors": 0}
if part == "stress":
    report.update({"frameMs": {"p50": 10.0, "p99": 20.0, "max": 30.0}, "stallsOver1s": 0, "caughtErrors": 0, "actions": {"deck": 3, "column": 4}})
else:
    report.update({"workMs": {"p50": 1.0, "p99": 2.0, "max": 3.0}, "missedFrames": 1, "pictureOk": True})
with open(value("--bench-out"), "w", encoding="utf-8") as handle:
    json.dump(report, handle)
sys.exit(0 if mode != "failed" else 2)
'''


ENCODER = '''import sys

if "libopenh264" in sys.argv or "gradients=size=2160x3840:rate=1:duration=1" in sys.argv:
    sys.exit(1)
with open(sys.argv[-1], "w", encoding="utf-8") as handle:
    handle.write(" ".join(sys.argv[1:]))
'''


class LongRunTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        root = self.folder.name
        self.binary = self.stand_in("nyrexvj", STUB)
        self.out = os.path.join(root, "result")
        self.media = os.path.join(root, "media")
        os.makedirs(self.media)
        self.modes = {}

    def stand_in(self, name, text):
        script = os.path.join(self.folder.name, name + ".py")
        with open(script, "w", encoding="utf-8") as handle:
            handle.write(text)
        path = os.path.join(self.folder.name, name + (".cmd" if os.name == "nt" else ""))
        with open(path, "w", encoding="utf-8") as handle:
            handle.write('@"%s" "%s" %%*\n' % (sys.executable, script) if os.name == "nt" else '#!/bin/sh\nexec "%s" "%s" "$@"\n' % (sys.executable, script))
        os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
        return path

    def run_script(self, *extra):
        with open(os.path.join(self.folder.name, "modes.json"), "w", encoding="utf-8") as handle:
            json.dump(self.modes, handle)
        lines = []
        code = long_run.main([self.binary, "--minutes", "2", "--out", self.out] + list(extra), lines.append)
        with open(os.path.join(self.out, "long-run.json"), encoding="utf-8") as handle:
            return code, json.load(handle), "\n".join(lines)

    def calls(self):
        with open(os.path.join(self.folder.name, "calls.txt"), encoding="utf-8") as handle:
            return [json.loads(line) for line in handle]

    def test_all_parts_pass(self):
        code, result, text = self.run_script("--media", self.media, "--seed", "9")
        self.assertEqual(code, 0)
        self.assertTrue(result["passed"])
        self.assertEqual([part["name"] for part in result["parts"]], ["looks", "media", "stress"])
        self.assertEqual([part["seconds"] for part in result["parts"]], [30, 30, 60])
        self.assertEqual(result["renderer_class"], "software-gl")
        calls = self.calls()
        self.assertIn("--soak-media", calls[1])
        self.assertEqual(calls[2][calls[2].index("--stress") + 1], "60,9")
        self.assertEqual(result["parts"][2]["summary"]["actions"], 7)
        self.assertIn("PASSED", text)
        self.assertFalse(os.path.exists(os.path.join(self.out, "data-stress")))
        self.assertTrue(os.path.exists(os.path.join(self.out, "stress.log")))

    def test_without_media_two_parts(self):
        code, result, _ = self.run_script()
        self.assertEqual(code, 0)
        self.assertEqual([(part["name"], part["seconds"]) for part in result["parts"]], [("looks", 48), ("stress", 72)])

    def test_crash_fails_and_the_rest_still_runs(self):
        self.modes = {"looks": "crash"}
        code, result, text = self.run_script()
        self.assertEqual(code, 1)
        self.assertFalse(result["parts"][0]["passed"])
        self.assertTrue(result["parts"][1]["passed"])
        self.assertTrue(any("crash report" in problem for problem in result["parts"][0]["problems"]))
        self.assertTrue(os.path.exists(os.path.join(self.out, "looks.crash-report.txt")))
        self.assertTrue(os.path.exists(os.path.join(self.out, "data-looks")))
        self.assertIn("FAILED", text)

    def test_hang_is_ended(self):
        self.modes = {"stress": "hang"}
        code, result, _ = self.run_script("--silence", "2")
        self.assertEqual(code, 1)
        self.assertIn("no sign of life", result["parts"][1]["problems"][0])

    def test_failed_and_missing_reports(self):
        self.modes = {"looks": "failed", "stress": "silent"}
        code, result, _ = self.run_script()
        self.assertEqual(code, 1)
        self.assertIn("reports a failed run", result["parts"][0]["problems"][0])
        self.assertIn("left no report", result["parts"][1]["problems"][0])

    def test_made_media_uses_the_next_encoder_and_leaves_out_what_does_not_work(self):
        encoder = self.stand_in("encoder", ENCODER)
        code, result, text = self.run_script("--make-media", encoder)
        self.assertEqual(code, 0)
        self.assertEqual([part["name"] for part in result["parts"]], ["looks", "media", "stress"])
        folder = os.path.join(self.out, "made-media")
        self.assertEqual(self.calls()[1][self.calls()[1].index("--soak-media") + 1], folder)
        names = sorted(os.listdir(folder))
        for name in ("made_1080p60.mp4", "made_hap.mov", "made_5k.jpg", "morph_cube.glb", "test_h264.mp4", "test_alpha.png"):
            self.assertIn(name, names)
        with open(os.path.join(folder, "made_1080p60.mp4"), encoding="utf-8") as handle:
            self.assertIn("libx264", handle.read())
        self.assertNotIn("made_tall.png", names)
        self.assertIn("made_tall.png could not be made", text)

    def test_a_table_is_added_to_the_summary(self):
        self.modes = {"stress": "failed"}
        summary = os.path.join(self.folder.name, "summary.md")
        with open(summary, "w", encoding="utf-8") as handle:
            handle.write("before\n")
        code, _, _ = self.run_script("--summary", summary)
        self.assertEqual(code, 1)
        with open(summary, encoding="utf-8") as handle:
            text = handle.read()
        self.assertTrue(text.startswith("before\n### Long run\n"))
        self.assertIn("**Failed**", text)
        self.assertIn("| looks | passed |", text)
        self.assertIn("| stress | the program reports a failed run", text)
        self.assertIn("30 ms", text)

    def test_wrong_arguments(self):
        nowhere = os.path.join(self.folder.name, "nowhere")
        for arguments in ([os.path.join(self.folder.name, "missing")], [self.binary, "--minutes", "0"], [self.binary, "--media", nowhere], [self.binary, "--make-media", nowhere], [self.binary, "--media", self.media, "--make-media", sys.executable]):
            with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(io.StringIO()):
                long_run.main(arguments, lambda text: None)
            self.assertEqual(raised.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
