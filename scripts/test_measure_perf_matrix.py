import json
import os
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import measure_perf_matrix as m


def histogram(p50, p95, p99, mx):
    return {"p50": p50, "p95": p95, "p99": p99, "max": mx}


def cell_json(scenario="layer-transition", fps=60, resolution="1920x1080", work=(5.0, 7.0, 9.0, 12.0), gpu=None, validation="software-gl", transitions=True):
    cell = {
        "countedFrames": 1700,
        "budgetMs": 1000.0 / fps,
        "workMs": histogram(*work),
        "gpuTimer": {"method": "GL_TIME_ELAPSED", "available": gpu is not None, "samples": 1700 if gpu else 0},
        "gpuMs": histogram(*gpu) if gpu else histogram(0, 0, 0, 0),
    }
    if transitions:
        cell["transitions"] = 14
        cell["workMsInTransition"] = histogram(6.0, 8.0, 10.0, 13.0)
        cell["workMsOutsideTransition"] = histogram(4.0, 5.0, 6.0, 7.0)
        cell["gpuMsInTransition"] = histogram(*(gpu or (0, 0, 0, 0)))
        cell["gpuMsOutsideTransition"] = histogram(*(gpu or (0, 0, 0, 0)))
    return {
        "kind": "perf-cell",
        "scenario": scenario,
        "finished": True,
        "passed": True,
        "targetFps": fps,
        "achievedFps": float(fps) - 0.2,
        "resolution": resolution,
        "overBudgetFraction": 0.01,
        "missedFrames": 3,
        "conditions": {"graphics": {"vendor": "Mesa", "renderer": "llvmpipe (LLVM 17.0.6, 256 bits)", "driver": "4.5 (Core Profile) Mesa 24.0.9", "validationClass": validation}},
        "cell": cell,
    }


def write_png(path, width, height, pixel, color=6):
    channels = 4 if color == 6 else 3
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            raw += bytes(pixel(x, y))[:channels]

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, color, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw))) + chunk(b"IEND", b"")
    with open(path, "wb") as handle:
        handle.write(data)


