import contextlib
import io
import json
import os
import re
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
if os.name == "nt":
    run_sanitizers = None
    print("The sanitizer runner needs Linux or macOS, its tests are skipped", flush=True)
else:
    import run_sanitizers

MEMORY = """=================================================================
==nvj_media_tests==7724==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000054 at pc 0x7fec85cfb303 bp 0x7ffe55b1c3b0 sp 0x7ffe55b1bb58
WRITE of size 7 at 0x502000000054 thread T0
    #0 0x7fec85cfb302 in memcpy ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:115
    #1 0x562b6172d030 in memcpy /usr/include/x86_64-linux-gnu/bits/string_fortified.h:29
    #2 0x562b6172d030 in nvj::copyBeyond(int) /home/runner/work/NyrexVJ/NyrexVJ/src/media/copy.cpp:15
    #3 0x562b6172d96f in main /home/runner/work/NyrexVJ/NyrexVJ/tests/test_media.cpp:26
    #4 0x7fec84c2a1c9 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #5 0x562b6172c2c4 in _start (/home/runner/work/NyrexVJ/NyrexVJ/build/nvj_media_tests+0x122c4) (BuildId: 4e3215570888f60c2f6a3a300c9027ecc2ac8dff)

0x502000000054 is located 0 bytes after 4-byte region [0x502000000050,0x502000000054)
allocated by thread T0 here:
    #0 0x7fec85cfe548 in operator new(unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:95
    #1 0x562b6172ea70 in std::__new_allocator<char>::allocate(unsigned long, void const*) /usr/include/c++/13/bits/new_allocator.h:151
    #2 0x562b6172cfeb in nvj::copyBeyond(int) /home/runner/work/NyrexVJ/NyrexVJ/src/media/copy.cpp:14

SUMMARY: AddressSanitizer: heap-buffer-overflow ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:115 in memcpy
Shadow bytes around the buggy address:
  0x501ffffffd80: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
"""

LEAKS = """=================================================================
==nvj_media_tests==7724==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 100 byte(s) in 1 object(s) allocated from:
    #0 0x7fec85cfd9c7 in malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0x562b6172ce5b in nvj::lost() /home/runner/work/NyrexVJ/NyrexVJ/src/core/lost.cpp:12

Indirect leak of 8 byte(s) in 1 object(s) allocated from:
    #0 0x7fec85cfd9c7 in malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0x562b6172ce5b in nvj::lost() /home/runner/work/NyrexVJ/NyrexVJ/src/core/lost.cpp:13

Direct leak of 24 byte(s) in 1 object(s) allocated from:
    #0 0x7fec85cfd9c7 in malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0x7fec85cfd9c7 in XOpenDisplay (/lib/x86_64-linux-gnu/libX11.so.6+0x32c1)
    #2 0x562b6172ce5b in nvj::openWindow() /home/runner/work/NyrexVJ/NyrexVJ/src/app/window.cpp:12

SUMMARY: AddressSanitizer: 132 byte(s) leaked in 3 allocation(s).
"""

CTEST_LOG = """1/3 Testing: nvj_first_tests
1/3 Test: nvj_first_tests
Output:
----------------------------------------------------------
/home/runner/work/NyrexVJ/NyrexVJ/src/core/cast.cpp:14:71: runtime error: 1e+20 is outside the range of representable values of type 'int'
    #0 0x562b6172cf17 in nvj::cast(float) /home/runner/work/NyrexVJ/NyrexVJ/src/core/cast.cpp:14
    #1 0x562b6172d945 in main /home/runner/work/NyrexVJ/NyrexVJ/tests/test_first.cpp:25

12 checks, 0 failed
<end of output>
2/3 Testing: nvj_second_tests
/home/runner/work/NyrexVJ/NyrexVJ/src/core/cast.cpp:14:71: runtime error: 3.5e+11 is outside the range of representable values of type 'int'
    #0 0x562b6172cf17 in nvj::cast(float) /home/runner/work/NyrexVJ/NyrexVJ/src/core/cast.cpp:14
/home/runner/work/NyrexVJ/NyrexVJ/third_party/stb/stb_image.h:900:9: runtime error: left shift of 255 by 24 places cannot be represented in type 'int'
    #0 0x562b6172cf17 in stbi__get32be(stbi__context*) /home/runner/work/NyrexVJ/NyrexVJ/third_party/stb/stb_image.h:900
    #1 0x562b6172cf17 in nvj::decode() /home/runner/work/NyrexVJ/NyrexVJ/src/media/decode.cpp:40
3/3 Testing: nvj_plugin_tests
/home/runner/work/NyrexVJ/NyrexVJ/tests/plugins/broken_plugin.c:77:5: runtime error: store to null pointer of type 'volatile int'
    #0 0x562b6172cf17 in crash /home/runner/work/NyrexVJ/NyrexVJ/tests/plugins/broken_plugin.c:77
"""

