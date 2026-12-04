import copy
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import release_gate as g

GATES = g.load_json(g.GATES)


def growth(leak=False):
    return {
        "rss": {"first": 300.0, "last": 420.0 if leak else 305.0, "growth": 120.0 if leak else 5.0, "limit": 64.0, "judged": True, "leak": leak, "unit": "MiB"},
        "gpuEstimate": {"first": 100.0, "last": 100.0, "growth": 0.0, "limit": 16.0, "judged": True, "leak": False, "unit": "MiB"},
        "threads": {"first": 20.0, "last": 20.0, "growth": 0.0, "limit": 2.0, "judged": True, "leak": False, "unit": "count"},
        "handles": {"first": 90.0, "last": 90.0, "growth": 0.0, "limit": 16.0, "judged": True, "leak": False, "unit": "count"},
    }


def report(cls="gpu-reported", seconds=1800.0, fps=60):
    return {
        "schema": "nyrexvj-run-report",
        "schemaVersion": 1,
        "kind": "soak",
        "finished": True,
        "passed": True,
        "wallSeconds": seconds,
        "frames": int(seconds * fps),
        "achievedFps": fps - 0.4,
        "targetFps": fps,
        "workMs": {"p50": 5.0, "p95": 9.0, "p99": 14.0, "max": 40.0, "avg": 5.5},
        "worstIntervalMs": 45.0,
        "overBudgetFraction": 0.004,
        "missedFrames": 20,
        "glErrors": 0,
        "playingFaultsMax": 0,
        "judged": True,
        "growth": growth(),
        "conditions": {
            "system": {"os": "Windows", "osVersion": "10.0.26100", "architecture": "x86-64", "cpu": "Example CPU", "logicalCores": 16, "memoryBytes": 34359738368},
            "build": {"version": "0.50.0", "buildNumber": "1", "configuration": "Release"},
            "graphics": {"vendor": "Example", "renderer": "Example GPU", "driver": "4.6.0 Example 555.00", "glsl": "4.60", "gpuVendor": "example", "validationClass": cls},
            "resolution": {"width": 1920, "height": 1080, "text": "1920x1080"},
            "quality": "High",
            "targetFps": fps,
            "durationSeconds": seconds,
            "scenario": "soak",
            "clips": ["Plasma", "Tunnel"],
            "effects": ["Glow"],
        },
    }


def status(results, gate):
    return next(item.status for item in results if item.gate == gate)


def run(item, profile="hardware-release", code=0):
    return g.evaluate(item, GATES, profile, code)


class HardwareRelease(unittest.TestCase):
    def test_a_clean_gpu_run_passes_every_gate(self):
        results = run(report())
        self.assertEqual([item.gate for item in results if item.status == "fail"], [])
        self.assertEqual(status(results, "G-FRAMETIME"), "pass")
        self.assertEqual(status(results, "G-GROWTH"), "pass")

    def test_software_opengl_can_never_pass_the_hardware_profile(self):
        for cls in ("software-gl", "virtual-gpu"):
            results = run(report(cls))
            self.assertEqual(status(results, "G-CLASS"), "fail", cls)

    def test_a_crash_exit_code_fails(self):
        self.assertEqual(status(run(report(), code=139), "G-EXIT"), "fail")
        self.assertEqual(status(run(report(), code=None), "G-EXIT"), "skipped")

    def test_a_cut_off_report_fails(self):
        item = report()
        item["finished"] = False
        self.assertEqual(status(run(item), "G-FINISHED"), "fail")

    def test_a_short_run_fails_the_duration_gate(self):
        self.assertEqual(status(run(report(seconds=300.0)), "G-DURATION"), "fail")

    def test_growth_above_the_limit_fails_and_names_the_series(self):
        item = report()
        item["growth"] = growth(leak=True)
        results = run(item)
        self.assertEqual(status(results, "G-GROWTH"), "fail")
        self.assertIn("rss", next(r.text for r in results if r.gate == "G-GROWTH"))

    def test_growth_that_was_not_judged_does_not_pass(self):
        item = report()
        item["judged"] = False
        self.assertEqual(status(run(item), "G-GROWTH"), "fail")

    def test_frame_time_percentiles_are_gated(self):
        slow = report()
        slow["workMs"]["p95"] = 20.0
        self.assertEqual(status(run(slow), "G-FRAMETIME"), "fail")
        spike = report()
        spike["workMs"]["max"] = 400.0
        self.assertEqual(status(run(spike), "G-FRAMETIME"), "fail")
        late = report()
        late["overBudgetFraction"] = 0.2
        self.assertEqual(status(run(late), "G-FRAMETIME"), "fail")
        low = report()
        low["achievedFps"] = 40.0
        self.assertEqual(status(run(low), "G-FRAMETIME"), "fail")

    def test_an_unknown_value_fails_instead_of_passing(self):
        item = report()
        del item["workMs"]["p99"]
        self.assertEqual(status(run(item), "G-FRAMETIME"), "fail")

    def test_gl_errors_and_failed_clips_fail(self):
        item = report()
        item["glErrors"] = 3
        self.assertEqual(status(run(item), "G-GLERROR"), "fail")
        item = report()
        item["playingFaultsMax"] = 1
        self.assertEqual(status(run(item), "G-FAULTS"), "fail")


