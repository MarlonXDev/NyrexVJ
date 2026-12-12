# Compatibility

What NyrexVJ is known to work with, what is known not to, and what nobody has tried. Every row says how it is known. A row is never "works" because it should.

Nothing in this document was measured on a real graphics card, a real projector or a real network. The test machine of the automated runs is a Linux container with two processor cores, Mesa llvmpipe (software OpenGL), no graphics card and no display. The words below mean this:

| Word | Meaning |
| --- | --- |
| tested on hardware | A person ran a manual test of [tests/hardware/matrix.json](../tests/hardware/matrix.json) on a real machine and recorded it in [tests/hardware/results.json](../tests/hardware/results.json) with system, driver, resolution, clips, effects and duration. |
| automated | A test ran with software OpenGL, fake libraries or test sources. It shows that the code does what it was written to do. It does not show that a graphics card, a driver or a device does. |
| implemented | The code exists. Nothing was recorded. |
| untested | Nobody has tried it. This is the state of every combination that is not in a table below as tested. |

How a run is classed (software, virtual machine or a renderer that may be a real card) and which gates a release has to pass is in [RELEASE.md](RELEASE.md). Known problems with steps to reproduce are in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## Graphics cards and operating systems

The table is generated from the results file by `python3 scripts/check_test_matrix.py --write`. It counts the manual tests that were recorded as passed on hardware for that card and system, out of all manual tests that exist for that system, and keeps software OpenGL on its own row so that it cannot be mistaken for a card.

<!-- vendors:start -->
| Graphics card | Windows | Linux |
| --- | --- | --- |
| NVIDIA | no hardware run recorded | no hardware run recorded |
| AMD | no hardware run recorded | no hardware run recorded |
| Intel | no hardware run recorded | no hardware run recorded |
| Software OpenGL (CI, containers, virtual machines) | software OpenGL, automated 0 of 445 checks, not hardware | software OpenGL, automated 352 of 442 checks, not hardware, failures recorded |
<!-- vendors:end -->

Reading it today: no hardware run is recorded for any card on any system. The program is built and unit tested on Windows, Linux and macOS for every change. It was run (self tests, soak, screenshots) on Linux with software OpenGL and on macOS with the Apple software renderer only. A step of the Windows job now tries to start `NyrexVJ.exe` through `scripts/smoke_run.py` (informational, see [RELEASE.md](RELEASE.md)); no result of that step is recorded here yet, so nothing is known about the program running on Windows.

Operating systems and builds:

| System | Built in the continuous build | Run by a test | Notes |
| --- | --- | --- | --- |
| Windows 10 and 11, 64 bit | Yes, `windows-latest`, 64 bit, with FFmpeg when it can be downloaded | The unit tests (`ctest`) and the Python checks. An informational step starts `NyrexVJ.exe` with `scripts/smoke_run.py` (shader check, short soak, screenshot, crash control); no run of it is recorded | A hosted Windows runner has no graphics card, so the step may end with `no-context` (no OpenGL 3.3 core context), and it cannot show anything about a real driver. No self test and no long soak run on Windows. Spout, the Windows system information of the reports, the driver counters of `scripts/measure_live.py` and hot plugging are manual. |
| Linux, 64 bit, glibc 2.35 or newer | Yes, Ubuntu 22.04 | Unit tests, self tests, soak smoke tests, on Mesa llvmpipe | `scripts/check_linux_deps.sh` checks that the file needs no newer glibc symbols than 2.35. No Wayland-only run: the build uses X11. |
| macOS 11 or newer, Apple silicon and Intel | Yes, `macos-15` (arm64) and `macos-15-intel` (x86_64), joined into one app with FFmpeg inside | The unit tests (`ctest`) on both. The program is started with the Apple software renderer, because the Mac runners have no graphics card: shader check, API self test, plugin self tests in process and isolated, two screenshots. The full shader self test runs in its own job on arm64 | Not signed and not notarized. No run on a real Mac with a graphics card. Syphon, Core Audio, Core MIDI, cameras through AVFoundation, VideoToolbox and the self update were never tried with real programs and devices. The timers of the Mac runners are too coarse for the timing checks, so `tests/timer_probe.hpp` skips those checks there and says so in the test output. |

