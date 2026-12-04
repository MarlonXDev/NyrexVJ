import contextlib
import io
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ki_matrix as k

CMAKE = "\n".join([
    "project(NyrexVJ VERSION 1.2.3 LANGUAGES C CXX)",
    "add_executable(nvj_demo_tests tests/demo.cpp)",
    "add_executable(nvj_helper tests/helper.cpp)",
    "add_test(NAME nvj_demo_tests COMMAND nvj_demo_tests)",
    "add_test(NAME nvj_other_tests COMMAND nvj_other_tests)",
    "",
])
MAIN = 'if (arg == "--demo-selftest") {}\nif (arg == "--other-uitest") {}\nif (arg == "--soak") {}\n'
CHANGELOG = "# Changelog\n\n## 1.2.3 - 2026-02-03\n\nx\n\n## 1.2.2 - 2026-02-02\n\ny\n\n## 1.0.0 - 2026-01-01\n\nz\n"
HEADER = (
    "# Known issues\n\nIntro.\n\nChecked at version: 1.0.0\n\n"
    "KI-1 to KI-2 were added at 1.0.0, and KI-3 was not walked through again at that version; the release did not change the areas they name. "
    "KI-4 and KI-5 were added and KI-1 was changed at 1.2.2; KI-2 was changed and KI-6 was added at 1.2.3. KI-4 was added at 1.1.0 and changed at 1.2.3.\n\n"
    "## Open\n\n"
)


def entry(number, title, fields=None, extra=""):
    fields = {"Area": "demo", "Known by": "read from the source", "Steps": "do it"} if fields is None else fields
    lines = ["### KI-%s %s" % (number, title), ""]
    for name, value in fields.items():
        lines.append("- **%s:** %s" % (name, value))
    if extra:
        lines.append(extra)
    lines.append("")
    return "\n".join(lines) + "\n"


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
            "automated": [
                {"id": "A-DEMO-1", "kind": "ctest", "name": "nvj_demo_tests"},
                {"id": "A-DEMO-2", "kind": "script", "command": "python3 scripts/check_demo.py", "note": "x"},
                {"id": "A-DEMO-3", "kind": "cli", "command": "NyrexVJ --demo-selftest", "note": "x"},
            ],
            "manual": [
                {"id": "M-DEMO-1", "title": "t", "needs": "A PC with a graphics card", "steps": ["one", "two"], "measure": "m", "criteria": "c"},
                {"id": "M-DEMO-2", "title": "t", "needs": "A projector", "steps": ["one", "two"], "measure": "m", "criteria": "c"},
                {"id": "M-DEMO-3", "title": "t", "needs": "A second PC", "steps": ["one", "two"], "measure": "m", "criteria": "c"},
            ],
        }
    ],
}
GATES = {"hardwareGates": ["M-DEMO-1"]}


def hardware(test="M-DEMO-1", outcome="passed", date="2026-12-04", **changes):
    item = {
        "area": "demo",
        "test": test,
        "platform": "windows",
        "gpu": "nvidia",
        "state": "hardware",
        "outcome": outcome,
        "date": date,
        "build": "1.2.3",
        "environment": "Windows 11, NVIDIA GeForce RTX 4080, driver 555.99",
        "tester": "A. Tester",
        "evidence": "https://example.com/logs/run-1",
        "notes": "ran for 30 minutes",
        "conditions": {"system": "Windows 11, Example CPU", "driver": "555.99", "resolution": "1920x1080", "clips": "six clips", "effects": "Glow", "durationSeconds": 1800},
    }
    item.update(changes)
    return item


def automated(test="A-DEMO-1", outcome="passed", date="2026-12-03"):
    return {
        "area": "demo",
        "test": test,
        "platform": "linux",
        "gpu": "software",
        "state": "automated",
        "outcome": outcome,
        "date": date,
        "build": "1.2.2",
        "environment": "Linux container, Mesa llvmpipe",
        "command": "ctest",
        "notes": "ok",
    }


class Tree:
    def __init__(self, issues="", results=None, overrides=None, header=HEADER, gates=GATES, matrix=MATRIX, doc=True):
        self.folder = tempfile.TemporaryDirectory()
        self.root = self.folder.name
        self.put("CMakeLists.txt", CMAKE)
        self.put("src/main.cpp", MAIN)
        self.put("CHANGELOG.md", CHANGELOG)
        self.put("docs/KNOWN_ISSUES.md", header + issues + "## Limits of the evidence\n\nNothing.\n")
        self.put("scripts/check_demo.py", "x\n")
        self.put("scripts/test_demo.py", "x\n")
        self.put("scripts/tool_demo.py", "x\n")
        self.put("docs/adr/0001-first.md", "x\n")
        self.put("docs/TESTING.md", "x\n")
        self.put("tests/hardware/evidence/run.log", "log\n")
        self.json("tests/hardware/matrix.json", matrix)
        self.json("tests/hardware/results.json", {"results": results or []})
        self.json("tests/hardware/gates.json", gates)
        if overrides is not None:
            self.json("tests/hardware/ki_overrides.json", overrides)
        if doc:
            self.put("docs/KI_MATRIX.md", "# Matrix\n\nHand written text.\n\n%s\n%s\n\nTail text.\n" % (k.START, k.END))

    def put(self, path, text, newline="\n"):
        full = os.path.join(self.root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="utf-8", newline=newline) as handle:
            handle.write(text)

    def json(self, path, value):
        self.put(path, json.dumps(value, indent=2) + "\n")

    def read(self, path):
        with open(os.path.join(self.root, path), encoding="utf-8", newline="") as handle:
            return handle.read()

    def analyze(self):
        return k.analyze(self.root)

    def close(self):
        self.folder.cleanup()


def overrides(*items, **rules):
    document = {"schema": "nyrexvj-ki-overrides", "schemaVersion": 1, "issues": list(items)}
    if rules:
        document["releaseRules"] = rules
    return document


