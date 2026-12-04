import copy
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_test_matrix as m

MATRIX = {
    "schema": "nyrexvj-test-matrix",
    "note": "x",
    "platforms": ["windows", "linux"],
    "gpus": ["nvidia", "amd", "intel", "software"],
    "areas": [
        {
            "id": "demo",
            "title": "Demo",
            "platforms": {"windows": True, "linux": True},
            "docs": ["docs/DEMO.md"],
            "sources": ["src/demo.cpp"],
            "automated": [{"id": "A-DEMO-1", "kind": "script", "command": "python3 scripts/demo.py", "note": "x"}],
            "manual": [{"id": "M-DEMO-1", "title": "t", "needs": "n", "steps": ["one", "two"], "measure": "m", "criteria": "c"}],
        }
    ],
}


def hardware(**changes):
    item = {
        "area": "demo",
        "test": "M-DEMO-1",
        "platform": "windows",
        "gpu": "nvidia",
        "state": "hardware",
        "outcome": "passed",
        "date": "2026-12-04",
        "build": "0.107.0",
        "environment": "Windows 11, NVIDIA GeForce RTX 4080, driver 555.99",
        "tester": "A. Tester",
        "evidence": "https://example.com/logs/run-1",
        "notes": "ran for 30 minutes",
        "conditions": {"system": "Windows 11, Example CPU", "driver": "555.99", "resolution": "1920x1080", "clips": "six clips", "effects": "Glow", "durationSeconds": 1800},
    }
    item.update(changes)
    return item


def automated(**changes):
    item = {
        "area": "demo",
        "test": "A-DEMO-1",
        "platform": "linux",
        "gpu": "software",
        "state": "automated",
        "outcome": "passed",
        "date": "2026-12-04",
        "build": "0.107.0",
        "environment": "Linux container, Mesa llvmpipe",
        "command": "python3 scripts/demo.py",
        "notes": "ok",
    }
    item.update(changes)
    return item


class Root:
    def __init__(self):
        self.folder = tempfile.TemporaryDirectory()
        self.path = self.folder.name
        os.makedirs(os.path.join(self.path, "tests", "hardware", "evidence"))
        with open(os.path.join(self.path, "tests", "hardware", "evidence", "m-demo-1.log"), "w", encoding="utf-8") as handle:
            handle.write("log\n")

    def close(self):
        self.folder.cleanup()


class Evidence(unittest.TestCase):
    def setUp(self):
        self.root = Root()
        self.addCleanup(self.root.close)

    def problems(self, *items):
        return m.check_results(MATRIX, {"results": list(items)}, self.root.path)

    def test_a_complete_hardware_result_passes_with_a_link_or_a_path_that_exists(self):
        self.assertEqual(self.problems(hardware()), [])
        self.assertEqual(self.problems(hardware(evidence="http://example.org/a")), [])
        self.assertEqual(self.problems(hardware(evidence="tests/hardware/evidence/m-demo-1.log")), [])
        self.assertEqual(self.problems(hardware(evidence=["https://example.com/x", "tests/hardware/evidence/m-demo-1.log"])), [])

    def test_free_text_is_not_evidence(self):
        for text in ("the tester said it works", "see my notebook", "ok", "log.txt on my desktop"):
            found = self.problems(hardware(evidence=text))
            self.assertTrue(any("neither a link" in item for item in found), text)

    def test_a_path_that_does_not_exist_or_leaves_the_repository_is_refused(self):
        self.assertTrue(any("neither a link" in item for item in self.problems(hardware(evidence="tests/hardware/evidence/missing.log"))))
        self.assertTrue(any("inside the repository" in item for item in self.problems(hardware(evidence="../outside.log"))))
        self.assertTrue(any("inside the repository" in item for item in self.problems(hardware(evidence="tests/hardware/evidence/../../../outside.log"))))
        self.assertTrue(any("inside the repository" in item for item in self.problems(hardware(evidence=os.path.abspath(__file__)))))
        for text in ("C:\\Users\\tester\\log.txt", "\\\\server\\share\\log.txt", "/home/tester/log.txt"):
            self.assertTrue(any("inside the repository" in item for item in self.problems(hardware(evidence=text))), text)

    def test_a_link_needs_a_host(self):
        for text in ("http://", "https://localhost", "https:// example.com", "ftp://example.com/log"):
            self.assertTrue(self.problems(hardware(evidence=text)), text)

    def test_missing_or_empty_evidence_is_refused(self):
        for value in (None, "", "   ", [], [""], [1], 5, {"url": "https://example.com/x"}):
            found = self.problems(hardware(evidence=value))
            self.assertTrue(any("needs evidence" in item for item in found), repr(value))
        item = hardware()
        del item["evidence"]
        self.assertTrue(any("needs evidence" in text for text in self.problems(item)))

    def test_one_bad_entry_in_a_list_is_named(self):
        found = self.problems(hardware(evidence=["https://example.com/x", "nowhere.log"]))
        self.assertEqual(len(found), 1)
        self.assertIn("nowhere.log", found[0])

    def test_a_hardware_result_needs_a_tester(self):
        self.assertTrue(any("needs tester" in item for item in self.problems(hardware(tester=" "))))

    def test_an_automated_result_needs_no_evidence_but_a_command(self):
        self.assertEqual(self.problems(automated()), [])
        item = automated()
        del item["command"]
        self.assertTrue(any("needs the command" in text for text in self.problems(item)))


