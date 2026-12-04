import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import measure_video_quality as m

PROBE = json.dumps({"streams": [{"width": 1920, "height": 1080, "avg_frame_rate": "30000/1001", "r_frame_rate": "30/1", "duration": "12.5"}], "format": {"duration": "12.6"}})


def flow_result(**changes):
    result = {
        "mode": "flow",
        "tier": "balanced",
        "fps": 30.0,
        "frames": 101,
        "pairs": 100,
        "sceneCuts": {"classic": 4, "brightnessSafe": 1, "rescued": 3, "fadeEdges": 2},
        "quality": {"good": 90, "degraded": 6, "poor": 4, "saturatedPairs": 0, "scoreMean": 0.95, "scoreP5": 0.8, "scoreMin": 0.3, "unmatchedMean": 0.02, "unmatchedP95": 0.05},
        "limits": {"good": 0.85, "poor": 0.5, "saturated": 0.25, "maxShiftPixels": 26.0},
        "analysisMs": {"p50": 4.0, "p95": 6.0, "p99": 8.0, "max": 9.0},
        "times": {"classicCuts": [1.0, 2.0], "brightnessSafeCuts": [2.0]},
    }
    result.update(changes)
    return result


def person_result(plain_tail=3.0, robust_tail=1.0, learning=10):
    item = {"frames": 100, "learningFrames": learning, "framesWithPerson": 80, "maxPersons": 1, "foregroundPercentMean": 4.0, "foregroundPercentP95": 6.0, "foregroundPercentLastQuarter": plain_tail, "maskFlickerMean": 0.02, "maskFlickerP95": 0.05, "analysisMs": {"p50": 1.0, "p95": 2.0, "p99": 3.0}}
    robust = dict(item)
    robust["foregroundPercentLastQuarter"] = robust_tail
    return {"mode": "person", "frames": 100, "default": item, "ghostRemoval": robust}


class Parsing(unittest.TestCase):
    def test_rates(self):
        self.assertAlmostEqual(m.parse_rate("30000/1001"), 29.97, places=2)
        self.assertEqual(m.parse_rate("25"), 25.0)
        self.assertEqual(m.parse_rate("0/0"), 0.0)
        self.assertEqual(m.parse_rate(""), 0.0)
        self.assertEqual(m.parse_rate(None), 0.0)
        self.assertEqual(m.parse_rate("abc"), 0.0)

    def test_probe(self):
        info = m.parse_probe(PROBE)
        self.assertEqual((info["width"], info["height"]), (1920, 1080))
        self.assertAlmostEqual(info["fps"], 29.97, places=2)
        self.assertEqual(info["duration"], 12.5)

    def test_probe_falls_back_to_the_container_duration_and_the_nominal_rate(self):
        text = json.dumps({"streams": [{"width": 640, "height": 360, "avg_frame_rate": "0/0", "r_frame_rate": "25/1"}], "format": {"duration": "7.25"}})
        info = m.parse_probe(text)
        self.assertEqual(info["fps"], 25.0)
        self.assertEqual(info["duration"], 7.25)

    def test_probe_without_a_video_stream(self):
        with self.assertRaises(RuntimeError):
            m.parse_probe(json.dumps({"streams": []}))


class Sizes(unittest.TestCase):
    def test_the_size_from_the_tool(self):
        self.assertEqual(m.parse_size("320 184\n"), (320, 184))

    def test_a_wrong_size_from_the_tool(self):
        for text in ("", "320", "0 0", "320 -8"):
            with self.assertRaises(RuntimeError):
                m.parse_size(text)

    def test_no_picture_size(self):
        with self.assertRaises(ValueError):
            m.analysis_size("tool", 0, 1080, "flow", "balanced")