class Conditions(unittest.TestCase):
    def test_every_required_condition_is_checked(self):
        for path in ("conditions.system.os", "conditions.build.version", "conditions.graphics.driver", "conditions.resolution.width", "conditions.durationSeconds", "conditions.clips", "conditions.effects"):
            item = report()
            node = item
            parts = path.split(".")
            for part in parts[:-1]:
                node = node[part]
            del node[parts[-1]]
            self.assertEqual(status(run(item), "G-FORMAT"), "fail", path)

    def test_empty_clip_list_and_blank_text_fail(self):
        item = report()
        item["conditions"]["clips"] = []
        self.assertEqual(status(run(item), "G-FORMAT"), "fail")
        item = report()
        item["conditions"]["graphics"]["driver"] = "  "
        self.assertEqual(status(run(item), "G-FORMAT"), "fail")

    def test_unknown_class_and_wrong_schema_fail(self):
        item = report()
        item["conditions"]["graphics"]["validationClass"] = "nvidia"
        self.assertEqual(status(run(item), "G-FORMAT"), "fail")
        item = report()
        item["schema"] = "something-else"
        self.assertEqual(status(run(item), "G-FORMAT"), "fail")


class SoftwareProfiles(unittest.TestCase):
    def test_smoke_on_software_passes_without_performance_limits(self):
        item = report("software-gl", seconds=6.0, fps=5)
        item["workMs"] = {"p50": 180.0, "p95": 214.0, "p99": 215.0, "max": 217.0, "avg": 185.0}
        item["worstIntervalMs"] = 228.0
        item["overBudgetFraction"] = 1.0
        item["judged"] = False
        results = run(item, "smoke")
        self.assertEqual([r.gate for r in results if r.status == "fail"], [])
        self.assertEqual(status(results, "G-FRAMETIME"), "skipped")
        self.assertEqual(status(results, "G-GROWTH"), "skipped")

    def test_smoke_still_catches_a_stall(self):
        item = report("software-gl", seconds=6.0, fps=5)
        item["worstIntervalMs"] = 30000.0
        self.assertEqual(status(run(item, "smoke"), "G-STALL"), "fail")

    def test_smoke_still_catches_gl_errors_and_a_dead_run(self):
        item = report("software-gl", seconds=6.0, fps=5)
        item["glErrors"] = 1
        item["frames"] = 0
        results = run(item, "smoke")
        self.assertEqual(status(results, "G-GLERROR"), "fail")
        self.assertEqual(status(results, "G-FRAMES"), "fail")

    def test_soak_profile_judges_growth_on_software(self):
        item = report("software-gl", seconds=600.0, fps=5)
        item["growth"] = growth(leak=True)
        self.assertEqual(status(run(item, "soak"), "G-GROWTH"), "fail")


