#!/usr/bin/env python3
import argparse
import ctypes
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

from manual_shots import helpers, show

ROOT = Path(__file__).resolve().parent.parent
KIT = ROOT / "scripts" / "manual_shots"
OUT = ROOT / "site" / "assets" / "manual"
DOCS = ROOT / "docs"

WINDOW = (0, 0, 1600, 875)
SCREEN = (1600, 900)
RUNS = ("tour", "evening")

CUTS = {
    "main-window": ("tour", "main-window", WINDOW),
    "clip-grid": ("tour", "main-window", (0, 20, 1290, 392)),
    "transport-bar": ("tour", "main-window", (0, 384, 1140, 48)),
    "clip-window": ("tour", "main-window", ["###clip"]),
    "status-window": ("tour", "status-window", ["###status"]),
    "master-window": ("tour", "master-window", ["###master"]),
    "trigger-window": ("tour", "trigger-window", ["###trigger"]),
    "library": ("tour", "library", ["###browser"]),
    "effects-library": ("tour", "effects-library", ["###browser"]),
    "presets": ("tour", "presets", ["###browser"]),
    "preset-trash": ("tour", "preset-trash", ["###browser", "##Popup"]),
    "audio-tab": ("tour", "audio-tab", ["###audio"]),
    "one-program": ("tour", "one-program", ["###audio", "##Combo"]),
    "settings-general": ("tour", "settings-general", ["###settingsWindow"]),
    "settings-audio": ("tour", "settings-audio", ["###settingsWindow"]),
    "settings-output": ("tour", "settings-output", ["###settingsWindow"]),
    "settings-control": ("tour", "settings-control", ["###settingsWindow"]),
    "settings-stage": ("tour", "settings-stage", ["###settingsWindow"]),
    "settings-sync": ("tour", "settings-sync", ["###settingsWindow"]),
    "settings-performance": ("tour", "settings-performance", ["###settingsWindow"]),
    "settings-video": ("tour", "settings-video", ["###settingsWindow"]),
    "settings-search": ("tour", "settings-search", ["###settingsWindow"]),
    "window-menu": ("tour", "window-menu", ["##Menu_00"]),
    "messages": ("tour", "messages", (0, 0, 1040, 262)),
    "drag-swap": ("tour", "drag-swap", (0, 20, 1062, 360)),
    "manual-window": ("tour", "manual-window", ["###manualWindow"]),
    "show-packages": ("tour", "show-packages", ["###showPackageWindow"]),
    "community-packages": ("tour", "community-packages", ["###communityPackagesWindow"]),
    "generators": ("tour", "generators", ["###generatorWindow"]),
    "gpu-particles": ("tour", "gpu-particles", ["###generatorWindow"]),
    "effect-chains": ("tour", "effect-chains", ["###chainWindow"]),
    "creator": ("tour", "creator", ["###creator"]),
    "led-wall": ("tour", "led-wall", ["###creator"]),
    "node-editor": ("tour", "node-editor", ["###nodeeditor"]),
    "node-examples": ("tour", "node-examples", ["###nodeExamples"]),
    "strobe-limit": ("tour", "strobe-limit", ["###master"]),
    "line-up": ("evening", "line-up", ["###lineUpWindow"]),
    "prepare-deck": ("evening", "prepare-deck", WINDOW),
    "still-picture": ("evening", "still-picture", ["###output"]),
    "emergency-picture": ("evening", "emergency-picture", ["###settingsWindow"]),
    "event-rules": ("evening", "event-rules", ["###eventWindow"]),
    "transitions": ("evening", "transitions", ["###transitionsWindow"]),
    "video-transition": ("evening", "video-transition", ["###transitionsWindow"]),
    "looks": ("evening", "looks", ["###looksWindow"]),
    "slices": ("evening", "slices", ["###settingsWindow"]),
    "world-screens": ("evening", "world-screens", ["###settingsWindow"]),
    "light-input": ("evening", "light-input", ["###settingsWindow"]),
    "settings-stream": ("evening", "settings-stream", ["###settingsWindow"]),
    "timeline": ("evening", "timeline", ["###timeline"]),
    "offline-render": ("evening", "offline-render", ["###offlineWindow"]),
    "club-stage": ("evening", "club-stage", None),
}
PICTURE_SIZES = {"club-stage": (1280, 720)}

