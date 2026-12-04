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


def picture(**changes):
    block = {
        "enabled": True,
        "strict": False,
        "method": "32 x 18 probe of the output",
        "probe": {"columns": 32, "rows": 18, "captures": 3600, "collected": 3590, "skipped": 10, "costMs": {"count": 3600, "avg": 0.02, "min": 0.01, "p50": 0.02, "p95": 0.03, "p99": 0.05, "max": 0.2}},
        "samples": 3590,
        "meanLuma": {"min": 20.0, "avg": 80.0, "max": 150.0},
        "blackAlarms": 0,
        "blackSeconds": 0.0,
        "longestBlackSeconds": 0.0,
        "intendedBlackSeconds": 4.0,
        "freezeAlarms": 0,
        "frozenSeconds": 0.0,
        "longestFreezeSeconds": 0.0,
        "stalls": 0,
        "longestStallSeconds": 0.0,
        "watchdogAlarms": 0,
        "recoveries": 0,
        "recoverySecondsMax": 0.0,
        "recoverySecondsAvg": 0.0,
        "events": [],
        "injected": [],
        "ok": True,
    }
    block.update(changes)
    return block


def report(cls="gpu-reported", seconds=1800.0, fps=60):
    return {
        "picture": picture(),
        "pictureOk": True,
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

    def test_a_different_driver_system_or_build_is_listed_and_does_not_block_the_comparison(self):
        item = report()
        item["conditions"]["graphics"]["driver"] = "4.6.0 Example 556.00"
        item["conditions"]["build"]["version"] = "0.51.0"
        item["conditions"]["system"]["os"] = "Linux"
        comparison, _ = compare(item, report())
        self.assertTrue(comparison["comparable"])
        self.assertEqual(sorted(entry["key"] for entry in comparison["machine"]), ["build", "driver", "os"])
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


def with_picture_config(**changes):
    gates = copy.deepcopy(GATES)
    gates["picture"].update(changes)
    return gates


class PictureWatch(unittest.TestCase):
    def results(self, item, profile="hardware-release", gates=None):
        return g.evaluate(item, gates or GATES, profile, 0)

    def gate(self, item, profile="hardware-release", gates=None):
        return next(entry for entry in self.results(item, profile, gates) if entry.gate == "G-PICTURE")

    def test_a_clean_watch_passes_the_hardware_profile_and_says_what_it_saw(self):
        found = self.gate(report())
        self.assertEqual(found.status, "pass")
        self.assertIn("black alarms 0", found.text)
        self.assertIn("watch cost P99 0.05 ms", found.text)

    def test_a_report_without_the_watch_fails_where_it_is_required_and_is_skipped_elsewhere(self):
        item = report()
        del item["picture"]
        del item["pictureOk"]
        self.assertEqual(self.gate(item).status, "fail")
        self.assertIn("would not have been noticed", self.gate(item).text)
        for profile in ("smoke", "soak"):
            self.assertEqual(self.gate(item, profile).status, "skipped", profile)

    def test_a_watch_that_was_switched_off_is_never_a_pass(self):
        item = report()
        item["picture"] = {"enabled": False, "strict": False}
        self.assertEqual(self.gate(item).status, "fail")
        self.assertIn("switched off", self.gate(item).text)
        self.assertEqual(self.gate(item, "smoke").status, "skipped")

    def test_a_watch_without_samples_cannot_judge(self):
        for collected in (0, None):
            item = report()
            item["picture"]["probe"]["collected"] = collected
            self.assertEqual(self.gate(item).status, "fail", collected)
            self.assertEqual(self.gate(item, "smoke").status, "skipped", collected)
        item = report()
        del item["picture"]["probe"]
        self.assertEqual(self.gate(item).status, "fail")

    def test_every_kind_of_alarm_fails_the_hardware_profile(self):
        for key, value in (("blackAlarms", 1), ("freezeAlarms", 2), ("watchdogAlarms", 1)):
            item = report()
            item["picture"][key] = value
            found = self.gate(item)
            self.assertEqual(found.status, "fail", key)
            self.assertIn("above 0", found.text, key)

    def test_the_same_alarms_are_shown_but_not_judged_in_smoke_and_soak(self):
        item = report()
        item["picture"]["blackAlarms"] = 3
        for profile in ("smoke", "soak"):
            found = self.gate(item, profile)
            self.assertEqual(found.status, "skipped", profile)
            self.assertIn("not judged", found.text)
            self.assertIn("would fail", found.text)
            self.assertEqual([r.gate for r in self.results(item, profile) if r.status == "fail" and r.gate == "G-PICTURE"], [])

    def test_a_profile_can_be_switched_to_judging_in_the_limit_file(self):
        item = report("software-gl", seconds=600.0, fps=5)
        item["picture"]["freezeAlarms"] = 1
        self.assertEqual(self.gate(item, "soak").status, "skipped")
        self.assertEqual(self.gate(item, "soak", with_picture_config(judgeIn=["soak", "hardware-release"])).status, "fail")

    def test_faults_that_were_injected_make_the_report_useless_as_evidence(self):
        item = report()
        item["picture"]["injected"] = [{"kind": "black", "atSeconds": 30.0, "seconds": 5.0, "applied": True}]
        found = self.gate(item)
        self.assertEqual(found.status, "fail")
        self.assertIn("injected", found.text)

    def test_a_phase_that_never_ended_fails(self):
        item = report()
        item["picture"]["events"] = [{"kind": "freeze", "startSeconds": 1700.0, "durationSeconds": 100.0, "ended": "open", "cause": "stall"}]
        found = self.gate(item)
        self.assertEqual(found.status, "fail")
        self.assertIn("did not come back", found.text)
        item["picture"]["events"] = [{"kind": "freeze", "startSeconds": 10.0, "durationSeconds": 1.0, "ended": "recovered", "cause": "stall"}]
        self.assertEqual(self.gate(item).status, "pass")

    def test_the_flag_of_the_program_is_trusted_when_nothing_else_explains_it(self):
        item = report()
        item["pictureOk"] = False
        found = self.gate(item)
        self.assertEqual(found.status, "fail")
        self.assertIn("pictureOk false", found.text)

    def test_limits_for_seconds_are_judged_only_when_set(self):
        item = report()
        item["picture"]["longestFreezeSeconds"] = 3.5
        item["picture"]["recoverySecondsMax"] = 0.5
        self.assertEqual(self.gate(item).status, "pass")
        gates = with_picture_config(maxLongestFreezeSeconds=2.0)
        found = self.gate(item, gates=gates)
        self.assertEqual(found.status, "fail")
        self.assertIn("longest frozen phase 3.5 above 2", found.text)
        del item["picture"]["longestFreezeSeconds"]
        self.assertIn("is missing", self.gate(item, gates=gates).text)
        gates = with_picture_config(maxProbeCostP99Ms=0.01)
        self.assertEqual(self.gate(report(), gates=gates).status, "fail")

    def test_a_limit_file_without_a_picture_section_changes_nothing(self):
        gates = copy.deepcopy(GATES)
        del gates["picture"]
        item = report()
        del item["picture"]
        self.assertEqual(self.gate(item, gates=gates).status, "skipped")
        self.assertEqual([r.gate for r in self.results(item, gates=gates) if r.status == "fail"], [])

    def test_the_limits_in_the_real_file_are_known_and_not_negative(self):
        config = GATES["picture"]
        known = {entry[1] for entry in g.PICTURE_LIMITS} | {"judgeIn", "requireIn", "minCollectedProbes"}
        self.assertEqual(set(config), known)
        for name in config["judgeIn"] + config["requireIn"]:
            self.assertIn(name, GATES["profiles"])
        self.assertEqual(config["requireIn"], ["hardware-release"])
        for key, value in config.items():
            if key not in ("judgeIn", "requireIn"):
                self.assertTrue(value is None or (isinstance(value, (int, float)) and not isinstance(value, bool) and value >= 0), key)

    def test_the_report_of_an_older_program_still_passes_the_old_gates(self):
        item = report("software-gl", seconds=10.0)
        del item["picture"]
        del item["pictureOk"]
        self.assertEqual([r.gate for r in self.results(item, "smoke") if r.status == "fail"], [])

    def test_the_gate_does_not_modify_its_input(self):
        item = report()
        item["picture"]["blackAlarms"] = 1
        before = copy.deepcopy(item)
        self.results(item)
        self.assertEqual(item, before)

    def test_the_watch_is_part_of_the_baseline_table_without_a_limit(self):
        before = report()
        item = report()
        item["picture"]["longestFreezeSeconds"] = 2.0
        item["picture"]["freezeAlarms"] = 1
        comparison, results = compare(item, before)
        entry = next(entry for entry in comparison["metrics"] if entry["key"] == "longestFreeze")
        self.assertEqual((entry["baseline"], entry["current"], entry["direction"]), (0.0, 2.0, "worse"))
        self.assertEqual(next(entry for entry in comparison["metrics"] if entry["key"] == "freezeAlarms")["direction"], "worse")
        self.assertEqual([r.gate for r in results if r.status == "fail"], [])
        text = "\n".join(g.comparison_lines(comparison))
        self.assertIn("longest frozen phase", text)

    def test_a_baseline_from_a_program_without_the_watch_shows_unknown(self):
        before = report()
        del before["picture"]
        comparison, results = compare(report(), before)
        self.assertTrue(comparison["comparable"])
        entry = next(entry for entry in comparison["metrics"] if entry["key"] == "freezeAlarms")
        self.assertEqual((entry["baseline"], entry["direction"]), (None, "unknown"))
        self.assertIn("unknown", "\n".join(g.comparison_lines(comparison)))


class SameHardware(unittest.TestCase):
    def test_another_graphics_card_is_not_comparable_and_says_so(self):
        item = report()
        item["conditions"]["graphics"]["renderer"] = "Other GPU"
        comparison, results = compare(item, report())
        self.assertFalse(comparison["comparable"])
        self.assertIn("the renderer (graphics card name) differs: baseline Example GPU, this run Other GPU", comparison["reasons"][0])
        self.assertEqual([(r.gate, r.status) for r in results], [("B-COMPARE", "skipped")])
        self.assertEqual(comparison["metrics"], [])

    def test_another_driver_with_the_same_card_is_compared_and_listed(self):
        item = report()
        item["conditions"]["graphics"]["driver"] = "4.6.0 Example 600.00"
        comparison, _ = compare(item, report())
        self.assertTrue(comparison["comparable"])
        self.assertEqual([entry["key"] for entry in comparison["machine"]], ["driver"])

    def test_a_missing_or_blank_card_name_is_not_comparable(self):
        for value in (None, "", "   "):
            item = report()
            item["conditions"]["graphics"]["renderer"] = value
            comparison, _ = compare(item, report())
            self.assertFalse(comparison["comparable"], repr(value))
            self.assertIn("missing in this run", comparison["reasons"][0])
            comparison, _ = compare(report(), item)
            self.assertIn("missing in the baseline", comparison["reasons"][0])

    def test_blanks_around_the_card_name_do_not_matter(self):
        item = report()
        item["conditions"]["graphics"]["renderer"] = "  Example GPU "
        self.assertTrue(compare(item, report())[0]["comparable"])

    def test_any_renderer_gives_back_the_old_behaviour_and_lists_the_card(self):
        item = report()
        item["conditions"]["graphics"]["renderer"] = "Other GPU"
        comparison, results = g.compare_baseline(item, report(), GATES, "hardware-release", any_renderer=True)
        self.assertTrue(comparison["comparable"])
        self.assertEqual([entry["key"] for entry in comparison["machine"]], ["renderer"])
        self.assertEqual(status(results, "B-COMPARE"), "pass")

    def test_the_renderer_class_still_has_to_match_with_any_renderer(self):
        item = report("software-gl")
        comparison, _ = g.compare_baseline(item, report(), GATES, "hardware-release", any_renderer=True)
        self.assertFalse(comparison["comparable"])

    def test_a_judged_limit_is_never_applied_across_cards(self):
        item = slower(report(), 3.0)
        item["conditions"]["graphics"]["renderer"] = "Other GPU"
        _, results = compare(item, report(), with_limits(workP95IncreaseFraction=0.1))
        self.assertEqual([item.gate for item in results if item.status == "fail"], [])


class BaselineFolder(unittest.TestCase):
    def write(self, folder, name, value):
        path = os.path.join(folder, name)
        with open(path, "w", encoding="utf-8") as handle:
            json.dump(value, handle)
        return path

    def with_build(self, version, **graphics):
        item = report()
        item["conditions"]["build"]["version"] = version
        item["conditions"]["graphics"].update(graphics)
        return item

    def test_the_newest_build_of_the_same_card_is_chosen(self):
        with tempfile.TemporaryDirectory() as folder:
            old = self.write(folder, "a.json", self.with_build("0.9.0"))
            new = self.write(folder, "b.json", self.with_build("0.10.0"))
            self.write(folder, "c.json", self.with_build("0.99.0", renderer="Other GPU"))
            self.write(folder, "notes.txt", "x")
            with open(os.path.join(folder, "broken.json"), "w", encoding="utf-8") as handle:
                handle.write("{")
            found, notes = g.find_baseline(folder, report())
            self.assertEqual(found, new)
            self.assertNotEqual(found, old)
            self.assertTrue(any("c.json" in note for note in notes))
            self.assertTrue(any("broken.json" in note for note in notes))

    def test_a_folder_without_a_match_gives_none_and_the_reasons(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(g.find_baseline(folder, report()), (None, []))
            self.write(folder, "other.json", self.with_build("0.1.0", renderer="Other GPU"))
            found, notes = g.find_baseline(folder, report())
            self.assertIsNone(found)
            self.assertIn("renderer", notes[0])
            self.assertEqual(g.find_baseline(folder, report(), any_renderer=True)[0], os.path.join(folder, "other.json"))

    def test_a_build_string_without_numbers_sorts_last(self):
        self.assertEqual(g.build_key(self.with_build("nightly")), (0,))
        self.assertGreater(g.build_key(self.with_build("0.10.0")), g.build_key(self.with_build("0.9.9")))

    def test_the_command_line_with_a_folder_and_without_a_baseline_says_it_was_not_run(self):
        with tempfile.TemporaryDirectory() as folder:
            now = self.write(folder, "now.json", report())
            empty = os.path.join(folder, "baselines")
            os.makedirs(empty)
            out = os.path.join(folder, "out.json")
            summary = os.path.join(folder, "summary.md")
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", empty, "--json", out, "--summary", summary]), 0)
            document = g.load_json(out)
            self.assertTrue(document["baseline"]["notRun"])
            self.assertEqual(next(item for item in document["results"] if item["gate"] == "B-COMPARE")["status"], "skipped")
            with open(summary, encoding="utf-8") as handle:
                text = handle.read()
            self.assertIn("The comparison was not run", text)
            self.assertNotIn("| Measure |", text)
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", os.path.join(folder, "missing")]), 2)

    def test_the_command_line_with_a_matching_baseline_compares_and_judges_only_a_set_limit(self):
        with tempfile.TemporaryDirectory() as folder:
            baselines = os.path.join(folder, "baselines")
            os.makedirs(baselines)
            self.write(baselines, "card.json", report())
            slow = slower(report(), 1.5)
            slow["achievedFps"] = report()["achievedFps"]
            now = self.write(folder, "now.json", slow)
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", baselines]), 0)
            limits = copy.deepcopy(GATES)
            limits["regression"]["workP95IncreaseFraction"] = 0.1
            gates_file = self.write(folder, "gates.json", limits)
            self.assertEqual(g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", baselines, "--gates", gates_file]), 1)
            other = report()
            other["conditions"]["graphics"]["renderer"] = "Other GPU"
            other_slow = slower(other, 1.5)
            other_slow["achievedFps"] = report()["achievedFps"]
            other_path = self.write(folder, "other.json", other_slow)
            self.assertEqual(g.main([other_path, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", baselines, "--gates", gates_file]), 0)
            self.assertEqual(g.main([other_path, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", baselines, "--gates", gates_file, "--any-renderer"]), 1)

    def test_an_explicit_baseline_wins_over_the_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            baselines = os.path.join(folder, "baselines")
            os.makedirs(baselines)
            self.write(baselines, "card.json", report())
            explicit = self.write(folder, "explicit.json", self.with_build("0.77.0"))
            now = self.write(folder, "now.json", report())
            out = os.path.join(folder, "out.json")
            g.main([now, "--profile", "hardware-release", "--exit-code", "0", "--baseline-dir", baselines, "--baseline", explicit, "--json", out])
            self.assertIn("build 0.77.0", g.load_json(out)["baseline"]["baseline"])

    def test_only_a_finished_run_on_a_real_card_is_a_stored_baseline(self):
        self.assertIsNone(g.baseline_problem(report()))
        self.assertIn("software OpenGL is not a baseline", g.baseline_problem(report("software-gl")))
        self.assertIn("software OpenGL is not a baseline", g.baseline_problem(report("virtual-gpu")))
        cut = report()
        cut["finished"] = False
        self.assertIn("cut off", g.baseline_problem(cut))
        self.assertIn("not a run report", g.baseline_problem({"schema": "other"}))
        self.assertIn("not a run report", g.baseline_problem([]))
        nameless = report()
        nameless["conditions"]["graphics"]["renderer"] = " "
        self.assertIn("renderer is missing", g.baseline_problem(nameless))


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
