import copy
import io
import json
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import video_path_protocol as p


def good_result(**changes):
    result = {
        "pathKind": "hardware-readback",
        "decoder": "h264_cuvid",
        "backend": "cuda",
        "copyRoute": "cpu-download",
        "copiesPerPicture": 3.0,
        "decodeMs": 2.5,
        "uploadMs": 0.9,
        "latencyMs": 3.4,
        "dropped": 0,
        "late": 0,
        "fallbackReason": "",
        "zeroCopy": False,
        "reportText": "NyrexVJ video path report",
    }
    result.update(changes)
    return result


def measured_document(card="rtx4080"):
    document = p.build_template(card)
    document["environment"] = {key: "x" for key in p.ENVIRONMENT_KEYS}
    cell = document["cells"][0]
    cell["state"] = "run"
    cell["result"] = good_result()
    return document


def run_main(arguments):
    out = io.StringIO()
    err = io.StringIO()
    with redirect_stdout(out), redirect_stderr(err):
        code = p.main(arguments)
    return code, out.getvalue(), err.getvalue()


class CellTests(unittest.TestCase):
    def test_every_cell_of_the_matrix_exists_once(self):
        cells = p.build_cells()
        self.assertEqual(len(cells), 3 * 2 * 3 * 2)
        self.assertEqual(len({cell["id"] for cell in cells}), len(cells))
        self.assertEqual({cell["codec"] for cell in cells}, {"h264", "hevc", "av1"})
        self.assertEqual({cell["height"] for cell in cells}, {1080, 2160})
        self.assertEqual({cell["fps"] for cell in cells}, {60, 120, 144})
        self.assertEqual({cell["mode"] for cell in cells}, {"hardware", "software"})

    def test_every_cell_starts_as_not_run_without_a_result(self):
        for cell in p.build_cells():
            self.assertEqual(cell["state"], "not run")
            self.assertIsNone(cell["result"])

    def test_program_command_names_mode_clip_and_resolution_index(self):
        command = p.program_command("hevc", 2160, 144, "hardware", "out.json")
        self.assertEqual(command[command.index("--video-mode") + 1], "hardware")
        self.assertEqual(command[command.index("--resolution") + 1], "4")
        self.assertEqual(command[command.index("--bench-video") + 1], "20:hevc_2160p_144")
        self.assertEqual(command[command.index("--bench-out") + 1], "out.json")
        self.assertIn("--no-update-check", command)
        first = p.program_command("h264", 1080, 60, "software", "out.json")
        self.assertEqual(first[first.index("--resolution") + 1], "2")

    def test_ffmpeg_command_names_size_rate_codec_and_file(self):
        command = p.ffmpeg_command("av1", 2160, 120)
        self.assertIn("testsrc2=size=3840x2160:rate=120", command)
        self.assertIn("libsvtav1", command)
        self.assertEqual(command[-1], "av1_2160p_120.mp4")
        self.assertEqual(command[command.index("-t") + 1], "20")

    def test_clip_names_match_the_program_command(self):
        for cell in p.build_cells():
            self.assertIn("20:" + cell["clip"], cell["command"])
            self.assertTrue(cell["ffmpegCommand"].endswith(cell["clip"] + ".mp4"))


