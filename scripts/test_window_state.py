import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

import x11_server

WINDOW = re.compile(r"Window (\d+)x(\d+)( at (-?\d+),(-?\d+))?(, maximized)?, (placed on the work area of the screen|test run, not restored or saved)")
SCREEN_WIDTH = 1920
SCREEN_HEIGHT = 1080


def write_settings(folder, values):
    with open(os.path.join(folder, "settings.json"), "w", encoding="utf-8", newline="\n") as handle:
        json.dump(values, handle)


def read_settings(folder):
    try:
        with open(os.path.join(folder, "settings.json"), "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return {}


def command_for(binary, seconds, extra):
    return [binary, "--fresh", "--no-update-check", "--no-welcome", "--audio-demo", "--run-seconds", str(seconds)] + (extra or [])


def run_app(binary, display_name, folder, extra=None, seconds=3, while_running=None):
    env = dict(os.environ)
    env["DISPLAY"] = display_name
    env["NYREXVJ_DATA_DIR"] = folder
    env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
    env.pop("WAYLAND_DISPLAY", None)
    process = subprocess.Popen(command_for(binary, seconds, extra), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if while_running is not None:
        try:
            while_running()
        except Exception as error:
            print("while running: %s" % error)
    try:
        output, _ = process.communicate(timeout=240)
    except subprocess.TimeoutExpired:
        process.kill()
        output, _ = process.communicate()
        return 124, output or ""
    return process.returncode, output or ""


class Suite:
    def __init__(self, binary, display_name, with_xlib):
        self.binary = binary
        self.display_name = display_name
        self.with_xlib = with_xlib
        self.results = []
        self.base = tempfile.mkdtemp(prefix="nvj-window-state-")
        self.counter = 0

    def folder(self):
        self.counter += 1
        path = os.path.join(self.base, "case%d" % self.counter)
        os.makedirs(path)
        return path

    def record(self, name, passed, detail):
        self.results.append({"name": name, "passed": bool(passed), "detail": detail})
        print("%s: %s (%s)" % ("PASS" if passed else "FAIL", name, detail))

    def start(self, settings, extra=None, seconds=3, while_running=None):
        folder = self.folder()
        if settings is not None:
            write_settings(folder, settings)
        code, output = run_app(self.binary, self.display_name, folder, extra, seconds, while_running)
        match = WINDOW.search(output)
        return folder, code, match

    def check_window(self, name, settings, width, height, position=None, extra=None):
        folder, code, match = self.start(settings, extra)
        passed = code == 0 and match is not None and int(match.group(1)) == width and int(match.group(2)) == height and match.group(7).startswith("placed")
        if position is None:
            passed = passed and match is not None and match.group(3) is None
        else:
            passed = passed and match is not None and match.group(3) is not None and (int(match.group(4)), int(match.group(5))) == position
        self.record(name, passed, "exit %d, %s" % (code, match.group(0) if match else "no Window line"))
        return folder

    def case_restore(self):
        self.check_window("without settings the window opens at 1600x900 and is placed", None, 1600, 900)
        self.check_window("a saved size is used", {"windowWidth": 1280, "windowHeight": 720}, 1280, 720)
        self.check_window("a saved size larger than the work area is made smaller", {"windowWidth": 3000, "windowHeight": 2000}, SCREEN_WIDTH - 16, SCREEN_HEIGHT - 48)
        self.check_window("a saved size below the smallest is ignored", {"windowWidth": 100, "windowHeight": 100}, 1600, 900)
        self.check_window("a saved size of the wrong type is ignored", {"windowWidth": "wide", "windowHeight": 720}, 1600, 900)
        self.check_window("one value of the size alone is ignored", {"windowWidth": 1280}, 1600, 900)
        self.check_window("a saved position is ignored while the option is off", {"windowX": 100, "windowY": 120}, 1600, 900)
        self.check_window("a saved position is used when the option is on", {"uiRememberWindowPosition": True, "windowX": 100, "windowY": 120, "windowWidth": 1280, "windowHeight": 720}, 1280, 720, (100, 120))
        self.check_window("a saved position outside every screen is dropped", {"uiRememberWindowPosition": True, "windowX": 5000, "windowY": 5000, "windowWidth": 1280, "windowHeight": 720}, 1280, 720)
        self.check_window("a saved position that sticks out is moved inside", {"uiRememberWindowPosition": True, "windowX": SCREEN_WIDTH - 200, "windowY": SCREEN_HEIGHT - 100, "windowWidth": 1280, "windowHeight": 720}, 1280, 720, (SCREEN_WIDTH - 8 - 1280, SCREEN_HEIGHT - 8 - 720))
        self.check_window("--reset-interface ignores the saved size and position", {"uiRememberWindowPosition": True, "windowX": 100, "windowY": 120, "windowWidth": 1280, "windowHeight": 720}, 1600, 900, None, ["--reset-interface"])

    def case_frames_run(self):
        folder = self.folder()
        write_settings(folder, {"windowWidth": 1280, "windowHeight": 720})
        env = dict(os.environ)
        env["DISPLAY"] = self.display_name
        env["NYREXVJ_DATA_DIR"] = folder
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        env.pop("WAYLAND_DISPLAY", None)
        done = subprocess.run([self.binary, "--fresh", "--no-update-check", "--no-welcome", "--audio-demo", "--frames", "20"], env=env, capture_output=True, text=True, timeout=240)
        output = (done.stdout or "") + (done.stderr or "")
        match = WINDOW.search(output)
        after = read_settings(folder)
        passed = done.returncode == 0 and match is not None and (match.group(1), match.group(2)) == ("1600", "900") and match.group(7).startswith("test run") and after.get("windowWidth") == 1280 and after.get("windowHeight") == 720
        self.record("a run with --frames neither restores nor changes the saved window", passed, match.group(0) if match else "no Window line")

    def resize_case(self, name, settings, target, expect):
        def work():
            deadline = time.time() + 20
            ids = []
            while time.time() < deadline and not ids:
                time.sleep(0.5)
                ids = x11_server.find_windows(self.display_name, "NyrexVJ")
            if not ids:
                return
            time.sleep(1.0)
            for window_id in ids:
                x11_server.resize_window(self.display_name, window_id, target[0], target[1])
                if len(target) > 2:
                    x11_server.move_window(self.display_name, window_id, target[2], target[3])
            time.sleep(1.5)
        folder, code, _ = self.start(settings, None, 9, work)
        after = read_settings(folder)
        passed = code == 0 and expect(after)
        keys = {k: after.get(k) for k in ("windowWidth", "windowHeight", "windowX", "windowY", "windowMaximized", "uiRememberWindowPosition") if k in after}
        self.record(name, passed, "exit %d, %s" % (code, json.dumps(keys)))

    def case_save(self):
        self.resize_case("a window that was resized is saved when the program ends", {"windowWidth": 1280, "windowHeight": 720}, (1400, 800),
                         lambda s: s.get("windowWidth") == 1400 and s.get("windowHeight") == 800 and "windowX" not in s and "windowMaximized" not in s)
        self.resize_case("a window that is back at 1600x900 leaves no size key in the file", {"windowWidth": 1280, "windowHeight": 720}, (1600, 900),
                         lambda s: "windowWidth" not in s and "windowHeight" not in s)
        self.resize_case("a window that was moved is saved with its position when the option is on", {"uiRememberWindowPosition": True}, (1200, 700, 300, 200),
                         lambda s: s.get("windowWidth") == 1200 and s.get("windowHeight") == 700 and s.get("windowX") == 300 and s.get("windowY") == 200)
        self.resize_case("a window that was moved is saved without its position when the option is off", {}, (1200, 700, 300, 200),
                         lambda s: s.get("windowWidth") == 1200 and s.get("windowHeight") == 700 and "windowX" not in s and "windowY" not in s)

    def maximize_case(self, name, settings, maximize_after, expect, seconds=12):
        def work():
            deadline = time.time() + 30
            ids = []
            while time.time() < deadline and not ids:
                time.sleep(0.5)
                ids = x11_server.find_windows(self.display_name, "NyrexVJ")
            if not ids:
                return
            time.sleep(2.0)
            for window_id in ids:
                x11_server.set_maximized(self.display_name, window_id, maximize_after)
            time.sleep(3.0)
        folder, code, _ = self.start(settings, None, seconds, work)
        after = read_settings(folder)
        passed = code == 0 and expect(after)
        keys = {k: after.get(k) for k in ("windowWidth", "windowHeight", "windowMaximized") if k in after}
        self.record(name, passed, "exit %d, %s" % (code, json.dumps(keys)))
        return folder

    def case_window_manager(self):
        manager = x11_server.start_window_manager(self.display_name)
        if manager is None:
            print("SKIP: the window manager did not start, the cases with maximize and restore were not made")
            return
        try:
            folder = self.maximize_case("maximizing the window with a window manager saves the state and keeps the size of the normal window", {"windowWidth": 1280, "windowHeight": 720}, True,
                                        lambda s: s.get("windowMaximized") is True and s.get("windowWidth") == 1280 and s.get("windowHeight") == 720)
            self.start_again("a saved maximized state starts the window maximized", folder)
            self.maximize_case("restoring a maximized window with a window manager removes the state and saves the normal size", {"windowMaximized": True, "windowWidth": 1280, "windowHeight": 720}, False,
                               lambda s: "windowMaximized" not in s and s.get("windowWidth", 1600) < SCREEN_WIDTH - 100)
        finally:
            x11_server.stop_server(manager)

    def start_again(self, name, folder):
        code, output = run_app(self.binary, self.display_name, folder, None, 4, None)
        match = WINDOW.search(output)
        passed = code == 0 and match is not None and match.group(6) is not None and match.group(7).startswith("placed")
        self.record(name, passed, "exit %d, %s" % (code, match.group(0) if match else "no Window line"))

    def run(self):
        self.case_restore()
        self.case_frames_run()
        if self.with_xlib:
            self.case_save()
            if x11_server.have_window_manager():
                self.case_window_manager()
            else:
                print("SKIP: openbox is not installed, the cases with maximize and restore under a window manager were not made")
        else:
            print("SKIP: python-xlib is not installed, the cases that resize and move a running window were not made")

    def finish(self, output):
        failed = [r for r in self.results if not r["passed"]]
        report = {"checks": self.results, "failed": len(failed), "passed": not failed and bool(self.results), "resizeCasesRun": self.with_xlib, "windowManagerCasesRun": self.with_xlib and x11_server.have_window_manager()}
        if output:
            with open(output, "w", encoding="utf-8", newline="\n") as handle:
                json.dump(report, handle, indent=2)
                handle.write("\n")
        shutil.rmtree(self.base, ignore_errors=True)
        print("%d checks, %d failed" % (len(self.results), len(failed)))
        return 0 if report["passed"] else 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary")
    parser.add_argument("--output", default="")
    args = parser.parse_args()
    if not x11_server.available():
        print("SKIP: Xvfb is not installed, the window state run was not made")
        return 0
    process, display_name = x11_server.start_server(SCREEN_WIDTH, SCREEN_HEIGHT)
    if process is None:
        print("FAIL: Xvfb did not start")
        return 1
    try:
        suite = Suite(os.path.abspath(args.binary), display_name, x11_server.have_xlib())
        suite.run()
        return suite.finish(args.output)
    finally:
        x11_server.stop_server(process)


if __name__ == "__main__":
    sys.exit(main())
