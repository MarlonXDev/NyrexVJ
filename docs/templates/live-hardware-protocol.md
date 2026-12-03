# Live hardware protocol

For the tests `M-LIVE-1` to `M-LIVE-9` in `tests/hardware/matrix.json`: the smoke run on a real Windows PC, the two hour and eight hour soaks, the RTX 4080 runs next to VRChat and OBS, and the live faults (display, driver reset, audio, network). Copy this file, fill it in while you test, and keep it with `soak.json`, `device.json`, `parallel.json` and `smoke-report.json`.

Every block starts with the result **not run**. Change it only when you really ran the test, and then to **passed** or **failed**. Write only what you saw. Leave a field empty rather than guessing it. A run on a virtual machine, on software OpenGL or on a card you did not name does not count as a hardware run, and `scripts/check_test_matrix.py` refuses it.

## The machine

| Item | Value |
| --- | --- |
| Tester | |
| Date | |
| NyrexVJ version, build number and SHA-256 of the file | |
| Operating system and version | |
| Processor and memory | |
| Graphics card and driver version (the RTX 4080 runs need an NVIDIA GeForce RTX 4080) | |
| Display or dummy plug, resolution and refresh rate | |
| Second display or projector, connection | |
| Audio interface | |
| Network (cable or Wi-Fi, switch, second PC) | |
| Power plan, sleep and screen saver switched off (yes or no) | |

## The programs next to NyrexVJ

| Item | Value |
| --- | --- |
| VRChat version, world and instance type | |
| How the NyrexVJ picture reaches the world (Spout or NDI) | |
| OBS Studio version, scene, output size and frame rate | |
| OBS encoder (for example NVENC), bitrate, recording or stream | |
| Other programs running (browser, recorder, chat) | |

## The show used

| Item | Value |
| --- | --- |
| Folder of the media (names and codecs) | |
| Resolution index and size (`--resolution`) | |
| Frame rate (`--soak SECONDS,FPS`) | |
| Effects and blend modes | |
| Scratch data folder (`NYREXVJ_DATA_DIR`) | |

## The tests

### M-LIVE-1 Smoke run on a Windows PC with a real graphics card

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at | |
| Command as run | |
| status, renderer and renderer_class of smoke-report.json | |
| Exit codes of the stages | |
| black_frame and mean brightness of the screenshot | |
| Crash report written by --crash-test, second start worked | |
| conditions.system of soak.json (Windows version, processor, memory) | |

What I saw:

### M-LIVE-2 Two hour soak

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at and ended at | |
| Command as run | |
| Exit code | |
| Gate output (profile hardware-release) | |
| Growth (RSS, GPU estimate, threads, handles) | |
| workMs p95, p99, max over the whole run | |
| worstIntervalMs, missedFrames, scheduleDriftSecondsPerHour | |
| VRAM curve of device.json | |

What I saw:

### M-LIVE-3 Eight hour soak

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at and ended at | |
| Command as run | |
| Exit code | |
| Gate output (profile hardware-release) | |
| Growth (RSS, GPU estimate, threads, handles) | |
| workMs p95, p99, max over the whole run | |
| worstIntervalMs, missedFrames, scheduleDriftSecondsPerHour | |
| VRAM curve of device.json | |
| Size of nyrexvj.log | |

What I saw:

### M-LIVE-4 RTX 4080, 1920 x 1080 at 144 frames per second, next to VRChat and OBS

| Item | With VRChat and OBS | Baseline without them |
| --- | --- | --- |
| Result (passed, failed, not run) | not run | not run |
| Gate output | | |
| workMs p95 and p99 | | |
| missedFrames and estimatedDroppedFrames | | |
| achievedFps | | |
| VRAM of the whole card | | |
| CPU and memory of NyrexVJ, VRChat, OBS | | |
| VRChat frame rate | | |
| OBS dropped frames | | |

What I saw:

### M-LIVE-5 RTX 4080, 3840 x 2160 at 60 frames per second, next to VRChat and OBS

| Item | With VRChat and OBS | Baseline without them |
| --- | --- | --- |
| Result (passed, failed, not run) | not run | not run |
| Gate output | | |
| workMs p95 and p99 | | |
| missedFrames and estimatedDroppedFrames | | |
| achievedFps | | |
| VRAM of the whole card | | |
| CPU and memory of NyrexVJ, VRChat, OBS | | |
| VRChat frame rate | | |
| OBS dropped frames | | |

What I saw:

### M-LIVE-6 Unplug and plug a display or projector

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Extended, fullscreen and duplicated: what the output window did | |
| Last lines of nyrexvj.log | |
| recovery/crash-report.txt present | |
| Frame time of the main window during the gap | |

What I saw:

### M-LIVE-7 Reset the graphics driver

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Picture came back (yes, no) and after how many seconds | |
| Program still running (yes, no), exit code if it ended | |
| recovery/crash-report.txt present | |
| Log lines after the reset | |

What I saw:

### M-LIVE-8 Lose the audio device

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Seconds until the input returned (unplugged, switched off) | |
| Picture kept running (yes, no) | |
| Log lines | |

What I saw:

### M-LIVE-9 Lose the network

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| State shown while the network was gone | |
| Seconds until the picture or the sync was back (30 seconds, 5 minutes) | |
| Memory of NyrexVJ before and after the long loss | |
| Log lines | |

What I saw:

## Entry for tests/hardware/results.json

Fill in one entry for every test that was run on the real machine, as shown in docs/TESTING.md, with `state` set to `hardware`, the tester, the evidence (the file names above) and `conditions` with system, driver, resolution, clips, effects and durationSeconds. Do not add an entry for a test that was not run. Then run `python3 scripts/check_test_matrix.py --write`.
