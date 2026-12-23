import hashlib
import json
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageDraw

KIT = Path(__file__).resolve().parent
ROOT = KIT.parent.parent
TEMPLATE = Path("/tmp/World template.png")
BEAT = 60 / 128
ON_AIR_MINUTES = 47

DECKS = [
    ("Opal", 1.0, [
        ["Milky Wave", "Noise Flow", "Liquid Marble", "Julia", "Clouds", "Plasma", "Metaballs", "Voronoi"],
        ["Starfield", "Swarm", "Truchet", "Pulse", "Radar", "Hex Grid", "Plexus", "Rings Burst"],
        [None] * 8,
        [None] * 8,
    ]),
    ("Nova", 0.85, [
        ["Synthwave", "Tunnel", "Ridgelines", "Kaleido", "Solar Surface", "Liquid Marble", "Noise Flow", "Synth Canyon Flight 3D"],
        ["Laser Fan", "Starfield", "Plexus", "Laser Web", "Spectrum Circle", "Rings Burst", "Warp Speed", "Oscilloscope"],
        ["Fireworks", "Pulse", "Lightning", "Equalizer", None, "Swarm", "Pulse", None],
        ["Pulse", None, "Grid Pulse", None, "Bars", None, "Laser Fan", "Truchet"],
    ]),
    ("Kestrel", 0.9, [
        ["Julia", "Laser Cathedral", "Sunburst", "Fire", "Kaleido", "Synthwave", "Mandelbrot", "Tunnel"],
        ["Rings Burst", "Hex Grid", "Laser Web", "Lightning", "Spectrum Circle", "Fireworks", "Sacred Geometry Bloom", "Starfield"],
        ["Equalizer", "Oscilloscope", None, "Bars", "Pulse", None, "Equalizer", "Plexus"],
        ["Laser Fan", None, "Swarm", "Pulse", None, "Grid Pulse", None, "Laser Fan"],
    ]),
    ("Mira", 0.8, [
        ["Black Hole Lens", "Volumetric Stage Beams", "Neon Sigil", "Milky Wave", "Aurora", "Clouds", "Voronoi", "Metaballs"],
        ["Swarm", "Laser Fan", "Starfield", "Truchet", "Radar", "Pulse", "Plexus", "Hex Grid"],
        [None] * 8,
        [None] * 8,
    ]),
]
BLENDS = ("Normal", "Add", "Screen", "Add")
COLORS = ([1.0, 0.45, 0.0], [0.0, 0.8, 1.0])
STAGE_DECK = [["Kaleido"] + [None] * 7, ["Club Stage Mesh"] + [None] * 7, [None] * 8, [None] * 8]
WIPE_SIZE = (960, 540)
WIPE_RATE = 15
WIPE_SECONDS = 6


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(content, ensure_ascii=False, indent=1), encoding="utf-8")


def layers(rows, second, blends=BLENDS):
    result = []
    for row, blend, opacity in zip(rows, blends, (1.0, second, 0.7, 0.6)):
        result.append({"cells": row, "blend": blend, "opacity": opacity, "active": 0, "colorA": COLORS[0], "colorB": COLORS[1]})
    return result


def master():
    return {"level": 1.0, "fx": [{"effect": "Glow", "enabled": True, "params": [0.35, 0.5, 0.35, 0.5]}, {"effect": "Vignette", "enabled": True, "params": [0.4, 0.6, 0.2, 0.5]}]}


def corners(x, y, w, h):
    return [[x, y], [x + w, y], [x + w, y + h], [x, y + h]]


def output(name, parts, guide=None):
    first, *others = parts
    result = {"name": name, "enabled": True, "virtual": {"width": 1920, "height": 1080}, "fill": True, "slice": first[1], "corners": corners(*first[2]), "slices": []}
    for number, (title, source, target) in enumerate(others, 2):
        result["slices"].append({"name": title, "enabled": True, "id": number, "fill": True, "slice": source, "corners": corners(*target)})
    if guide is not None:
        result["guide"] = {"image": str(guide), "opacity": 0.75}
    return result


