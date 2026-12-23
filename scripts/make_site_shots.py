#!/usr/bin/env python3
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))

from make_manual_shots import move_pointer_away

ROOT = Path(__file__).resolve().parent.parent
SEED = ROOT / "scripts" / "site_shots"
OUT = ROOT / "site" / "assets" / "pictures"
LAYOUT_SOURCE = "layout.txt"
LAYOUT = "layout_v9.ini"

COMMON = ["--no-welcome", "--no-update-check", "--audio-demo", "--resolution", "0", "--preset", "Club Night"]
WINDOW = (1600, 900)

CLIPS = {
    "black-hole-lens": "Black Hole Lens",
    "infinite-mirror-room": "Infinite Mirror Room 3D",
    "laser-cathedral": "Laser Cathedral",
    "liquid-metal-ocean": "Liquid Metal Ocean 3D",
    "monumental-arches": "Monumental Arches 3D",
    "neon-garage": "Neon Garage 3D",
    "neon-rain-city": "Neon Rain City 3D",
    "volumetric-stage-beams": "Volumetric Stage Beams",
}
CLIP_SIZE = (800, 450)

OUTPUTS = {
    "club-stage": (["--preset", "Stage Walls"], ()),
    "hologram-stage": (["--effect", "Hologram Stage 3D"], ()),
    "vrsl-strip": ([], ("dmx",)),
}
OUTPUT_SIZE = (1280, 720)

PAGES = {"output": 3, "control": 5, "stage": 6, "sync": 7, "performance": 10, "stream": 14}
RUNS = {
    "main": ["--tab", "1", "--library-mode", "0", "--library-kind", "2"],
    "audio": ["--tab", "2"],
    "creator": ["--creator"],
    "nodes": ["--node-editor", "Wavy Rainbow"],
    "timeline": ["--timeline"],
    "manual": ["--manual", "first-show"],
    **{name: ["--settings", str(page)] for name, page in PAGES.items()},
}
EXTRA = {"stage": ("dmx",), "stream": ("streamOut",)}
SETTINGS_FILES = {"dmx": "dmx.json", "streamOut": "stream.json"}
STAGE_UNIVERSES = 2
STREAM_KEY = "example"

LARGE = 1.15
SCALES = {**{name: LARGE for name in PAGES}, "stream": 1.0, "manual": 1.0}

SCREENS = [
    ("main-window", "main", (0, 0, 1600, 880)),
    ("clip-grid", "main", (0, 18, 1112, 412)),
    ("audio", "audio", (496, 437, 1104, 370)),
    ("library", "main", (883, 437, 717, 443)),
    ("creator", "creator", (239, 118, 1122, 658)),
    ("nodes", "nodes", (273, 127, 1054, 645)),
    ("timeline", "timeline", (239, 294, 1122, 524)),
    ("outputs", "output", 2),
    ("control", "control", 8),
    ("stage", "stage", 3),
    ("sync", "sync", 1),
    ("performance", "performance", 3),
    ("stream", "stream", 2),
    ("manual-window", "manual", (280, 100, 1040, 700)),
]
SETTINGS_WINDOW = (30, 20, 744, 870)
BAR_COLOUR = (40, 50)

CHECKS = {
    "preshow": ("round4", "round4-pre-show-check.png", (60, 60, 460, 92)),
    "audio-program": ("audio", "audio-source-list.png", (1150, 440, 436, 203)),
    "settings-search": ("settings", "settings-search-results.png", (604, 278, 560, 296)),
}
EXAMPLES = {"audio-program": (1520, 583, 66, 17)}
EXAMPLE_TEXT = 100
CHECK_TRIES = 3


def secret_file(targets):
    keys = {f"key{number}": {"address": target["url"], "values": [f"{STREAM_KEY}-{number}"]} for number, target in enumerate(targets, 1)}
    return {"format": "nyrexvj-stream-secrets", "version": 1, "entries": {}, "output": keys}