class Output(unittest.TestCase):
    def test_software_banner_never_claims_hardware(self):
        text = g.render(run(report("software-gl"), "smoke"), report("software-gl"), "smoke")
        self.assertIn("NOT a validation on a real graphics card", text.splitlines()[0])
        md = g.markdown(run(report("software-gl"), "smoke"), report("software-gl"), "smoke")
        self.assertIn("not** a validation on a real graphics card or projector", md)

    def test_a_gpu_report_still_asks_for_a_recorded_test(self):
        text = g.render(run(report()), report(), "hardware-release")
        self.assertIn("also needs a named tester", text)

    def test_command_line_exit_codes(self):
        with tempfile.TemporaryDirectory() as folder:
            good = os.path.join(folder, "good.json")
            bad = os.path.join(folder, "bad.json")
            out = os.path.join(folder, "out.json")
            summary = os.path.join(folder, "summary.md")
            with open(good, "w") as handle:
                json.dump({**report("software-gl", seconds=6.0, fps=5), "judged": False}, handle)
            broken = report("software-gl", seconds=6.0, fps=5)
            broken["glErrors"] = 2
            with open(bad, "w") as handle:
                json.dump(broken, handle)
            self.assertEqual(g.main([good, "--profile", "smoke", "--exit-code", "0", "--json", out, "--summary", summary]), 0)
            self.assertEqual(g.main([bad, "--profile", "smoke", "--exit-code", "0"]), 1)
            self.assertEqual(g.main([good, "--profile", "smoke", "--exit-code", "1"]), 1)
            self.assertEqual(g.main([os.path.join(folder, "missing.json")]), 2)
            self.assertEqual(g.load_json(out)["class"], "software-gl")
            with open(summary, encoding="utf-8") as handle:
                self.assertIn("Software OpenGL only", handle.read())


def live(**changes):
    item = {
        "schema": "nyrexvj-live-report",
        "seconds": 1800.0,
        "gpu_mode": "nvidia",
        "conditions": {"system": "Windows 11, Example CPU", "build": "0.50.0", "resolution": "1920x1080", "clips": "Plasma, Tunnel", "effects": "Glow", "durationSeconds": 1800},
        "summary": {
            "NyrexVJ": {"seen_running": True, "rss_growth": {"judged": True, "leak": False, "growth": 3.0, "limit": 64.0}},
            "VRChat": {"seen_running": True, "rss_growth": {"judged": True, "leak": False, "growth": 20.0, "limit": 64.0}},
            "gpu_cards": {"0": {"vram_growth": {"judged": True, "leak": False, "growth": 2.0, "limit": 16.0}}},
        },
    }
    item.update(changes)
    return item


class LiveReport(unittest.TestCase):
    def test_a_good_live_report_passes(self):
        results = g.evaluate_live(live(), GATES, "hardware-release")
        self.assertEqual([r.gate for r in results if r.status == "fail"], [])

    def test_missing_conditions_fail(self):
        item = live()
        del item["conditions"]["clips"]
        results = g.evaluate_live(item, GATES, "hardware-release")
        self.assertEqual(status(results, "L-CONDITIONS"), "fail")

    def test_a_process_that_never_ran_and_growth_fail(self):
        item = live()
        item["summary"]["VRChat"]["seen_running"] = False
        item["summary"]["NyrexVJ"]["rss_growth"]["leak"] = True
        item["summary"]["gpu_cards"]["0"]["vram_growth"]["leak"] = True
        results = g.evaluate_live(item, GATES, "hardware-release")
        self.assertEqual(status(results, "L-RUNNING-VRChat"), "fail")
        self.assertEqual(status(results, "L-RSS-NyrexVJ"), "fail")
        self.assertEqual(status(results, "L-VRAM-0"), "fail")

    def test_a_short_sample_fails_and_a_wrong_schema_fails(self):
        self.assertEqual(status(g.evaluate_live(live(seconds=60.0), GATES, "hardware-release"), "L-DURATION"), "fail")
        self.assertEqual(g.evaluate_live({"schema": "x"}, GATES, "smoke")[0].status, "fail")