def outputs(word):
    world = [("", [0.0, 0.0, 1.0, 1.0], (0.25, 0.0, 0.5, 0.5)), (word("Left screen", "Linke Wand"), [0.0, 0.0, 0.3, 1.0], (0.0, 0.0, 0.25, 0.5)), (word("Right screen", "Rechte Wand"), [0.7, 0.0, 0.3, 1.0], (0.75, 0.0, 0.25, 0.5))]
    club = [("", [0.02, 0.06, 0.2, 0.88], (0.0, 0.0, 0.25, 1.0)), (word("Main wall", "Hauptwand"), [0.26, 0.2, 0.48, 0.6], (0.25, 0.0, 0.5, 1.0)), (word("Right tower", "Turm rechts"), [0.78, 0.06, 0.2, 0.88], (0.75, 0.0, 0.25, 1.0))]
    return [output("Output 1", world, TEMPLATE), output("Output 2", club)]


def line_up(word):
    return [
        {"id": 1, "name": "DJ Opal", "time": "21:00", "deck": 1, "column": 1},
        {"id": 2, "name": "DJ Nova", "time": "22:00", "deck": 2, "column": 1},
        {"id": 3, "name": "DJ Kestrel", "time": "23:00", "deck": 3, "column": 1, "logo": "Image: Kestrel Logo", "colors": [[0.95, 0.45, 0.15], [0.15, 0.75, 0.85]], "note": word("Comes over the stream, ready from 22:50", "Kommt über den Stream, ab 22:50 bereit")},
        {"id": 4, "name": "DJ Mira", "time": "00:30", "deck": 5, "column": 1},
    ]


def looks(word):
    plan = ((word("Calm", "Ruhig"), 5, 8.0, 0.2), (word("Build-up", "Aufbau"), 3, 4.0, 0.45), (word("Peak time", "Höhepunkt"), 1, 8.0, 0.95), (word("Last song", "Letzter Song"), 6, 12.0, 0.7))
    result = []
    for name, color, seconds, share in plan:
        levels = (1.0, share, 0.8 * share, 0.6 * share)
        result.append({"name": name, "color": color, "time": seconds, "layers": [{"index": row, "values": {"opacity": level}} for row, level in enumerate(levels)], "master": {"values": {"level": 1.0}}})
    return {"list": result, "blend": [0, 2]}


def evening(word):
    slots = []
    for index, (name, second, rows) in enumerate(DECKS):
        slot = {"slot": index, "name": name}
        if index != 1:
            slot.update(layers=layers(rows, second), master=master())
        slots.append(slot)
    slots.append({"slot": 4, "name": word("Closing", "Schluss"), "layers": layers([[None] * 8] * 4, 1.0), "master": master()})
    slots.append({"slot": 5, "name": word("Stage", "Bühne"), "layers": layers(STAGE_DECK, 1.0, ("Normal",) * 4), "master": {"level": 1.0, "fx": []}})
    return {
        "app": "NyrexVJ",
        "format": 2,
        "name": word("Friday Night", "Freitagnacht"),
        "bpm": 128.0,
        "beatsPerBar": 4,
        "resolution": [960, 540],
        "layers": layers(DECKS[1][2], DECKS[1][1]),
        "master": master(),
        "decks": {"active": 1, "settings": {"seconds": 0.5, "transition": "Fade"}, "slots": slots},
        "looks": looks(word),
        "lineup": {"title": "", "djs": line_up(word), "playing": 2, "since": int(time.time()) - ON_AIR_MINUTES * 60},
    }


def rules():
    pairs = [
        ({"kind": "input-lost"}, "output/emergency"),
        ({"kind": "clock-time", "clock": 23 * 60 + 59}, "column/8"),
        ({"kind": "silence", "span": 20}, "column/7"),
    ]
    nodes = []
    for number, (event, target) in enumerate(pairs):
        first = number * 2 + 1
        nodes.append({"id": first, "type": "event", "interval": 300, "x": 40, "y": 40 + 120 * number, **event})
        nodes.append({"id": first + 1, "type": "action", "in": [first, 0], "target": target, "mode": "value", "value": 1.0, "when": "any", "x": 320, "y": 40 + 120 * number})
    return {"version": 1, "nodes": nodes}


