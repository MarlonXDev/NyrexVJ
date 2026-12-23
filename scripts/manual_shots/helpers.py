import ctypes
import json
import math
import os
import random
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time
import wave
from pathlib import Path

from PIL import Image

EVENING = 22 * 60 + 46
RATE = 48000
PLAYING = ("Google Chrome", "chrome")
SILENT = (("VLC media player", "vlc"), ("Discord", "discord"), ("Spotify", "spotify"))
STREAM_ADDRESS = "rtmp://localhost/live"
STREAM_KEY = "example"
LIGHT_PORT = 6454


def evening_zone():
    now = time.gmtime()
    ahead = (EVENING - now.tm_hour * 60 - now.tm_min) % 1440
    return f"NVJ-{ahead // 60}:{ahead % 60:02d}"


def write_music(path, bars=8):
    beat = 60 / 128
    count = int(RATE * beat * 4 * bars)
    noise = random.Random(4)
    samples = [0.0] * count
    for step in range(bars * 4):
        start = int(step * beat * RATE)
        for i in range(min(int(0.3 * RATE), count - start)):
            t = i / RATE
            samples[start + i] += 0.8 * math.sin(2 * math.pi * (48 * t + 9 * (1 - math.exp(-t * 32)))) * math.exp(-t * 11)
        half = start + int(beat * RATE / 2)
        for i in range(min(int(0.2 * RATE), count - half)):
            t = i / RATE
            bass = 0.3 if math.sin(2 * math.pi * (55, 65.4, 49, 58.3)[step // 8 % 4] * t) > 0 else -0.3
            samples[half + i] += bass * math.exp(-t * 7) + 0.2 * noise.uniform(-1, 1) * math.exp(-t * 55)
        if step % 2:
            for i in range(min(int(0.18 * RATE), count - start)):
                samples[start + i] += 0.3 * noise.uniform(-1, 1) * math.exp(-i / RATE * 22)
    frames = b"".join(struct.pack("<hh", value, value) for value in (int(max(min(sample * 0.75, 0.98), -0.98) * 32767) for sample in samples))
    with wave.open(str(path), "wb") as file:
        file.setnchannels(2)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(frames)


def hold_silent_players():
    pulse = ctypes.CDLL("libpulse.so.0")

    class Format(ctypes.Structure):
        _fields_ = [("format", ctypes.c_int), ("rate", ctypes.c_uint32), ("channels", ctypes.c_uint8)]

    for name in ("pa_threaded_mainloop_new", "pa_threaded_mainloop_get_api", "pa_context_new_with_proplist", "pa_proplist_new", "pa_stream_new"):
        getattr(pulse, name).restype = ctypes.c_void_p
    loop = ctypes.c_void_p(pulse.pa_threaded_mainloop_new())
    api = ctypes.c_void_p(pulse.pa_threaded_mainloop_get_api(loop))
    pulse.pa_threaded_mainloop_start(loop)
    kept = []
    for name, program in SILENT:
        pulse.pa_threaded_mainloop_lock(loop)
        labels = ctypes.c_void_p(pulse.pa_proplist_new())
        pulse.pa_proplist_sets(labels, b"application.name", name.encode())
        pulse.pa_proplist_sets(labels, b"application.process.binary", program.encode())
        context = ctypes.c_void_p(pulse.pa_context_new_with_proplist(api, name.encode(), labels))
        pulse.pa_context_connect(context, None, 0, None)
        pulse.pa_threaded_mainloop_unlock(loop)
        for _ in range(60):
            if pulse.pa_context_get_state(context) == 4:
                break
            time.sleep(0.05)
        pulse.pa_threaded_mainloop_lock(loop)
        sound = Format(3, RATE, 2)
        stream = ctypes.c_void_p(pulse.pa_stream_new(context, b"Sound", ctypes.byref(sound), None))
        pulse.pa_stream_connect_playback(stream, None, None, 1, None, None)
        pulse.pa_threaded_mainloop_unlock(loop)
        kept.append((context, stream, sound))
    while True:
        time.sleep(5)


class Sound:
    def __init__(self, work):
        self.folder = Path(work) / "sound"
        self.processes = []
        self.stop = threading.Event()
        self.source = ""

    def environment(self):
        return {"PULSE_SERVER": f"unix:{self.folder}/native"} if self.source else {}

    def __enter__(self):
        if not all(shutil.which(name) for name in ("pulseaudio", "pacat", "pactl")):
            print("PulseAudio is missing, the pictures of the sound show the demo signal", file=sys.stderr)
            return self
        shutil.rmtree(self.folder, ignore_errors=True)
        self.folder.mkdir(parents=True)
        self.folder.chmod(0o700)
        env = dict(os.environ, HOME=str(self.folder), XDG_RUNTIME_DIR=str(self.folder), PULSE_RUNTIME_PATH=str(self.folder), PULSE_SERVER=f"unix:{self.folder}/native")
        server = dict(env)
        server.pop("PULSE_SERVER")
        self.processes.append(subprocess.Popen(["pulseaudio", "--daemonize=no", "--exit-idle-time=-1", "--log-level=error", "-n", "-L", "module-null-sink sink_name=headphones sink_properties=device.description=Headphones", "-L", f"module-native-protocol-unix socket={self.folder}/native auth-anonymous=1"], env=server, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        ready = False
        for _ in range(60):
            time.sleep(0.25)
            ready = subprocess.run(["pactl", "info"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
            if ready:
                break
        if not ready:
            print("PulseAudio did not start, the pictures of the sound show the demo signal", file=sys.stderr)
            return self
        music = self.folder / "music.wav"
        write_music(music)
        self.processes.append(subprocess.Popen([sys.executable, str(Path(__file__).resolve())], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        name, program = PLAYING
        with wave.open(str(music), "rb") as sound:
            layout = [f"--rate={sound.getframerate()}", f"--channels={sound.getnchannels()}", "--format=s16le"]
            bars = sound.readframes(sound.getnframes())
        command = ["pacat", "--playback", *layout, f"--client-name={name}", f"--property=application.name={name}", f"--property=application.process.binary={program}"]
        player = subprocess.Popen(command, env=env, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.processes.append(player)

        def play():
            try:
                while not self.stop.is_set():
                    player.stdin.write(bars)
            except OSError:
                pass

        threading.Thread(target=play, daemon=True).start()
        self.source = f"app:{program}"
        return self

    def __exit__(self, *_):
        self.stop.set()
        for process in reversed(self.processes):
            process.terminate()
        for process in self.processes:
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()


class StreamServer:
    def __init__(self, wanted):
        self.wanted = wanted
        self.process = None
        self.address = os.environ.get("NYREXVJ_MANUAL_STREAM", STREAM_ADDRESS)

    def __enter__(self):
        if not self.wanted:
            return self
        ffmpeg = shutil.which("ffmpeg")
        if ffmpeg is None:
            print("ffmpeg is missing, the picture of the stream shows a server that does not answer", file=sys.stderr)
            return self
        self.process = subprocess.Popen([ffmpeg, "-loglevel", "error", "-listen", "1", "-i", f"rtmp://127.0.0.1:1935/live/{STREAM_KEY}", "-c", "copy", "-f", "null", "-"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return self

    def __exit__(self, *_):
        if self.process is not None:
            self.process.kill()
            self.process.wait()


class LightProgram:
    def __init__(self):
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.send, daemon=True)

    def send(self):
        sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        tick = 0
        while not self.stop.wait(1 / 30):
            tick += 1
            for universe in range(3):
                values = bytes(int((0.5 + 0.5 * math.sin(c * (0.05 + 0.03 * universe) + tick * 0.05)) * (230 if c % 16 < 11 else 40)) for c in range(512))
                header = b"Art-Net\0" + struct.pack("<H", 0x5000) + struct.pack(">H", 14) + bytes([tick % 255 + 1, 0, universe, 0]) + struct.pack(">H", 512)
                try:
                    sender.sendto(header + values, ("127.0.0.1", LIGHT_PORT))
                except OSError:
                    pass
        sender.close()

    def __enter__(self):
        self.thread.start()
        return self

    def __exit__(self, *_):
        self.stop.set()
        self.thread.join(timeout=5)


def demo_pack(binary, work, env):
    folder = Path(work) / "pack-demo"
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "presets").mkdir(parents=True)
    (folder / "shaders").mkdir()
    manifest = {
        "id": "neon-starter",
        "version": "1.2",
        "name": "Neon Starter Pack",
        "author": "NyrexFur",
        "description": "A few presets and a glow shader to get started.",
        "license": "MIT",
        "homepage": "https://example.invalid/neon",
        "nyrexvj": {"min": "0.40", "max": ""},
        "dependencies": [],
    }
    (folder / "pack.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    (folder / "LICENSE.txt").write_text("MIT License\n\nA demonstration package.\n", encoding="utf-8")
    (folder / "presets" / "Neon Pulse.json").write_text(json.dumps({"name": "Neon Pulse"}), encoding="utf-8")
    (folder / "shaders" / "glow.frag").write_text("void main() {}\n", encoding="utf-8")
    preview = Image.new("RGB", (260, 146))
    preview.putdata([(40 + x // 3, 20 + y, 120 + (x + y) // 4) for y in range(146) for x in range(260)])
    preview.save(folder / "preview.png")
    target = Path(work) / "neon-starter.nyxpack"
    result = subprocess.run([str(binary), "--pack-build", str(folder), str(target), "--pack-overwrite"], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    if result.returncode != 0 or not target.is_file():
        print(result.stdout.decode(errors="replace")[-600:], file=sys.stderr)
        raise SystemExit("the demonstration package could not be built")
    return target


if __name__ == "__main__":
    hold_silent_players()