README_SHOTS = {
    "screenshot-main": ("tour", "main-window"),
    "screenshot-audio": ("tour", "settings-audio"),
    "screenshot-creator": ("tour", "creator"),
    "screenshot-nodes": ("tour", "node-editor"),
}


def move_pointer_away(display):
    try:
        x11 = ctypes.CDLL("libX11.so.6")
        x11.XOpenDisplay.restype = ctypes.c_void_p
        handle = x11.XOpenDisplay(display.encode())
        if not handle:
            return
        root = x11.XDefaultRootWindow(ctypes.c_void_p(handle))
        screen_w = x11.XDisplayWidth(ctypes.c_void_p(handle), 0)
        screen_h = x11.XDisplayHeight(ctypes.c_void_p(handle), 0)
        x11.XWarpPointer(ctypes.c_void_p(handle), 0, ctypes.c_ulong(root), 0, 0, 0, 0, screen_w - 2, screen_h - 2)
        x11.XFlush(ctypes.c_void_p(handle))
    except OSError:
        pass


def environment(data, shots, script):
    env = dict(os.environ)
    env["NYREXVJ_DATA_DIR"] = str(data)
    env["NYREXVJ_UITEST_SHOTS"] = str(shots)
    env["NYREXVJ_UITEST_SCRIPT"] = str(script)
    env["LIBGL_ALWAYS_SOFTWARE"] = "1"
    env["TZ"] = helpers.evening_zone()
    return env


def run_program(binary, lang, run, work, prefix, limit):
    data = work / lang / "data"
    shots = work / f"{lang}-{run}"
    for folder in (data, shots):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
    script = shots / "script.txt"
    script.write_text((KIT / f"{run}.txt").read_text(encoding="utf-8"), encoding="utf-8")
    env = environment(data, shots, script)
    show.prepare(run, lang, data)
    extra = []
    with helpers.Sound(work) as sound, helpers.StreamServer(work) as server, helpers.LightProgram():
        env.update(sound.environment())
        show.connect(data, run, sound.source, server.address)
        if run == "tour":
            extra = ["--community-packages", "1", "--pack-file", str(helpers.demo_pack(binary, work, env))]
        move_pointer_away(env.get("DISPLAY", ":0"))
        command = [*prefix, str(binary), "--interface-uitest", "--no-update-check", "--no-welcome", "--lang", lang, *extra]
        with open(shots / "log.txt", "wb") as log:
            result = subprocess.run(command, env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, timeout=limit)
    for line in (shots / "log.txt").read_text(encoding="utf-8", errors="replace").splitlines():
        if "Picture script: " in line:
            print(f"{lang}/{run}: {line.split('Picture script: ', 1)[1]}", file=sys.stderr)
    if result.returncode != 0:
        print(f"{lang}/{run}: the program ended with {result.returncode}, see {shots / 'log.txt'}", file=sys.stderr)
    return shots


def areas_of(shots):
    areas = {}
    path = shots / "areas.txt"
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            picture, window, *numbers = line.split("\t")
            if len(numbers) == 4:
                areas.setdefault(picture, []).append((window, [float(value) for value in numbers]))
    return areas


def area_of(areas, picture, windows):
    boxes = []
    for wanted in windows:
        found = [box for window, box in areas.get(picture, []) if wanted in window]
        if not found:
            raise ValueError(f"{picture}: no window {wanted}")
        boxes += found
    left = max(min(x for x, _, _, _ in boxes), 0)
    top = max(min(y for _, y, _, _ in boxes), 0)
    right = min(max(x + w for x, _, w, _ in boxes), SCREEN[0])
    bottom = min(max(y + h for _, y, _, h in boxes), WINDOW[3])
    return round(left), round(top), round(right - left), round(bottom - top)