THREADS = """==================
WARNING: ThreadSanitizer: data race (pid=8098)
  Write of size 4 at 0x7ffefe330f64 by thread T1:
    #0 nvj::Counter::add() /home/runner/work/NyrexVJ/NyrexVJ/src/core/counter.cpp:6 (NyrexVJ+0x23cc) (BuildId: b638b31191bd6f3dc524d3ef27e3c9bf4f79f17e)
    #1 _M_run /usr/include/c++/13/bits/std_thread.h:244 (NyrexVJ+0x23cc)
    #2 <null> <null> (libstdc++.so.6+0xecdb3) (BuildId: 753c6c8608b61d4e67be8f0c890e03e0aa046b8b)

  Previous read of size 4 at 0x7ffefe330f64 by main thread:
    #0 nvj::Counter::read() const /home/runner/work/NyrexVJ/NyrexVJ/src/core/counter.cpp:7 (NyrexVJ+0x26cf)
    #1 main /home/runner/work/NyrexVJ/NyrexVJ/src/main.cpp:15 (NyrexVJ+0x26cf)

  Thread T1 (tid=8110, running) created by main thread at:
    #0 pthread_create ../../../../src/libsanitizer/tsan/tsan_interceptors_posix.cpp:1022 (libtsan.so.2+0x5ac1a)
    #1 nvj::Counter::start() /home/runner/work/NyrexVJ/NyrexVJ/src/core/counter.cpp:9 (NyrexVJ+0x26cf)

SUMMARY: ThreadSanitizer: data race /home/runner/work/NyrexVJ/NyrexVJ/src/core/counter.cpp:6 in nvj::Counter::add()
==================
==================
WARNING: ThreadSanitizer: data race (pid=8098)
  Write of size 8 at 0x7b0400000800 by thread T2:
    #0 memcpy ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors.inc:827 (libtsan.so.2+0x6243e)
    #1 <null> <null> (libsomething.so.1+0x1234)

  Previous write of size 8 at 0x7b0400000800 by thread T3:
    #0 memcpy ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors.inc:827 (libtsan.so.2+0x6243e)
    #1 <null> <null> (libsomething.so.1+0x4321)

  Thread T2 (tid=8111, running) created by main thread at:
    #0 pthread_create ../../../../src/libsanitizer/tsan/tsan_interceptors_posix.cpp:1022 (libtsan.so.2+0x5ac1a)
    #1 nvj::openWindow() /home/runner/work/NyrexVJ/NyrexVJ/src/app/window.cpp:12 (NyrexVJ+0x26cf)

SUMMARY: ThreadSanitizer: data race (/lib/x86_64-linux-gnu/libsomething.so.1+0x1234)
==================
ThreadSanitizer: reported 2 warnings
ThreadSanitizer: Matched 2 suppressions (pid=8098):
12 race:libgallium
3 thread:libLLVM
"""