class CheckTests(unittest.TestCase):
    def test_a_template_passes_and_says_that_nothing_was_measured(self):
        problems, counts = p.check_document(p.build_template("amd"))
        self.assertEqual(problems, [])
        self.assertEqual(counts["not run"], 36)
        self.assertEqual(counts["run"], 0)

    def test_a_measured_cell_with_an_environment_passes(self):
        problems, counts = p.check_document(measured_document())
        self.assertEqual(problems, [])
        self.assertEqual(counts["run"], 1)
        self.assertEqual(counts["not run"], 35)

    def test_a_measured_cell_without_an_environment_is_a_problem(self):
        document = measured_document()
        document["environment"]["driver"] = ""
        problems, _ = p.check_document(document)
        self.assertTrue(any("environment.driver" in problem for problem in problems))

    def test_a_run_without_a_result_is_a_problem(self):
        document = measured_document()
        document["cells"][0]["result"] = None
        problems, _ = p.check_document(document)
        self.assertTrue(any("result is missing" in problem for problem in problems))

    def test_a_missing_result_field_is_named(self):
        document = measured_document()
        del document["cells"][0]["result"]["decodeMs"]
        problems, _ = p.check_document(document)
        self.assertTrue(any("no decodeMs" in problem for problem in problems))

    def test_negative_and_text_numbers_are_refused(self):
        document = measured_document()
        document["cells"][0]["result"]["uploadMs"] = -1
        document["cells"][0]["result"]["dropped"] = "3"
        problems, _ = p.check_document(document)
        self.assertTrue(any("uploadMs" in problem for problem in problems))
        self.assertTrue(any("dropped" in problem for problem in problems))

    def test_latency_may_be_null_but_not_negative(self):
        document = measured_document()
        document["cells"][0]["result"]["latencyMs"] = None
        self.assertEqual(p.check_document(document)[0], [])
        document["cells"][0]["result"]["latencyMs"] = -0.5
        self.assertTrue(p.check_document(document)[0])

    def test_zero_copy_on_a_readback_path_is_refused(self):
        document = measured_document()
        document["cells"][0]["result"]["zeroCopy"] = True
        problems, _ = p.check_document(document)
        self.assertTrue(any("only gpu-frame can be zero copy" in problem for problem in problems))

    def test_zero_copy_with_two_or_more_copies_is_refused(self):
        document = measured_document()
        result = document["cells"][0]["result"]
        result["pathKind"] = "gpu-frame"
        result["zeroCopy"] = True
        result["copiesPerPicture"] = 2.0
        problems, _ = p.check_document(document)
        self.assertTrue(any("copies per picture" in problem for problem in problems))

    def test_a_software_run_cannot_report_a_hardware_path(self):
        document = measured_document()
        document["cells"][0]["mode"] = "software"
        problems, _ = p.check_document(document)
        self.assertTrue(any("a software run reports the path" in problem for problem in problems))

    def test_a_hardware_run_that_ended_on_the_processor_needs_a_reason(self):
        document = measured_document()
        document["cells"][0]["mode"] = "hardware"
        result = document["cells"][0]["result"]
        result["pathKind"] = "software"
        result["copyRoute"] = "cpu-decode"
        problems, _ = p.check_document(document)
        self.assertTrue(any("names no fallback reason" in problem for problem in problems))
        result["fallbackReason"] = "no hardware decoder worked on this computer"
        self.assertEqual(p.check_document(document)[0], [])

    def test_an_unknown_path_and_an_unknown_state_are_refused(self):
        document = measured_document()
        document["cells"][0]["result"]["pathKind"] = "magic"
        document["cells"][1]["state"] = "done"
        problems, _ = p.check_document(document)
        self.assertTrue(any("pathKind" in problem for problem in problems))
        self.assertTrue(any("state 'done'" in problem for problem in problems))

    def test_failed_and_not_supported_need_a_reason(self):
        document = p.build_template("intel")
        document["environment"] = {key: "x" for key in p.ENVIRONMENT_KEYS}
        document["cells"][0]["state"] = "failed"
        document["cells"][1]["state"] = "not supported"
        problems, counts = p.check_document(document)
        self.assertEqual(len(problems), 2)
        self.assertEqual(counts["failed"], 1)
        document["cells"][0]["reason"] = "the card hung"
        document["cells"][1]["reason"] = "this card has no AV1 decoder"
        self.assertEqual(p.check_document(document)[0], [])

    def test_a_result_on_a_not_run_cell_is_refused(self):
        document = p.build_template("amd")
        document["cells"][3]["result"] = good_result()
        problems, _ = p.check_document(document)
        self.assertTrue(any("state is not run but a result is given" in problem for problem in problems))

    def test_a_duplicate_id_and_a_foreign_file_are_refused(self):
        document = p.build_template("amd")
        document["cells"][1] = copy.deepcopy(document["cells"][0])
        self.assertTrue(any("twice" in problem for problem in p.check_document(document)[0]))
        self.assertTrue(p.check_document({"schema": "other"})[0])
        self.assertTrue(p.check_document([])[0])

    def test_an_empty_report_text_is_refused(self):
        document = measured_document()
        document["cells"][0]["result"]["reportText"] = "  "
        problems, _ = p.check_document(document)
        self.assertTrue(any("reportText is empty" in problem for problem in problems))


class CommandLineTests(unittest.TestCase):
    def test_template_writes_a_file_that_check_accepts_and_refuses_to_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "rtx4080.json")
            code, out, _ = run_main(["template", "--card", "rtx4080", "--out", path])
            self.assertEqual(code, 0)
            self.assertIn("36 cells, all not run", out)
            code, out, _ = run_main(["check", path])
            self.assertEqual(code, 0)
            self.assertIn("not run: 36", out)
            self.assertIn("no cell was measured", out)
            code, _, err = run_main(["template", "--card", "rtx4080", "--out", path])
            self.assertEqual(code, 2)
            self.assertIn("--force", err)
            code, _, _ = run_main(["template", "--card", "amd", "--out", path, "--force"])
            self.assertEqual(code, 0)
            with open(path, "r", encoding="utf-8") as handle:
                self.assertEqual(json.load(handle)["card"], "amd")

    def test_check_exit_code_and_markdown_for_a_measured_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "result.json")
            table = os.path.join(folder, "result.md")
            with open(path, "w", encoding="utf-8") as handle:
                json.dump(measured_document(), handle)
            code, out, _ = run_main(["check", path, "--markdown", table])
            self.assertEqual(code, 0)
            self.assertIn("run: 1", out)
            self.assertNotIn("no cell was measured", out)
            with open(table, "r", encoding="utf-8") as handle:
                text = handle.read()
            self.assertIn("| h264-1080p-60-hardware | run | hardware-readback | 3.0 | 2.50 | 0.90 | 3.40 | 0 | - |", text)
            self.assertIn("| h264-1080p-60-software | not run | - |", text)

    def test_check_returns_one_on_a_problem_and_two_on_an_unreadable_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "bad.json")
            document = measured_document()
            document["cells"][0]["result"]["zeroCopy"] = True
            with open(path, "w", encoding="utf-8") as handle:
                json.dump(document, handle)
            code, out, _ = run_main(["check", path])
            self.assertEqual(code, 1)
            self.assertIn("problem:", out)
            code, _, err = run_main(["check", os.path.join(folder, "missing.json")])
            self.assertEqual(code, 2)
            self.assertIn("cannot read", err)
            broken = os.path.join(folder, "broken.json")
            with open(broken, "w", encoding="utf-8") as handle:
                handle.write("{")
            self.assertEqual(run_main(["check", broken])[0], 2)

    def test_plan_lists_every_clip_and_every_cell_of_a_card(self):
        code, out, _ = run_main(["plan", "--card", "intel"])
        self.assertEqual(code, 0)
        self.assertEqual(out.count("ffmpeg -f lavfi"), 18)
        self.assertEqual(out.count("--bench-video"), 36)
        self.assertIn("intel (Intel graphics", out)
        self.assertNotIn("rtx4080", out)


if __name__ == "__main__":
    unittest.main()