def block(source, start, length, color, fade_in=0, fade_out=0, offset=0):
    result = {"start": start * BEAT, "length": length * BEAT, "source": source, "color": color}
    for name, beats in (("fadeIn", fade_in), ("fadeOut", fade_out), ("offset", offset)):
        if beats:
            result[name] = beats * BEAT
    return result


def timeline(word):
    green, blue, violet, pink = [0.2, 0.55, 0.52], [0.26, 0.42, 0.7], [0.55, 0.36, 0.72], [0.62, 0.26, 0.45]
    tracks = [
        {"name": word("Background", "Hintergrund"), "kind": "clip", "target": 1, "color": [0.3, 0.75, 0.62], "blocks": [block("Synthwave", 0, 16, green, 2, 4, 8), block("Kaleido", 16, 16, blue, 4, 2), block("Tunnel", 32, 16, green, 2, 4)]},
        {"name": word("Overlay", "Darüber"), "kind": "clip", "target": 2, "color": [0.33, 0.52, 0.85], "blocks": [block("Laser Fan", 8, 12, violet, 2, 2), block("Starfield", 26, 16, violet, 4, 4)]},
        {"name": word("Effects", "Effekte"), "kind": "effect", "target": 0, "color": [0.8, 0.33, 0.55], "blocks": [block("Glow", 12, 8, pink, 4, 2), block("Kaleidoscope", 30, 10, pink, 2, 2)]},
    ]
    points = ((8, 0.0, "smooth"), (12, 0.9, "smooth"), (20, 0.3, "smooth"), (26, 0.3, "smooth"), (32, 1.0, "smooth"), (42, 0.0, "linear"))
    return {
        "version": 1,
        "length": 48 * BEAT,
        "loop": {"enabled": False, "start": 0.0, "end": 0.0},
        "grid": {"unit": "beats", "bpm": 128.0, "beatsPerBar": 4, "offset": 0.0},
        "tracks": tracks,
        "lanes": [{"target": "layer/2/opacity", "muted": False, "keys": [{"seconds": beat * BEAT, "value": value, "shape": shape} for beat, value, shape in points]}],
    }


def cues():
    return {"version": 1, "cues": [{"seconds": 16 * BEAT, "target": "layer/3/clip/2", "value": 1.0}, {"seconds": 32 * BEAT, "target": "record/toggle", "value": 1.0}]}


def text(word):
    return {
        "format": "nyrexvj-text",
        "version": 1,
        "text": word("FRIDAY\nNIGHT", "FREITAG\nNACHT"),
        "font": "Sans Bold",
        "size": 0.32,
        "align": "center",
        "vertical": "middle",
        "color": "gradient",
        "colorA": [1.0, 0.85, 0.35],
        "colorB": [1.0, 0.25, 0.45],
        "gradientAngle": 90.0,
        "outline": 0.6,
        "outlineColor": [0.05, 0.05, 0.15],
        "glow": 0.8,
        "glowColor": [0.35, 0.65, 1.0],
        "animation": "none",
    }


def chain(word):
    def slot(effect, *values):
        return {"effect": effect, "enabled": True, "params": list(values)}

    empty = (0.5, 0.5, 0.5, 0.5)
    return {
        "format": "nyrexvj-chain",
        "version": 1,
        "description": word("Glow with a mirrored kaleidoscope, a good start for dark scenes", "Glow mit einem gespiegelten Kaleidoskop, ein guter Anfang für dunkle Szenen"),
        "slots": [slot("Glow", 0.7, 0.5, 0.25, 0.0), slot("Kaleidoscope", 0.6, 0.5, 0.5, 0.5), slot(None, *empty), slot(None, *empty)],
    }