LEFT_BEHIND = """==================
WARNING: ThreadSanitizer: thread leak (pid=9001)
  Thread T56 (tid=9100, running) created by main thread at:
    #0 pthread_create ../../../../src/libsanitizer/tsan/tsan_interceptors_posix.cpp:1022 (libtsan.so.2+0x5ac1a)
    #1 nvj::VideoRecorder::Impl::addSender(nvj::streamout::Target const&) /home/runner/work/NyrexVJ/NyrexVJ/src/media/video_recorder.cpp:868 (nvj_record_tests+0x23cc)
    #2 testHangingTarget /home/runner/work/NyrexVJ/NyrexVJ/tests/test_record.cpp:1113 (nvj_record_tests+0x26cf)

SUMMARY: ThreadSanitizer: thread leak /home/runner/work/NyrexVJ/NyrexVJ/src/media/video_recorder.cpp:868 in nvj::VideoRecorder::Impl::addSender(nvj::streamout::Target const&)
==================
"""

IN_A_LIBRARY = """/home/runner/work/NyrexVJ/NyrexVJ/build/_deps/imgui-src/imgui.cpp:7249:71: runtime error: -nan is outside the range of representable values of type 'long long int'
    #0 0x562b6172cf17 in ImGui::ItemSize(ImVec2 const&, float) /home/runner/work/NyrexVJ/NyrexVJ/build/_deps/imgui-src/imgui.cpp:7249
    #1 0x562b6172cf17 in nvj::drawKnob(float) /home/runner/work/NyrexVJ/NyrexVJ/src/ui/knob.cpp:%d
    #2 0x562b6172d945 in main /home/runner/work/NyrexVJ/NyrexVJ/src/main.cpp:25

"""

TWO_PROGRAMS = """import os, subprocess, sys, tempfile
code = subprocess.run([sys.argv[1], "--netsync-role"], env=dict(os.environ, NYREXVJ_DATA_DIR=tempfile.mkdtemp())).returncode
print(("PASS" if code == 0 else "FAIL") + " the master process ends normally (%d)" % code)
print("FAIL the beat stays close to the master " + "x" * 500)
open(sys.argv[sys.argv.index("--output") + 1], "w").write(tempfile.gettempdir())
sys.exit(1)
"""

PROGRAM = """#!%s
import os, sys
data = os.environ["NYREXVJ_DATA_DIR"]
folder = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(data, "nyrexvj.log"), "w") as handle:
    handle.write("[   0.1] Renderer llvmpipe\\n")
with open(os.path.join(folder, "calls.txt"), "a") as handle:
    handle.write(" ".join(sys.argv[1:]) + " ndi=" + os.environ.get("NYREXVJ_NDI_LIB", "") + "\\n")
if "--record-selftest" in sys.argv:
    print(open(os.path.join(folder, "report.txt")).read())
if "--offline-selftest" in sys.argv:
    print("ALSA lib seq_hw.c:528:(snd_seq_hw_open) open /dev/snd/seq failed: No such file or directory")
    print("offline self test the picture: FAILED (late)")
    sys.exit(1)
if "--interface-uitest" in sys.argv or "--netsync-role" in sys.argv and os.path.exists(os.path.join(folder, "crash")):
    os.kill(os.getpid(), 11)
print("4 checks, 0 failed")
"""

CTEST = """#!%s
import os, sys
build = sys.argv[sys.argv.index("--test-dir") + 1]
os.makedirs(os.path.join(build, "Testing", "Temporary"), exist_ok=True)
with open(os.path.join(build, "Testing", "Temporary", "LastTest.log"), "w") as handle:
    handle.write(open(os.path.join(build, "log.txt")).read())
with open(os.path.join(build, "ctest.txt"), "w") as handle:
    handle.write(" ".join(sys.argv[1:]) + "\\n" + os.environ.get("ASAN_OPTIONS", "") + os.environ.get("TSAN_OPTIONS", ""))
lines = open(os.path.join(build, "failed.txt")).read()
print("75%% tests passed, 1 tests failed out of 4")
if lines:
    print("\\nThe following tests FAILED:\\n" + lines + "Errors while running CTest")
    sys.exit(8)
"""