class RunSummary(unittest.TestCase):
    def test_the_additive_fields_of_the_percentile_summary_change_no_verdict(self):
        for profile, cls in (("hardware-release", "gpu-reported"), ("smoke", "software-gl")):
            item = report(cls, seconds=1800.0 if profile == "hardware-release" else 10.0)
            before = [(r.gate, r.status, r.text) for r in run(item, profile)]
            item["workMs"].update({"count": 4147200, "min": 3.1, "method": "log-histogram", "relativeError": 0.00498756})
            item["intervalMs"] = {"count": 4147199, "avg": 6.94, "min": 6.0, "p50": 6.9, "p95": 7.2, "p99": 8.1, "max": 45.0, "method": "log-histogram", "relativeError": 0.00498756}
            self.assertEqual([(r.gate, r.status, r.text) for r in run(item, profile)], before)

    def test_a_report_of_an_older_program_without_those_fields_still_passes(self):
        item = report("software-gl", seconds=10.0)
        self.assertNotIn("method", item["workMs"])
        self.assertEqual([r.gate for r in run(item, "smoke") if r.status == "fail"], [])


def slower(item, factor):
    item = copy.deepcopy(item)
    for key in ("p50", "p95", "p99", "max"):
        item["workMs"][key] *= factor
    item["achievedFps"] = item["achievedFps"] / factor
    return item


def with_limits(**limits):
    gates = copy.deepcopy(GATES)
    gates["regression"].update(limits)
    return gates


def compare(item, baseline, gates=None, profile="hardware-release"):
    return g.compare_baseline(item, baseline, gates or GATES, profile)


