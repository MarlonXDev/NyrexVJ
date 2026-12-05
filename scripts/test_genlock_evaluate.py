import json
import os
import random
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import genlock_evaluate as g


def bars_columns(count, rate, rates, bits=12):
    modulus = 1 << bits
    times = [i / rate for i in range(count)]
    columns = [[int(t * r) % modulus for t in times] for r in rates]
    return times, columns


def samples(frames, fps, bpm, ppm, offset_beats=0.0, paused_between=None, seed=1):
    rng = random.Random(seed)
    rows = []
    for i in range(frames):
        wall = 1000.0 + i / fps + rng.uniform(-0.0005, 0.0005)
        beat = 8.0 + offset_beats + (wall - 1000.0) * (1.0 + ppm * 1e-6) * bpm / 60.0
        paused = 1 if paused_between and paused_between[0] <= i < paused_between[1] else 0
        rows.append([wall, beat, bpm, paused])
    return rows


class BarsTests(unittest.TestCase):
    def test_equal_counters_are_in_step(self):
        times, columns = bars_columns(2400, 4.0, [60, 60])
        result = g.evaluate_bars(["left", "right"], times, columns)
        pair = result["pairs"][0]
        self.assertEqual(pair["verdict"], "in step")
        self.assertEqual(pair["changesOfTheDifference"], 0)
        self.assertEqual(pair["largestAbsoluteDifference"], 0)

    def test_a_steady_offset_is_reported_as_an_offset(self):
        times, columns = bars_columns(2400, 4.0, [60, 60])
        columns[1] = [(value + 2) % 4096 for value in columns[1]]
        pair = g.evaluate_bars(["left", "right"], times, columns)["pairs"][0]
        self.assertEqual(pair["verdict"], "constant offset of 2 frames")
        self.assertEqual(pair["mostCommonDifference"], 2)

    def test_screens_with_59_94_and_60_hertz_slip(self):
        times, columns = bars_columns(24000, 10.0, [60.0, 59.94])
        pair = g.evaluate_bars(["left", "right"], times, columns)["pairs"][0]
        self.assertEqual(pair["verdict"], "not in step")
        self.assertGreater(pair["changesOfTheDifference"], 100)
        self.assertGreater(pair["largestAbsoluteDifference"], 100)

    def test_the_counter_wraps(self):
        times = [i / 10.0 for i in range(100)]
        left = [(4090 + i) % 4096 for i in range(100)]
        right = list(left)
        pair = g.evaluate_bars(["left", "right"], times, [left, right])["pairs"][0]
        self.assertEqual(pair["verdict"], "in step")
        shifted = [(value + 4094) % 4096 for value in left]
        pair = g.evaluate_bars(["left", "right"], times, [left, shifted])["pairs"][0]
        self.assertEqual(pair["mostCommonDifference"], -2)

    def test_three_screens(self):
        times, columns = bars_columns(2400, 4.0, [60, 60, 60])
        result = g.evaluate_bars(["a", "b", "c"], times, columns)
        self.assertEqual(len(result["pairs"]), 2)

    def test_bad_input_is_refused(self):
        with self.assertRaises(ValueError):
            g.evaluate_bars(["a", "b"], [0.0, 1.0], [[1, 2], [1, 2]])
        times, columns = bars_columns(100, 4.0, [60, 60])
        columns[0][3] = 5000
        with self.assertRaises(ValueError):
            g.evaluate_bars(["a", "b"], times, columns)
        times, columns = bars_columns(100, 4.0, [60, 60])
        times[10] = times[9]
        with self.assertRaises(ValueError):
            g.evaluate_bars(["a", "b"], times, columns)

    def test_file_reading(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "bars.csv")
            with open(path, "w", encoding="utf-8") as handle:
                handle.write("time_s,left,right\n")
                for i in range(40):
                    handle.write("%.2f,%d,%d\n" % (i * 0.25, i % 4096, i % 4096))
            names, times, columns = g.read_bars(path)
            self.assertEqual(names, ["left", "right"])
            self.assertEqual(len(times), 40)
            self.assertEqual(g.main(["bars", path, "--strict"]), 0)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write("when,left,right\n1,1,1\n")
            self.assertEqual(g.main(["bars", path]), 2)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write("time_s,left,right\n")
                for i in range(60):
                    handle.write("%.2f,%d,%d\n" % (i * 0.25, i % 4096, (i * 2) % 4096))
            self.assertEqual(g.main(["bars", path, "--strict"]), 1)
            self.assertEqual(g.main(["bars", path]), 0)