@unittest.skipIf(run_sanitizers is None, "no resource module on this system")
class Reports(unittest.TestCase):
    def groups(self, text, source="test"):
        found, hidden = run_sanitizers.reports_in(text, source)
        return run_sanitizers.grouped(found), hidden

    def test_a_memory_error_names_our_function_and_not_the_run_time(self):
        groups, _ = self.groups(MEMORY)
        self.assertEqual(len(groups), 1)
        self.assertEqual((groups[0]["family"], groups[0]["title"], groups[0]["own"]), ("memory", "heap-buffer-overflow", True))
        text = "\n".join(groups[0]["lines"])
        self.assertIn("nvj::copyBeyond(int)  src/media/copy.cpp:15", text)
        self.assertIn("allocated by thread T0 here:", text)
        self.assertNotIn("libsanitizer", text)
        self.assertNotIn("_start", text)

    def test_leaks_count_for_the_function_that_took_the_memory(self):
        groups, _ = self.groups(LEAKS)
        self.assertEqual([(group["title"], group["own"]) for group in groups], [("Direct leak", True), ("Direct leak", False)])

    def test_the_same_place_is_one_report_and_names_its_tests(self):
        groups, _ = self.groups(CTEST_LOG)
        self.assertEqual([(group["family"], group["count"], group["own"], group["on_purpose"]) for group in groups], [("undefined", 2, True, False), ("undefined", 1, False, False), ("undefined", 1, True, True)])
        self.assertEqual(groups[0]["from"], ["nvj_first_tests", "nvj_second_tests"])
        self.assertEqual(groups[0]["lines"][0], "src/core/cast.cpp:14:71")

    def test_a_crash_on_purpose_is_only_excused_for_a_crash(self):
        text = MEMORY.replace("src/media/copy.cpp", "tests/plugins/broken_plugin.c")
        self.assertFalse(self.groups(text)[0][0]["on_purpose"])
        self.assertTrue(self.groups(text.replace("heap-buffer-overflow on address 0x502000000054", "SEGV on unknown address 0x000000000000"))[0][0]["on_purpose"])

    def test_only_the_thread_that_a_test_leaves_behind_is_excused(self):
        self.assertTrue(self.groups(LEFT_BEHIND)[0][0]["on_purpose"])
        for other in (("testHangingTarget", "testOther"), ("tests/test_record.cpp", "tests/test_media.cpp"), ("thread leak", "data race")):
            self.assertFalse(self.groups(LEFT_BEHIND.replace(*other))[0][0]["on_purpose"], other)
        with open(os.path.join(ROOT, "tests", "test_record.cpp"), encoding="utf-8") as handle:
            self.assertIn("void testHangingTarget(", handle.read())

    def test_a_plugin_that_failed_may_keep_its_memory_and_nothing_else_may(self):
        plugin = LEAKS.replace("nvj::lost() /home/runner/work/NyrexVJ/NyrexVJ/src/core/lost.cpp", "create /home/runner/work/NyrexVJ/NyrexVJ/tests/plugins/broken_plugin.c")
        self.assertEqual([(group["title"], group["own"], group["on_purpose"]) for group in self.groups(plugin)[0]], [("Direct leak", False, False), ("Direct leak", True, True)])
        for other in ((" create ", " frame "), ("tests/plugins/broken_plugin.c", "plugins/example/example_plugin.c")):
            self.assertFalse(any(group["on_purpose"] for group in self.groups(plugin.replace(*other))[0]), other)
        with open(os.path.join(ROOT, "docs", "PLUGINS.md"), encoding="utf-8") as handle:
            self.assertIn("After that NyrexVJ calls nothing of the plugin any more, not even `destroy`", handle.read())

    def test_a_report_inside_a_library_names_our_functions_that_led_there(self):
        groups, hidden = self.groups(IN_A_LIBRARY % 12 + IN_A_LIBRARY % 40 + IN_A_LIBRARY % 12)
        self.assertEqual([(group["own"], group["count"], group["reached"]) for group in groups], [(False, 3, ["nvj::drawKnob(float)  src/ui/knob.cpp:12", "nvj::drawKnob(float)  src/ui/knob.cpp:40"])])
        self.assertIn("3 times, reached from `nvj::drawKnob(float)  src/ui/knob.cpp:12`, `nvj::drawKnob(float)  src/ui/knob.cpp:40`", run_sanitizers.markdown("address", [], groups, hidden))
        self.assertEqual(len(groups[0]["raw"]), 5)

    def test_races_count_for_the_code_that_touches_the_memory(self):
        groups, hidden = self.groups(THREADS)
        self.assertEqual([(group["title"], group["own"]) for group in groups], [("data race", True), ("data race", False)])
        self.assertIn("Previous read of size 4 by main thread:", groups[0]["lines"])
        self.assertIn("    nvj::Counter::read() const  src/core/counter.cpp:7", groups[0]["lines"])
        self.assertEqual(hidden, {"libgallium": 12, "libLLVM": 3})

    def test_a_crash_is_a_report_with_either_kind_of_check(self):
        crash = MEMORY.replace("heap-buffer-overflow on address 0x502000000054", "SEGV on unknown address 0x000000000000")
        for text in (crash, crash.replace("AddressSanitizer", "ThreadSanitizer")):
            groups, _ = self.groups(text)
            self.assertEqual([(group["family"], group["title"], group["own"]) for group in groups], [("memory", "SEGV", True)])
        for kind, name in (("address", "ASAN_OPTIONS"), ("thread", "TSAN_OPTIONS")):
            self.assertIn(":handle_segv=2:", run_sanitizers.options_for(kind, "reports", "stress", True)[name])
            self.assertIn(":handle_segv=1:", run_sanitizers.options_for(kind, "reports", "tests", False)[name])

    def test_a_check_that_could_not_start_is_never_overlooked(self):
        groups, _ = self.groups("FATAL: ThreadSanitizer: unexpected memory mapping 0x55d0-0x55e0\n")
        self.assertEqual((groups[0]["family"], groups[0]["own"]), ("stopped", True))

    def test_foreign_sources_are_not_ours(self):
        for path in ("/x/build/_deps/glfw-src/src/window.c", "/x/deps/imgui-src/imgui.cpp", "/x/third_party/miniaudio/miniaudio.h", "../../../../src/libsanitizer/asan/asan_malloc_linux.cpp", "/usr/include/c++/13/bits/new_allocator.h"):
            self.assertEqual(run_sanitizers.own_path(path), "", path)
        self.assertEqual(run_sanitizers.own_path("../src/audio/audio_hub.cpp"), "src/audio/audio_hub.cpp")

    def test_the_suppressions_only_name_libraries(self):
        with open(run_sanitizers.SUPPRESSIONS, encoding="utf-8") as handle:
            lines = [line.strip() for line in handle if line.strip()]
        self.assertTrue(lines)
        for line in lines:
            self.assertRegex(line, r"^(race|mutex|thread|signal|deadlock):lib[A-Za-z0-9_.-]+$")
            self.assertNotRegex(line, r"(?i)nvj|nyrex|libc\b|libstdc|libm\b")
        self.assertEqual(len(lines), len(set(lines)))

    def test_the_list_of_tests_with_threads_names_real_tests_and_new_ones_are_found(self):
        with open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8") as handle:
            build = handle.read()
        listed = re.search(r"set\(nyrexvj_thread_tests\n(.*?)\)", build, re.DOTALL).group(1).split()
        self.assertEqual(len(listed), len(set(listed)))
        for name in listed:
            self.assertIn("add_test(NAME %s " % name, build)
        for name in run_sanitizers.CRASH_TESTS:
            self.assertIn("add_test(NAME %s " % name, build)
        self.assertIn("file(STRINGS ${source} starts_threads REGEX", build)


