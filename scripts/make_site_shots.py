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

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent))

from make_manual_shots import move_pointer_away

ROOT = Path(__file__).resolve().parent.parent
SEED = ROOT / "scripts" / "site_shots"
OUT = ROOT / "site" / "assets" / "pictures"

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
    "hologram-stage": (["--effect", "Hologram Stage 3D"], None),
    "vrsl-strip": ([], "dmx.json"),
}
OUTPUT_SIZE = (1280, 720)

RUNS = {
    "main": [],
    "audio": ["--tab", "2"],
    "library": ["--tab", "1", "--library-mode", "0", "--library-kind", "2"],
    "creator": ["--creator"],
    "nodes": ["--node-editor", "Wavy Rainbow"],
    "timeline": ["--timeline"],
    "output": ["--settings", "3"],
    "control": ["--settings", "5"],
    "stage": ["--settings", "6"],
    "sync": ["--settings", "7"],
    "performance": ["--settings", "10"],
    "manual": ["--manual", "first-show"],
}
WITH_STAGE = {"stage": "dmx.json"}

LARGE = {"output", "control", "stage", "sync", "performance", "manual"}
LARGE_SCALE = 1.0

SETTINGS = (300, 110, 1000, 680)

SCREENS = [
    ("main-window", "main", (0, 0, 1600, 875)),
    ("clip-grid", "main", (0, 18, 1112, 412)),
    ("audio", "audio", (496, 437, 1104, 370)),
    ("library", "library", (496, 437, 1104, 441)),
    ("creator", "creator", (239, 118, 1122, 658)),
    ("nodes", "nodes", (273, 127, 1054, 645)),
    ("timeline", "timeline", (239, 294, 1122, 524)),
    ("outputs", "output", SETTINGS),
    ("control", "control", SETTINGS),
    ("stage", "stage", SETTINGS),
    ("sync", "sync", SETTINGS),
    ("performance", "performance", SETTINGS),
    ("manual-window", "manual", (279, 98, 1042, 704)),
]

FRAME_RATES = ((60, 674, 32, 13),)
RECT_BACKGROUND = 3

CHECKS = {"preshow": ("round4-pre-show-check.png", (60, 60, 460, 130))}


def show_folder(work, stage=None, large=False):
    data = work / "data"
    if data.exists():
        shutil.rmtree(data)
    shutil.copytree(SEED, data)
    path = data / "settings.json"
    settings = json.loads(path.read_text(encoding="utf-8"))
    if stage:
        settings["dmx"] = json.loads((SEED / stage).read_text(encoding="utf-8"))
    if large:
        settings["uiScale"] = LARGE_SCALE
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
    return Image.open(target).convert("RGB")


def run_window_check(binary, lang, wanted, work):
    data = work / f"check-{lang}"
    shots = work / f"check-{lang}-shots"
    data.mkdir()
    shots.mkdir()
    env = environment(data)
    env["NYREXVJ_UITEST_SECTION"] = "round4"
    env["NYREXVJ_UITEST_SHOTS"] = str(shots)
    command = [str(binary), "--interface-uitest", "--no-update-check", "--lang", lang]
    process = subprocess.Popen(command, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    target = shots / wanted
    limit = time.monotonic() + 900
    while process.poll() is None and time.monotonic() < limit and not target.is_file():
        time.sleep(0.5)
    time.sleep(1)
    process.kill()
    process.wait()
    if not target.is_file():
        raise SystemExit(f"{lang}/{wanted}: the interface test did not write the picture")
    return Image.open(target).convert("RGB")


def hide_frame_rate(image):
    draw = ImageDraw.Draw(image)
    for x, y, w, h in FRAME_RATES:
        draw.rectangle((x, y, x + w, y + h), fill=image.getpixel((x - RECT_BACKGROUND, y)))


def save(image, path, size=None, quality=82):
    if size is not None and image.size != size:
        image = image.resize(size, Image.LANCZOS)
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path, "WEBP", quality=quality, method=6)
    print(path.relative_to(OUT).as_posix())


def make_neutral(binary, wanted, work):
    for name, clip in CLIPS.items():
        if wanted and name not in wanted:
            continue
        target = work / f"{name}.png"
        arguments = ["--resolution", "1", "--clip", clip, "--frames", "36", "--dump-output", str(target)]
        save(run(binary, show_folder(work), arguments, target), OUT / "clips" / f"{name}.webp", CLIP_SIZE, 80)
    for name, (extra, stage) in OUTPUTS.items():
        if wanted and name not in wanted:
            continue
        target = work / f"{name}.png"
        arguments = ["--resolution", "1", *extra, "--frames", "36", "--dump-output", str(target)]
        save(run(binary, show_folder(work, stage), arguments, target), OUT / "output" / f"{name}.webp", OUTPUT_SIZE)


def make_screens(binary, lang, wanted, work):
    shots = {}
    for name, key, (x, y, w, h) in SCREENS:
        if wanted and name not in wanted:
            continue
        if key not in shots:
            target = work / f"{lang}-{key}.png"
            arguments = ["--lang", lang, *RUNS[key], "--frames", "40", "--screenshot", str(target)]
            shots[key] = run(binary, show_folder(work, WITH_STAGE.get(key), key in LARGE), arguments, target)
            if shots[key].size != WINDOW:
                raise SystemExit(f"{lang}/{key}: unexpected picture size {shots[key].size}")
            hide_frame_rate(shots[key])
        save(shots[key].crop((x, y, x + w, y + h)), OUT / lang / f"{name}.webp")
    for name, (file, (x, y, w, h)) in CHECKS.items():
        if not wanted or name in wanted:
            save(run_window_check(binary, lang, file, work).crop((x, y, x + w, y + h)), OUT / lang / f"{name}.webp", quality=88)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True)
    parser.add_argument("--langs", nargs="*", default=["en", "de"])
    parser.add_argument("--only", nargs="*", default=[])
    args = parser.parse_args()
    binary = Path(args.binary).resolve()
    if not binary.is_file():
        raise SystemExit(f"{binary} not found")
    if not os.environ.get("DISPLAY"):
        raise SystemExit("DISPLAY is not set, start the program under Xvfb with a screen of 2560x1440")
    wanted = set(args.only)
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        make_neutral(binary, wanted, work)
        for lang in args.langs:
            make_screens(binary, lang, wanted, work)


if __name__ == "__main__":
    main()
