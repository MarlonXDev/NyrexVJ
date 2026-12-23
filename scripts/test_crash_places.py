import contextlib
import gzip
import importlib.util
import io
import os
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("crash_places", os.path.join(HERE, "crash_places.py"))
crash_places = importlib.util.module_from_spec(spec)
spec.loader.exec_module(crash_places)

MAP = """ NyrexVJ

 Timestamp is 676a1b2c (Mon Dec 23 10:00:00 2026)

 Preferred load address is 0000000140000000

 Start         Length     Name                   Class
 0001:00000000 00abcdefH .text$mn                CODE

  Address         Publics by Value              Rva+Base               Lib:Object

 0000:00000000       __guard_flags              0000000000500500     <absolute>
 0001:00000000       drawFirst                  0000000140001000 f   app.cpp.obj
 0001:00000100       drawSecond                 0000000140001100 f i app.cpp.obj
 0002:00000000       someText                   0000000140200000     app.cpp.obj

 entry point at        0001:00000100

 Static symbols

 0001:00000200       helper                     0000000140001200 f   app.cpp.obj
"""

NM = """0000000000001000 T drawFirst
0000000000001100 t drawSecond
0000000000001180 r notAFunction
0000000000001200 W helper
"""

REPORT = """NyrexVJ 0.137.0
reason: unhandled exception
code: 3221225477
access: read 0x18
frame: NyrexVJ.exe+0x1110
frame: nvoglv64.dll+0x1110
frame: NyrexVJ.exe+0x1000
frame: 0x7ff812345678
frame: NyrexVJ.exe+0x12ff
"""


class CrashPlaces(unittest.TestCase):
    def test_both_kinds_of_symbol_files_are_read(self):
        self.assertIn((0x1100, "drawSecond"), crash_places.read_symbols(MAP))
        self.assertIn((0x1200, "helper"), crash_places.read_symbols(MAP))
        self.assertNotIn("__guard_flags", [name for _, name in crash_places.read_symbols(MAP)])
        self.assertEqual(crash_places.read_symbols(NM), [(0x1000, "drawFirst"), (0x1100, "drawSecond"), (0x1200, "helper")])

    def test_only_places_of_the_program_get_a_name(self):
        for symbols in (MAP, NM):
            lines = crash_places.translate(REPORT, crash_places.read_symbols(symbols), "NyrexVJ.exe").splitlines()
            self.assertEqual(lines[4], "frame: NyrexVJ.exe+0x1110  drawSecond + 16")
            self.assertEqual(lines[5], "frame: nvoglv64.dll+0x1110")
            self.assertEqual(lines[6], "frame: NyrexVJ.exe+0x1000  drawFirst + 0")
            self.assertEqual(lines[7], "frame: 0x7ff812345678")
            self.assertEqual(lines[8], "frame: NyrexVJ.exe+0x12ff  helper + 255")
            self.assertEqual(lines[:4], REPORT.splitlines()[:4])

    def test_a_place_before_the_first_function_has_no_name(self):
        self.assertEqual(crash_places.translate("frame: NyrexVJ+0x10", crash_places.read_symbols(NM), "NyrexVJ"), "frame: NyrexVJ+0x10")

    def test_the_program_is_found_in_the_report(self):
        self.assertEqual(crash_places.program_of(REPORT), "NyrexVJ.exe")
        self.assertEqual(crash_places.program_of("frame: libc.so.6+0x10"), "")

    def test_the_command_line_reads_plain_and_packed_files(self):
        with tempfile.TemporaryDirectory() as folder:
            report = os.path.join(folder, "crash-report.txt")
            symbols = os.path.join(folder, "symbols.txt.gz")
            with open(report, "w", encoding="utf-8") as handle:
                handle.write(REPORT)
            with gzip.open(symbols, "wb") as handle:
                handle.write(NM.encode())
            shown = io.StringIO()
            with contextlib.redirect_stdout(shown):
                self.assertEqual(crash_places.main([report, symbols]), 0)
            self.assertIn("drawSecond + 16", shown.getvalue())
            with open(report, "w", encoding="utf-8") as handle:
                handle.write("nothing")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(crash_places.main([report, symbols]), 1)


if __name__ == "__main__":
    unittest.main()