class Commands(unittest.TestCase):
    def test_soak_spec_has_four_fields(self):
        self.assertEqual(m.soak_spec(30.0, 144, "feedback-time", 2160), "30,144,feedback-time,2160")
        self.assertEqual(m.soak_spec(7.5, 60, "baseline", 1080), "7.5,60,baseline,1080")

    def test_cell_command_contains_all_options(self):
        command = m.build_cell_command(["/x/NyrexVJ"], ["xvfb-run", "-a"], 20.0, 120, "effect-blend", 1080, "/o/c.json")
        self.assertEqual(command[:3], ["xvfb-run", "-a", "/x/NyrexVJ"])
        self.assertIn("--no-update-check", command)
        self.assertIn("--fresh", command)
        self.assertEqual(command[command.index("--soak") + 1], "20,120,effect-blend,1080")
        self.assertEqual(command[command.index("--bench-out") + 1], "/o/c.json")

    def test_matrix_has_every_combination(self):
        cells = m.matrix_cells(m.SCENARIOS, m.DEFAULT_FPS, m.DEFAULT_HEIGHTS)
        self.assertEqual(len(cells), 6 * 3 * 2)
        self.assertEqual(len(set(cells)), len(cells))
        self.assertIn(("feedback", 144, 2160), cells)

    def test_file_names_are_unique_and_plain(self):
        names = {m.cell_name(s, f, h) for s, f, h in m.matrix_cells(m.SCENARIOS, m.DEFAULT_FPS, m.DEFAULT_HEIGHTS)}
        self.assertEqual(len(names), 36)
        self.assertTrue(all("/" not in name and " " not in name for name in names))

    def test_split_command(self):
        self.assertEqual(m.split_command("xvfb-run -a"), ["xvfb-run", "-a"])
        self.assertEqual(m.split_command(""), [])

    def test_name_list_rejects_unknown(self):
        self.assertEqual(m.parse_name_list("baseline,feedback"), ["baseline", "feedback"])
        with self.assertRaises(Exception):
            m.parse_name_list("baseline,nonsense")

    def test_dry_run_runs_nothing_and_writes_nothing(self):
        with tempfile.TemporaryDirectory() as directory:
            code = m.main(["run", "--binary", "/does/not/exist", "--out", directory, "--seconds", "5", "--fps", "60", "--heights", "540", "--scenarios", "baseline", "--dry-run"])
            self.assertEqual(code, 0)
            self.assertEqual(os.listdir(directory), [])

    def test_seconds_below_five_are_refused(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(m.main(["run", "--binary", "x", "--out", directory, "--seconds", "2"]), 2)

    def test_missing_binary_is_reported_not_raised(self):
        with tempfile.TemporaryDirectory() as directory:
            code = m.main(["run", "--binary", os.path.join(directory, "missing"), "--out", directory, "--seconds", "5", "--fps", "60", "--heights", "540", "--scenarios", "baseline"])
            self.assertEqual(code, 0)
            with open(os.path.join(directory, "run.json"), encoding="utf-8") as handle:
                summary = json.load(handle)
            self.assertEqual(summary["requested"], 1)
            self.assertFalse(summary["cells"][0]["wrote"])
            self.assertEqual(summary["cells"][0]["state"], "failed")


class Summary(unittest.TestCase):
    def write(self, directory, name, data):
        with open(os.path.join(directory, name), "w", encoding="utf-8") as handle:
            if isinstance(data, str):
                handle.write(data)
            else:
                json.dump(data, handle)

    def test_software_renderer_is_labelled(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("layer-transition", 60, 1080), cell_json())
            report = m.summarize(directory)
            self.assertTrue(report["softwareRenderer"])
            self.assertFalse(report["measuredOnHardware"])
            text = m.markdown(report)
            self.assertIn("Software renderer, not a GPU", text)
            self.assertIn("llvmpipe", text)
            self.assertIn("1920x1080", text)

    def test_gpu_numbers_and_timer_columns(self):
        with tempfile.TemporaryDirectory() as directory:
            data = cell_json(gpu=(2.0, 3.0, 4.0, 5.0), validation="gpu-reported")
            data["conditions"]["graphics"]["renderer"] = "Example GPU"
            self.write(directory, m.cell_name("layer-transition", 60, 1080), data)
            report = m.summarize(directory)
            self.assertFalse(report["softwareRenderer"])
            self.assertTrue(report["measuredOnHardware"])
            text = m.markdown(report)
            self.assertNotIn("Software renderer, not a GPU", text)
            self.assertIn("Example GPU", text)
            self.assertIn("| 2.00 | 3.00 | 4.00 |", text)

    def test_missing_gpu_timer_shows_na(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("baseline", 60, 1080), cell_json("baseline", transitions=False))
            row = m.summarize(directory)["rows"][0]
            self.assertFalse(row["gpuTimer"])
            self.assertIsNone(row["gpu"]["p50"])
            self.assertIn("n/a", m.markdown(m.summarize(directory)))

    def test_frame_budget_verdict(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("baseline", 144, 1080), cell_json("baseline", fps=144, work=(3.0, 5.0, 7.5, 9.0), transitions=False))
            self.write(directory, m.cell_name("baseline", 60, 1080), cell_json("baseline", fps=60, work=(3.0, 5.0, 7.5, 9.0), transitions=False))
            rows = {row["fps"]: row for row in m.summarize(directory)["rows"]}
            self.assertFalse(rows[144]["p99FitsPeriod"])
            self.assertTrue(rows[60]["p99FitsPeriod"])

    def test_difference_to_baseline(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("baseline", 60, 1080), cell_json("baseline", work=(4.0, 5.0, 6.0, 7.0), transitions=False))
            self.write(directory, m.cell_name("feedback", 60, 1080), cell_json("feedback", work=(6.5, 7.0, 8.0, 9.0), transitions=False))
            text = m.markdown(m.summarize(directory))
            self.assertIn("+2.50", text)

    def test_broken_and_unfinished_cells_are_listed_not_hidden(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, "cell_broken.json", "{not json")
            unfinished = cell_json()
            unfinished["finished"] = False
            self.write(directory, "cell_unfinished.json", unfinished)
            self.write(directory, "unrelated.json", "{}")
            report = m.summarize(directory)
            self.assertEqual(report["cellsFound"], 2)
            self.assertEqual(report["cellsUsable"], 0)
            text = m.markdown(report)
            self.assertIn("No usable cell", text)
            self.assertIn("cell_broken.json", text)
            self.assertIn("cell_unfinished.json", text)

    def test_cell_without_counted_frames_is_not_shown_as_zero_milliseconds(self):
        with tempfile.TemporaryDirectory() as directory:
            data = cell_json("baseline", transitions=False)
            data["cell"]["countedFrames"] = 0
            self.write(directory, m.cell_name("baseline", 60, 1080), data)
            report = m.summarize(directory)
            self.assertEqual(report["cellsUsable"], 0)
            self.assertIn("no frame was counted", m.markdown(report))

    def test_empty_folder_gives_exit_code_one(self):
        with tempfile.TemporaryDirectory() as directory:
            out = os.path.join(directory, "x.md")
            self.assertEqual(m.main(["summarize", "--in", directory, "--out", out]), 1)
            with open(out, encoding="utf-8") as handle:
                self.assertIn("No usable cell", handle.read())

    def test_transition_table_present_for_layer_transition_only(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("layer-transition", 60, 1080), cell_json())
            text = m.markdown(m.summarize(directory))
            self.assertIn("work time while a transition runs", text)

    def test_a_cell_without_picture_watch_data_adds_no_section(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("layer-transition", 60, 1080), cell_json())
            report = m.summarize(directory)
            self.assertIsNone(report["rows"][0]["picture"])
            self.assertNotIn("Picture watch", m.markdown(report))

    def test_picture_watch_numbers_are_listed_and_a_missing_one_stays_n_a(self):
        with tempfile.TemporaryDirectory() as directory:
            watched = cell_json()
            watched["picture"] = {"enabled": True, "probe": {"collected": 120, "costMs": {"p99": 0.125}}, "blackAlarms": 1, "freezeAlarms": 0, "watchdogAlarms": 0, "longestBlackSeconds": 2.5, "longestFreezeSeconds": 0.0}
            watched["pictureOk"] = False
            self.write(directory, m.cell_name("layer-transition", 60, 1080), watched)
            self.write(directory, m.cell_name("baseline", 60, 1080), cell_json(scenario="baseline", transitions=False))
            report = m.summarize(directory)
            row = next(item for item in report["rows"] if item["scenario"] == "layer-transition")
            self.assertEqual(row["picture"]["blackAlarms"], 1)
            self.assertEqual(row["picture"]["ok"], False)
            text = m.markdown(report)
            self.assertIn("## Picture watch", text)
            self.assertIn("| layer-transition | 60 | 1920x1080 | 120 | 1 | 0 | 0 | 2.50 | 0.00 | 0.125 | picture problem |", text)
            self.assertIn("1 usable cell carried no picture watch data", text)

    def test_a_watch_that_was_off_is_said_so(self):
        with tempfile.TemporaryDirectory() as directory:
            data = cell_json()
            data["picture"] = {"enabled": False}
            self.write(directory, m.cell_name("layer-transition", 60, 1080), data)
            text = m.markdown(m.summarize(directory))
            self.assertIn("watch was off", text)
            self.assertIn("| layer-transition | 60 | 1920x1080 | n/a | n/a | n/a | n/a | n/a | n/a | n/a | watch was off |", text)

    def test_json_output_roundtrips(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write(directory, m.cell_name("layer-transition", 60, 1080), cell_json())
            target = os.path.join(directory, "summary.json")
            self.assertEqual(m.main(["summarize", "--in", directory, "--out", os.path.join(directory, "s.md"), "--json", target]), 0)
            with open(target, encoding="utf-8") as handle:
                data = json.load(handle)
            self.assertEqual(data["schema"], "nyrexvj-perf-matrix")
            self.assertEqual(data["cellsUsable"], 1)


class Pictures(unittest.TestCase):
    def test_fnv64_known_values(self):
        self.assertEqual(m.fnv64(b""), 0xCBF29CE484222325)
        self.assertEqual(m.fnv64(b"a"), 0xAF63DC4C8601EC8C)
        self.assertEqual(m.hex64(m.fnv64(b"foobar")), "0x85944171f73967e8")

    def test_png_roundtrip_rgba_and_rgb(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "a.png")
            write_png(path, 5, 3, lambda x, y: (x * 40, y * 80, (x + y) * 10, 200 + x))
            width, height, rgba = m.decode_png_rgba(path)
            self.assertEqual((width, height, len(rgba)), (5, 3, 60))
            self.assertEqual(rgba[(1 * 5 + 2) * 4:(1 * 5 + 2) * 4 + 4], bytes((80, 80, 30, 202)))
            write_png(path, 4, 2, lambda x, y: (x, y, 9), color=2)
            width, height, rgba = m.decode_png_rgba(path)
            self.assertEqual(rgba[:4], bytes((0, 0, 9, 255)))

    def test_png_with_filters_is_decoded(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "f.png")
            width, height = 4, 4
            rows = [[(x * 30 + y * 7) & 255 for x in range(width * 4)] for y in range(height)]
            raw = bytearray()
            previous = [0] * (width * 4)
            for y, row in enumerate(rows):
                kind = y + 1 if y < 4 else 0
                raw.append(kind)
                for i, value in enumerate(row):
                    left = row[i - 4] if i >= 4 else 0
                    up = previous[i]
                    upper_left = previous[i - 4] if i >= 4 else 0
                    if kind == 1:
                        predictor = left
                    elif kind == 2:
                        predictor = up
                    elif kind == 3:
                        predictor = (left + up) >> 1
                    else:
                        predictor = m.paeth(left, up, upper_left)
                    raw.append((value - predictor) & 255)
                previous = row

            def chunk(kind_, body):
                return struct.pack(">I", len(body)) + kind_ + body + struct.pack(">I", zlib.crc32(kind_ + body) & 0xFFFFFFFF)

            with open(path, "wb") as handle:
                handle.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw))) + chunk(b"IEND", b""))
            _, _, rgba = m.decode_png_rgba(path)
            self.assertEqual(list(rgba), [value for row in rows for value in row])

    def test_garbage_is_not_a_png(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "b.png")
            with open(path, "wb") as handle:
                handle.write(b"hello")
            with self.assertRaises(ValueError):
                m.decode_png_rgba(path)

    def test_flip_rows(self):
        data = bytes([1, 1, 1, 1, 2, 2, 2, 2])
        self.assertEqual(m.flip_rows(data, 1, 2), bytes([2, 2, 2, 2, 1, 1, 1, 1]))

    def test_scene_command_matches_the_documented_scene(self):
        command = m.scene_command(["/b/NyrexVJ"], [], "Plasma", "Trails", 120, "/t/p.png")
        self.assertEqual(command[command.index("--clip") + 1], "Plasma")
        self.assertEqual(command[command.index("--effect") + 1], "Trails")
        self.assertEqual(command[command.index("--frames") + 1], "120")
        self.assertEqual(command[command.index("--resolution") + 1], "0")
        self.assertEqual(command[command.index("--dump-output") + 1], "/t/p.png")

    def test_compare_with_fake_programs(self):
        with tempfile.TemporaryDirectory() as directory:
            fake = os.path.join(directory, "fake.py")
            with open(fake, "w", encoding="utf-8") as handle:
                handle.write(
                    "import struct, sys, zlib\n"
                    "args = sys.argv[1:]\n"
                    "out = args[args.index('--dump-output') + 1]\n"
                    "shade = int(sys.argv[1])\n"
                    "raw = b''.join(b'\\x00' + bytes([shade, 20, 30, 255]) * 3 for _ in range(2))\n"
                    "def chunk(k, b):\n"
                    "    return struct.pack('>I', len(b)) + k + b + struct.pack('>I', zlib.crc32(k + b) & 0xFFFFFFFF)\n"
                    "open(out, 'wb').write(b'\\x89PNG\\r\\n\\x1a\\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 3, 2, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))\n")
            command = "%s %s 10" % (shlex_quote(sys.executable), shlex_quote(fake))
            other = "%s %s 99" % (shlex_quote(sys.executable), shlex_quote(fake))
            result = m.picture_hash(m.split_command(command), [], "Plasma", "Trails", 5, 60)
            self.assertTrue(result["ok"], result)
            self.assertEqual(result["width"], 3)
            same = m.main(["compare", "--old", command, "--new", command, "--scene", "Plasma:Trails", "--frames", "5", "--timeout", "60", "--out", os.path.join(directory, "c.json")])
            self.assertEqual(same, 0)
            with open(os.path.join(directory, "c.json"), encoding="utf-8") as handle:
                self.assertTrue(json.load(handle)["allIdentical"])
            different = m.main(["compare", "--old", command, "--new", other, "--scene", "Plasma:Trails", "--frames", "5", "--timeout", "60"])
            self.assertEqual(different, 1)
            missing = m.main(["compare", "--old", os.path.join(directory, "none"), "--new", command, "--scene", "Plasma:Trails", "--frames", "5", "--timeout", "60"])
            self.assertEqual(missing, 1)


def shlex_quote(text):
    import shlex
    return shlex.quote(text)


if __name__ == "__main__":
    unittest.main()