class Base(unittest.TestCase):
    def setUp(self):
        quiet = contextlib.redirect_stdout(io.StringIO())
        quiet.__enter__()
        self.addCleanup(quiet.__exit__, None, None, None)

    def tree(self, *args, **kwargs):
        tree = Tree(*args, **kwargs)
        self.addCleanup(tree.close)
        return tree

    def one(self, issues, **kwargs):
        tree = self.tree(issues, **kwargs)
        matrix, errors = tree.analyze()
        return matrix, errors

    def status_of(self, title, number=7, **kwargs):
        matrix, errors = self.one(entry(number, title, kwargs.pop("fields", None), kwargs.pop("extra", "")), **kwargs)
        self.assertEqual(errors, [])
        found = next(item for item in matrix["issues"] if item["number"] == number)
        return found["status"], found


class Reading(Base):
    def test_every_number_is_read_with_gaps_and_no_upper_limit(self):
        matrix, errors = self.one(entry(1, "First") + entry(7, "Seventh") + entry(900, "Far away") + entry(66, "Sixty six"))
        self.assertEqual(errors, [])
        self.assertEqual([item["number"] for item in matrix["issues"]], [1, 7, 66, 900])
        self.assertEqual(matrix["numbersNotInUse"], ["2-6", "8-65", "67-899"])
        self.assertEqual(matrix["counts"]["total"], 4)

    def test_the_entries_are_sorted_by_number_not_by_position(self):
        matrix, _ = self.one(entry(30, "b") + entry(28, "a") + entry(100, "c") + entry(9, "d"))
        self.assertEqual([item["id"] for item in matrix["issues"]], ["KI-9", "KI-28", "KI-30", "KI-100"])

    def test_a_missing_title_a_repeated_number_and_a_heading_without_a_number_are_errors(self):
        _, errors = self.one("### KI-3\n\n- **Area:** x\n\n")
        self.assertTrue(any("KI-3" in item and "no title" in item for item in errors), errors)
        _, errors = self.one(entry(4, "One") + entry(4, "Two"))
        self.assertTrue(any("KI-4 appears twice" in item for item in errors), errors)
        _, errors = self.one("### KI-x Something\n\n")
        self.assertTrue(any("has no number" in item for item in errors), errors)
        _, errors = self.one("### KI- \n\n")
        self.assertTrue(any("has no number" in item for item in errors), errors)

    def test_a_heading_inside_a_code_fence_is_not_an_entry(self):
        matrix, errors = self.one(entry(5, "Real", extra="```\n### KI-77 Not an entry\n```"))
        self.assertEqual(errors, [])
        self.assertEqual([item["number"] for item in matrix["issues"]], [5])

    def test_fields_continue_over_lines_and_the_area_is_kept(self):
        matrix, _ = self.one(entry(5, "Real", {"Area": "outputs", "Known by": "one"}, extra="  and another line\n"))
        self.assertEqual(matrix["issues"][0]["area"], "outputs")

    def test_a_tree_without_the_issue_file_or_the_matrix_says_so(self):
        tree = self.tree(entry(1, "x"))
        os.remove(os.path.join(tree.root, "docs", "KNOWN_ISSUES.md"))
        matrix, errors = tree.analyze()
        self.assertIsNone(matrix)
        self.assertIn("does not exist", errors[0])
        tree = self.tree(entry(1, "x"))
        os.remove(os.path.join(tree.root, "tests", "hardware", "matrix.json"))
        matrix, errors = tree.analyze()
        self.assertIsNone(matrix)

    def test_an_input_that_is_not_json_is_reported_and_not_a_crash(self):
        for path in ("tests/hardware/matrix.json", "tests/hardware/results.json", "tests/hardware/gates.json"):
            tree = self.tree(entry(1, "x"))
            tree.put(path, "{")
            matrix, errors = tree.analyze()
            self.assertIsNone(matrix)
            self.assertIn("is not valid JSON", errors[0])
            self.assertIn(path, errors[0])

    def test_an_empty_list_is_a_valid_matrix(self):
        matrix, errors = self.one("")
        self.assertEqual(errors, [])
        self.assertEqual(matrix["counts"]["total"], 0)
        self.assertEqual(matrix["numbersNotInUse"], [])


class History(unittest.TestCase):
    def test_the_sentences_of_the_page_header_are_read(self):
        text = (
            "KI-9 to KI-11 were added at 0.51.0, and KI-1 to KI-8 were not walked through again at that version; the release did not change the areas they name. "
            "KI-15 and KI-16 were added and KI-8 was changed at 0.53.0; KI-27 was changed and KI-30 was added at 0.92.0; KI-37 was added at 0.99.0 and changed at 0.100.0; "
            "KI-4 and KI-41 were changed and KI-43 to KI-45 were added at 0.105.0; KI-1 to KI-4, KI-6 to KI-8, KI-20, KI-21 and KI-53 were changed and KI-57, KI-58 and KI-61 were added at 0.108.0; "
            "the other entries were not walked through again."
        )
        events = k.parse_history(text)
        self.assertEqual(events[9], {"added": ["0.51.0"], "changed": []})
        self.assertEqual(events[11]["added"], ["0.51.0"])
        self.assertNotIn(5, [n for n in events if events[n]["added"] == ["0.51.0"]])
        self.assertEqual(events[8]["changed"], ["0.53.0", "0.108.0"])
        self.assertEqual(events[16]["added"], ["0.53.0"])
        self.assertEqual(events[27]["changed"], ["0.92.0"])
        self.assertEqual(events[30]["added"], ["0.92.0"])
        self.assertEqual(events[37], {"added": ["0.99.0"], "changed": ["0.100.0"]})
        self.assertEqual(events[41]["changed"], ["0.105.0"])
        self.assertEqual(events[44]["added"], ["0.105.0"])
        self.assertEqual(events[3]["changed"], ["0.108.0"])
        self.assertEqual(events[7]["changed"], ["0.108.0"])
        self.assertEqual(events[58]["added"], ["0.108.0"])
        self.assertNotIn(5, events)

    def test_a_page_without_a_history_gives_nothing(self):
        self.assertEqual(k.parse_history("Just some text without numbers."), {})
        self.assertEqual(k.parse_history(""), {})

    def test_the_evidence_version_is_the_newest_walk_and_the_date_comes_from_the_changelog(self):
        matrix, errors = self.make()
        self.assertEqual(errors, [])
        by = {item["number"]: item for item in matrix["issues"]}
        self.assertEqual((by[4]["addedAt"], by[4]["changedAt"]), ("1.1.0", ["1.2.3"]))
        self.assertEqual(by[4]["evidence"]["version"], "1.2.3")
        self.assertEqual(by[4]["evidence"]["versionSource"], "history")
        self.assertEqual(by[4]["evidence"]["date"], "2026-02-03")
        self.assertEqual(by[1]["evidence"]["version"], "1.2.2")
        self.assertEqual(by[1]["evidence"]["date"], "2026-02-02")

    def test_an_entry_that_was_never_walked_takes_the_version_of_the_page_and_says_so(self):
        matrix, _ = self.make()
        by = {item["number"]: item for item in matrix["issues"]}
        self.assertEqual(by[3]["evidence"]["version"], "1.0.0")
        self.assertEqual(by[3]["evidence"]["versionSource"], "page")
        self.assertEqual(by[3]["evidence"]["date"], "2026-01-01")

    def test_a_version_without_a_changelog_entry_has_no_date(self):
        tree = Tree(entry(2, "x"), header=HEADER.replace("1.2.3", "9.9.9"))
        self.addCleanup(tree.close)
        matrix, _ = tree.analyze()
        self.assertEqual(matrix["issues"][0]["evidence"]["version"], "9.9.9")
        self.assertIsNone(matrix["issues"][0]["evidence"]["date"])

    def make(self):
        tree = Tree(entry(1, "a") + entry(2, "b") + entry(3, "c") + entry(4, "d"))
        self.addCleanup(tree.close)
        return tree.analyze()