@unittest.skipIf(run_sanitizers is None, "no resource module on this system")
class Runs(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.build = os.path.join(self.folder.name, "build")
        self.tools = os.path.join(self.folder.name, "tools")
        os.makedirs(self.build)
        os.makedirs(self.tools)
        self.put(os.path.join(self.build, "NyrexVJ"), PROGRAM % sys.executable, True)
        self.put(os.path.join(self.tools, "ctest"), CTEST % sys.executable, True)
        self.put(os.path.join(self.build, "fake_ndi.so"), "")
        self.put(os.path.join(self.build, "report.txt"), "")
        self.put(os.path.join(self.build, "log.txt"), "")
        self.put(os.path.join(self.build, "failed.txt"), "")
        self.environment = dict(os.environ)
        os.environ["PATH"] = self.tools + os.pathsep + os.environ["PATH"]
        self.addCleanup(self.restore)

    def restore(self):
        os.environ.clear()
        os.environ.update(self.environment)

    def put(self, path, text, program=False):
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
        if program:
            os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)

    def run_with(self, *arguments):
        summary = os.path.join(self.folder.name, "summary.md")
        self.put(summary, "")
        shown = io.StringIO()
        with contextlib.redirect_stdout(shown):
            code = run_sanitizers.main(["--build", self.build, "--work", os.path.join(self.folder.name, "work"), "--summary", summary] + list(arguments))
        with open(summary, encoding="utf-8") as handle:
            text = handle.read()
        return code, text, shown.getvalue()

    def test_unit_tests_without_a_report_pass_even_when_a_slow_check_failed(self):
        self.put(os.path.join(self.build, "failed.txt"), "\t  2 - nvj_clock_tests (Failed)\n")
        code, text, _ = self.run_with("--kind", "address", "--part", "tests")
        self.assertEqual(code, 0)
        self.assertIn("0 different reports with our own functions", text)
        self.assertIn("nvj_clock_tests (Failed)", text)
        with open(os.path.join(self.build, "ctest.txt"), encoding="utf-8") as handle:
            call = handle.read()
        self.assertNotIn("-L", call)
        self.assertIn("-E ^(nvj_crash_report_tests|nvj_crash_restart_tests)$", call)
        self.assertIn("detect_leaks=1", call)

    def test_a_crashed_unit_test_and_a_report_fail_the_run(self):
        self.put(os.path.join(self.build, "failed.txt"), "\t  2 - nvj_clock_tests (SEGFAULT)                 threads\n")
        code, text, _ = self.run_with("--kind", "thread", "--part", "tests")
        self.assertEqual(code, 1)
        self.assertIn("nvj_clock_tests (SEGFAULT)", text)
        with open(os.path.join(self.build, "ctest.txt"), encoding="utf-8") as handle:
            call = handle.read()
        self.assertIn("-L ^threads$", call)
        self.assertIn("tsan.supp", call)
        self.put(os.path.join(self.build, "failed.txt"), "\t  1 - nvj_first_tests (Failed)\n\t  4 - nvj_slow_tests (Failed)\n")
        self.put(os.path.join(self.build, "log.txt"), CTEST_LOG)
        code, text, shown = self.run_with("--kind", "address", "--part", "tests")
        self.assertEqual(code, 1)
        self.assertIn("::group::nvj_first_tests failed\n| 1/3 Testing: nvj_first_tests\n", shown)
        self.assertIn("\n| 12 checks, 0 failed\n", shown)
        self.assertNotIn("nvj_plugin_tests failed", shown)
        self.assertIn("::group::undefined: 1e+20 is outside the range of representable values of type 'int'\n| /home/runner/work/NyrexVJ/NyrexVJ/src/core/cast.cpp:14:71: runtime error", shown)
        self.assertEqual(shown.count("::group::"), shown.count("::endgroup::"))
        self.assertIn("nvj_slow_tests (Failed)", text)
        self.assertNotIn("nvj_first_tests (Failed)", text)
        self.assertIn("1 different reports with our own functions (2 in total), 1 different reports only inside libraries", text)
        self.assertIn("1 reports come from tests that do this on purpose", text)
        self.assertIn("nvj::cast(float)  src/core/cast.cpp:14", text)

    def test_the_program_runs_one_after_the_other_and_a_report_in_its_output_counts(self):
        self.put(os.path.join(self.build, "report.txt"), MEMORY)
        code, text, shown = self.run_with("--kind", "address", "--part", "media")
        self.assertEqual(code, 1)
        self.assertIn("heap-buffer-overflow", text)
        self.assertIn("offline self test the picture: FAILED (late)", text)
        self.assertNotIn("ALSA", text)
        self.assertIn("stream-output  not run", shown)
        with open(os.path.join(self.build, "calls.txt"), encoding="utf-8") as handle:
            calls = handle.read().splitlines()
        self.assertEqual(len(calls), 3)
        self.assertTrue(calls[2].endswith("ndi=" + os.path.join(self.build, "fake_ndi.so")))
        self.assertTrue(calls[0].endswith("ndi="))
        with open(os.path.join(self.folder.name, "work", "files", "sanitizers.json"), encoding="utf-8") as handle:
            report = json.load(handle)
        self.assertEqual([result["name"] for result in report["results"]], ["record", "offline", "output"])

    def test_a_crash_of_the_program_and_a_missing_program_fail(self):
        code, text, _ = self.run_with("--part", "interface")
        self.assertEqual(code, 1)
        self.assertIn("SIGSEGV", text)
        os.remove(os.path.join(self.build, "NyrexVJ"))
        code, text, _ = self.run_with("--part", "tests", "--part", "stress", "--stress-seconds", "5")
        self.assertEqual(code, 1)
        self.assertIn("the program was not built", text)

    def test_two_programs_need_no_ffmpeg_and_only_a_crash_of_one_of_them_fails_the_run(self):
        script = os.path.join(self.folder.name, "two.py")
        self.put(script, TWO_PROGRAMS)
        known = run_sanitizers.SCRIPTS
        self.addCleanup(setattr, run_sanitizers, "SCRIPTS", known)
        run_sanitizers.SCRIPTS = {"network": [("two-programs-1", script, 60)]}
        code, text, shown = self.run_with("--part", "network")
        self.assertEqual(code, 0)
        self.assertRegex(text, r"\| two-programs-1 \| 0 \|  \| FAIL the beat stays close to the master x{50,100} \.\.\. \|")
        self.assertIn("x" * 500, shown)
        self.assertIn("\n| PASS the master process ends normally (0)\n", shown)
        with open(os.path.join(self.folder.name, "work", "files", "two-programs-1.json"), encoding="utf-8") as handle:
            self.assertEqual(handle.read(), os.path.join(self.folder.name, "work", "two-programs-1"))
        self.put(os.path.join(self.build, "crash"), "")
        code, text, _ = self.run_with("--part", "network")
        self.assertEqual(code, 1)
        self.assertIn("| the master process ends normally: killed by SIGSEGV | FAIL the beat stays close to the master x", text)

    def test_the_scripts_with_two_programs_are_there_and_take_these_arguments(self):
        for part, scripts in run_sanitizers.SCRIPTS.items():
            for name, script, _ in scripts:
                with open(os.path.join(HERE, script), encoding="utf-8") as handle:
                    text = handle.read()
                for argument in ("--binary", "--ffmpeg", "--work", "--out") if script in run_sanitizers.WITH_FFMPEG else ("binary", "--output"):
                    self.assertIn('add_argument("%s"' % argument, text, name)
                if part == "network":
                    self.assertIn('ends normally", str(', text, name)

    def test_the_stress_run_gets_its_length(self):
        code, _, _ = self.run_with("--part", "stress", "--stress-seconds", "20")
        self.assertEqual(code, 0)
        with open(os.path.join(self.build, "calls.txt"), encoding="utf-8") as handle:
            self.assertIn("--resolution 0 --stress 20 ", handle.read())
        self.assertEqual(self.run_with("--part", "stress", "--stress-seconds", "0")[0], 2)

    def test_old_logs_can_be_read_again(self):
        folder = os.path.join(self.folder.name, "old", "reports")
        os.makedirs(folder)
        self.put(os.path.join(folder, "tests.nvj_media_tests.7724"), MEMORY + "\n" + LEAKS)
        shown = io.StringIO()
        with contextlib.redirect_stdout(shown):
            code = run_sanitizers.main(["--read", os.path.dirname(folder)])
        self.assertEqual(code, 1)
        self.assertIn("in nvj_media_tests", shown.getvalue())


if __name__ == "__main__":
    unittest.main()
