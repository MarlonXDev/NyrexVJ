import contextlib
import copy
import io
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import release_evidence as e
import test_check_test_matrix as tm

MATRIX = copy.deepcopy(tm.MATRIX)
MATRIX["areas"][0]["manual"].append({"id": "M-DEMO-2", "title": "second", "needs": "n", "steps": ["one", "two"], "measure": "m", "criteria": "c"})
GATES = {"schema": "nyrexvj-release-gates", "status": "Proposed limits. The maintainer decides the real ones.", "hardwareGates": ["M-DEMO-1", "M-DEMO-2"]}


def smoke_report(status="passed", cls="software-gl", **changes):
    item = {"schema": "nyrexvj-smoke-report", "schema_version": 1, "finished": True, "status": status, "renderer_class": cls, "renderer": "llvmpipe (stub)"}
    item.update(changes)
    return item


def gate_report(cls="software-gl", failing=()):
    results = [{"gate": "G-EXIT", "status": "pass"}] + [{"gate": name, "status": "fail"} for name in failing]
    return {"profile": "smoke", "class": cls, "results": results}


class Tree:
    def __init__(self, results=None, gates=None, matrix=None):
        self.folder = tempfile.TemporaryDirectory()
        self.root = self.folder.name
        hardware = os.path.join(self.root, "tests", "hardware")
        os.makedirs(os.path.join(hardware, "evidence"))
        self.write(os.path.join("tests", "hardware", "matrix.json"), matrix or MATRIX)
        self.write(os.path.join("tests", "hardware", "results.json"), {"schema": "nyrexvj-test-results", "results": results or []})
        self.write(os.path.join("tests", "hardware", "gates.json"), gates or GATES)
        with open(os.path.join(self.root, "CMakeLists.txt"), "w", encoding="utf-8") as handle:
            handle.write("project(NyrexVJ VERSION 0.107.0 LANGUAGES C CXX)\n")
        with open(os.path.join(hardware, "evidence", "run.log"), "w", encoding="utf-8") as handle:
            handle.write("log\n")

    def write(self, name, value):
        path = os.path.join(self.root, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as handle:
            if isinstance(value, str):
                handle.write(value)
            else:
                json.dump(value, handle)
        return path

    def evidence(self, jobs=(), smoke=(), reports=(), **options):
        return e.build_evidence(self.root, list(jobs), list(smoke), list(reports), **options)

    def close(self):
        self.folder.cleanup()


def tree(test, **kwargs):
    made = Tree(**kwargs)
    test.addCleanup(made.close)
    return made


def gate(evidence, test_id):
    return next(item for item in evidence["hardwareGates"] if item["id"] == test_id)


def run_main(arguments):
    buffer = io.StringIO()
    with contextlib.redirect_stdout(buffer):
        code = e.main(arguments)
    return code, buffer.getvalue()


class NothingRan(unittest.TestCase):
    def test_without_a_hardware_result_every_gate_is_not_run(self):
        evidence = tree(self).evidence()
        self.assertEqual([item["status"] for item in evidence["hardwareGates"]], ["not run", "not run"])
        self.assertEqual(evidence["totals"], {"passed": 0, "failed": 0, "notRun": 2, "gates": 2})
        self.assertEqual(evidence["problems"], [])

    def test_a_hundred_automated_software_results_do_not_make_a_gate_pass(self):
        results = [tm.automated(date="2026-12-%02d" % (1 + index % 28)) for index in range(100)]
        evidence = tree(self, results=results).evidence()
        self.assertEqual(evidence["totals"]["passed"], 0)
        self.assertEqual(evidence["totals"]["notRun"], 2)

    def test_the_real_repository_lists_every_hardware_gate_and_names_no_unknown_test(self):
        evidence = e.build_evidence(e.ROOT, [], [], [])
        gates = e.load_json(os.path.join(e.ROOT, "tests", "hardware", "gates.json"))
        self.assertEqual(evidence["problems"], [])
        self.assertEqual([item["id"] for item in evidence["hardwareGates"]], gates["hardwareGates"])
        for expected in ["M-RQ-1", "M-RQ-2", "M-RQ-3", "M-RQ-4", "M-SOAK-1", "M-VRC-1", "M-DISP-1"] + ["M-LIVE-%d" % number for number in range(1, 10)]:
            self.assertIn(expected, gates["hardwareGates"])
        results = e.load_json(os.path.join(e.ROOT, "tests", "hardware", "results.json"))["results"]
        recorded = {item["test"] for item in results if item.get("state") == "hardware" and item.get("test") in gates["hardwareGates"]}
        self.assertEqual({item["id"] for item in evidence["hardwareGates"] if item["status"] != "not run"}, recorded)
        self.assertEqual(sum(evidence["totals"][key] for key in ("passed", "failed", "notRun")), len(gates["hardwareGates"]))

    def test_the_text_and_the_markdown_say_not_run_for_every_gate(self):
        evidence = tree(self).evidence(jobs=[("windows", "success"), ("linux", "success")])
        text = e.render_text(evidence)
        self.assertEqual(text.count("not run  "), 2)
        self.assertIn("Hardware gates: 0 passed, 0 failed, 2 not run (of 2)", text)
        markdown = e.render_markdown(evidence)
        self.assertIn("| Hardware gates | 0 passed, 0 failed, 2 not run (of 2) |", markdown)
        self.assertEqual(markdown.count("| not run |"), 2)
        self.assertIn("Proposed limits", markdown)


class RecordedResults(unittest.TestCase):
    def test_a_passed_hardware_run_counts_and_shows_its_evidence(self):
        evidence = tree(self, results=[tm.hardware()]).evidence()
        record = gate(evidence, "M-DEMO-1")
        self.assertEqual(record["status"], "passed")
        self.assertEqual(record["latest"]["evidence"], ["https://example.com/logs/run-1"])
        self.assertEqual(record["latest"]["tester"], "A. Tester")
        self.assertEqual(gate(evidence, "M-DEMO-2")["status"], "not run")
        self.assertEqual(evidence["totals"], {"passed": 1, "failed": 0, "notRun": 1, "gates": 2})
        self.assertIn("https://example.com/logs/run-1", e.render_markdown(evidence))
        self.assertIn("https://example.com/logs/run-1", e.render_text(evidence))

    def test_a_path_in_the_repository_is_evidence_too(self):
        item = tm.hardware(evidence="tests/hardware/evidence/run.log")
        record = gate(tree(self, results=[item]).evidence(), "M-DEMO-1")
        self.assertEqual(record["status"], "passed")
        self.assertEqual(record["latest"]["evidence"], ["tests/hardware/evidence/run.log"])

    def test_a_failed_run_is_failed_and_stays_visible(self):
        evidence = tree(self, results=[tm.hardware(outcome="failed")]).evidence()
        self.assertEqual(gate(evidence, "M-DEMO-1")["status"], "failed")
        self.assertEqual(evidence["totals"]["failed"], 1)
        self.assertIn("FAILED", e.render_text(evidence))
        self.assertIn("| failed |", e.render_markdown(evidence))

    def test_a_newer_failure_wins_over_an_older_pass(self):
        results = [tm.hardware(date="2026-12-01"), tm.hardware(date="2026-12-03", outcome="failed")]
        record = gate(tree(self, results=results).evidence(), "M-DEMO-1")
        self.assertEqual(record["status"], "failed")
        self.assertEqual(record["passedResults"], 1)
        self.assertIn("1 earlier pass recorded", e.gate_detail(record))

    def test_a_newer_pass_wins_but_the_earlier_failure_is_still_listed(self):
        results = [tm.hardware(date="2026-12-01", outcome="failed"), tm.hardware(date="2026-12-03")]
        evidence = tree(self, results=results).evidence()
        record = gate(evidence, "M-DEMO-1")
        self.assertEqual(record["status"], "passed")
        self.assertEqual(record["failedResults"], 1)
        self.assertEqual(len(record["failures"]), 1)
        self.assertIn("1 earlier failure recorded", e.gate_detail(record))
        self.assertIn("1 earlier failure recorded", e.render_markdown(evidence))

    def test_a_pass_and_a_failure_on_the_same_day_count_as_failed(self):
        results = [tm.hardware(outcome="failed"), tm.hardware()]
        self.assertEqual(gate(tree(self, results=results).evidence(), "M-DEMO-1")["status"], "failed")
        self.assertEqual(gate(tree(self, results=list(reversed(results))).evidence(), "M-DEMO-1")["status"], "failed")

    def test_a_result_for_an_older_build_is_marked(self):
        record = gate(tree(self, results=[tm.hardware(build="0.99.0 (release)")]).evidence(), "M-DEMO-1")
        self.assertEqual(record["status"], "passed")
        self.assertFalse(record["latest"]["currentBuild"])
        self.assertIn("(not this build)", e.gate_detail(record))
        record = gate(tree(self, results=[tm.hardware(build="0.107.0 (release)")]).evidence(), "M-DEMO-1")
        self.assertTrue(record["latest"]["currentBuild"])
        self.assertNotIn("(not this build)", e.gate_detail(record))

    def test_results_of_other_tests_do_not_move_a_gate(self):
        results = [tm.hardware(test="M-DEMO-2")]
        evidence = tree(self, results=results).evidence()
        self.assertEqual(gate(evidence, "M-DEMO-1")["status"], "not run")
        self.assertEqual(gate(evidence, "M-DEMO-2")["status"], "passed")


class SoftwareIsNeverHardware(unittest.TestCase):
    def refused(self, item, expect):
        evidence = tree(self, results=[item]).evidence()
        record = gate(evidence, "M-DEMO-1")
        self.assertEqual(record["status"], "not run", expect)
        self.assertEqual(len(record["rejected"]), 1, expect)
        self.assertTrue(any(expect in problem for problem in evidence["problems"]), (expect, evidence["problems"]))
        self.assertEqual(evidence["totals"]["passed"], 0)
        return evidence

    def test_the_software_gpu_is_refused(self):
        self.refused(tm.hardware(gpu="software"), "software gpu")

    def test_a_software_renderer_named_in_the_text_is_refused(self):
        self.refused(tm.hardware(environment="Windows 11 in a virtual machine, llvmpipe"), "not a hardware result")
        conditions = copy.deepcopy(tm.hardware()["conditions"])
        conditions["driver"] = "Mesa llvmpipe"
        self.refused(tm.hardware(conditions=conditions), "conditions.driver")

    def test_an_automated_result_for_a_hardware_gate_is_refused(self):
        evidence = self.refused(tm.automated(test="M-DEMO-1", state="automated"), "hardware results belong to manual tests")
        self.assertEqual(evidence["totals"]["notRun"], 2)

    def test_free_text_as_evidence_and_a_missing_tester_are_refused(self):
        self.refused(tm.hardware(evidence="the tester said it works"), "neither a link")
        self.refused(tm.hardware(tester=""), "needs tester")

    def test_a_refused_result_makes_the_command_line_fail_and_is_listed(self):
        made = tree(self, results=[tm.hardware(gpu="software")])
        code, output = run_main(["--root", made.root])
        self.assertEqual(code, 1)
        self.assertIn("PROBLEM: result 1:", output)
        self.assertIn("1 recorded result refused", output)
        code, output = run_main(["--root", made.root, "--check"])
        self.assertEqual(code, 1)

    def test_a_good_result_next_to_a_refused_one_still_counts(self):
        results = [tm.hardware(gpu="software"), tm.hardware(test="M-DEMO-2")]
        evidence = tree(self, results=results).evidence()
        self.assertEqual(gate(evidence, "M-DEMO-2")["status"], "passed")
        self.assertEqual(gate(evidence, "M-DEMO-1")["status"], "not run")
        self.assertEqual(len(evidence["problems"]), 1)


class GateList(unittest.TestCase):
    def problems(self, gates):
        return tree(self, gates=gates).evidence()["problems"]

    def test_an_unknown_test_is_a_problem(self):
        found = self.problems({**GATES, "hardwareGates": ["M-DEMO-1", "M-NOPE-1"]})
        self.assertEqual(len(found), 1)
        self.assertIn("M-NOPE-1", found[0])

    def test_an_automated_test_cannot_be_a_hardware_gate(self):
        found = self.problems({**GATES, "hardwareGates": ["A-DEMO-1"]})
        self.assertTrue(any("not a manual test" in item for item in found))

    def test_a_missing_empty_or_repeated_list_is_a_problem(self):
        self.assertTrue(any("no list hardwareGates" in item for item in self.problems({"status": "x"})))
        self.assertTrue(any("no list hardwareGates" in item for item in self.problems({**GATES, "hardwareGates": []})))
        self.assertTrue(any("twice" in item for item in self.problems({**GATES, "hardwareGates": ["M-DEMO-1", "M-DEMO-1"]})))
        self.assertTrue(any("not a test id" in item for item in self.problems({**GATES, "hardwareGates": ["M-DEMO-1", 5]})))


class ProgramRuns(unittest.TestCase):
    def runs(self, **reports):
        made = tree(self)
        smoke = []
        for label, value in reports.items():
            if value is None:
                smoke.append((label, os.path.join(made.root, "missing.json")))
            else:
                smoke.append((label, made.write(label + ".json", value)))
        return made.evidence(smoke=smoke)

    def test_windows_without_a_context_is_no_context_and_never_a_pass(self):
        evidence = self.runs(windows=smoke_report("no-context", "unknown"))
        run = evidence["programRuns"]["windows"]
        self.assertEqual(run["status"], "no-context")
        self.assertIn("This is not a pass", run["reason"])
        self.assertIn("no-context", e.render_markdown(evidence))
        self.assertTrue(any(line.startswith("::warning title=Program started on Windows") and "no-context" in line for line in e.annotations(evidence)))
        self.assertEqual(evidence["totals"]["passed"], 0)

    def test_every_status_of_the_smoke_run_is_passed_on(self):
        self.assertEqual(self.runs(linux=smoke_report("passed"))["programRuns"]["linux"]["status"], "passed")
        self.assertEqual(self.runs(linux=smoke_report("failed"))["programRuns"]["linux"]["status"], "failed")

    def test_a_missing_cut_off_or_wrong_report_is_not_a_pass(self):
        self.assertEqual(self.runs(windows=None)["programRuns"]["windows"]["status"], "not run")
        self.assertEqual(self.runs(windows=smoke_report("running", finished=False))["programRuns"]["windows"]["status"], "incomplete")
        self.assertEqual(self.runs(windows=smoke_report("passed", finished=False))["programRuns"]["windows"]["status"], "incomplete")
        self.assertEqual(self.runs(windows=smoke_report("something"))["programRuns"]["windows"]["status"], "incomplete")
        self.assertEqual(self.runs(windows={"schema": "other"})["programRuns"]["windows"]["status"], "unreadable")
        self.assertEqual(self.runs(windows="not json {")["programRuns"]["windows"]["status"], "unreadable")
        self.assertEqual(self.runs(windows=[1, 2])["programRuns"]["windows"]["status"], "unreadable")

    def test_a_passed_run_gives_no_annotation_and_the_others_do(self):
        self.assertEqual(e.annotations(self.runs(linux=smoke_report("passed"))), [])
        self.assertEqual(len(e.annotations(self.runs(linux=smoke_report("passed"), windows=smoke_report("failed")))), 1)
        self.assertEqual(len(e.annotations(self.runs(windows=None))), 1)

    def test_a_directory_instead_of_a_file_is_not_run(self):
        made = tree(self)
        evidence = made.evidence(smoke=[("windows", made.root)])
        self.assertEqual(evidence["programRuns"]["windows"]["status"], "not run")


class SoftwareClass(unittest.TestCase):
    def evidence(self, smoke=(), gates=()):
        made = tree(self)
        smoke_files = [(label, made.write(label + ".json", value)) for label, value in smoke]
        gate_files = [(label, made.write(label + ".json", value)) for label, value in gates]
        return made.evidence(smoke=smoke_files, reports=gate_files)

    def test_a_software_run_is_named_in_the_banner(self):
        evidence = self.evidence(smoke=[("linux", smoke_report())], gates=[("soak", gate_report())])
        self.assertEqual(evidence["class"], "software-gl")
        self.assertTrue(evidence["banner"].startswith("Software OpenGL only"))
        self.assertIn("**not** a validation on a real graphics card", evidence["banner"])
        self.assertIn("software-gl", e.render_markdown(evidence))

    def test_virtual_and_mixed_classes_are_named(self):
        evidence = self.evidence(smoke=[("linux", smoke_report(cls="virtual-gpu"))])
        self.assertEqual(evidence["class"], "virtual-gpu")
        self.assertTrue(evidence["banner"].startswith("A virtual GPU only"))
        evidence = self.evidence(smoke=[("linux", smoke_report())], gates=[("soak", gate_report("virtual-gpu"))])
        self.assertEqual(evidence["class"], "software-gl, virtual-gpu")
        self.assertTrue(evidence["banner"].startswith("Software OpenGL only"))

    def test_a_reported_renderer_in_an_automated_run_is_still_not_hardware_evidence(self):
        evidence = self.evidence(smoke=[("linux", smoke_report(cls="gpu-reported"))])
        self.assertEqual(evidence["class"], "gpu-reported")
        self.assertIn("still not hardware evidence", evidence["banner"])
        self.assertEqual(evidence["totals"]["passed"], 0)

    def test_without_a_report_the_class_is_unknown_and_says_so(self):
        evidence = self.evidence()
        self.assertEqual(evidence["class"], "unknown")
        self.assertIn("Nothing here is hardware evidence", evidence["banner"])

    def test_a_windows_run_without_a_context_does_not_turn_the_class_into_a_reported_renderer(self):
        evidence = self.evidence(smoke=[("windows", smoke_report("no-context", "unknown")), ("linux", smoke_report())])
        self.assertEqual(evidence["class"], "software-gl")
        self.assertTrue(evidence["banner"].startswith("Software OpenGL only"))
        evidence = self.evidence(smoke=[("windows", smoke_report("no-context", "unknown"))])
        self.assertEqual(evidence["class"], "unknown")
        self.assertIn("Nothing here is hardware evidence", evidence["banner"])
        evidence = self.evidence(smoke=[("windows", smoke_report("failed", "unknown"))])
        self.assertEqual(evidence["class"], "unknown")

    def test_an_unreadable_report_does_not_decide_the_class(self):
        evidence = self.evidence(smoke=[("windows", {"schema": "other"})])
        self.assertEqual(evidence["class"], "unknown")

    def test_a_failed_soak_gate_is_shown_with_its_gates(self):
        evidence = self.evidence(gates=[("soak", gate_report(failing=["G-GLERROR"]))])
        run = evidence["gateRuns"]["soak"]
        self.assertEqual(run["status"], "failed")
        self.assertIn("G-GLERROR", run["reason"])
        self.assertIn("Soak run soak through the release gate", e.render_markdown(evidence))


class Jobs(unittest.TestCase):
    def test_job_results_are_listed_and_an_empty_one_is_not_run(self):
        evidence = tree(self).evidence(jobs=[("windows", "success"), ("linux", "failure"), ("scenes", "")])
        markdown = e.render_markdown(evidence)
        self.assertIn("| Job linux | failure |", markdown)
        self.assertIn("| Job windows | success |", markdown)
        self.assertIn("| Job scenes | not run |", markdown)


class Output(unittest.TestCase):
    def test_the_brief_markdown_names_the_runs_and_no_gates(self):
        made = tree(self)
        path = made.write("windows.json", smoke_report("no-context", "unknown"))
        evidence = made.evidence(smoke=[("windows", path)])
        brief = e.render_markdown(evidence, brief=True)
        self.assertIn("no-context", brief)
        self.assertNotIn("| Hardware gate |", brief)
        self.assertIn("| Hardware gate |", e.render_markdown(evidence))

    def test_the_command_line_writes_the_json_the_markdown_and_the_summary(self):
        made = tree(self, results=[tm.hardware()])
        smoke = made.write("windows.json", smoke_report("no-context", "unknown"))
        out = os.path.join(made.root, "evidence.json")
        markdown = os.path.join(made.root, "evidence.md")
        summary = os.path.join(made.root, "summary.md")
        with open(summary, "w", encoding="utf-8") as handle:
            handle.write("existing\n")
        code, output = run_main(["--root", made.root, "--job", "windows=success", "--smoke", "windows=" + smoke, "--commit", "abcdef0123456789", "--json", out, "--markdown", markdown, "--summary", summary, "--annotate"])
        self.assertEqual(code, 0)
        self.assertIn("::warning title=Program started on Windows", output)
        document = e.load_json(out)
        self.assertEqual(document["schema"], "nyrexvj-release-evidence")
        self.assertEqual(document["schemaVersion"], 1)
        self.assertEqual(document["build"], {"version": "0.107.0", "commit": "abcdef0123456789"})
        self.assertEqual(document["programRuns"]["windows"]["status"], "no-context")
        self.assertEqual(document["totals"]["passed"], 1)
        with open(markdown, encoding="utf-8") as handle:
            self.assertIn("### Test evidence of this build", handle.read())
        with open(summary, encoding="utf-8") as handle:
            text = handle.read()
        self.assertTrue(text.startswith("existing\n"))
        self.assertIn("### Test evidence of this build", text)

    def test_a_failed_gate_fails_the_command_line_only_when_asked(self):
        made = tree(self, results=[tm.hardware(outcome="failed")])
        self.assertEqual(run_main(["--root", made.root])[0], 0)
        self.assertEqual(run_main(["--root", made.root, "--fail-on-failed"])[0], 1)
        clean = tree(self)
        self.assertEqual(run_main(["--root", clean.root, "--fail-on-failed"])[0], 0)

    def test_check_mode_prints_the_counts_or_the_problems(self):
        made = tree(self, results=[tm.hardware()])
        code, output = run_main(["--root", made.root, "--check"])
        self.assertEqual(code, 0)
        self.assertIn("release evidence inputs ok: 2 hardware gates (1 passed, 0 failed, 1 not run)", output)
        broken = tree(self, gates={**GATES, "hardwareGates": ["M-NOPE-1"]})
        code, output = run_main(["--root", broken.root, "--check"])
        self.assertEqual(code, 1)
        self.assertIn("M-NOPE-1", output)

    def test_an_unreadable_input_is_exit_code_two(self):
        made = tree(self)
        os.remove(os.path.join(made.root, "tests", "hardware", "results.json"))
        self.assertEqual(run_main(["--root", made.root])[0], 2)
        broken = tree(self)
        broken.write(os.path.join("tests", "hardware", "gates.json"), "{ not json")
        self.assertEqual(run_main(["--root", broken.root])[0], 2)

    def test_a_pair_without_a_name_or_a_value_separator_is_refused(self):
        for arguments in (["--job", "windows"], ["--smoke", "=file.json"], ["--gate-report", "nofile"]):
            with self.assertRaises(SystemExit) as caught:
                with contextlib.redirect_stderr(io.StringIO()):
                    e.main(arguments)
            self.assertEqual(caught.exception.code, 2)

    def test_the_version_comes_from_cmake_or_the_option(self):
        made = tree(self)
        self.assertEqual(made.evidence()["build"]["version"], "0.107.0")
        self.assertEqual(made.evidence(version="1.2.3")["build"]["version"], "1.2.3")
        made.write("CMakeLists.txt", "nothing\n")
        self.assertEqual(made.evidence()["build"]["version"], "unknown")

    def test_the_inputs_are_not_modified(self):
        made = tree(self, results=[tm.hardware()])
        def read_all():
            found = {}
            for name in ("matrix.json", "results.json", "gates.json"):
                with open(os.path.join(made.root, "tests", "hardware", name), "rb") as handle:
                    found[name] = handle.read()
            return found

        before = read_all()
        made.evidence()
        self.assertEqual(read_all(), before)


if __name__ == "__main__":
    unittest.main()