class Status(Base):
    def test_an_entry_without_a_marker_is_open(self):
        status, found = self.status_of("Something is wrong")
        self.assertEqual(status, "open")
        self.assertEqual(found["statusSource"], "text")

    def test_a_fix_in_the_title_is_fixed_but_unconfirmed(self):
        status, found = self.status_of("Something (fixed at 0.108.0)")
        self.assertEqual(status, "fixed-unconfirmed")
        self.assertEqual(found["fixedAt"], "0.108.0")
        self.assertIn("no hardware result", found["statusBasis"])
        status, found = self.status_of("Something (found and fixed at 0.55.0, not confirmed on a graphics card)")
        self.assertEqual(status, "fixed-unconfirmed")
        self.assertIn("what was not confirmed", found["statusBasis"])

    def test_a_not_confirmed_field_counts_as_the_caveat(self):
        fields = {"Area": "a", "Known by": "k", "Not confirmed": "the Windows build"}
        status, found = self.status_of("Something (fixed at 0.108.0)", fields=fields)
        self.assertEqual(status, "fixed-unconfirmed")
        self.assertIn("what was not confirmed", found["statusBasis"])

    def test_the_word_fixed_outside_the_parenthesis_is_not_a_fix(self):
        self.assertEqual(self.status_of("Sizes stay fixed in pixels")[0], "open")
        self.assertEqual(self.status_of("Sizes stay fixed in pixels (not fixed at all)")[0], "open")

    def test_a_change_marker_in_the_title_is_partly_fixed(self):
        self.assertEqual(self.status_of("Sizes (changed at 0.108.0)")[0], "partly-fixed")
        self.assertEqual(self.status_of("Fade (kept as motion since 0.109.0 when a switch is on)")[0], "partly-fixed")

    def test_a_list_of_what_is_still_open_is_partly_fixed(self):
        fields = {"Area": "a", "Known by": "k", "What happens": "it works now. **Still open:** a, b and c"}
        status, found = self.status_of("Something", fields=fields)
        self.assertEqual(status, "partly-fixed")
        self.assertIn("still open", found["statusBasis"])

    def test_a_fix_with_a_list_of_what_is_still_open_is_partly_fixed(self):
        fields = {"Area": "a", "Known by": "k", "What happens": "**Still open:** one"}
        self.assertEqual(self.status_of("Something (fixed at 1.0.0)", fields=fields)[0], "partly-fixed")

    def test_a_changed_field_without_a_marker_is_unclear(self):
        fields = {"Area": "a", "Known by": "k", "What changed": "the code"}
        status, found = self.status_of("Something", fields=fields)
        self.assertEqual(status, "unclear")
        self.assertIn("What changed", found["statusReason"])
        self.assertTrue(any(f["code"] == "unclear-status" for f in found["findings"]))

    def test_an_entry_outside_the_open_section_is_unclear(self):
        text = "## Archive\n\n" + entry(5, "Old (fixed at 1.0.0)")
        tree = self.tree(text, header=HEADER.replace("## Open\n\n", ""))
        matrix, _ = tree.analyze()
        self.assertEqual(matrix["issues"][0]["status"], "unclear")
        self.assertIn("section", matrix["issues"][0]["statusReason"])

    def test_every_status_is_one_of_the_five(self):
        text = entry(1, "a") + entry(2, "b (fixed at 1.0.0)") + entry(3, "c (changed at 1.0.0)")
        matrix, _ = self.one(text)
        self.assertTrue(all(item["status"] in k.STATUSES for item in matrix["issues"]))
        self.assertEqual(sum(matrix["counts"]["byStatus"].values()), 3)