class SoftwareIsNeverHardware(unittest.TestCase):
    def setUp(self):
        self.root = Root()
        self.addCleanup(self.root.close)

    def problems(self, *items):
        return m.check_results(MATRIX, {"results": list(items)}, self.root.path)

    def test_the_software_gpu_cannot_carry_a_hardware_result(self):
        self.assertTrue(any("cannot use the software gpu" in item for item in self.problems(hardware(gpu="software"))))

    def test_a_software_renderer_or_virtual_machine_in_the_text_is_refused(self):
        for text in ("Windows 11 in a VM, llvmpipe", "Linux, Xvfb", "WARP software renderer", "Microsoft Basic Render Driver", "VirtualBox guest"):
            self.assertTrue(any("not a hardware result" in item for item in self.problems(hardware(environment=text))), text)
        conditions = copy.deepcopy(hardware()["conditions"])
        conditions["driver"] = "Mesa llvmpipe"
        self.assertTrue(any("conditions.driver" in item for item in self.problems(hardware(conditions=conditions))))
        conditions = copy.deepcopy(hardware()["conditions"])
        conditions["system"] = "Linux virtual machine"
        self.assertTrue(any("conditions.system" in item for item in self.problems(hardware(conditions=conditions))))

    def test_the_states_belong_to_their_kind_of_test(self):
        self.assertTrue(self.problems(hardware(test="A-DEMO-1")))
        self.assertTrue(self.problems(automated(test="M-DEMO-1")))
        self.assertTrue(self.problems(hardware(state="manual")))

    def test_the_conditions_block_is_complete_for_hardware(self):
        for key in m.CONDITION_KEYS + ["durationSeconds"]:
            conditions = copy.deepcopy(hardware()["conditions"])
            del conditions[key]
            self.assertTrue(self.problems(hardware(conditions=conditions)), key)
        self.assertTrue(self.problems(hardware(conditions="x")))
        conditions = copy.deepcopy(hardware()["conditions"])
        conditions["durationSeconds"] = 0
        self.assertTrue(self.problems(hardware(conditions=conditions)))

    def test_a_bad_date_outcome_platform_or_area_is_refused(self):
        self.assertTrue(self.problems(hardware(date="04.12.2026")))
        self.assertTrue(self.problems(hardware(outcome="skipped")))
        self.assertTrue(self.problems(hardware(platform="macos")))
        self.assertTrue(self.problems(hardware(area="other")))