class Baseline(unittest.TestCase):
    def test_the_same_conditions_show_the_differences_and_judge_nothing_by_default(self):
        before = report()
        comparison, results = compare(slower(before, 1.2), before)
        self.assertTrue(comparison["comparable"])
        self.assertEqual(status(results, "B-COMPARE"), "pass")
        p95 = next(entry for entry in comparison["metrics"] if entry["key"] == "workP95")
        self.assertAlmostEqual(p95["delta"], 1.8)
        self.assertAlmostEqual(p95["deltaFraction"], 0.2)
        self.assertEqual(p95["direction"], "worse")
        self.assertEqual(next(entry for entry in comparison["metrics"] if entry["key"] == "achievedFps")["direction"], "worse")
        self.assertEqual([item.gate for item in results if item.status == "fail"], [])
        self.assertEqual({item.status for item in results if item.gate != "B-COMPARE"}, {"skipped"})
        self.assertFalse(comparison["limitsSet"])
        self.assertIn("Not judged", "\n".join(g.comparison_lines(comparison)))

    def test_a_faster_run_is_called_better_and_an_equal_one_the_same(self):
        before = report()
        comparison, _ = compare(slower(before, 0.5), before)
        self.assertEqual(next(entry for entry in comparison["metrics"] if entry["key"] == "workP99")["direction"], "better")
        self.assertEqual(next(entry for entry in comparison["metrics"] if entry["key"] == "achievedFps")["direction"], "better")
        comparison, _ = compare(report(), before)
        self.assertEqual({entry["direction"] for entry in comparison["metrics"]}, {"same"})

    def test_a_different_condition_is_not_comparable_and_says_which(self):
        before = report()
        cases = {
            "resolution": lambda r: r["conditions"]["resolution"].update(width=1280, height=720),
            "class": lambda r: r["conditions"]["graphics"].update(validationClass="software-gl"),
            "target frame rate": lambda r: r["conditions"].update(targetFps=144),
            "scenario": lambda r: r["conditions"].update(scenario="soak-media"),
            "clips": lambda r: r["conditions"].update(clips=["Plasma"]),
            "effects": lambda r: r["conditions"].update(effects=["Glow", "Blur"]),
        }
        for name, change in cases.items():
            item = report()
            change(item)
            comparison, results = compare(item, before)
            self.assertFalse(comparison["comparable"], name)
            self.assertIn(name, comparison["reasons"][0], name)
            self.assertEqual(comparison["metrics"], [], name)
            self.assertEqual([(r.gate, r.status) for r in results], [("B-COMPARE", "skipped")], name)
            self.assertIn("not comparable", results[0].text, name)

    def test_the_order_of_the_clips_does_not_matter(self):
        item = report()
        item["conditions"]["clips"] = ["Tunnel", "Plasma"]
        self.assertTrue(compare(item, report())[0]["comparable"])

    def test_a_baseline_that_is_cut_off_wrong_or_incomplete_is_not_comparable(self):
        cut = report()
        cut["finished"] = False
        self.assertIn("cut off", compare(report(), cut)[0]["reasons"][0])
        self.assertIn("not a run report", compare(report(), {"schema": "x"})[0]["reasons"][0])
        self.assertIn("not a run report", compare(report(), [])[0]["reasons"][0])
        old = report()
        del old["conditions"]["clips"]
        self.assertIn("missing in the baseline", compare(report(), old)[0]["reasons"][0])
        self.assertIn("missing in this run", compare(old, report())[0]["reasons"][0])

    def test_a_limit_from_the_maintainer_is_judged(self):
        before = report()
        gates = with_limits(workP95IncreaseFraction=0.1, achievedFpsDecreaseFraction=0.1, overBudgetFractionIncrease=0.01)
        _, results = compare(slower(before, 1.2), before, gates)
        self.assertEqual(status(results, "B-WORKP95"), "fail")
        self.assertEqual(status(results, "B-ACHIEVEDFPS"), "fail")
        self.assertEqual(status(results, "B-OVERBUDGETFRACTION"), "pass")
        self.assertEqual(status(results, "B-WORKP99"), "skipped")
        _, results = compare(slower(before, 1.05), before, gates)
        self.assertEqual(status(results, "B-WORKP95"), "pass")
        self.assertEqual(status(results, "B-ACHIEVEDFPS"), "pass")
        worse = report()
        worse["overBudgetFraction"] = 0.05
        _, results = compare(worse, before, gates)
        self.assertEqual(status(results, "B-OVERBUDGETFRACTION"), "fail")
        worse = report()
        worse["missedFrames"] = 5000
        _, results = compare(worse, before, with_limits(missedFractionIncrease=0.001))
        self.assertEqual(status(results, "B-MISSEDFRACTION"), "fail")

    def test_a_faster_run_never_fails_a_limit(self):
        before = report()
        gates = with_limits(workP50IncreaseFraction=0.0, workP95IncreaseFraction=0.0, workP99IncreaseFraction=0.0, achievedFpsDecreaseFraction=0.0)
        _, results = compare(slower(before, 0.5), before, gates)
        self.assertEqual([item.gate for item in results if item.status == "fail"], [])

    def test_a_missing_value_fails_when_a_limit_is_set(self):
        before = report()
        item = report()
        del item["workMs"]["p95"]
        _, results = compare(item, before, with_limits(workP95IncreaseFraction=0.1))
        self.assertEqual(status(results, "B-WORKP95"), "fail")
        zero = report()
        zero["workMs"]["p99"] = 0.0
        _, results = compare(report(), zero, with_limits(workP99IncreaseFraction=0.1))
        self.assertEqual(status(results, "B-WORKP99"), "fail")

    def test_a_profile_that_does_not_judge_frame_times_never_judges_the_baseline(self):
        before = report("software-gl", seconds=10.0, fps=5)
        item = slower(before, 3.0)
        comparison, results = compare(item, before, with_limits(workP95IncreaseFraction=0.0), "smoke")
        self.assertTrue(comparison["comparable"])
        self.assertEqual(status(results, "B-WORKP95"), "skipped")
        self.assertIn("does not judge frame times", next(r.text for r in results if r.gate == "B-WORKP95"))
        self.assertFalse(comparison["judged"])

    def test_an_old_limit_file_without_regression_values_judges_nothing(self):
        gates = copy.deepcopy(GATES)
        del gates["regression"]
        before = report()
        _, results = compare(slower(before, 3.0), before, gates)
        self.assertEqual([item.gate for item in results if item.status == "fail"], [])

    def test_a_different_machine_is_listed_and_does_not_block_the_comparison(self):
        item = report()
        item["conditions"]["graphics"]["renderer"] = "Other GPU"
        item["conditions"]["build"]["version"] = "0.51.0"
        comparison, _ = compare(item, report())
        self.assertTrue(comparison["comparable"])
        self.assertEqual(sorted(entry["key"] for entry in comparison["machine"]), ["build", "renderer"])
        self.assertIn("not checked for comparability", "\n".join(g.comparison_lines(comparison)))

    def test_the_comparison_does_not_modify_its_inputs(self):
        item = report()
        before = report()
        copies = (copy.deepcopy(item), copy.deepcopy(before), copy.deepcopy(GATES))
        compare(item, before, with_limits(workP95IncreaseFraction=0.1))
        self.assertEqual((item, before), copies[:2])

    def test_the_command_line_shows_the_baseline_and_only_a_set_limit_fails(self):
        with tempfile.TemporaryDirectory() as folder:
            def write(name, value):
                path = os.path.join(folder, name)
                with open(path, "w", encoding="utf-8") as handle:
                    json.dump(value, handle)
                return path

            before = write("before.json", report())
            slow = slower(report(), 1.5)
            slow["achievedFps"] = report()["achievedFps"]
            now = write("now.json", slow)
            other = write("other.json", {**report(), "conditions": {**report()["conditions"], "scenario": "other"}})
            out = os.path.join(folder, "out.json")
            summary = os.path.join(folder, "summary.md")
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline", before, "--json", out, "--summary", summary]), 0)
            document = g.load_json(out)
            self.assertTrue(document["baseline"]["comparable"])
            self.assertFalse(document["baseline"]["limitsSet"])
            with open(summary, encoding="utf-8") as handle:
                text = handle.read()
            self.assertIn("Baseline: build 0.50.0", text)
            self.assertIn("| work time P95 |", text)
            self.assertIn("Not judged", text)
            self.assertEqual(g.main([other, "--profile", "hardware-release", "--exit-code", "0", "--baseline", before]), 0)
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline", os.path.join(folder, "missing.json")]), 2)
            limits = copy.deepcopy(GATES)
            limits["regression"]["workP95IncreaseFraction"] = 0.1
            gates_file = write("gates.json", limits)
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline", before, "--gates", gates_file]), 1)
            self.assertEqual(g.main([before, "--profile", "hardware-release", "--exit-code", "0", "--baseline", before, "--gates", gates_file]), 0)

    def test_a_run_without_a_baseline_prints_no_baseline_lines(self):
        text = g.render(run(report()), report(), "hardware-release", GATES)
        self.assertNotIn("Baseline", text)
        self.assertNotIn("baseline", g.markdown(run(report()), report(), "hardware-release", GATES))