def cut(shots, areas, name):
    _, picture, area = CUTS[name]
    path = shots / f"{picture}.png"
    if not path.is_file():
        raise ValueError(f"{picture}: the program did not write this picture")
    image = Image.open(path).convert("RGB")
    if area is None:
        return image
    if image.size != SCREEN:
        raise ValueError(f"{picture}: unexpected size {image.size}")
    x, y, w, h = area_of(areas, picture, area) if isinstance(area, list) else area
    return image.crop((x, y, x + w, y + h))


def save(image, path, size=None, quality=82):
    if size is not None and image.size != size:
        image = image.resize(size, Image.LANCZOS)
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path, "WEBP", quality=quality, method=6)
    print(f"{path.parent.name}/{path.name}: {image.size[0]} x {image.size[1]}, {max(path.stat().st_size // 1024, 1)} KiB")


def pictures_in(run):
    lines = (KIT / f"{run}.txt").read_text(encoding="utf-8").splitlines()
    return {line.split()[1] for line in lines if line.startswith(("picture ", "output "))}


def make(args, work):
    wanted = set(args.only)
    missing = []
    for lang in args.langs:
        for run in args.runs:
            names = [name for name, (of, _, _) in CUTS.items() if of == run and (not wanted or name in wanted)]
            if not names:
                continue
            shots = args.keep / f"{lang}-{run}" if args.cut_only else run_program(args.binary, lang, run, work, args.start_with, args.limit)
            areas = areas_of(shots)
            for name in names:
                try:
                    save(cut(shots, areas, name), args.out / lang / f"{name}.webp", PICTURE_SIZES.get(name))
                except ValueError as problem:
                    missing.append(f"{lang}/{name}: {problem}")
            if args.readme:
                for name, (of, picture) in README_SHOTS.items():
                    path = shots / f"{picture}.png"
                    if of == run and path.is_file():
                        x, y, w, h = WINDOW
                        Image.open(path).convert("RGB").crop((x, y, x + w, y + h)).save(DOCS / f"{name}{'' if lang == 'en' else '-' + lang}.png", "PNG", optimize=True)
    for line in missing:
        print(line, file=sys.stderr)
    return 1 if missing else 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--langs", nargs="*", default=["en", "de"])
    parser.add_argument("--runs", nargs="*", default=list(RUNS), choices=RUNS)
    parser.add_argument("--only", nargs="*", default=[])
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--keep", type=Path)
    parser.add_argument("--cut-only", action="store_true")
    parser.add_argument("--readme", action="store_true")
    parser.add_argument("--start-with", nargs="*", default=[])
    parser.add_argument("--limit", type=int, default=5400)
    args = parser.parse_args()
    args.binary = args.binary.resolve()
    if not args.binary.is_file():
        raise SystemExit(f"{args.binary} not found")
    if not os.environ.get("DISPLAY"):
        raise SystemExit("DISPLAY is not set, start the program under Xvfb with a screen larger than 1600x900")
    unknown = set(args.only) - set(CUTS)
    if unknown:
        raise SystemExit(f"unknown pictures: {', '.join(sorted(unknown))}")
    absent = sorted(name for name, (run, picture, _) in CUTS.items() if picture not in pictures_in(run))
    if absent:
        raise SystemExit(f"no step takes a picture for: {', '.join(absent)}")
    if args.keep is not None:
        args.keep.mkdir(parents=True, exist_ok=True)
        raise SystemExit(make(args, args.keep.resolve()))
    with tempfile.TemporaryDirectory() as folder:
        raise SystemExit(make(args, Path(folder)))


if __name__ == "__main__":
    main()