class HardwareResultsChangeTheStatus(Base):
    FIXED = "Something (fixed at 1.2.0)"

    def fixed(self, results, manual="`M-DEMO-1`", title=None, extra_fields=None):
        fields = {"Area": "a", "Known by": "see " + manual, "Steps": "x"}
        fields.update(extra_fields or {})
        return self.status_of(title or self.FIXED, fields=fields, results=results)

    def test_a_passed_hardware_result_for_every_linked_test_confirms_a_fix(self):
        status, found = self.fixed([hardware()])
        self.assertEqual(status, "confirmed")
        self.assertEqual(found["evidence"]["confirmedBy"], {"source": "hardware result", "version": "1.2.3", "date": "2026-12-04", "reference": "tests/hardware/results.json"})

    def test_one_of_two_linked_tests_is_not_enough(self):
        status, _ = self.fixed([hardware()], manual="`M-DEMO-1` and `M-DEMO-2`")
        self.assertEqual(status, "fixed-unconfirmed")
        status, _ = self.fixed([hardware(), hardware("M-DEMO-2")], manual="`M-DEMO-1` and `M-DEMO-2`")
        self.assertEqual(status, "confirmed")

    def test_a_range_of_manual_tests_is_expanded(self):
        matrix, errors = self.one(entry(7, "x", {"Area": "a", "Known by": "`M-DEMO-1` to `M-DEMO-3`"}))
        self.assertEqual(errors, [])
        self.assertEqual(matrix["issues"][0]["tests"]["manual"], ["M-DEMO-1", "M-DEMO-2", "M-DEMO-3"])

    def test_a_software_result_or_an_automated_result_never_confirms(self):
        status, _ = self.fixed([hardware(gpu="software")])
        self.assertEqual(status, "fixed-unconfirmed")
        status, _ = self.fixed([hardware(environment="Windows 11 in a virtual machine")])
        self.assertEqual(status, "fixed-unconfirmed")
        status, _ = self.fixed([automated()], manual="`A-DEMO-1`")
        self.assertEqual(status, "fixed-unconfirmed")
        status, _ = self.fixed([hardware(tester="")])
        self.assertEqual(status, "fixed-unconfirmed")
        status, _ = self.fixed([hardware(evidence="the tester said so")])
        self.assertEqual(status, "fixed-unconfirmed")

    def test_the_newest_hardware_result_decides_and_a_failure_beats_a_pass_on_the_same_day(self):
        status, found = self.fixed([hardware(date="2026-12-01"), hardware(outcome="failed", date="2026-12-02")])
        self.assertEqual(status, "unclear")
        self.assertIn("failed", found["statusReason"])
        self.assertTrue(any(f["code"] == "hardware-failed" for f in found["findings"]))
        status, _ = self.fixed([hardware(outcome="failed", date="2026-12-01"), hardware(date="2026-12-02")])
        self.assertEqual(status, "confirmed")
        status, _ = self.fixed([hardware(), hardware(outcome="failed")])
        self.assertEqual(status, "unclear")

    def test_an_open_entry_whose_linked_hardware_tests_all_passed_is_unclear_not_closed(self):
        status, found = self.fixed([hardware()], title="Something")
        self.assertEqual(status, "unclear")
        self.assertIn("not marked as fixed", found["statusReason"])

    def test_a_failed_hardware_result_keeps_an_open_entry_open_and_warns(self):
        status, found = self.fixed([hardware(outcome="failed")], title="Something")
        self.assertEqual(status, "open")
        self.assertTrue(any(f["code"] == "hardware-failed" for f in found["findings"]))

    def test_a_failed_automated_result_warns(self):
        matrix, errors = self.one(entry(7, "x", {"Area": "a", "Known by": "`nvj_demo_tests`"}), results=[automated(outcome="failed")])
        self.assertEqual(errors, [])
        self.assertTrue(any(f["code"] == "linked-test-failed" for f in matrix["issues"][0]["findings"]))

    def test_the_results_are_counted_per_linked_test(self):
        matrix, _ = self.one(entry(7, "x", {"Area": "a", "Known by": "`nvj_demo_tests` and `M-DEMO-1` and `M-DEMO-2`"}), results=[automated(), hardware(), hardware("M-DEMO-2", outcome="failed")])
        evidence = matrix["issues"][0]["evidence"]
        self.assertEqual(evidence["automatedResults"], {"tests": 1, "withPassed": 1, "withFailed": 0, "latestDate": "2026-12-03", "latestBuild": "1.2.2"})
        self.assertEqual(evidence["hardwareResults"], {"tests": 2, "withPassed": 1, "withFailed": 1, "latestDate": "2026-12-04"})