The display scale (the 4.00 limit of interface size times display scale) was checked only through `Xft.dpi` on a virtual X server (`scripts/test_x11_display_scale.py`), and the window size, position and maximised state only on a blank virtual X server and under openbox (`scripts/test_window_state.py`). Windows (per monitor DPI), Wayland, a real 4K or ultrawide monitor, two monitors with different scales and a window moved between them were not run (`M-UISCALE-1`, `M-UISCALE-2`).

## Video codecs and decode paths

The self test `NyrexVJ --video-selftest tests/data` decodes each test clip on the processor and through the route the program picks, compares the pictures and fails if they differ more than a limit. Its result on the build machine (Linux, llvmpipe, FFmpeg decoders in software, no hardware decoder) was **passed for all 27 clips**:

| File | Decoder | Route | Mean difference | Worst difference |
| --- | --- | --- | --- | --- |
| `test_cs_2020_444_10.mp4` | hevc | gpu convert | 0.00 | 2 |
| `test_cs_2020_full10.mp4` | hevc | gpu convert | 1.74 | 82 |
| `test_cs_2020_limited10.mp4` | hevc | gpu convert | 1.87 | 94 |
| `test_cs_601_limited.mp4` | h264 | gpu convert | 2.50 | 114 |
| `test_cs_709_full.mp4` | h264 | gpu convert | 2.40 | 106 |
| `test_dxv_dxt1.mov` | dxv | cpu rgba | 0.00 | 0 |
| `test_flow_30.mp4` | h264 | gpu convert | 0.87 | 18 |
| `test_flow_60.mp4` | h264 | gpu convert | 0.86 | 17 |
| `test_flow_cut.mp4` | h264 | gpu convert | 0.87 | 18 |
| `test_flow_vfr.mp4` | h264 | gpu convert | 0.87 | 18 |
| `test_h264.mp4` | h264 | gpu convert | 2.42 | 108 |
| `test_h264_422_10.mp4` | h264 | gpu convert | 1.91 | 87 |
| `test_h264_444.mp4` | h264 | gpu convert | 0.00 | 2 |
| `test_hap.mov` | HAP direct upload | compressed direct | 0.27 | 3 |
| `test_hap_alpha.mov` | HAP direct upload | compressed direct | 0.02 | 3 |
| `test_hap_chunks.mov` | HAP direct upload | compressed direct | 0.27 | 3 |
| `test_hap_plain.mov` | HAP direct upload | compressed direct | 0.27 | 3 |
| `test_hap_q.mov` | HAP direct upload | compressed direct | 0.61 | 24 |
| `test_hdr_hlg.mp4` | hevc | gpu convert | 1.87 | 94 |
| `test_hdr_hlg_meta.mp4` | hevc | gpu convert | 1.80 | 89 |
| `test_hdr_pq.mp4` | hevc | gpu convert | 1.87 | 94 |
| `test_hdr_pq_709.mp4` | hevc | gpu convert | 1.87 | 103 |
| `test_hdr_pq_meta.mp4` | hevc | gpu convert | 1.20 | 90 |
| `test_hevc10.mp4` | hevc | gpu convert | 1.69 | 98 |
| `test_index_h264.mp4` | h264 | gpu convert | 1.07 | 3 |
| `test_prores_alpha.mov` | prores | gpu convert | 0.00 | 2 |
| `test_ycocg.mkv` | ffv1 | gpu convert | 0.00 | 0 |

"Route" is what the program chose: `gpu convert` sends the colour planes to the graphics card and converts there, `compressed direct` uploads HAP blocks without decoding, `cpu rgba` lets FFmpeg convert on the processor (DXV). The difference columns compare the picture of that route with FFmpeg's own conversion, per colour channel out of 255, over the whole picture (mean) and for the single worst pixel. A clip passes when the mean difference is under 4, the route is the expected one and the picture is not black. The worst pixel is only reported, it has no limit. The clips are small synthetic test files, so these numbers say nothing about real footage.