class LimitsAreProposals(unittest.TestCase):
    def test_the_output_says_that_the_limits_are_proposals(self):
        item = report()
        text = g.render(run(item), item, "hardware-release", GATES)
        self.assertIn("Limits: Proposed limits. The maintainer decides the real ones.", text)
        self.assertIn("Limits: Proposed limits. The maintainer decides the real ones.", g.markdown(run(item), item, "hardware-release", GATES))

    def test_a_gates_file_without_a_statement_says_so(self):
        self.assertIn("does not say", g.limits_text({}))
        self.assertIn("does not say", g.limits_text({"status": "  "}))
        self.assertIn("does not say", g.limits_text(None))

    def test_the_json_carries_the_statement(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "run.json")
            out = os.path.join(folder, "out.json")
            with open(path, "w", encoding="utf-8") as handle:
                json.dump(report(), handle)
            g.main([path, "--profile", "hardware-release", "--exit-code", "0", "--json", out])
            self.assertTrue(g.load_json(out)["limits"].startswith("Proposed limits"))

    def test_the_regression_limits_in_the_real_file_are_known_keys_and_not_negative(self):
        known = {entry[5] for entry in g.BASELINE_METRICS if entry[5]}
        self.assertEqual(set(GATES["regression"]), known)
        for key, value in GATES["regression"].items():
            self.assertTrue(value is None or (isinstance(value, (int, float)) and not isinstance(value, bool) and value >= 0), key)


class Gates(unittest.TestCase):
    def test_the_limit_file_is_complete(self):
        for name in ("smoke", "soak", "hardware-release"):
            self.assertIn(name, GATES["profiles"])
        self.assertEqual(GATES["profiles"]["hardware-release"]["requireClass"], "gpu-reported")
        self.assertIsNone(GATES["profiles"]["smoke"]["requireClass"])
        for key in ("p95PeriodFactor", "p99PeriodFactor", "maxOverBudgetFraction", "maxMissedFraction", "maxWorkMs", "minFpsFactor"):
            self.assertIn(key, GATES["performance"])

    def test_the_gate_does_not_modify_its_input(self):
        item = report()
        before = copy.deepcopy(item)
        run(item)
        self.assertEqual(item, before)


if __name__ == "__main__":
    unittest.main()