def settings_window(key):
    x, y, w, h = SETTINGS_WINDOW
    return x, y, round(w * SCALES[key] / LARGE), h


def show_folder(work, extra=(), key=""):
    data = work / "data"
    if data.exists():
        shutil.rmtree(data)
    shutil.copytree(SEED, data)
    (data / LAYOUT_SOURCE).rename(data / LAYOUT)
    path = data / "settings.json"
    settings = json.loads(path.read_text(encoding="utf-8"))
    for name in extra:
        settings[name] = json.loads((SEED / SETTINGS_FILES[name]).read_text(encoding="utf-8"))
    if key == "stage":
        settings["dmx"]["lanes"] = [lane for lane in settings["dmx"]["lanes"] if lane["universe"] <= STAGE_UNIVERSES]
    if "streamOut" in extra:
        secrets = data / "stream_secrets.json"
        secrets.write_text(json.dumps(secret_file(settings["streamOut"]["targets"])), encoding="utf-8")
        secrets.chmod(0o600)
    if key == "timeline":
        settings["timelineEnabled"] = True
    if key in SCALES:
        settings["uiScale"] = SCALES[key]
    if key in PAGES:
        layout = data / LAYOUT
        size = "Size={},{}".format(*SETTINGS_WINDOW[2:])
        text = layout.read_text(encoding="utf-8")
        if size not in text:
            raise SystemExit(f"{LAYOUT_SOURCE}: the settings window does not have the size {size}")
        layout.write_text(text.replace(size, "Size={},{}".format(*settings_window(key)[2:])), encoding="utf-8")
    path.write_text(json.dumps(settings), encoding="utf-8")
    return data


def environment(data):
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = str(data)
    env["LIBGL_ALWAYS_SOFTWARE"] = "1"
    move_pointer_away(env.get("DISPLAY", ":0"))
    return env


