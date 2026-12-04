import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

NOT_RUN = 77

SETTINGS = {
    "outputs": [
        {"name": "Output 1", "enabled": True, "monitor": 0, "fullscreen": True},
        {"name": "Output 2", "enabled": True, "monitor": 1, "fullscreen": True},
        {"name": "Output 3", "enabled": False, "monitor": 2},
        {"name": "Output 4", "enabled": False, "monitor": 3},
    ]
}


def read(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as handle:
            return handle.read()
    except OSError:
        return ""


def wait_for(path, text, timeout, process):
    end = time.time() + timeout
    while time.time() < end:
        if text in read(path):
            return True
        if process.poll() is not None:
            return text in read(path)
        time.sleep(0.2)
    return False


def load_randr():
    try:
        from Xlib import X, display
        from Xlib.ext import randr
    except ImportError:
        return None
    return X, display, randr


def main():
    parser = argparse.ArgumentParser(description="Switches the only display of a virtual X server off and on while NyrexVJ has two fullscreen outputs")
    parser.add_argument("binary")
    parser.add_argument("--out", default="")
    parser.add_argument("--seconds", type=int, default=30)
    args = parser.parse_args()

    result = {"test": "display-hotplug", "state": "not run", "checks": [], "failed": 0}

    def finish(code):
        result["failed"] = sum(1 for check in result["checks"] if not check["ok"])
        if args.out:
            with open(args.out, "w", encoding="utf-8") as handle:
                json.dump(result, handle, indent=2)
        print(json.dumps(result, indent=2))
        return code

    def check(name, ok, detail=""):
        result["checks"].append({"name": name, "ok": bool(ok), "detail": detail})
        print(("ok   " if ok else "FAIL ") + name + (": " + detail if detail and not ok else ""))

    if sys.platform != "linux" or not os.environ.get("DISPLAY"):
        result["reason"] = "needs an X server (run it under xvfb-run -a)"
        return finish(NOT_RUN)
    modules = load_randr()
    if modules is None:
        result["reason"] = "python-xlib is not installed"
        return finish(NOT_RUN)
    X, display, randr = modules
    link = display.Display()
    root = link.screen().root
    if not link.has_extension("RANDR"):
        result["reason"] = "the X server has no RANDR extension"
        return finish(NOT_RUN)
    resources = randr.get_screen_resources(root)
    if not resources.outputs or not resources.crtcs:
        result["reason"] = "the X server lists no output"
        return finish(NOT_RUN)
    output_info = randr.get_output_info(root, resources.outputs[0], resources.config_timestamp)
    crtc = output_info.crtc if output_info.crtc else resources.crtcs[0]
    crtc_info = randr.get_crtc_info(root, crtc, resources.config_timestamp)
    if not crtc_info.outputs:
        result["reason"] = "the X server has no active output"
        return finish(NOT_RUN)
    display_name = output_info.name if isinstance(output_info.name, str) else output_info.name.decode("utf-8", "replace")

    work = tempfile.mkdtemp(prefix="nvj_hotplug_")
    log = os.path.join(work, "app.log")
    with open(os.path.join(work, "settings.json"), "w", encoding="utf-8") as handle:
        json.dump(SETTINGS, handle)
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = work
    env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
    command = [args.binary, "--run-seconds", str(args.seconds), "--output", "--no-update-check", "--no-welcome", "--audio-demo"]
    with open(log, "w", encoding="utf-8") as sink:
        process = subprocess.Popen(command, env=env, stdout=sink, stderr=subprocess.STDOUT)
    try:
        opened = wait_for(log, "Output window 1 opened", 90, process)
        check("output 1 opens", opened)
        if opened:
            time.sleep(3)
            check("output 2 waits because display 2 does not exist", "Output window 2: the display is missing" in read(log))
            resources = randr.get_screen_resources(root)
            randr.set_crtc_config(root, crtc, resources.config_timestamp, crtc_info.x, crtc_info.y, 0, crtc_info.rotation, [])
            link.sync()
            check("the program sees the display go", wait_for(log, "Display disconnected: " + display_name, 30, process))
            left = wait_for(log, "Output window 1 left fullscreen because its display went away", 30, process)
            check("output 1 leaves fullscreen when its display goes", left)
            check("the program is still running while the display is gone", process.poll() is None)
            time.sleep(3)
            check("nothing went fullscreen on another display", "is fullscreen on its display again" not in read(log))
            resources = randr.get_screen_resources(root)
            randr.set_crtc_config(root, crtc, resources.config_timestamp, crtc_info.x, crtc_info.y, crtc_info.mode, crtc_info.rotation, list(crtc_info.outputs))
            link.sync()
            check("the program sees the display return", wait_for(log, "Display connected: " + display_name, 30, process))
            check("output 1 is fullscreen again on its display", wait_for(log, "Output window 1 is fullscreen on its display again", 30, process))
        try:
            code = process.wait(timeout=args.seconds + 60)
        except subprocess.TimeoutExpired:
            process.kill()
            code = -9
        check("the program exits cleanly", code == 0, "exit code " + str(code))
        settings = {}
        try:
            with open(os.path.join(work, "settings.json"), "r", encoding="utf-8") as handle:
                settings = json.load(handle)
        except (OSError, ValueError):
            pass
        outputs = settings.get("outputs", [])
        first = outputs[0] if outputs else {}
        second = outputs[1] if len(outputs) > 1 else {}
        check("output 1 remembers its display by name", first.get("monitorId", {}).get("name") == display_name)
        check("output 2 keeps its display number and its fullscreen wish", second.get("monitor") == 1 and second.get("fullscreen") is True and "monitorId" not in second)
        result["state"] = "automated"
        result["display"] = display_name
        result["log"] = [line for line in read(log).splitlines() if "isplay" in line or "Output window" in line][:40]
    finally:
        if process.poll() is None:
            process.kill()
        shutil.rmtree(work, ignore_errors=True)
    return finish(0 if all(item["ok"] for item in result["checks"]) else 1)


if __name__ == "__main__":
    sys.exit(main())