def scene(name, objects, lights, camera=None):
    result = {
        "format": "nyxscene",
        "version": 7,
        "name": name,
        "look": {"antialias": 4, "glow": {"on": True, "strength": 0.4}, "fog": {"on": True, "color": [0.0, 0.0, 0.0], "start": 3.0, "density": 0.25}},
        "objects": objects,
        "lights": lights,
    }
    if camera is not None:
        result["camera"] = camera
    return result


def floor(word, height=-0.8):
    return {"name": word("Floor", "Boden"), "kind": "plane", "framing": False, "position": [0.0, height, 0.0], "scale": [6.0, 1.0, 6.0], "material": {"color": [0.1, 0.1, 0.13], "metallic": 0.0, "roughness": 0.35, "doubleSided": True}}


def main_light(word):
    return {"name": word("Main light", "Hauptlicht"), "type": "directional", "position": [0.5, 0.8, 0.6], "color": [1.0, 1.0, 1.0], "intensity": 3.0, "shadow": True}


def gold_sphere(word):
    sphere = {"name": word("Sphere", "Kugel"), "kind": "sphere", "material": {"color": [0.9, 0.55, 0.15], "metallic": 1.0, "roughness": 0.25}}
    spot = {"name": word("Spotlight", "Scheinwerfer"), "type": "spot", "position": [1.6, 2.6, 1.6], "target": [0.0, 0.0, 0.0], "color": [0.35, 0.65, 1.0], "intensity": 40.0, "angle": 40.0, "softness": 0.3, "beam": 0.6, "shadow": True}
    return scene(word("Gold sphere", "Goldkugel"), [sphere, floor(word)], [main_light(word), spot])


def led_wall(word):
    picture = {"source": "below", "use": "light", "fit": "fill", "light": 1.0}
    wall = {"name": word("LED wall", "LED-Wand"), "kind": "cube", "scale": [3.2, 1.8, 0.1], "material": {"color": [0.05, 0.05, 0.06], "metallic": 0.0, "roughness": 0.45, "picture": picture}}
    return scene(word("LED wall", "LED-Wand"), [wall, floor(word, -1.0)], [main_light(word)])


def write_scene(path, content):
    data = json.dumps(content, ensure_ascii=False, indent=2).encode("utf-8")
    name = b"scene.json"
    head = b"NYXCLIP1" + struct.pack("<II", 1, 1)
    entry = struct.pack("<H", len(name)) + name
    start = len(head) + len(entry) + 8 + 8 + 32
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(head + entry + struct.pack("<QQ", len(data), start) + hashlib.sha256(data).digest() + data)