class Commands(unittest.TestCase):
    def test_decode_command(self):
        command = m.decode_command("ffmpeg", "a.mp4", 320, 180, 10.0, ["-fps_mode", "passthrough"])
        self.assertEqual(command[0], "ffmpeg")
        self.assertIn("scale=320:180:flags=area", command)
        self.assertEqual(command[command.index("-t") + 1], "10.000")
        self.assertEqual(command[-3:], ["-f", "rawvideo", "-"])
        self.assertIn("passthrough", command)

    def test_no_time_limit_by_default(self):
        self.assertNotIn("-t", m.decode_command("ffmpeg", "a.mp4", 320, 180, 0.0, []))

    def test_tool_candidates_start_with_the_explicit_path(self):
        self.assertEqual(m.tool_candidates("x/tool")[0], "x/tool")


class Notes(unittest.TestCase):
    def test_fades_and_remaining_cuts_are_named(self):
        notes = m.flow_notes(flow_result())
        self.assertTrue(any("3 of 4 scene cuts" in note for note in notes))
        self.assertTrue(any("1 scene cuts remain" in note for note in notes))

    def test_a_high_share_of_poor_pairs_is_named(self):
        quality = dict(flow_result()["quality"], poor=30)
        notes = m.flow_notes(flow_result(quality=quality))
        self.assertTrue(any("30 % of the pairs are rated poor" in note for note in notes))

    def test_a_low_share_of_poor_pairs_is_not_named(self):
        self.assertFalse(any("rated poor" in note for note in m.flow_notes(flow_result())))

    def test_slow_analysis_is_named(self):
        timing = {"p50": 40.0, "p95": 60.0, "p99": 70.0, "max": 80.0}
        self.assertTrue(any("longer than one frame" in note for note in m.flow_notes(flow_result(analysisMs=timing))))

    def test_no_pairs(self):
        self.assertEqual(m.flow_notes(flow_result(pairs=0)), ["no picture pair could be measured"])

    def test_ghost_removal_gap(self):
        self.assertTrue(any("2.0 percentage points" in note for note in m.person_notes(person_result(3.0, 1.0))))
        self.assertEqual(m.person_notes(person_result(1.0, 1.0)), [])

    def test_a_video_that_is_too_short_for_the_learning_phase(self):
        self.assertTrue(any("too short" in note for note in m.person_notes(person_result(1.0, 1.0, learning=100))))


class Output(unittest.TestCase):
    def entry(self):
        flow = flow_result(width=320, height=184)
        flow["notes"] = m.flow_notes(flow)
        person = person_result()
        person.update(width=160, height=90)
        person["notes"] = m.person_notes(person)
        return {"file": "a.mp4", "source": {"width": 1920, "height": 1080, "fps": 30.0, "duration": 3.4}, "analysis": {"fps": 30.0, "tier": "balanced", "seconds": 0.0}, "flow": flow, "person": person}

    def test_the_text_has_every_part(self):
        text = m.format_entry(self.entry())
        for part in ("a.mp4: 1920x1080", "analysed at 320x184", "analysed at 160x90", "scene cuts: classic 4", "quality: good 90", "analysis per pair", "classic cuts at s: 1.00, 2.00", "ghost removal", "note:"):
            self.assertIn(part, text)

    def test_expectations_of_the_selftest(self):
        steady = self.entry()
        steady["file"] = "test_flow_30.mp4"
        steady["flow"]["sceneCuts"] = {"classic": 0, "brightnessSafe": 0, "rescued": 0, "fadeEdges": 0}
        steady["flow"]["quality"]["poor"] = 0
        cut = self.entry()
        cut["file"] = "test_flow_cut.mp4"
        self.assertEqual(m.selftest_expectations([steady, cut]), [])
        cut["flow"]["sceneCuts"] = {"classic": 0, "brightnessSafe": 0, "rescued": 0, "fadeEdges": 0}
        self.assertEqual(len(m.selftest_expectations([steady, cut])), 1)
        steady["flow"]["sceneCuts"]["classic"] = 1
        self.assertEqual(len(m.selftest_expectations([steady, cut])), 2)


if __name__ == "__main__":
    unittest.main()
