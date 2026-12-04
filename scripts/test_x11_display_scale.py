import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

import x11_server

CASES = [
    {"name": "96 dpi is a display scale of 1.00", "dpi": 96, "uiScale": 1.0, "display": 1.0, "user": 1.0, "total": 1.0, "limited": False},
    {"name": "144 dpi is a display scale of 1.50", "dpi": 144, "uiScale": 1.0, "display": 1.5, "user": 1.0, "total": 1.5, "limited": False},
    {"name": "192 dpi is a display scale of 2.00", "dpi": 192, "uiScale": 1.0, "display": 2.0, "user": 1.0, "total": 2.0, "limited": False},
    {"name": "192 dpi with an interface size of 2.50 is limited to 4.00 together", "dpi": 192, "uiScale": 2.5, "display": 2.0, "user": 2.0, "total": 4.0, "limited": True},
    {"name": "384 dpi is a display scale of 4.00", "dpi": 384, "uiScale": 1.0, "display": 4.0, "user": 1.0, "total": 4.0, "limited": False},
    {"name": "960 dpi is taken as 4.00 at most", "dpi": 960, "uiScale": 1.0, "display": 4.0, "user": 1.0, "total": 4.0, "limited": False},
]

LINE = re.compile(r"Display scale ([0-9.]+), interface size ([0-9.]+), together ([0-9.]+)(, limited)?")


def run_case(binary, display_name, case, folder):
    x11_server.set_resolution(display_name, case["dpi"])
    with open(os.path.join(folder, "settings.json"), "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"uiAutoScale": True, "uiScale": case["uiScale"]}, handle)
    env = dict(os.environ)
    env["DISPLAY"] = display_name
    env["NYREXVJ_DATA_DIR"] = folder
    env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
    env.pop("WAYLAND_DISPLAY", None)
    command = [binary, "--fresh", "--no-update-check", "--no-welcome", "--audio-demo", "--frames", "20"]
    try:
        done = subprocess.run(command, env=env, capture_output=True, text=True, timeout=240)
    except subprocess.TimeoutExpired:
        return 124, ""
    return done.returncode, (done.stdout or "") + (done.stderr or "")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary")
    parser.add_argument("--output", default="")
    args = parser.parse_args()
    binary = os.path.abspath(args.binary)
    if not x11_server.available():
        print("SKIP: Xvfb is not installed, the X11 display scale run was not made")
        return 0
    if not x11_server.have_xlib():
        print("SKIP: python-xlib is not installed, the X11 display scale run was not made")
        return 0
    process, display_name = x11_server.start_server(1600, 900)
    if process is None:
        print("FAIL: Xvfb did not start")
        return 1
    results = []
    base = tempfile.mkdtemp(prefix="nvj-x11-scale-")
    try:
        for index, case in enumerate(CASES):
            folder = os.path.join(base, "case%d" % index)
            os.makedirs(folder)
            code, output = run_case(binary, display_name, case, folder)
            match = LINE.search(output)
            passed = False
            detail = "exit %d, no display scale line in the log" % code
            if code == 0 and match:
                display, user, total = float(match.group(1)), float(match.group(2)), float(match.group(3))
                limited = match.group(4) is not None
                passed = abs(display - case["display"]) < 0.006 and abs(user - case["user"]) < 0.006 and abs(total - case["total"]) < 0.006 and limited == case["limited"]
                detail = "display %.2f, interface size %.2f, together %.2f%s" % (display, user, total, ", limited" if limited else "")
            results.append({"name": case["name"], "passed": passed, "detail": detail})
            print("%s: %s (%s)" % ("PASS" if passed else "FAIL", case["name"], detail))
    finally:
        x11_server.stop_server(process)
        shutil.rmtree(base, ignore_errors=True)
    failed = [r for r in results if not r["passed"]]
    report = {"checks": results, "failed": len(failed), "passed": not failed and bool(results)}
    if args.output:
        with open(args.output, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(report, handle, indent=2)
            handle.write("\n")
    print("%d checks, %d failed" % (len(results), len(failed)))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