class References(Base):
    def issue(self, text, **kwargs):
        matrix, errors = self.one(entry(7, "x", {"Area": "a", "Known by": text}), **kwargs)
        return matrix, errors

    def test_a_ctest_name_a_test_script_and_a_self_test_option_are_links(self):
        matrix, errors = self.issue("`nvj_demo_tests`, `scripts/test_demo.py`, `--demo-selftest` and `--other-uitest`")
        self.assertEqual(errors, [])
        tests = matrix["issues"][0]["tests"]
        self.assertEqual(tests["ctest"], ["nvj_demo_tests"])
        self.assertEqual(tests["scripts"], ["scripts/test_demo.py"])
        self.assertEqual(tests["options"], ["--demo-selftest", "--other-uitest"])
        self.assertEqual(tests["automated"], ["A-DEMO-1"])
        self.assertEqual([item for item in matrix["issues"][0]["findings"] if item["level"] == "warning"], [])

    def test_a_matrix_script_counts_and_a_plain_tool_script_does_not(self):
        matrix, errors = self.issue("`scripts/check_demo.py` and `scripts/tool_demo.py`")
        self.assertEqual(errors, [])
        tests = matrix["issues"][0]["tests"]
        self.assertEqual(tests["scripts"], ["scripts/check_demo.py"])
        self.assertEqual(tests["automated"], ["A-DEMO-2"])

    def test_an_entry_that_names_only_a_tool_has_no_test(self):
        matrix, _ = self.issue("`scripts/tool_demo.py` and `--soak`")
        self.assertTrue(any(f["code"] == "no-test" for f in matrix["issues"][0]["findings"]))

    def test_a_ctest_name_that_does_not_exist_is_an_error_and_a_helper_program_is_not(self):
        _, errors = self.issue("`nvj_missing_tests`")
        self.assertEqual(len(errors), 1)
        self.assertIn("KI-7", errors[0])
        self.assertIn("nvj_missing_tests", errors[0])
        _, errors = self.issue("`nvj_helper` builds the data")
        self.assertEqual(errors, [])

    def test_a_test_id_that_does_not_exist_is_an_error(self):
        _, errors = self.issue("`M-DEMO-9` asks for it")
        self.assertTrue(any("M-DEMO-9" in item for item in errors), errors)
        _, errors = self.issue("`A-NOPE-1`")
        self.assertTrue(any("A-NOPE-1" in item for item in errors), errors)

    def test_a_script_that_does_not_exist_is_an_error(self):
        _, errors = self.issue("`scripts/test_gone.py`")
        self.assertTrue(any("scripts/test_gone.py" in item and "does not exist" in item for item in errors), errors)

    def test_a_self_test_option_that_is_not_in_the_program_is_an_error(self):
        _, errors = self.issue("`--gone-selftest`")
        self.assertTrue(any("--gone-selftest" in item for item in errors), errors)
        _, errors = self.issue("`--build-something` is not a test option")
        self.assertEqual(errors, [])

    def test_a_range_ends_at_two_names_of_the_same_area_only(self):
        matrix, errors = self.issue("`M-DEMO-1` to `M-DEMO-2` and `A-DEMO-1` to `M-DEMO-3`")
        self.assertEqual(errors, [])
        self.assertEqual(matrix["issues"][0]["tests"]["manual"], ["M-DEMO-1", "M-DEMO-2", "M-DEMO-3"])
        matrix, _ = self.issue("`M-DEMO-3` to `M-DEMO-1`")
        self.assertEqual(matrix["issues"][0]["tests"]["manual"], ["M-DEMO-1", "M-DEMO-3"])

    def test_the_same_reference_in_two_places_is_listed_once_and_sorted(self):
        matrix, _ = self.issue("`nvj_other_tests`, `nvj_demo_tests`, `nvj_other_tests`")
        self.assertEqual(matrix["issues"][0]["tests"]["ctest"], ["nvj_demo_tests", "nvj_other_tests"])

    def test_a_test_that_is_not_in_the_matrix_is_noted_and_not_a_warning(self):
        matrix, _ = self.issue("`nvj_other_tests`")
        findings = matrix["issues"][0]["findings"]
        self.assertTrue(any(f["code"] == "not-in-matrix" and "nvj_other_tests" in f["text"] for f in findings))
        self.assertEqual([f for f in findings if f["level"] == "warning"], [])

    def test_a_link_to_a_missing_file_is_a_warning_and_a_link_to_an_adr_is_a_reference(self):
        matrix, errors = self.issue("[ADR 1](adr/0001-first.md), [gone](GONE.md), [site](https://example.com/x) and [section](#a)")
        self.assertEqual(errors, [])
        found = matrix["issues"][0]
        self.assertEqual(found["evidence"]["references"], ["ADR 0001", "docs/GONE.md"])
        self.assertTrue(any(f["code"] == "broken-link" and "docs/GONE.md" in f["text"] for f in found["findings"]))

    def test_an_entry_without_any_test_warns_with_its_number(self):
        matrix, _ = self.issue("read from the source")
        self.assertEqual(matrix["counts"]["withoutTest"], 1)
        self.assertEqual(matrix["counts"]["warnings"], 1)
        self.assertEqual(k.warning_lines(matrix)[0][:2], ("KI-7", "no-test"))
        self.assertIn("::warning title=KI-7 no-test::", k.annotations(matrix)[0])

    def test_a_reason_in_the_overrides_waives_the_warning_and_stays_visible(self):
        matrix, errors = self.issue("read from the source", overrides=overrides({"ki": 7, "noTestReason": "nothing can be run: it is about a screen reader"}))
        self.assertEqual(errors, [])
        found = matrix["issues"][0]["findings"]
        self.assertEqual([f for f in found if f["level"] == "warning"], [])
        self.assertTrue(any(f["code"] == "no-test-waived" and "screen reader" in f["text"] for f in found))
        self.assertEqual(matrix["counts"]["warnings"], 0)

    def test_hardware_words_count_only_in_sentences_that_say_it_was_not_tried(self):
        text = "Windows is a fine system. Nothing was run on Windows. A graphics card helps. Nobody tried a projector."
        matrix, _ = self.one(entry(7, "x", {"Area": "a", "Known by": text}))
        self.assertEqual(matrix["issues"][0]["hardware"]["tags"], ["display", "windows"])
        matrix, _ = self.one(entry(7, "x", {"Area": "a", "Known by": "Windows and a graphics card work well."}))
        self.assertEqual(matrix["issues"][0]["hardware"]["tags"], [])

    def test_the_needs_of_the_linked_manual_tests_are_listed(self):
        matrix, _ = self.issue("`M-DEMO-1` and `M-DEMO-2`")
        self.assertEqual(matrix["issues"][0]["hardware"]["needs"], ["A PC with a graphics card", "A projector"])