def write_wipe(path):
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg is None:
        print("ffmpeg is missing, the picture of the video transition has no video", file=sys.stderr)
        return
    width, height = WIPE_SIZE
    slant = height // 3
    band = width
    strip = Image.new("RGBA", (band + slant, height), (0, 0, 0, 0))
    draw = ImageDraw.Draw(strip)
    draw.polygon([(slant, 0), (band + slant, 0), (band, height), (0, height)], fill=(16, 20, 34, 255))
    for offset, color in ((0, (242, 115, 38, 255)), (band - 26, (38, 191, 217, 255))):
        draw.polygon([(slant + offset, 0), (slant + offset + 26, 0), (offset + 26, height), (offset, height)], fill=color)
    logo = Image.open(KIT / "pictures" / "Kestrel Logo.png").convert("RGBA").resize((width * 2 // 3, height * 2 // 3), Image.LANCZOS)
    strip.alpha_composite(logo, ((band + slant - logo.width) // 2, (height - logo.height) // 2))
    count = WIPE_RATE * WIPE_SECONDS
    path.parent.mkdir(parents=True, exist_ok=True)
    command = [ffmpeg, "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", f"{width}x{height}", "-r", str(WIPE_RATE), "-i", "-", "-c:v", "png", "-pred", "none", str(path)]
    with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
        for index in range(count):
            frame = Image.new("RGBA", WIPE_SIZE, (0, 0, 0, 0))
            left = round(-strip.width + (width + strip.width) * index / (count - 1))
            frame.paste(strip, (left, 0))
            encoder.stdin.write(frame.tobytes())
        encoder.stdin.close()
    if encoder.returncode != 0:
        print("the video of the video transition could not be written", file=sys.stderr)


def common_settings(lang):
    return {"language": lang, "uiScale": 1.0, "uiAutoScale": False, "checkUpdates": False, "showTimings": False, "gpuParticles": True, "offlineEnabled": True}


def evening_settings(lang, word):
    settings = common_settings(lang)
    settings.update(
        timelineEnabled=True,
        eventMode="live",
        outputs=outputs(word),
        cover={"clip": "Image: Club Logo", "color": [0.0, 0.0, 0.0], "fade": 0.4, "byItself": False, "afterSeconds": 5.0, "stillFade": 1.0, "inRecording": True},
        dmx={"stripEnabled": False, "stripAtTop": True, "stripPadUniverses": True, "lanes": [], "input": {"kind": "artnet", "artnetFirst": 0, "sacnFirst": 1, "universes": ["max", "input", "input"], "loss": "hold", "lossSeconds": 3.0, "fadeSeconds": 2.0, "toOutputs": False}},
    )
    return settings


def prepare(run, lang, data):
    def word(english, german):
        return german if lang == "de" else english

    (data / "media").mkdir(parents=True, exist_ok=True)
    for picture in ("Club Logo.png", "Kestrel Logo.png"):
        shutil.copy(KIT / "pictures" / picture, data / "media" / picture)
    (data / "shaders").mkdir(exist_ok=True)
    shutil.copy(ROOT / "docs" / "shaders" / "transition_iris.glsl", data / "shaders" / "transition_iris.glsl")
    show = evening(word)
    for name in (word("Friday Night", "Freitagnacht"), word("New Year", "Silvester")):
        write(data / "presets" / f"{name}.json", {**show, "name": name})
    for name in (word("Old test", "Alter Test"), word("Summer party", "Sommerfest")):
        write(data / "presets" / "trash" / f"{name}.json", {**show, "name": name})
    if run == "tour":
        write(data / "settings.json", common_settings(lang))
        write(data / "texts" / f"{show['name']}.nyxtext", text(word))
        write(data / "chains" / "Neon Glow.nyxchain", chain(word))
        for content in (gold_sphere(word), led_wall(word)):
            write_scene(data / "clips" / f"{content['name']}.nyxclip", content)
        return
    shutil.copy(KIT / "pictures" / TEMPLATE.name, TEMPLATE)
    name = word("Logo wipe", "Logo-Wechsel")
    write_wipe(data / "media" / f"{name}.mov")
    write(data / "transitions" / f"{name}.nyxwipe", {"format": "nyrexvj-video-transition", "version": 1, "kind": "stinger", "clip": f"Video: {name}", "cut": 0.5, "softCut": 0.0, "blackIsClear": False, "fit": "fill", "ownLength": True, "sound": False, "soundDb": 0.0})
    write(data / "settings.json", evening_settings(lang, word))
    write(data / "autosave.json", show)
    write(data / "events.json", rules())
    write(data / "timeline.json", timeline(word))
    write(data / "cues.json", cues())


def connect(data, run, source, address):
    path = data / "settings.json"
    settings = json.loads(path.read_text(encoding="utf-8"))
    if source:
        settings["audioDevice"] = source
    if run == "evening":
        target = {"url": address, "on": True, "name": "World"}
        settings["streamOut"] = {"url": address, "profile": 1, "codec": "h264", "width": 1280, "height": 720, "fps": 30, "quality": 60, "targets": [target], "service": "vrchat", "rateMode": 1, "bitrate": 3000, "keyframeMs": 1000, "sound": "1" if source else "tone", "soundBitrate": 192}
        secrets = data / "stream_secrets.json"
        write(secrets, {"format": "nyrexvj-stream-secrets", "version": 1, "entries": {}, "output": {"key1": {"address": address, "values": ["example"]}}})
        secrets.chmod(0o600)
    write(path, settings)