class NetsyncTests(unittest.TestCase):
    def test_a_steady_follower_has_no_slope(self):
        master = samples(36000, 60.0, 128.0, 0.0, seed=1)
        follower = samples(36000, 60.0, 128.0, 0.0, offset_beats=0.0, seed=2)
        result = g.evaluate_netsync(follower, master, window_minutes=2.0)
        self.assertEqual(result["verdict"], "steady")
        self.assertLess(abs(result["slopePpm"]), 2.0)
        self.assertLess(result["meanAbsoluteMs"], 1.0)
        self.assertGreaterEqual(len(result["windows"]), 4)

    def test_a_follower_that_runs_away_is_found(self):
        master = samples(36000, 60.0, 128.0, 0.0, seed=1)
        follower = samples(36000, 60.0, 128.0, 40.0, seed=2)
        result = g.evaluate_netsync(follower, master, window_minutes=2.0)
        self.assertEqual(result["verdict"], "the error moves over time")
        self.assertAlmostEqual(result["slopePpm"], 40.0, delta=3.0)

    def test_a_constant_offset_is_measured_and_a_known_clock_offset_removes_it(self):
        master = samples(6000, 60.0, 120.0, 0.0, seed=1)
        follower = samples(6000, 60.0, 120.0, 0.0, offset_beats=0.02, seed=2)
        result = g.evaluate_netsync(follower, master)
        self.assertAlmostEqual(result["meanSignedMs"], 10.0, delta=0.5)
        late_clock = [[row[0] + 0.010, row[1], row[2], row[3]] for row in samples(6000, 60.0, 120.0, 0.0, seed=2)]
        without = g.evaluate_netsync(late_clock, master)
        self.assertAlmostEqual(without["meanSignedMs"], -10.0, delta=0.5)
        compensated = g.evaluate_netsync(late_clock, master, clock_offset_ms=10.0)
        self.assertLess(abs(compensated["meanSignedMs"]), 0.5)

    def test_paused_frames_and_gaps_are_skipped(self):
        master = samples(6000, 60.0, 120.0, 0.0, seed=1)
        follower = samples(6000, 60.0, 120.0, 0.0, paused_between=(1000, 2000), seed=2)
        result = g.evaluate_netsync(follower, master)
        self.assertLess(result["frames"], 5100)
        self.assertGreater(result["frames"], 4900)

    def test_no_overlap_is_refused(self):
        master = samples(1000, 60.0, 120.0, 0.0)
        follower = [[row[0] + 5000.0, row[1], row[2], row[3]] for row in samples(1000, 60.0, 120.0, 0.0)]
        with self.assertRaises(ValueError):
            g.evaluate_netsync(follower, master)

    def test_report_files(self):
        with tempfile.TemporaryDirectory() as folder:
            master_path = os.path.join(folder, "master.json")
            follower_path = os.path.join(folder, "follower.json")
            out = os.path.join(folder, "result.json")
            with open(master_path, "w", encoding="utf-8") as handle:
                json.dump({"samples": samples(6000, 60.0, 120.0, 0.0, seed=1)}, handle)
            with open(follower_path, "w", encoding="utf-8") as handle:
                json.dump({"samples": samples(6000, 60.0, 120.0, 0.0, seed=2)}, handle)
            self.assertEqual(g.main(["netsync", master_path, follower_path, "--strict", "--json", out]), 0)
            with open(out, encoding="utf-8") as handle:
                self.assertEqual(json.load(handle)["kind"], "netsync")
            with open(follower_path, "w", encoding="utf-8") as handle:
                json.dump({"samples": []}, handle)
            self.assertEqual(g.main(["netsync", master_path, follower_path]), 2)
            self.assertEqual(g.main(["netsync", master_path, os.path.join(folder, "missing.json")]), 2)


if __name__ == "__main__":
    unittest.main()