def run(binary, data, arguments, target):
    command = [str(binary), *COMMON, *arguments]
    result = subprocess.run(command, env=environment(data), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
    if result.returncode != 0 or not target.is_file():
        print(result.stdout.decode(errors="replace")[-600:], file=sys.stderr)
        raise SystemExit(f"{target.name}: the program did not write a picture")
    used = sorted(path.name for path in data.glob("layout_v*.ini"))
    if used != [LAYOUT]:
        raise SystemExit(f"the program uses another layout file than {LAYOUT}: {', '.join(used)}. Arrange the panels again and save the new file as scripts/site_shots/{LAYOUT_SOURCE}")
    return Image.open(target).convert("RGB")


def run_window_check(binary, lang, section, wanted, work):
    data = work / f"check-{section}-{lang}"
    shots = work / f"check-{section}-{lang}-shots"
    for folder in (data, shots):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
    env = environment(data)
    env["NYREXVJ_UITEST_SECTION"] = section
    env["NYREXVJ_UITEST_SHOTS"] = str(shots)
    command = [str(binary), "--interface-uitest", "--no-update-check", "--lang", lang]
    process = subprocess.Popen(command, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    target = shots / wanted
    limit = time.monotonic() + 1800
    while process.poll() is None and time.monotonic() < limit and not target.is_file():
        time.sleep(0.5)
    time.sleep(1)
    process.kill()
    process.wait()
    if not target.is_file():
        raise SystemExit(f"{lang}/{wanted}: the interface test did not write the picture")
    return Image.open(target).convert("RGB")


def section_tops(image, window):
    x, y, w, h = window
    tops = []
    thickness = 0
    for row in range(y, y + h):
        colours = image.crop((x + w // 2, row, x + w * 3 // 4, row + 1)).getextrema()
        if all(low >= BAR_COLOUR[0] and high <= BAR_COLOUR[1] and high - low <= 2 for low, high in colours):
            thickness += 1
            continue
        if thickness >= 8:
            tops.append(row - thickness)
        thickness = 0
    return tops[1:]


def settings_area(image, name, key, sections):
    window = settings_window(key)
    tops = section_tops(image, window)
    if len(tops) <= sections:
        raise SystemExit(f"{name}: the page shows {len(tops)} sections, the picture needs {sections} and the start of the next one")
    x, y, w, _ = window
    return x, y, w, tops[sections] - 2 - y


def cut(image, area):
    x, y, w, h = area
    return image.crop((x, y, x + w, y + h))


def save(image, out, name, size=None, quality=82):
    if size is not None and image.size != size:
        image = image.resize(size, Image.LANCZOS)
    path = out / f"{name}.webp"
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path, "WEBP", quality=quality, method=6)
    print(f"{name}: {image.size[0]} x {image.size[1]}, {path.stat().st_size // 1024} KiB")


def make_neutral(binary, out, wanted, work):
    for name, clip in CLIPS.items():
        if wanted and name not in wanted:
            continue
        target = work / f"{name}.png"
        arguments = ["--resolution", "1", "--clip", clip, "--frames", "36", "--dump-output", str(target)]
        save(run(binary, show_folder(work), arguments, target), out, f"clips/{name}", CLIP_SIZE, 80)
    for name, (arguments, extra) in OUTPUTS.items():
        if wanted and name not in wanted:
            continue
        target = work / f"{name}.png"
        arguments = ["--resolution", "1", *arguments, "--frames", "36", "--dump-output", str(target)]
        save(run(binary, show_folder(work, extra), arguments, target), out, f"output/{name}", OUTPUT_SIZE)


def make_screens(binary, out, lang, wanted, work):
    shots = {}
    for name, key, area in SCREENS:
        if wanted and name not in wanted:
            continue
        if key not in shots:
            target = work / f"{lang}-{key}.png"
            arguments = ["--lang", lang, *RUNS[key], "--frames", "40", "--screenshot", str(target)]
            shots[key] = run(binary, show_folder(work, EXTRA.get(key, ()), key), arguments, target)
            if shots[key].size != WINDOW:
                raise SystemExit(f"{lang}/{key}: unexpected picture size {shots[key].size}")
        if key in PAGES:
            area = settings_area(shots[key], f"{lang}/{name}", key, area)
        save(cut(shots[key], area), out, f"{lang}/{name}")
    for name, (section, file, area) in CHECKS.items():
        if wanted and name not in wanted:
            continue
        for _ in range(CHECK_TRIES):
            shot = run_window_check(binary, lang, section, file, work)
            if name not in EXAMPLES or cut(shot, EXAMPLES[name]).convert("L").getextrema()[1] > EXAMPLE_TEXT:
                break
        else:
            raise SystemExit(f"{lang}/{name}: the list shows the devices of this computer and not the examples of the test, try again when the computer is less busy")
        save(cut(shot, area), out, f"{lang}/{name}", quality=88)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True)
    parser.add_argument("--langs", nargs="*", default=["en", "de"])
    parser.add_argument("--only", nargs="*", default=[])
    parser.add_argument("--out", type=Path, default=OUT)
    args = parser.parse_args()
    binary = Path(args.binary).resolve()
    if not binary.is_file():
        raise SystemExit(f"{binary} not found")
    if not os.environ.get("DISPLAY"):
        raise SystemExit("DISPLAY is not set, start the program under Xvfb with a screen of 2560x1440")
    out = args.out.resolve()
    wanted = set(args.only)
    known = {*CLIPS, *OUTPUTS, *CHECKS, *(name for name, _, _ in SCREENS)}
    if wanted - known:
        raise SystemExit(f"unknown pictures: {', '.join(sorted(wanted - known))}")
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        make_neutral(binary, out, wanted, work)
        for lang in args.langs:
            make_screens(binary, out, lang, wanted, work)


if __name__ == "__main__":
    main()