class Overrides(Base):
    def run_with(self, document, issues=None):
        return self.one(issues if issues is not None else entry(7, "x", {"Area": "a", "Known by": "`nvj_demo_tests`"}), overrides=document)

    def test_an_owner_and_a_hardware_list_are_taken_as_they_are(self):
        matrix, errors = self.run_with(overrides({"ki": 7, "owner": "A. Maintainer", "hardware": ["rtx", "windows"]}))
        self.assertEqual(errors, [])
        found = matrix["issues"][0]
        self.assertEqual(found["owner"], "A. Maintainer")
        self.assertEqual(found["hardware"]["tags"], ["rtx", "windows"])
        self.assertEqual(found["hardware"]["tagsSource"], "override")
        self.assertEqual(matrix["counts"]["withoutOwner"], 0)

    def test_an_empty_file_changes_nothing(self):
        first, _ = self.run_with(overrides())
        second, _ = self.one(entry(7, "x", {"Area": "a", "Known by": "`nvj_demo_tests`"}))
        self.assertEqual(first, second)

    def test_a_status_needs_a_reason_and_a_known_value(self):
        _, errors = self.run_with(overrides({"ki": 7, "status": "open"}))
        self.assertTrue(any("needs a reason" in item for item in errors), errors)
        _, errors = self.run_with(overrides({"ki": 7, "status": "done", "reason": "x"}))
        self.assertTrue(any("status must be one of" in item for item in errors), errors)

    def test_a_status_by_hand_wins_and_says_so(self):
        matrix, errors = self.run_with(overrides({"ki": 7, "status": "partly-fixed", "reason": "the code exists, the card was not tried"}))
        self.assertEqual(errors, [])
        found = matrix["issues"][0]
        self.assertEqual(found["status"], "partly-fixed")
        self.assertEqual(found["statusSource"], "override")
        self.assertIn("set by hand", found["statusBasis"])

    def test_confirmed_needs_evidence_with_a_version_a_date_and_a_real_reference(self):
        _, errors = self.run_with(overrides({"ki": 7, "status": "confirmed", "reason": "seen on a PC"}))
        self.assertTrue(any("confirmed needs evidence" in item for item in errors), errors)
        good = {"version": "1.2.3", "date": "2026-12-05", "reference": "tests/hardware/evidence/run.log"}
        matrix, errors = self.run_with(overrides({"ki": 7, "status": "confirmed", "reason": "seen on a PC", "evidence": good}))
        self.assertEqual(errors, [])
        found = matrix["issues"][0]
        self.assertEqual(found["status"], "confirmed")
        self.assertEqual(found["evidence"]["confirmedBy"], {"source": "override", "version": "1.2.3", "date": "2026-12-05", "reference": "tests/hardware/evidence/run.log"})
        for bad in ({"version": "x", "date": "2026-12-05", "reference": "https://example.com/a"}, {"version": "1.2.3", "date": "5.12.", "reference": "https://example.com/a"}, {"version": "1.2.3", "date": "2026-12-05", "reference": "the tester said so"}, {"version": "1.2.3", "date": "2026-12-05", "reference": "../outside.log"}, {"version": "1.2.3", "date": "2026-12-05"}):
            _, errors = self.run_with(overrides({"ki": 7, "status": "confirmed", "reason": "r", "evidence": bad}))
            self.assertTrue(errors, bad)

    def test_a_number_that_does_not_exist_a_repeat_an_unknown_key_and_a_bad_type_are_errors(self):
        _, errors = self.run_with(overrides({"ki": 8, "owner": "x"}))
        self.assertTrue(any("KI-8" in item and "no such entry" in item for item in errors), errors)
        _, errors = self.run_with(overrides({"ki": 7}, {"ki": 7}))
        self.assertTrue(any("listed twice" in item for item in errors), errors)
        _, errors = self.run_with(overrides({"ki": 7, "colour": "red"}))
        self.assertTrue(any("unknown key colour" in item for item in errors), errors)
        for item in ({"owner": 5}, {"ki": "7"}, {"ki": True}, {"ki": 7, "blocksRelease": "yes"}, {"ki": 7, "hardware": "windows"}, {"ki": 7, "noTestReason": " "}, {"ki": 7, "tests": "x"}):
            _, errors = self.run_with(overrides(item))
            self.assertTrue(errors, item)
        _, errors = self.run_with(["not an object"])
        self.assertTrue(errors)
        document = overrides()
        document["schema"] = "other"
        _, errors = self.run_with(document)
        self.assertTrue(any("schema must be" in item for item in errors), errors)

    def test_extra_tests_must_exist_and_are_added_to_the_links(self):
        matrix, errors = self.run_with(overrides({"ki": 7, "tests": ["nvj_other_tests", "M-DEMO-2", "scripts/test_demo.py", "--demo-selftest"]}))
        self.assertEqual(errors, [])
        tests = matrix["issues"][0]["tests"]
        self.assertEqual(tests["ctest"], ["nvj_demo_tests", "nvj_other_tests"])
        self.assertEqual(tests["manual"], ["M-DEMO-2"])
        self.assertEqual(tests["scripts"], ["scripts/test_demo.py"])
        self.assertEqual(tests["options"], ["--demo-selftest"])
        for bad in ("nvj_gone_tests", "M-DEMO-9", "scripts/test_gone.py", "--gone-selftest", "", 5):
            _, errors = self.run_with(overrides({"ki": 7, "tests": [bad]}))
            self.assertTrue(errors, bad)

    def test_a_file_that_is_not_json_is_an_error(self):
        tree = self.tree(entry(7, "x"))
        tree.put("tests/hardware/ki_overrides.json", "{")
        _, errors = tree.analyze()
        self.assertTrue(any("not valid JSON" in item for item in errors), errors)

    def test_a_missing_file_is_not_an_error(self):
        matrix, errors = self.one(entry(7, "x"))
        self.assertEqual(errors, [])
        self.assertEqual(matrix["issues"][0]["owner"], "")

    def test_the_rules_are_checked(self):
        for rules in ({"blockingStatuses": ["bogus"]}, {"blockingStatuses": "unclear"}, {"requireConfirmed": ["7"]}, {"requireConfirmed": [99]}, {"blockOnFailedHardware": "yes"}, {"unknownRule": True}):
            _, errors = self.run_with(overrides(**rules))
            self.assertTrue(errors, rules)
        _, errors = self.run_with(overrides(blockingStatuses=["unclear", "open"], requireConfirmed=[7], blockOnFailedHardware=False, blockOnUnrunHardwareGate=True))
        self.assertEqual(errors, [])