class Tables(unittest.TestCase):
    def results(self, *items):
        return {"results": list(items)}

    def test_a_hardware_result_shows_in_the_cell_and_a_failure_stays_visible(self):
        area = MATRIX["areas"][0]
        self.assertEqual(m.cell(MATRIX, self.results(), area, "windows"), "implemented")
        self.assertEqual(m.cell(MATRIX, self.results(automated(platform="windows")), area, "windows"), "automated 1/1")
        self.assertEqual(m.cell(MATRIX, self.results(hardware()), area, "windows"), "hardware 1/1")
        self.assertEqual(m.cell(MATRIX, self.results(hardware(), hardware(outcome="failed")), area, "windows"), "hardware 1/1, failures recorded")
        self.assertEqual(m.cell(MATRIX, self.results(hardware(outcome="failed")), area, "windows"), "implemented, failures recorded")

    def test_the_vendor_table_never_counts_software_as_hardware(self):
        text = m.vendor_table(MATRIX, self.results(automated(), hardware()))
        lines = {line.split("|")[1].strip(): line for line in text.splitlines()[2:]}
        self.assertIn("not hardware", lines["Software OpenGL (CI, containers, virtual machines)"])
        self.assertIn("hardware 1 of 1 manual tests", lines["NVIDIA"])
        self.assertIn("no hardware run recorded", lines["AMD"])

    def test_the_manual_column_says_open_until_a_pass_is_recorded(self):
        area = MATRIX["areas"][0]
        self.assertEqual(m.manual_column(self.results(), area), "M-DEMO-1 open")
        self.assertEqual(m.manual_column(self.results(hardware(outcome="failed")), area), "M-DEMO-1 open")
        self.assertEqual(m.manual_column(self.results(hardware()), area), "M-DEMO-1 done on nvidia")


class FakeKnownIssues:
    def __init__(self, matrix, errors):
        self.matrix = matrix
        self.errors = errors
        self.calls = []

    def run(self, root, write=False, check=True):
        self.calls.append((root, write, check))
        return self.matrix, list(self.errors)

    def summary_line(self, matrix):
        return "summary line"

    def warning_lines(self, matrix):
        return [("KI-9", "no-test", "no test is assigned")]

    def annotations(self, matrix):
        return ["::warning title=KI-9 no-test::no test is assigned"]


class KnownIssuePart(unittest.TestCase):
    def part(self, fake, write=False, github=False):
        saved = sys.modules.get("ki_matrix")
        saved_env = os.environ.get("GITHUB_ACTIONS")
        sys.modules["ki_matrix"] = fake
        if github:
            os.environ["GITHUB_ACTIONS"] = "true"
        else:
            os.environ.pop("GITHUB_ACTIONS", None)
        try:
            return m.known_issue_part(write)
        finally:
            if saved is None:
                del sys.modules["ki_matrix"]
            else:
                sys.modules["ki_matrix"] = saved
            if saved_env is None:
                os.environ.pop("GITHUB_ACTIONS", None)
            else:
                os.environ["GITHUB_ACTIONS"] = saved_env

    def test_errors_are_problems_and_warnings_are_only_notes(self):
        fake = FakeKnownIssues({"x": 1}, ["KI-4 appears twice"])
        problems, notes = self.part(fake)
        self.assertEqual(problems, ["known issues: KI-4 appears twice"])
        self.assertEqual(notes, ["summary line", "warning: KI-9: no test is assigned"])
        self.assertEqual(fake.calls, [(m.ROOT, False, True)])

    def test_a_clean_list_has_no_problem_and_write_is_passed_on(self):
        fake = FakeKnownIssues({"x": 1}, [])
        problems, _ = self.part(fake, write=True)
        self.assertEqual(problems, [])
        self.assertEqual(fake.calls, [(m.ROOT, True, True)])

    def test_annotations_only_appear_in_github_actions(self):
        fake = FakeKnownIssues({"x": 1}, [])
        self.assertFalse(any(note.startswith("::") for note in self.part(fake)[1]))
        self.assertTrue(any(note.startswith("::warning") for note in self.part(fake, github=True)[1]))

    def test_a_list_that_cannot_be_read_gives_the_error_and_no_notes(self):
        problems, notes = self.part(FakeKnownIssues(None, ["docs/KNOWN_ISSUES.md does not exist"]))
        self.assertEqual(problems, ["known issues: docs/KNOWN_ISSUES.md does not exist"])
        self.assertEqual(notes, [])


class Repository(unittest.TestCase):
    def test_the_real_matrix_and_results_are_consistent(self):
        matrix = m.load(m.MATRIX)
        results = m.load(m.RESULTS)
        self.assertEqual(m.check_matrix(matrix), [])
        self.assertEqual(m.check_results(matrix, results), [])

    def test_no_real_hardware_result_is_recorded_without_a_link_or_a_file(self):
        results = m.load(m.RESULTS)["results"]
        for item in results:
            if item.get("state") == "hardware":
                for entry in m.evidence_items(item.get("evidence")) or []:
                    self.assertIsNone(m.evidence_problem(entry, m.ROOT), entry)


if __name__ == "__main__":
    unittest.main()