What this does not say: nothing here was run through NVDEC, D3D11VA, DXVA2, VAAPI or any other hardware decoder, because the machine has none. The hardware paths exist in the program and are covered by the manual test `M-FF-1`. HDR files (PQ, HLG) are detected; they are tone mapped to SDR only when Tone map HDR videos to SDR is on and the graphics card converts them, otherwise they are shown without tone mapping. Their MaxCLL and mastering display are read and shown, see [COLOR.md](COLOR.md) and [MEDIA.md](MEDIA.md). The sound of videos plays only when Clip sound is turned on, see [CLIP_AUDIO.md](CLIP_AUDIO.md), and it was not run through a real sound device. A video that is cut off may stay silent without a message, see [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

Containers and codecs other than these are decoded if the FFmpeg build can decode them, and are untested.

## Inputs, outputs and the PCs around the program

| Link | Automated evidence | Not tested | Manual test |
| --- | --- | --- | --- |
| Spout output and input (Windows only) | Built in the Windows job, never run. `--spout-test-pattern` and `nvj_output_tests` cover the parts that do not need Spout | Any Spout receiver or sender, OBS, Unreal, Unity, VRChat capture | `M-SPOUT-1`, `M-SPOUTIN-1` |
| NDI output and input | `nvj_ndi_tests`, `nvj_ndi_receive_tests`, `nvj_ndi_v3_tests`, `nvj_live_tests`, `--output-selftest` and `--live-selftest` against a fake NDI library, and compile time layout checks against the numbers of the repository | The real NDI runtime, the official header, a network, another NDI program | `M-NDIOUT-1`, `M-NDIIN-1` |
| MIDI input, clock and feedback | `nvj_midi_clock_tests`, `nvj_control_tests`, `nvj_linux_midi_tests` with a fake ALSA, `--midi-inject` | A real controller or interface, Windows MIDI | `M-MIDI-1` |
| OSC input and output | `nvj_control_tests` | Unreal Engine, TouchOSC, VRChat | none yet, see the OSC rows of [INTERFACES.md](INTERFACES.md) |
| Art-Net / DMX | `nvj_venue_tests`, `nvj_control_tests` | A real node, a lighting desk, a fixture | `M-ART-1` |
| Projectors, several displays, hot plugging | `nvj_output_tests`, `nvj_frame_lock_tests`, `--output-selftest` (output window logic, slices, warp, blending, frame lock), `scripts/test_display_hotplug.py` on a virtual X server | Any real projector or display, unplugging one during a show, two displays with the same name | `M-DISP-1` |
| Cameras and capture cards | `nvj_camera_tests`, `nvj_live_tests` with fake sources | A real camera or capture card | `M-CAM-1` |
| Several PCs: sync and hot standby | `nvj_netsync_tests`, `nvj_failover_tests`, self tests, two processes on one PC | Two real PCs, a real network, a pulled cable | `M-SYNC-1` and the areas for multi-PC sync and hot standby |
| Running next to VRChat | `scripts/measure_live.py` can sample both | Any run next to VRChat | `M-VRC-1` |
| Recording | `nvj_record_tests`, `--record-selftest` | Hardware encoders | `M-RECORD-1` to `M-RECORD-5` |

The manual tests are written out in `tests/hardware/matrix.json` and listed with their status in [TESTING.md](TESTING.md).

## Live runs and faults

What a show on a real PC has to survive, what runs automatically for it today, and what only a person with the hardware can do. Every manual line below is **not run**: nothing was run on a graphics card, on Windows, with VRChat or OBS, or with a real display, driver, audio device or network fault. The protocol sheet for the manual tests is [templates/live-hardware-protocol.md](templates/live-hardware-protocol.md).

| Scenario | Automated evidence | Not tested | Manual test |
| --- | --- | --- | --- |
| The program starts and draws (Linux) | `scripts/smoke_run.py` in the Linux job on software OpenGL: shader check, a 10 s soak through the `smoke` gate, a screenshot read back (black fails), `--crash-test` and the start after it; `scripts/test_smoke_run.py` against stand-in programs | A real graphics card | `M-LIVE-1` (on Windows) |
| The program starts and draws (Windows) | The informational Windows step of the same script; no result recorded | Any Windows run | `M-LIVE-1`, check `A-LIVE-3` |
| Runs of 2 and 8 hours | Soak up to 7200 s on software OpenGL (the manual workflow `soak`); the percentiles of a simulated 8 hour run at 144 frames per second in `nvj_soak_tests` | Any run of 2 or 8 hours on a graphics card, 8 hours anywhere | `M-LIVE-2`, `M-LIVE-3` |
| NVIDIA RTX 4080 at 1920 x 1080 and 144 frames per second, and at 3840 x 2160 and 60, next to VRChat and OBS | `scripts/measure_live.py` can sample several processes | Any run on that card, with VRChat or with OBS | `M-LIVE-4`, `M-LIVE-5` |
| A display or projector unplugged | `scripts/test_display_hotplug.py` switches the screen of a virtual X server off and on (RandR) and checks that an output window waits in a window and goes back to full screen, and `resolveMonitor` is tested in `nvj_output_tests` (`A-DISP-4`), see KI-2 | Any real unplugging, on Windows or Linux, what a window manager does with the waiting window | `M-LIVE-6`, `M-DISP-1` |
| A driver reset | `nvj_gpu_health_tests` test the status function and the save, auto-save and restart chain with fake actions (`A-RENDER-6`); the detection stays off on software OpenGL, see KI-3 | A real reset (Win+Ctrl+Shift+B, a timeout), whether real drivers accept the robustness hint with shared contexts | `M-LIVE-7`, `M-RQ-3` |
| The audio device lost | `nvj_audio_hub_tests` with fake devices that go away and return | A real device | `M-LIVE-8`, `M-AIN-1` |
| The network lost | `nvj_netsync_tests`, `nvj_ndi_receive_tests` and the stream tests on the loopback interface | A real cable, switch or Wi-Fi | `M-LIVE-9`, `M-MS-1` to `M-MS-5`, `M-STREAM-1` to `M-STREAM-5` |
| A black or frozen picture during a long run | One screenshot in the smoke run | Anything during a soak, see KI-44 | `M-LIVE-2` to `M-LIVE-5` (look at the output) |

## File formats: older and newer files

The rules for every file and protocol are in [INTERFACES.md](INTERFACES.md). The test `nvj_compat_tests` checks the behaviour of the code today with files kept in `tests/data/compat`:

| Format | Number in the file | An older shape | A newer shape |
| --- | --- | --- | --- |
| Preset and session (`presets/*.json`, `autosave.json`) | `format` 2, written, not checked | A file with only a `layers` list loads with defaults for everything else | Unknown keys are ignored. They are lost when the preset is saved again (read from the code). There is no refusal, so a preset that needs something the older program lacks loads without it and without a message |
| Settings (`settings.json`) | none | A file with a few keys loads, the rest stay at their defaults, values off the allowed steps snap to the nearest step (read from the code) | Unknown keys are ignored and dropped on the next save. A file that is not JSON loads nothing and the defaults apply |
| Venue setup (`venues/*.json`) | `version` 1, checked | A file without a version loads | Refused with the message "This venue setup was made with a newer version of NyrexVJ" |
| Controller profile (`*.json` with `nyrexvj-midi-profile`) | `version` 1, checked | A file without a version is refused with "The profile has no valid version" | Refused with "The profile was written by a newer version of NyrexVJ" |
| Cue list (`cues.json`) | `version` 1, written, not checked | A cue without a value gets 1.0 | Unknown keys are ignored |
| Show timeline (`timeline.json`) | `version` 1, written, not checked | A key without a shape is a linear key, a file without a loop has none | Unknown keys are ignored |
| Show and community packages, clip packs, scene documents | version numbers, checked | see [INTERFACES.md](INTERFACES.md) | Refused with a message that names the version (read from the code; not part of `nvj_compat_tests`) |

Two kinds of fixtures are kept. Files named `*_v0.50.0.json` were written by the code of 0.50.0 and are frozen: the test loads them, checks values, and checks that the current code writes the same JSON again, so a change of the writer fails the test until somebody writes fixtures for the new version on purpose. Files named `*_older*.json` or `venue_no_version.json` were written by hand to show an older shape. **They were not written by an older release.** They show what the loader accepts today, not what 0.30.0 really wrote. No file of an older release has been collected yet; when one comes in, it belongs into `tests/data/compat` with the release number in its name.

Since 0.81.0 the settings fixture is `settings_v0.81.0.json` (the keys `mixxxEnabled`, `mixxxDevice` and `mixxxDeck` and the clock mode `mixxx` were added); `settings_v0.80.0.json` (the keys `linkEnabled`, `linkQuantum`, `linkSendTempo` and `linkStartStop` and the clock mode `link`), `settings_v0.79.0.json` (the keys `audioMain`, `audioRecorder`, `audioInput1Mix`, `audioReconnect` and `audioInputs`), `settings_v0.64.0.json` and `settings_v0.50.0.json` are kept and loaded as settings files of earlier releases, with the new keys at their defaults. Since 0.64.0 the settings fixture had been `settings_v0.64.0.json` (five audio keys were added).

What nobody has checked: opening a file of 0.49.0 or older on a real user's machine with real media, and opening a 0.50.0 preset in an older program.