class ReleaseBlockers(Base):
    ISSUES = entry(1, "a", {"Area": "a", "Known by": "`M-DEMO-1`"}) + entry(2, "b") + entry(3, "c", {"Area": "a", "Known by": "`M-DEMO-2`"})

    def blockers(self, results=None, document=None):
        matrix, errors = self.one(self.ISSUES, results=results or [], overrides=document)
        self.assertEqual(errors, [])
        return matrix["releaseRules"]["blockers"], matrix

    def test_the_proposal_is_marked_as_a_proposal_and_blocks_nothing_by_default(self):
        blockers, matrix = self.blockers()
        self.assertEqual(blockers, [])
        self.assertTrue(matrix["releaseRules"]["proposal"])
        self.assertEqual(matrix["releaseRules"]["rules"], k.DEFAULT_RULES)

    def test_an_unclear_status_blocks_under_r1(self):
        blockers, _ = self.blockers(results=[hardware(), hardware("M-DEMO-2")])
        self.assertEqual([(item["rule"], item["ki"]) for item in blockers], [("R1", 1), ("R1", 3)])

    def test_a_failed_hardware_result_blocks_under_r3_and_can_be_switched_off(self):
        blockers, _ = self.blockers(results=[hardware(outcome="failed")])
        self.assertIn(("R3", 1), [(item["rule"], item["ki"]) for item in blockers])
        blockers, _ = self.blockers(results=[hardware(outcome="failed")], document=overrides(blockOnFailedHardware=False))
        self.assertEqual(blockers, [])

    def test_entries_that_must_be_confirmed_block_until_they_are_under_r2(self):
        blockers, _ = self.blockers(document=overrides(requireConfirmed=[2]))
        self.assertEqual([(item["rule"], item["ki"]) for item in blockers], [("R2", 2)])
        self.assertIn("must be confirmed", blockers[0]["text"])
        good = {"version": "1.2.3", "date": "2026-12-05", "reference": "https://example.com/a"}
        blockers, _ = self.blockers(document=overrides({"ki": 2, "status": "confirmed", "reason": "seen", "evidence": good}, requireConfirmed=[2]))
        self.assertEqual(blockers, [])

    def test_an_entry_marked_as_blocking_blocks_until_it_is_confirmed_under_r4(self):
        blockers, _ = self.blockers(document=overrides({"ki": 2, "blocksRelease": True}))
        self.assertEqual([(item["rule"], item["ki"]) for item in blockers], [("R4", 2)])

    def test_a_hardware_gate_without_a_pass_blocks_only_when_the_rule_is_on_under_r5(self):
        blockers, _ = self.blockers(document=overrides(blockOnUnrunHardwareGate=True))
        self.assertEqual([(item["rule"], item["ki"]) for item in blockers], [("R5", 1)])
        blockers, _ = self.blockers(results=[hardware()], document=overrides(blockOnUnrunHardwareGate=True))
        self.assertEqual([item for item in blockers if item["rule"] == "R5"], [])

    def test_the_blockers_are_sorted_by_rule_and_number(self):
        blockers, _ = self.blockers(results=[hardware(outcome="failed"), hardware("M-DEMO-2", outcome="failed")], document=overrides(requireConfirmed=[3, 2], blockOnUnrunHardwareGate=True))
        order = [(item["rule"], item["ki"]) for item in blockers]
        self.assertEqual(order, sorted(order))


class Outputs(Base):
    ISSUES = entry(1, "a (fixed at 1.2.0)", {"Area": "a", "Known by": "`nvj_demo_tests` and `M-DEMO-1`", "Not confirmed": "x"}) + entry(9, "b", {"Area": "a", "Known by": "nothing"})

    def test_two_runs_give_the_same_bytes(self):
        tree = self.tree(self.ISSUES, results=[automated()])
        first = k.render_json(tree.analyze()[0])
        second = k.render_json(tree.analyze()[0])
        self.assertEqual(first, second)
        self.assertEqual(k.render_block(tree.analyze()[0]), k.render_block(tree.analyze()[0]))
        self.assertTrue(first.endswith("}\n"))

    def test_the_matrix_does_not_depend_on_the_folder_it_is_made_in(self):
        one = self.tree(self.ISSUES)
        two = self.tree(self.ISSUES)
        self.assertEqual(k.render_json(one.analyze()[0]), k.render_json(two.analyze()[0]))

    def test_the_keys_of_every_entry_are_complete(self):
        matrix, _ = self.one(self.ISSUES)
        found = matrix["issues"][0]
        for key in ("number", "id", "title", "section", "area", "status", "statusSource", "statusBasis", "statusReason", "fixedAt", "addedAt", "changedAt", "tests", "hardware", "owner", "blocksRelease", "evidence", "findings"):
            self.assertIn(key, found)
        for key in ("ctest", "scripts", "options", "automated", "manual"):
            self.assertIn(key, found["tests"])
        for key in ("version", "versionSource", "date", "references", "automatedResults", "hardwareResults", "confirmedBy"):
            self.assertIn(key, found["evidence"])
        self.assertEqual(matrix["schema"], "nyrexvj-ki-matrix")
        self.assertEqual(matrix["schemaVersion"], 1)

    def test_write_creates_the_json_and_replaces_only_the_block_of_the_document(self):
        tree = self.tree(self.ISSUES)
        matrix, errors = k.run(tree.root, write=True)
        self.assertEqual(errors, [])
        self.assertEqual(tree.read("tests/hardware/ki_matrix.json"), k.render_json(matrix))
        text = tree.read("docs/KI_MATRIX.md")
        self.assertTrue(text.startswith("# Matrix\n\nHand written text.\n\n" + k.START + "\n"))
        self.assertTrue(text.endswith(k.END + "\n\nTail text.\n"))
        self.assertIn("| KI-1 |", text)
        self.assertIn("| KI-9 |", text)
        self.assertEqual(k.run(tree.root)[1], [])

    def test_a_document_that_is_out_of_date_or_missing_is_an_error(self):
        tree = self.tree(self.ISSUES)
        k.run(tree.root, write=True)
        tree.put("docs/KNOWN_ISSUES.md", tree.read("docs/KNOWN_ISSUES.md") + entry(10, "new entry"))
        _, errors = k.run(tree.root)
        self.assertEqual(len(errors), 2)
        self.assertTrue(all("out of date" in item for item in errors), errors)
        os.remove(os.path.join(tree.root, "tests", "hardware", "ki_matrix.json"))
        _, errors = k.run(tree.root)
        self.assertTrue(any("does not exist" in item for item in errors), errors)

    def test_a_document_without_markers_is_an_error(self):
        tree = self.tree(self.ISSUES)
        tree.put("docs/KI_MATRIX.md", "no markers\n")
        _, errors = k.run(tree.root)
        self.assertTrue(any("no ki-matrix markers" in item for item in errors), errors)
        os.remove(os.path.join(tree.root, "docs", "KI_MATRIX.md"))
        _, errors = k.run(tree.root)
        self.assertTrue(any("KI_MATRIX.md does not exist" in item for item in errors), errors)

    def test_windows_line_endings_in_every_input_and_output_change_nothing(self):
        tree = self.tree(self.ISSUES, results=[automated()])
        matrix, errors = k.run(tree.root, write=True)
        self.assertEqual(errors, [])
        for path in ("docs/KNOWN_ISSUES.md", "docs/KI_MATRIX.md", "tests/hardware/ki_matrix.json", "CHANGELOG.md", "tests/hardware/results.json"):
            text = tree.read(path)
            tree.put(path, text.replace("\r\n", "\n"), newline="\r\n")
        again, errors = k.run(tree.root)
        self.assertEqual(errors, [])
        self.assertEqual(again, matrix)

    def test_write_does_nothing_when_there_are_errors(self):
        tree = self.tree(entry(4, "One") + entry(4, "Two"))
        _, errors = k.run(tree.root, write=True)
        self.assertTrue(errors)
        self.assertFalse(os.path.exists(os.path.join(tree.root, "tests", "hardware", "ki_matrix.json")))

    def test_the_table_has_one_row_per_entry_and_escapes_pipes(self):
        tree = self.tree(entry(2, "A | B", {"Area": "a", "Known by": "x"}))
        matrix, _ = tree.analyze()
        block = k.render_block(matrix)
        rows = [line for line in block.splitlines() if line.startswith("| KI-")]
        self.assertEqual(len(rows), 1)
        self.assertIn("A / B", rows[0])
        self.assertEqual(rows[0].count("|"), 8)

    def test_a_long_title_is_cut_at_a_word(self):
        title = "word " * 60
        shown = k.shorten(title)
        self.assertTrue(shown.endswith(" ..."))
        self.assertLessEqual(len(shown), 115)
        self.assertEqual(k.shorten("short"), "short")

    def test_the_summary_line_names_every_status(self):
        matrix, _ = self.one(self.ISSUES)
        line = k.summary_line(matrix)
        for label in k.STATUS_LABELS.values():
            self.assertIn(label, line)

    def test_the_command_line_exit_codes(self):
        tree = self.tree(self.ISSUES)
        self.assertEqual(k.main(["--root", tree.root]), 0)
        self.assertEqual(k.main(["--root", tree.root, "--check"]), 1)
        self.assertEqual(k.main(["--root", tree.root, "--write"]), 0)
        self.assertEqual(k.main(["--root", tree.root, "--check", "--annotate", "--blockers"]), 0)
        tree.put("docs/KNOWN_ISSUES.md", tree.read("docs/KNOWN_ISSUES.md") + entry(9, "again"))
        self.assertEqual(k.main(["--root", tree.root]), 1)
        self.assertEqual(k.main(["--root", os.path.join(tree.root, "nowhere")]), 1)

    def test_the_inputs_are_not_modified(self):
        tree = self.tree(self.ISSUES, results=[automated()], overrides=overrides({"ki": 1, "owner": "x"}))
        before = {path: tree.read(path) for path in ("docs/KNOWN_ISSUES.md", "tests/hardware/results.json", "tests/hardware/matrix.json", "tests/hardware/ki_overrides.json", "CMakeLists.txt")}
        k.run(tree.root, write=True)
        for path, text in before.items():
            self.assertEqual(tree.read(path), text, path)


class Repository(unittest.TestCase):
    def test_the_real_list_is_read_without_errors(self):
        matrix, errors = k.analyze(k.ROOT)
        self.assertEqual(errors, [])
        self.assertGreaterEqual(matrix["counts"]["total"], 54)
        numbers = [item["number"] for item in matrix["issues"]]
        self.assertEqual(numbers, sorted(set(numbers)))
        self.assertTrue({1, 44, 61, 66} <= set(numbers))

    def test_every_status_is_known_and_no_entry_claims_a_confirmation_without_evidence(self):
        matrix, _ = k.analyze(k.ROOT)
        for item in matrix["issues"]:
            self.assertIn(item["status"], k.STATUSES, item["id"])
            if item["status"] == "confirmed":
                self.assertIsNotNone(item["evidence"]["confirmedBy"], item["id"])
            self.assertTrue(item["title"], item["id"])

    def test_the_hand_inputs_in_the_repository_are_valid(self):
        matrix, errors = k.analyze(k.ROOT)
        self.assertEqual(errors, [])
        document = k.load_json(k.ROOT, k.OVERRIDES)
        self.assertEqual(document["schema"], k.OVERRIDES_SCHEMA)
        self.assertEqual(matrix["releaseRules"]["rules"]["blockingStatuses"], document["releaseRules"]["blockingStatuses"])

    def test_the_two_entries_of_the_prompt_are_in_the_matrix_with_tests_and_hardware(self):
        matrix, _ = k.analyze(k.ROOT)
        by = {item["number"]: item for item in matrix["issues"]}
        self.assertTrue(by[44]["tests"]["manual"] or by[44]["tests"]["scripts"])
        self.assertTrue(by[61]["tests"]["scripts"])
        self.assertIn("graphics-card", by[44]["hardware"]["tags"])
        self.assertIn("graphics-card", by[61]["hardware"]["tags"])

    def test_the_real_matrix_is_reproducible(self):
        first, _ = k.analyze(k.ROOT)
        second, _ = k.analyze(k.ROOT)
        self.assertEqual(k.render_json(first), k.render_json(second))
        self.assertEqual(k.render_block(first), k.render_block(second))

    def test_the_real_document_has_its_markers(self):
        with open(os.path.join(k.ROOT, k.OUTPUT_DOC), encoding="utf-8") as handle:
            text = handle.read()
        self.assertIn(k.START, text)
        self.assertIn(k.END, text)

    def test_nothing_in_the_real_results_makes_a_hardware_entry_confirmed_today(self):
        results = k.load_json(k.ROOT, "tests/hardware/results.json")["results"]
        if not any(item.get("state") == "hardware" for item in results):
            matrix, _ = k.analyze(k.ROOT)
            document = k.load_json(k.ROOT, k.OVERRIDES)
            if not document["issues"]:
                self.assertEqual(matrix["counts"]["byStatus"]["confirmed"], 0)


if __name__ == "__main__":
    unittest.main()
