# Testing live stability and hardware

This page says what is tested automatically, what needs real hardware and what has been run on real hardware so far. Design and reasons: [ADR 0027](adr/0027-live-stability-and-hardware-test-matrix.md).

The short version: **no hardware result has been recorded yet.** Everything below that says "open" is open. Nothing in this project was run on a real NVIDIA, AMD or Intel graphics card, with a real projector, camera, MIDI controller, Art-Net node, DJ player or VRChat.

## The four states

| State | Meaning |
| --- | --- |
| n/a | The feature does not exist on that platform (Spout on Linux). |
| implemented | The feature exists. No run is recorded in `tests/hardware/results.json`. |
| automated | An automatic test ran and is recorded, without real hardware (software OpenGL, fake libraries, test sources). |
| hardware | A manual test ran on real hardware and is recorded with date, build, tester, environment and evidence. |

The continuous build runs the unit tests on Windows and on Linux for every change. Those runs are not copied into the results file: it records only runs that somebody documented on purpose. A cell therefore says "implemented" when nothing was recorded, even if a unit test covers part of it.

## Build and test commands

These are the commands of the continuous build (`.github/workflows/build.yml`), so a run on your own machine does what the runner does. The video part is optional: without the FFmpeg headers and libraries the program builds with `-DNYREXVJ_VIDEO=OFF` and the video tests are skipped. The Linux commands use the options of the build that produced the results in this project (release build, Ubuntu 22.04, software OpenGL on a virtual screen); the Windows commands are copied from the workflow and were not run on a Windows machine while this page was written.

Linux (CMake 3.21 or newer, a C++20 compiler, Ninja, Xvfb):

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DGLFW_BUILD_WAYLAND=OFF -DNYREXVJ_FFMPEG_ROOT=/path/to/ffmpeg-sdk
cmake --build build --parallel
Xvfb :99 -screen 0 1280x720x24 &
export DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1
mkdir -p build/ffmpeg && cp -a /path/to/ffmpeg-sdk/lib/*.so* build/ffmpeg/
export NYREXVJ_REQUIRE_VIDEO=1 LD_LIBRARY_PATH="$PWD/build/ffmpeg"
ctest --test-dir build --output-on-failure
export NYREXVJ_DATA_DIR=/tmp/nyrexvj-data
build/NyrexVJ --check-shaders
build/NyrexVJ --shader-selftest
```

Replace `-DNYREXVJ_FFMPEG_ROOT=...` by `-DNYREXVJ_VIDEO=OFF` and leave out the lines about `build/ffmpeg`, `NYREXVJ_REQUIRE_VIDEO` and `LD_LIBRARY_PATH` to build without video. On a machine with two cores, `ctest -j2` under `ulimit -s 1024` keeps the memory use of the tests low.

Windows (PowerShell, Visual Studio 2022 with the C++ workload, CMake 3.21 or newer):

```
cmake -S . -B build -A x64 -DNYREXVJ_FFMPEG_ROOT=C:\ffmpeg-sdk
cmake --build build --config Release --parallel
New-Item -ItemType Directory -Path build/Release/ffmpeg -Force | Out-Null
Copy-Item C:\ffmpeg-sdk\bin\*.dll build/Release/ffmpeg/
$env:NYREXVJ_REQUIRE_VIDEO = '1'
ctest --test-dir build -C Release --output-on-failure
$env:NYREXVJ_DATA_DIR = "$env:TEMP\nyrexvj-data"
build\Release\NyrexVJ.exe --check-shaders
build\Release\NyrexVJ.exe --shader-selftest
```

Without video, leave out `-DNYREXVJ_FFMPEG_ROOT`, the `Copy-Item` line and `NYREXVJ_REQUIRE_VIDEO`, and add `-DNYREXVJ_VIDEO=OFF`. The `ctest` and `--shader-selftest` runs open a window, so they need a desktop session or, on Linux, the virtual display above.

The checks on the repository itself need only Python 3 and run the same way on both systems (`python` instead of `python3` on Windows):

```
python3 -B scripts/check_i18n.py
python3 -B scripts/check_test_matrix.py
python3 -B scripts/build_manual_site.py --check
python3 -B scripts/test_measure_live.py
python3 -B scripts/check_release.py
python3 -B scripts/test_release_gate.py
python3 -B scripts/test_check_release.py
python3 -B scripts/test_check_test_matrix.py
python3 -B scripts/test_release_evidence.py
python3 -B scripts/release_evidence.py --check
python3 -B scripts/test_workflows.py
python3 -B scripts/test_smoke_run.py
python3 -B scripts/test_long_run.py
python3 -B scripts/test_run_sanitizers.py
python3 -B scripts/test_stagelinq_anonymise.py
python3 -B scripts/check_unreal_plugin.py
python3 -B scripts/test_check_unreal_plugin.py
```

At 0.108.0 the program also has three test entry points for the interface: `NyrexVJ --id-audit` walks the standard layout and the Outputs page and exits with 1 when two controls share an id (2 when the program was built without the Dear ImGui test engine hooks); `NYREXVJ_UITEST_SECTION=scale-audit` and `NYREXVJ_UITEST_SECTION=editor-keys` run one section of `--interface-uitest` alone (the scale audit takes 13 to 15 minutes on a loaded two core machine; `NYREXVJ_UITEST_LAYOUT_OUT` and `NYREXVJ_UITEST_LAYOUT_BASELINE` write and compare the structural layout file `tests/data/ui_layout_baseline.json`, which was written with llvmpipe and is not part of the continuous build); and `scripts/test_library_kind.py`, `scripts/test_x11_display_scale.py`, `scripts/test_window_state.py` and `scripts/test_display_hotplug.py` drive the program on a virtual X server (the last three need python-xlib, the window state test also openbox for three of its checks; without python-xlib or Xvfb the first two print `SKIP` and exit 0, and the hot plug script exits 77 and records the state "not run"). A self test that starts the program for the first time with an empty data folder should be given `--no-update-check`, and parallel self tests should each have their own `TMPDIR` and `NYREXVJ_DATA_DIR`: `--shader-selftest` uses a folder under `TMPDIR`, and runs side by side disturb each other.

`NYREXVJ_UITEST_SECTION=settings` runs only the checks of the settings window, the messages, the menu Window and live safety: every setting that the search knows must be on its page and every section of a page must be in the search (`src/app/settings_index.cpp`), a hit opens its page and is marked, Reset this page asks first, single keys do nothing while an editor is in front, and F8 asks before it closes the outputs. With `NYREXVJ_UITEST_SHOTS=FOLDER` it takes a picture of every page; `NYREXVJ_UITEST_LANG=CODE` adds the same pictures in a second language, which shows texts that are too long. `NYREXVJ_UITEST_SECTION=round6..visual` runs everything from the first to the last section named, to find what one section leaves behind for the next.

`NYREXVJ_UITEST_SECTION=event-canvas` runs only the window Event automation with its canvas. It opens and closes the window with 64 nodes in 15 turns of six frames and compares the frame times of each turn, so other work of the computer does not decide the result. `nvj_canvas_tests` drives the canvas that the event graph and the geometry graph share with mouse and keys of its own and needs no display.

The soak runs, the 4K smoke run and the other self tests are described under [Long runs](#long-runs---soak) and in the matrix below. A software renderer such as llvmpipe runs these commands, but its frame times say nothing about a graphics card.

## How the build server runs the tests

The `linux` job builds the program, runs `ctest`, the smoke run and the soak runs and packs the files. Right after the build it keeps the program, the plugins and two test helpers as the artifact `linux-selftest-build`. Four `linux-selftests` jobs then run the long self tests in parallel, each one part of `scripts/ci_selftests.sh`: part 1 the start, plugin, output, colour, collaboration and shader self tests, part 2 the network stream and recording tests, part 3 the two interface tests, the recovery and the library test, part 4 sync, standby, Unreal, 3D scenes, events, pixel mapping, video, restart and nodes. Every command of the former single step is in exactly one part. To run them on your own computer after a build: `bash scripts/ci_selftests.sh all` (or `1` to `4`), with a display and, for the video parts, `FFMPEG_SDK` set.

The Linux and the Windows job keep a compiler cache (ccache) between runs, so a run only compiles the files that changed. The version and the build number live in the generated header `nyrexvj_build_info.h`, which only the files that print them include, so a new build number does not make every file compile again. Windows builds with Ninja and the Visual C++ tools; the program is still in `build/Release`. When ccache cannot be downloaded the build runs without it.

## The matrix

The table is generated from `tests/hardware/matrix.json` and `tests/hardware/results.json` by `python3 scripts/check_test_matrix.py --write`. The script checks that every test it names exists (unit tests in `CMakeLists.txt`, options in `src/main.cpp`, scripts, documents, sources), that results are complete, and that the table below is current. A result marked `hardware` is refused when its environment names a software renderer or a virtual machine.

<!-- matrix:start -->
| Area | Windows | Linux | Automatic checks | Manual tests |
| --- | --- | --- | --- | --- |
| Rendering, shaders and 3D scenes on graphics card vendors | implemented | automated 5/6 | 6 | M-RENDER-1 open |
| Spout output to OBS, Unreal or VRChat capture (Windows) | implemented | n/a | 2 | M-SPOUT-1 open |
| Spout input from Unreal or Unity (Windows) | implemented | n/a | 1 | M-SPOUTIN-1 open |
| NDI output | implemented | automated 2/2 | 2 | M-NDIOUT-1 open |
| NDI input | implemented | automated 3/3 | 3 | M-NDIIN-1 open; M-NDIIN-2 open |
| Recording the final picture to a video file | implemented | automated 3/3 | 3 | M-RECORD-1 open; M-RECORD-2 open; M-RECORD-3 open; M-RECORD-4 open; M-RECORD-5 open |
| Cameras and capture cards | implemented | automated 2/3 | 3 | M-CAM-1 open |
| Several displays and projectors, hot plugging | implemented | automated 4/4 | 4 | M-DISP-1 open |
| MIDI controllers and MIDI clock | implemented | automated 2/3 | 3 | M-MIDI-1 open |
| Art-Net / DMX output | implemented | automated 2/2 | 2 | M-ART-1 open |
| DJ sync: Pro DJ Link, MIDI clock, timecode | implemented | automated 5/5 | 5 | M-SYNC-1 open |
| FFmpeg, hardware decoders and the fallback to the processor | implemented | automated 9/9 | 9 | M-FF-1 open; M-FF-2 open; M-FF-3 open; M-FF-4 open; M-FF-5 open; M-FF-6 open; M-FF-7 open; M-FF-8 open; M-FF-9 open; M-FF-10 open; M-FF-11 open; M-FF-12 open |
| Plugin errors, limits and recovery | implemented | automated 7/16 | 16 | M-PLG-1 open; M-PLG-2 open; M-PLG-3 open |
| Long shows: frame times, memory growth, threads and handles over time | implemented | automated 6/7 | 7 | M-SOAK-1 open; M-SOAK-2 open; M-SOAK-3 open; M-SOAK-4 open; M-SOAK-5 open |
| Live hardware stability: the program started on a real machine, long runs, a real card next to VRChat and OBS, hot plugging, a driver reset and lost audio or network | implemented | automated 1/4 | 4 | M-LIVE-1 open; M-LIVE-2 open; M-LIVE-3 open; M-LIVE-4 open; M-LIVE-5 open; M-LIVE-6 open; M-LIVE-7 open; M-LIVE-8 open; M-LIVE-9 open |
| Restart and recovery after a crash | implemented | automated 2/3 | 3 | M-REC-1 open |
| Running next to VRChat (CPU, GPU and VRAM shared) | implemented | n/a | 0 | M-VRC-1 open |
| Media outages: file removed or truncated while it plays | implemented | automated 1/1 | 1 | M-OUT-1 open |
| Web interface and REST API | implemented | automated 3/3 | 3 | M-API-1 open; M-API-2 open; M-API-3 open |
| ISF shader import: generators, image filters, several passes | implemented | automated 4/4 | 4 | M-ISF-1 open; M-ISF-2 open; M-ISF-3 open; M-ISF-4 open |
| Show timeline: blocks of clips, sounds, effects and columns that follow the position, keyframe lanes, cues on a ruler, a grid in bars and beats, timecode following, hand moves | implemented | automated 4/7 | 7 | M-TL-1 open; M-TL-2 open; M-TL-3 open; M-TL-4 open; M-TL-5 open |
| User manual and website: the manual window, the generated website, the pictures, English and German text | implemented | automated 4/4 | 4 | M-MN-1 open; M-MN-2 open; M-MN-3 open; M-MN-4 open |
| Live workflow: launch quantize, favorites and tags, replace everywhere, MIDI feedback, controller profiles | implemented | automated 2/2 | 2 | M-LW-1 open; M-LW-2 open; M-LW-3 open |
| Show packages: export, import, dry run, path repair, rollback, the Show package window | implemented | automated 4/4 | 4 | M-SP-1 open; M-SP-2 open; M-SP-3 open |
| Community packages: .nyxpack, versioned manifest, dependencies, conflicts, plugin consent, update, removal and rollback, the Community packages window | implemented | automated 5/5 | 5 | M-CP-1 open; M-CP-2 open; M-CP-3 open |
| Text clips, limited particle clips and effect chains: fonts and Unicode, transparency, audio and beat modulation, particle limits, damaged files, chain save, search, preview, export and import | implemented | automated 6/7 | 7 | M-GN-1 open; M-GN-2 open; M-GN-3 open |
| Looks: the values of layers, groups and the master stored under a name and reached softly, a blend of two looks, recall by hand, MIDI, OSC, keyboard, Stream Deck, timeline and rules | implemented | implemented | 3 | M-LK-1 open |
| Strobe as an effect and as a clip: colour, invert, random, triplets, fade out, bursts, flashes on kick and snare, and the limit of flashes in any running second | implemented | implemented | 2 | M-ST-1 open |
| GPU particles with transform feedback and a processor fallback: card against processor reference, repeatability, ring reuse, memory budget, every fallback, audio and beat modulation, state left clean | implemented | automated 4/4 | 4 | M-GP-1 open; M-GP-2 open; M-GP-3 open |
| Graphics memory diagnostics: driver readout kept apart from the estimate, P95 and P99, dropped frames, upload traffic, eight warnings with hysteresis, an optional memory budget that releases only idle clips by priority and never a playing one, the pressure ladder and its recovery | implemented | automated 4/4 | 4 | M-GD-1 open; M-GD-2 open; M-GD-3 open |
| Shader editor with a live preview: text editing with undo and redo, highlighting, compiler messages on their lines, a compile that waits for typing to stop and never blocks, the last working version kept on every failure, an isolated preview that never touches a playing clip, a cost control, templates, safe saving as a shader asset with a conflict check and hot reload | implemented | automated 5/5 | 5 | M-SE-1 open; M-SE-2 open; M-SE-3 open; M-SE-4 open |
| Video routing: route clips that play a layer, a group of layers or the master (same frame, or the previous frame as feedback), loops refused, GPU only copies with a memory limit and release, copies for each deck of a transition, sender sources for Spout, NDI and the recording, and the Video routing window | implemented | automated 4/4 | 4 | M-VR-1 open; M-VR-2 open; M-VR-3 open; M-VR-4 open |
| Network sync: one master and followers over UDP with a signed protocol, a state snapshot with incremental updates, sequence numbers, packet loss and reconnect, a clock estimate for the beat and the timecode, missing media shown instead of sent, version negotiation, and the Network sync block on the Sync page | implemented | automated 7/7 | 7 | M-MS-1 open; M-MS-2 open; M-MS-3 open; M-MS-4 open; M-MS-5 open; M-MS-6 open |
| Hot standby: a primary and a standby PC with readiness checks, health reports, a takeover by hand or automatic, a leader epoch against two leaders, a held output on the standby, and the Hot standby window | implemented | automated 6/6 | 6 | M-HS-1 open; M-HS-2 open; M-HS-3 open; M-HS-4 open |
| Release quality: gates for crash freedom, growth and frame times, the compatibility matrix, old and new file formats, and the release checklist | implemented | automated 14/14 | 14 | M-RQ-1 open; M-RQ-2 open; M-RQ-3 open; M-RQ-4 open |
| Interface and accessibility: workspaces and the export and import of layouts, your own shortcuts, interface size and display scale, high contrast, keyboard navigation, zoom of the node canvas, and recovery from damaged layout, settings and shortcut files | implemented | automated 4/6 | 6 | M-UI-1 open; M-UI-2 open; M-UI-3 open; M-UI-4 open; M-UI-5 open; M-UI-6 open; M-UI-7 open; M-UI-8 open; M-UI-9 open; M-UI-10 open; M-UI-11 open; M-UI-12 open |
| Interface scaling limit, the remembered window size and position, ultrawide window sizes, the audit of item IDs and the checked --library-kind option | implemented | automated 7/7 | 7 | M-UISCALE-1 open; M-UISCALE-2 open; M-UI-13 open |
| 3D mapping onto real surfaces: a virtual projector and viewer, surfaces, perspective, occlusion, calibration points and the manual calibration | implemented | automated 4/4 | 4 | M-SPATIAL-1 open; M-SPATIAL-2 open; M-SPATIAL-3 open; M-SPATIAL-4 open; M-SPATIAL-5 open |
| Colour management: the colour model, the .cube LUT stage, HDR to SDR for videos, the display of an output, and what depth the real window, master and outputs keep | implemented | automated 5/5 | 5 | M-COLOR-1 open; M-COLOR-2 open; M-COLOR-3 open; M-COLOR-4 open; M-COLOR-5 open; M-COLOR-6 open |
| Optical flow: motion estimation, frame interpolation, motion blur and the vector view for video clips, and what they do on real footage, real graphics cards and next to other programs | implemented | automated 6/6 | 6 | M-FLOW-1 open; M-FLOW-2 open; M-FLOW-3 open; M-FLOW-4 open; M-FLOW-5 open |
| Network stream inputs (RTSP, SRT, UDP) and the NDI runtime: real cameras and servers, real networks, Windows, SDI capture cards, the real NDI runtime and VRChat on the same PC | implemented | automated 7/8 | 8 | M-STREAM-1 open; M-STREAM-2 open; M-STREAM-3 open; M-STREAM-4 open; M-STREAM-5 open; M-STREAM-6 open; M-STREAM-7 open; M-STREAM-8 open |
| Person detection (mask and 2D tracking from a camera, NDI or stream picture; background difference and the optional AI model U2-Net-P with a one time download): real cameras, real stage light, a real graphics card, Windows, a processor without AVX2 and VRChat on the same PC | implemented | automated 3/3 | 3 | M-PERSON-1 open; M-PERSON-2 open; M-PERSON-3 open; M-PERSON-4 open; M-PERSON-5 open; M-PERSON-6 open; M-PERSON-7 open; M-PERSON-8 open; M-PERSON-9 open |
| Hardware frame lock and genlock status: the swap group and genlock extension names a real driver lists, what a consumer card, a professional card and a card with a sync board show, the software frame lock next to it, Windows and Linux | implemented | automated 8/8, failures recorded | 8 | M-GENLOCK-1 open; M-GENLOCK-2 open; M-GENLOCK-3 open; M-GENLOCK-4 open; M-GENLOCK-5 open; M-GENLOCK-6 open; M-GENLOCK-7 open; M-GENLOCK-8 open; M-GENLOCK-9 open |
| Unreal Engine link: the plugin in a real editor and a packaged game, the connection state, the ping and pong round trip, the Python example client, Windows and Linux | implemented | automated 6/6 | 6 | M-UNREAL-1 open; M-UNREAL-2 open; M-UNREAL-3 open; M-UNREAL-4 open; M-UNREAL-5 open; M-UNREAL-6 open |
| ResoPort (Resolume import), translucent 3D meshes, output while the window is minimized or moved, the effect list drop-down, the 15 transitions and the glass effects: real Resolume compositions, real Windows, real graphics cards | implemented | automated 13/16 | 16 | M-RP-1 open; M-RP-2 open; M-RP-3 open; M-RP-4 open; M-RP-5 open; M-RP-6 open; M-WIN-1 open; M-WIN-2 open; M-RP-7 open; M-RP-8 open; M-RP-9 open; M-RP-10 open; M-RP-11 open |
| Audio analysis 2: the optional beat tracker (tempo, phase, confidence, grid beats), the audio latency setting, the adjustable band split and the left, right or mixed channel choice | implemented | implemented | 2 | M-AUD-1 open |
| Transitions: files of your own as GLSL, ISF or GL Transitions, the shipped GL Transitions, video transitions (stinger and luma matte), the Transitions window, for decks, layers and clips (outgoing and incoming picture, progress, controls, preview, fallback to a built-in transition) | implemented | implemented | 9 | M-TRN-1 open; M-TRN-2 open |
| GPU feedback lab: a memory budget for feedback buffers, buffer reuse, freeze and reset, the frame time as uDelta, and the new effects Time Echo, Motion Smear, Feedback Transform and Accumulate | implemented | automated 7/8 | 8 | M-FBK-1 open; M-FBK-2 open |
| GPU effect graph optimizer: the last layer is drawn straight into the output, the colour look needs no extra picture, and a transition draws its two decks without a copy, with the switch Skip passes that only copy | implemented | implemented | 6 | M-GRF-1 open |
| Music on 3D materials: the beat and eight spectrum bands as sources, Colour shift, Roughness, Texture shift X and Y, Inflate and Ripple as targets, four rows, scene version 2 only when needed, notes for unknown keys, and the switch Music moves 3D materials | implemented | implemented | 4 | M-MBD-1 open |
| Virtual camera for 3D scenes: roll, look-at offset and shot length per camera, a glide between cameras on the Show timeline curves, seven camera targets for the audio bindings, three layer controls (camera-orbit, camera-tilt, camera-fov), model cameras as a choice in the Clip Creator, scene version 3 only when needed, and the switch Camera moves in 3D scenes | implemented | implemented | 4 | M-VCM-1 open |
| Shared 3D scene: a parent for objects, a model used twice built once, shared worlds across layers with one depth buffer per world, culling of instances outside the view, four layer controls (world-x, world-y, world-z, world-yaw), scene version 4 only when needed, and the switch Shared 3D worlds | implemented | implemented | 5 | M-WLD-1 open |
| Geometry graphs for 3D scenes: a separate node graph that builds, changes and repeats a mesh once on the processor, cached by content, with instances that share one mesh, music through the shader, limits, visible errors, scene version 5 only when used, and the switch Geometry graphs | implemented | automated 1/4 | 4 | M-GEO-1 open; M-GEO-2 open |
| Event automation: an optional graph of rules (Event, Compare, Condition, Delay, Gate, State, Action) on the existing control targets and the beat clock, with the order hand, timeline, rules, limits, a stop after sustained overload, dry run, a debug view, a follower pause and the setting eventMode | implemented | implemented | 4 | M-EVT-1 open |
| LED pixel mapping: an optional mapping of the output picture onto LED matrices, strips and point fixtures, sent as Art-Net over the existing socket, with the modes Off, Offline test and Live, wire and picture test patterns, a packet budget, a power limit, a blackout on leaving and the setting pixelMapMode | implemented | implemented | 5 | M-PIX-1 open |
| Stage simulator: an optional 3D room that draws the real 3D mapping of the outputs, saved venue setups and the pixel mapper (projection surfaces lit by every projector, cones, LED walls, platforms, a free camera and fixed views, test pictures, a coverage and overlap check, stagesim.json and a plan export), created only while its window is open | implemented | automated 2/5 | 5 | M-SIM-1 open; M-SIM-2 open |
| VRChat stage toolkit: a diagnostic window on top of the existing Art-Net, VRSL strip and VRChat OSC output (a channel report and checks, a preview of the parameters and of the strip in both layouts, the test patterns Single channel, Sector and Strip corners, one ArtPoll to a configured node, a listener for what VRChat sends, one OSC test value, and stage profiles in stageprofiles.json), opening no socket and doing no work while its window is closed | implemented | implemented | 4 | M-VST-1 open |
| DJ show automation: an optional window with sets, songs the user assigns, a trigger per song (MIDI note, program change, controller, OSC or timecode window), cue sets played on the beat clock, commands, a safe hand override and a hold when the beat clock is gone, writing through the existing control layer, with no track recognition | implemented | implemented | 4 | M-DJS-1 open |
| Offline render and render queue: a deterministic frame by frame render of the show and its timeline with a virtual clock into a file through the existing recorder and encoder, a defined audio source, the sound of the clips, an optional VRSL strip, a queue of jobs with pause, cancel, a report and resource limits, optional transparency, and an honest list of what cannot be reproduced | implemented | implemented | 4 | M-OFF-1 open; M-OFF-2 open |
| Live collaboration: an optional mode (off by default) in which two or more people edit one project document from their own computers over TCP with personal invitations, roles, authenticated frames, a change log kept by the host, three-way merging with listed clashes, presence, undo and redo of their own changes and reconnecting, with the project kept apart from the running show so that remote changes to the live part wait until they are taken | implemented | automated 10/12 | 12 | M-COL-1 open; M-COL-2 open; M-COL-3 open; M-COL-4 open; M-COL-5 open; M-COL-6 open |
| Multiple audio inputs: up to four inputs with their own analysis, a rate matching mix, the routes Drives the show and Recorder source, the sources Audio 1 Bass to Audio 4 Kick, and a lost or missing device that connects again in the background | implemented | automated 4/4 | 4 | M-AIN-1 open |
| Ableton Link as an optional beat source: a build switch that is off by default, the source between timecode and MIDI clock that reports only while a peer is connected, the quantum, nothing sent by default, Send my tempo and Share play and pause | implemented | automated 5/5 | 5 | M-LNK-1 open |
| Mixxx as an optional beat source through a controller script and a MIDI port: the mapping and script for Mixxx, a source between Pro DJ Link and timecode with a heartbeat, the deck choice, three modulation sources, nothing sent to Mixxx, an emulator with scenarios, a setup hint and a diagnostics export | implemented | automated 7/12 | 12 | M-MIX-1 open; M-MIX-2 open; M-MIX-3 open; M-MIX-4 open |
| Follow actions per clip and per layer, trigger modes Normal, Toggle and Piano, start mode Restart and Continue, quantize and ignore column trigger per clip, the pass counter of the play head and the release of piano clips | implemented | automated 5/5 | 5 | M-TR-1 open |
| A/B buses, groups and a crossfader: layers on bus A, bus B or the neutral bus, a crossfader with four curves, two groups with their own effects, opacity, blend and bypass, a monitor for A, B and the mix, and the targets for MIDI and OSC | implemented | automated 6/6 | 6 | M-MX-1 open |
| Transform and Slice Transform: position, scale, rotation, anchor and fit mode for a clip cell, a layer, a group and the master, position, scale and rotation as controls, Transform and Slice Transform as effects, stable numbers for output slices, and a gizmo in the Preview window | implemented | automated 5/6 | 6 | M-TS-1 open; M-TS-2 open |
| Dashboard: eight named knobs on the macros, each moving up to 16 controls through an input range, an output range, Invert and a curve, with scopes, a source, hand priority and a refusal of loops | implemented | automated 4/4 | 4 | M-DB-1 open |
| Clip sound: the sound of video clips and audio files played through a sound output, mixed per layer, group and master with level, mute, solo, EQ, filter and a limiter, following the position, speed and loop of the clip, off by default | implemented | automated 7/7 | 7 | M-CA-1 open; M-CA-2 open; M-CA-3 open; M-CA-4 open |
| Media manager: clips that keep their name when the file is missing, linking a clip or a folder of files to them again, duplicates by content, collecting the media of a project, extra media folders, and selecting, moving and changing many cells and clips at once with one undo step | implemented | automated 6/6 | 6 | M-MM-1 open; M-MM-2 open; M-MM-3 open |
| DMX input: Art-Net received on its own port and mapped to the controls of MIDI and OSC, with learn, a 16 bit mode, invert, protection against overlapping channels and against a loop through the program's own Art-Net output, and a list that is saved in dmxinput.json | implemented | automated 3/3 | 3 | M-DIN-1 open |
| Fixture types and editing of pixel fixtures: channel profiles of 1 to 16 channels (red, green, blue, white, dimmer, fixed, off) with 12 built in, own types in the layout and in the library file fixtures.json, the patch check with several fixtures one after the other, snapping, a point editor and editing of many fixtures at once | implemented | automated 4/4 | 4 | M-FXT-1 open |
| Slice layouts: reusable sets of picture areas for the slices of an output, seven built in and own ones in slicelayouts.json, with a check of the coverage and without touching corners, warp, masks, colour or blending of existing slices | implemented | automated 3/5 | 5 | M-SLY-1 open; M-SLY-2 open |
| Node workflow: groups (subgraphs with typed ports, flattened before the effect compiler), comments, search, layout, copy and paste through the clipboard, one canvas for the event graph and the geometry graph, transition graphs that become a transition shader, graph checks on the node and a file version raised only when used | implemented | automated 6/6 | 6 | M-NWF-1 open |
| Optional plugin worker process: versioned IPC, bounded shared memory, timeouts that stop the process, restart after a crash, a memory limit and unchanged behaviour for old plugins and old settings | implemented | automated 4/4 | 4 | M-PIS-1 open; M-PIS-2 open |
| Network output (RTMP, SRT caller and listener, RTSP publisher) to several targets with sound, from the recording encoder, reconnecting, bounded queues, delay per profile, and the separate status of NDI and SDI: real networks, real streaming servers, real graphics cards, Windows, a real NDI runtime and an SDI card | implemented | automated 5/5 | 5 | M-STREAMOUT-1 open; M-STREAMOUT-2 open; M-STREAMOUT-3 open; M-STREAMOUT-4 open; M-STREAMOUT-5 open; M-STREAMOUT-6 open; M-STREAMOUT-7 open |
| Linear light composition of the layers with 16 bit float targets (clip, soft shoulder, filmic) and the probe of the depth and extensions of every window: real graphics cards, frame time and graphics memory, 10 bit and HDR screens, Windows | implemented | automated 3/3 | 3 | M-LINEAR-1 open; M-LINEAR-2 open; M-LINEAR-3 open |
| Undo and redo in parts with batches, the clipboard for cells, layers and effects, the order of the effects, focus rules and shortcut presets: live use with controllers, a shared session, Windows with its small stack, and clipboards between two projects | implemented | automated 3/3 | 3 | M-EDIT-1 open; M-EDIT-2 open; M-EDIT-3 open; M-EDIT-4 open; M-EDIT-5 open |
| WebSocket stream on the web interface: real clients and browsers, a second computer, reconnecting over Wi-Fi, a slow client, changes by an app during a show, Windows, a TLS proxy, and hours of running | implemented | automated 7/7 | 7 | M-WS-1 open; M-WS-2 open; M-WS-3 open; M-WS-4 open; M-WS-5 open; M-WS-6 open |
| Opacity and blend mode per effect: all 14 modes on a real graphics card, the cost of the blend on a real card, feedback effects, user ISF filters and node graphs with a blend, a long show with blended chains, and Windows | implemented | automated 6/6 | 6 | M-FX-1 open; M-FX-2 open; M-FX-3 open; M-FX-4 open |
| StageLinq discovery listener: an optional listener on UDP 51337 that lists the Denon DJ devices that announce themselves (off by default, no send call, no beats, not a sync source), never run against a real device | implemented | automated 5/5 | 5 | M-STAGELINQ-1 open; M-STAGELINQ-2 open; M-STAGELINQ-5 open |
| Layer strip and composition controls: M, A and V faders, previous and next clip, Auto Pilot, a transition per layer and the strip itself, on a real display, a real graphics card and a real controller | implemented | implemented | 3 | M-LS-1 open |
| Ableton Link through a separate bridge program: a GPL bridge outside the main build, an MIT adapter plugin that reports offline and connecting by itself and never extrapolates, a versioned loopback protocol, nothing sent by default, and the built-in Link source and a sync plugin never sending together | implemented | automated 1/4 | 4 | M-LB-1 open; M-LB-2 open |
| ResoPort archives, .pack and .avc2: the safe unpacking unit, the notice for a .pack, .avc2 or archive in the dialog, on the file drop and on the command line, and the listing without an import (no .pack or .avc2 is read) | implemented | automated 6/6 | 6 | M-RPK-1 open; M-RPK-2 open; M-RPK-3 open; M-RPK-4 open; M-RPK-5 open; M-RPK-6 open |
| Vibrance, Channel Mask, Slit Scan and Smooth Transform: the pixels and the glide on a real graphics card, a real camera or live input with alpha under the mask, Slit Scan with a smaller feedback picture and in a long show, and Windows | implemented | automated 6/6 | 6 | M-GAP-1 open; M-GAP-2 open; M-GAP-3 open; M-GAP-4 open; M-GAP-5 open |
| Frame rate independence of the fade by time and of layer transitions, and the performance matrix (60, 120 and 144 frames per second at 1080p and 4K: layer transition, effect blend, feedback) | implemented | automated 6/6 | 6 | M-PERF-1 open; M-PERF-2 open; M-PERF-3 open |
| Matrix of the known issues, the proposed release blocker rules, the picture watch gate and baselines of the same graphics card | implemented | automated 2/2 | 2 | M-KIM-1 open; M-KIM-2 open |
| Transparent 3D scene background, background colour, scene opacity and object opacity, premultiplied alpha from the scene renderer to the offline export, premultiplied textures for Mask and Blend materials, optional scene keys without a version change, and the audit of the effects on a transparent 3D layer | implemented | automated 5/5 | 5 | M-ALPHA-1 open; M-ALPHA-2 open; M-ALPHA-3 open; M-ALPHA-4 open |
| Translucent 3D surfaces: the stable order of translucent objects that does not depend on the list, the optional weighted blended mode without sorting, the depth range of the scene camera, Mask and halo at several camera distances, and the draw order and additive passes of the Stage simulator | implemented | automated 4/4 | 4 | M-TRANS-1 open; M-TRANS-2 open; M-TRANS-3 open; M-TRANS-4 open |
| Failures during a show: a watch on the output picture (black, frozen), a watchdog for a stuck render thread, a warning for low memory and a claim rule for twin displays, all of which only report and are off by default in the program, and the soak with injected faults | implemented | automated 6/6 | 6 | M-LIVEFAIL-1 open; M-LIVEFAIL-2 open; M-LIVEFAIL-3 open; M-LIVEFAIL-4 open; M-LIVEFAIL-5 open; M-LIVEFAIL-6 open; M-LIVEFAIL-7 open |
| Chroma Key and Edge Mask, the exact fade by time of Trails and Hue Feedback, Slit Scan at the full size and the feedback table against the frame rate: the pixels and the frame times on a real graphics card, a real keying clip, a screen at 144 Hz and Windows, and the interface switch seen on a screen | implemented | automated 6/6 | 6 | M-KEY-1 open; M-KEY-2 open; M-KEY-3 open; M-KEY-4 open |
| Laser output, OMT, the Stream Deck without the Elgato software and more sound outputs: real DACs, a real laser, the real libomt, real Stream Decks and sound cards with many channels | implemented | implemented | 4 | M-LASER-1 open; M-OMT-1 open; M-SDECK-1 open; M-SOUND-1 open |
| Timeline sound tracks, clip sound at 44.1 kHz, deinterlacing and the colour settings of capture cards, and the five new official plugins: real sound files and sound cards, an interlaced capture card, the plugins inside the program | implemented | implemented | 4 | M-TLSOUND-1 open; M-RATE-1 open; M-DEINT-1 open; M-PLUG8-1 open |
| 3D material shaders: glass refraction with dispersion over the layers below, custom GLSL materials, material overrides on glTF models, material presets and the glass controls of a layer | implemented | implemented | 3 | M-GLASS-1 open; M-GLASS-2 open |
| The look of 3D scenes: smooth edges, glow, fog, visible sky, spotlights, shadows, light beams, pictures on objects and 3D text, with the automatic quality of the 3D effects | implemented | implemented | 4 | M-LOOK-1 open; M-LOOK-2 open |
<!-- matrix:end -->

Each area in `matrix.json` lists its automatic tests (`A-...`) and its manual tests (`M-...`) with the steps, what to measure and a proposed pass criterion. The pass criteria are proposals: the maintainer decides the real limits.

## Recording a result

1. Run the manual test from `tests/hardware/matrix.json` on the real machine.
2. Add one entry to `tests/hardware/results.json`:

```json
{
  "area": "displays",
  "test": "M-DISP-1",
  "platform": "windows",
  "gpu": "nvidia",
  "state": "hardware",
  "outcome": "passed",
  "date": "2026-12-01",
  "build": "0.50.0",
  "environment": "Windows 11, GeForce RTX 3060, driver 560.94, two 1080p displays",
  "conditions": {
    "system": "Windows 11 23H2, Ryzen 7 5800X, 32 GB",
    "driver": "NVIDIA 560.94",
    "resolution": "1920x1080",
    "clips": ["Plasma", "Tunnel", "Video: show-intro"],
    "effects": ["Glow", "RGB Split"],
    "durationSeconds": 1800
  },
  "tester": "name",
  "evidence": "link or path to the measurement files",
  "notes": "what was seen, including problems"
}
```

3. Run `python3 scripts/check_test_matrix.py --write` and commit the file, `docs/TESTING.md` and `docs/COMPATIBILITY.md`.

A hardware result needs the `conditions` block: system, driver, resolution, clips, effects and a duration above zero (since 0.50.0). The values in the example above are made up to show the shape; they are not a result. The templates `docs/templates/measurement-report.json` and `docs/templates/test-log.md` hold the numbers and the log that belong to such an entry. The checker refuses a block whose system or driver names a software renderer or a virtual machine.

A failed run is recorded with `"outcome": "failed"`. A failure stays visible in the table.

## Long runs: `--soak`

```
NyrexVJ --fresh --no-update-check --no-welcome --soak SECONDS[,FPS] --bench-out soak.json
```

The soak run renders in real time (60 frames per second unless FPS is given: 30, 60, 90, 120 or 144, the same steps as the frame limit in Settings) for 5 to 86400 seconds. It does what a show does to the program: it changes the look every 20 seconds, switches between two decks every 7 seconds (a half second transition) and cycles the render quality every 11 seconds. Every few seconds (a thirtieth of the run, 0.5 to 60 seconds) it records a sample.

What a sample holds: the render time of the frames of that window (average, 50th, 95th and 99th percentile, maximum), the frames over the budget of one frame period, the CPU use of the whole process in percent of one core (more than 100 means more than one core, and with software OpenGL the rasteriser threads count), the resident memory of the process, the program's own estimate of graphics memory (render targets, media, scenes, shader buffers; not what the driver really holds), the number of threads and the number of handles (open files and sockets on Linux, handles on Windows).

At the end it writes the totals (frames, frames over the budget of one period, frames longer than two periods, missed frames, which are gaps of more than one and a half periods between two frame starts, an estimate of the frames dropped in them, and the render time and frame interval statistics of the whole run) and a **growth verdict** for the memory, graphics estimate, thread and handle series. The first quarter of the run is ignored (loading, caches). The median of the first third of the rest is compared with the median of the last third. It counts as growth when the difference is larger than 64 MiB and 10 percent (memory), 16 MiB and 5 percent (graphics estimate), 2 (threads) or 16 (handles). The medians make a single spike harmless and a steady climb visible. The verdict is only given for runs of at least 60 seconds; a shorter run reports the numbers and "too short to judge". The exit code is 0 when no growth and no OpenGL error was found, 2 otherwise, 1 when the arguments are wrong. The report is rewritten after every sample, so a run that crashes leaves its last samples behind.

The limits are proposals for catching steady leaks, not performance targets. The run does not fail because frames were slow: whether 16.7 ms is achieved depends on the machine. Since 0.50.0 the judgement lives outside the program, in `scripts/release_gate.py` and `tests/hardware/gates.json` (see [RELEASE.md](RELEASE.md)), and frame times are judged only for a run on a real graphics card.

Since 0.50.0 the report names where it came from (`conditions`: system, build, graphics card, driver, resolution, clips, effects, duration) and which kind of renderer produced it (`software-gl`, `virtual-gpu` or `gpu-reported`).

`--soak-media FOLDER` replaces the look changes by a media churn: it imports the files of FOLDER, launches a clip on a layer every second second, clears a layer every ninth, and fails the run when a clip that should be playing has failed. Because the import copies the files into the data folder, it refuses to run unless `NYREXVJ_DATA_DIR` points at a scratch folder.

```
NYREXVJ_DATA_DIR=/tmp/soak-data NyrexVJ --fresh --no-update-check --no-welcome --soak 1800 --soak-media /path/to/clips --bench-out soak.json
python3 scripts/release_gate.py soak.json --profile hardware-release --exit-code 0
```

The continuous build runs a 6 s soak and a 20 s media soak through the `smoke` gate and writes the verdicts into the summary of the run, under a line that says the run used a software renderer and says nothing about a graphics card, a projector or a driver. The manual workflow `soak` runs a longer one by hand, or, with the way `long run`, `scripts/long_run.py` with videos (see below). Device loss, a driver reset, video memory almost full and a monitor that goes away have no automatic test; they are the manual tests `M-RQ-3`, `M-RQ-4` and `M-DISP-1` and the entries KI-2 and KI-3 of [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## Doing everything at once: `--stress`

```
NYREXVJ_DATA_DIR=/tmp/stress-data NyrexVJ --fresh --no-update-check --no-welcome --stress SECONDS[,SEED] --bench-out stress.json
```

The soak run drives the engine alone. The stress run drives the whole program with its window and interface: about three times a second it does one thing at random. It switches decks and columns, puts clips into cells and starts them, sets effects with random values, changes the resolution and the render quality, starts and stops the recording and a stream to an address nobody listens on, saves and loads the show, loads factory looks, opens and closes the output windows, takes snapshots, clears layers, takes edits back, blacks out and behaves as if the window were minimised for up to two seconds. The same seed gives the same choices, but not the same moments, because these follow the clock.

It changes the show and the settings and deletes its own recordings, so it refuses to run unless `NYREXVJ_DATA_DIR` points at a scratch folder. Every five seconds a sample goes into the log: frame times, memory, the estimate of graphics memory, threads, handles and processor use. The report has the samples, how often each thing was done, frames longer than one second, OpenGL errors and errors the safety net caught. The exit code is 0 when there was no OpenGL error, no caught error and, from 120 seconds on, no steady growth. The first 40 percent of the run is ignored, then the median of the first third of the rest is compared with the median of the last third, and more than 160 MiB and 20 percent of memory, 8 threads and 25 percent, or 32 handles and 25 percent counts as growth. The limits are wider than those of the soak run because the content changes all the time. Slow frames do not fail the run.

## A long run with one command: `scripts/long_run.py`

```
python3 scripts/long_run.py build/NyrexVJ --minutes 480 --media /path/to/clips --out long-run
python scripts\long_run.py NyrexVJ.exe --minutes 480 --media D:\clips --out long-run
```

It starts the soak run, the soak run with the media folder and the stress run one after the other (a quarter, a quarter and half of the time; without `--media` 40 and 60 percent), each with an empty data folder of its own below `--out`, so the show and the settings of the person are not touched. From outside it watches whether the program still writes to its log or report and ends it after 300 seconds of silence (`--silence`), which counts as a hang. At the end it prints the result of every part and writes `long-run.json`, the reports, the logs and a crash report if there is one. The exit code is 0 when every part passed. On Linux without a display it uses a virtual one (Xvfb). `scripts/test_long_run.py` tests the script with a stand-in program that passes, fails, crashes, hangs or leaves no report.

Without clips of your own, `--make-media FFMPEG` makes test videos (1080p60 H.264, 720p with sound, HAP), a picture of 5120 x 2880 and a tall one with that FFmpeg program and uses them together with the models and small files of `tests/data`. `--summary FILE` adds a short table to a file.

The workflow `soak` runs this on GitHub: start it by hand, choose the way `long run` and give the minutes (30 to 330, a job may take six hours). It builds with FFmpeg, makes the test media, adds the table to the summary of the run and keeps logs and reports as `long-run-software-gl`. The runner has four processor cores and no graphics card, so the result is about crashes, hangs and growth, not about speed.

## Memory errors and data races: the workflow `sanitizers`

```
cmake -S . -B build-address -G Ninja -DNYREXVJ_SANITIZE=address -DNYREXVJ_FFMPEG_ROOT=/path/to/ffmpeg
cmake --build build-address
python3 scripts/run_sanitizers.py --kind address --part tests --part stress --build build-address --work result
```

`-DNYREXVJ_SANITIZE=address` builds everything with AddressSanitizer and UndefinedBehaviorSanitizer (also conversions of numbers that do not fit, and reads behind the end of a `std::vector`), `-DNYREXVJ_SANITIZE=thread` with ThreadSanitizer. GCC and Clang only, only for tests: the program is several times slower and needs several times the memory.

The workflow `sanitizers` does this on GitHub by hand and after every push to `main` that changes `src`, `tests` or `CMakeLists.txt`. No release waits for it. The job `address` builds the program and all unit tests and runs `ctest`; four more jobs run the program: the stress run (10 minutes unless `stress_seconds` says otherwise), the interface test, the self tests of recording, offline render, outputs, network streams out and in, and `network`: two programs that keep in step over the network, eight times one after the other, and the standby that takes over. The job `thread` builds the program and the unit tests with the label `threads` (`nyrexvj_thread_tests` in `CMakeLists.txt`; `ctest -L threads` lists them), runs these tests, a stress run and the part `network`. A test whose source starts threads gets the label by itself; the list is for tests that use threads of the program.

`scripts/run_sanitizers.py` runs the parts one after the other and goes on after a failure. The program also goes on after a report, so one run finds many. At the end it groups equal reports and writes into the summary how many different ones there are, and for each one with our own functions in the stack its first lines. For a report only inside a library it names our function that led there. The log also has the first reports as they came and the whole output of every test that failed, folded in groups. A run is red when there is a report with our own functions or when something crashed or did not end. A check that failed without a report is listed but does not make the run red, because many checks measure time and everything is slower here. The raw logs and `sanitizers.json` are kept as artifacts; `--read FOLDER` sums up such a folder again.

`tests/sanitizers/tsan.supp` hides reports of libraries that were not built with ThreadSanitizer and that it therefore misunderstands: the graphics driver (Mesa llvmpipe), X11 and FFmpeg. The summary says how many were hidden for each. Nothing of our own code may be listed there. The two tests of the crash report and of the restart after a crash are left out by name (`CRASH_TESTS` in the script), they need the crash to reach the program and not the sanitizer. The test plugins crash on purpose, and one test of the recorder leaves a thread behind on purpose; both are counted apart (`ON_PURPOSE_FILES`, `LEFT_BEHIND`), any other report in them is not excused.

The FFmpeg libraries come from `scripts/get_ffmpeg.py`. The file of the newest build is replaced once a day and is missing for some minutes then, so the script tries again for about twelve minutes and also takes the builds with a date. If there is no FFmpeg at all, the job builds without video and says so in the summary.

## Measuring the machine: `scripts/measure_live.py`

The soak run sees the process from inside. `scripts/measure_live.py` sees it from outside, together with other programs and the graphics card:

```
python3 scripts/measure_live.py --seconds 1800 --interval 1 --process NyrexVJ --process VRChat --out parallel.json
```

It needs only Python 3. For each named process it records CPU use (percent of one core) and resident memory every interval, and the summary has minimum, average, 95th percentile and maximum plus a growth check of the memory. For the graphics card it uses what the system offers:

| Source | Used when | What it reads |
| --- | --- | --- |
| `nvidia-smi` | `--gpu nvidia`, or automatic when `nvidia-smi -L` works | load and memory use of each card |
| amdgpu files in `/sys/class/drm` | `--gpu amd`, or automatic on Linux with such files | load and memory use of each card |
| `typeperf` counters | `--gpu windows`, automatic on Windows | graphics memory and 3D load of the processes (`GPU Process Memory`, `GPU Engine`), any vendor |
| none | `--gpu none` | nothing |

Intel on Linux has no source here (`intel_gpu_top` usually needs elevated rights and prints a stream, which this script does not parse); on Windows the counters cover Intel.

## Faults tested without hardware

| Fault | How it is tested | Result |
| --- | --- | --- |
| Video file cut to half, a tenth or nothing before opening | `nvj_media_tests` (`testMediaOutage`) | Half: opens and plays. A tenth: opens, no pictures and **no error message** within a second. Nothing: refused with a message. No crash or hang in any case. |
| Video file cut to a third while it plays | same | Playback continues (pictures already read and the shorter file), no crash. |
| Second half of the file overwritten while it plays | same | Playback continues, no crash. |
| Video file deleted while it plays | same (Linux; on Windows the delete is refused while the file is open and the check is skipped) | Playback continues. |
| File gone, then back, opened again | same | Opens again and plays. |
| Program ended with `kill -9`, then started again | `scripts/test_restart.sh` | The second run starts, draws, writes its picture, keeps the log of the killed run and ends its own session cleanly. |
| A plugin that fails, hangs, leaks or sends wrong data | `nvj_plugin_tests` ([PLUGINS.md](PLUGINS.md)) | See that page. |
| Recording: disk almost full, write error, slow encoder, cancel, a copy of the file taken while it is written | `nvj_record_tests` and `NyrexVJ --record-selftest` ([RECORDING.md](RECORDING.md)) | A full disk ends the recording cleanly with a playable file, a write error ends it as failed with the partial file, a slow encoder drops and counts frames and never blocks the render loop, cancel deletes the file, a copy of an MP4 or MOV taken while it is written plays up to a moment before. No crash or hang. Not tested: a drive that is unplugged during a recording (manual test `M-RECORD-4`). |
| A camera or NDI sender that goes away | `nvj_live_tests`, `nvj_ndi_receive_tests`, `nvj_camera_tests` ([LIVE.md](LIVE.md)) | See that page. |
| Damaged or extreme 3D mapping data in a venue file (text where a number or a flag belongs, a projector that is a string, surfaces that are numbers, text or have too few corners, points with two coordinates or a text output position, 40 surfaces with 5000 divisions each, a position of 1e30, a field of view and a yaw of 1e9) | `nvj_spatial_tests` | Wrong entries are skipped or read as the defaults, the surfaces are cut to 16 and the divisions to 32, coordinates and angles are limited, nothing crashes, and a venue without the block is read as before. |
| A damaged, truncated, empty, 1D, oversized (more than 64 MB), badly numbered or unsafely named `.cube` file, text where a number belongs in `colorStage`, `colorLut`, `colorLutStrength`, `hdrToSdr`, `hdrWhiteNits`, `hdrPeakNits`, `hdrTone` or in the `display` of an output, a LUT that cannot be uploaded | `nvj_color_tests`, and `--color-selftest` for a broken table in the real engine | The file is refused with the reason and the line number, nothing is applied and the picture stays bit identical; wrong settings values are read as the defaults or brought into range; a venue without the new key is the same file as before. Not tested: a graphics card that is out of memory for the scratch target of the stage. |
| Linear light composition: damaged or extreme `linearCompose`, `linearTone` and `linearPeak` in `settings.json` (text where a number or a flag belongs, a white point outside 1.5 to 16, not a number), values above white, negative and not-a-number input, a picture that is made while a bus mixes, a change of the picture size while it is on, switching it on and off during the show, shaders or float targets that cannot be made | `nvj_color_tests` and `--color-selftest` | Wrong values are read as the defaults or brought into range, the keys are written only when they are not the defaults, a mixed picture is made the normal way and counted, the targets follow the size and are freed when it is switched off, and the picture is bit identical to the picture before after it was switched on and off. Not tested: a graphics card that is out of memory for the two targets, and a driver that refuses a float target. |
| Hard cuts, quick fades, dissolves, a gap in the frame times, a frame time that goes backwards at a loop, backwards playback, a full graphics memory limit, a clip with alpha, frames skipped because the output is slow, and text, wrong types or out-of-range numbers in `flowMode`, `flowQuality`, `flowBudgetMb` or `flowShutterPercent` | `nvj_flow_tests`, and `--flow-selftest` for the same cases in the real player | A hard cut is never blended and equals normal playback; a gap, backwards playback and a full memory limit fall back to the plain picture with a reason; skipped frames do not stop the clip and cause no upload failure; wrong settings values are read as the defaults or brought into range. A quick fade to black (4 frames) is read as a cut and held ([KI-18](KNOWN_ISSUES.md)). Not tested: real footage, a real graphics card, Windows, VRChat running next to NyrexVJ. |
| A person-shaped area in a camera picture: an empty scene, the area at different sizes, a faint area, several people, two people who cross, an area that is partly or fully covered, light that changes (brighter, darker, warmer, cooler, a slow drift, a strobe), a camera that goes away and comes back, a scene that changes completely, pictures of the wrong size or too short, random pictures, a worker that is destroyed with pictures waiting, and text, wrong types or out-of-range numbers in `personMode`, `personInput`, `personQuality`, `personRate`, `personSensitivity`, `personSoftness` or `personStability` | `nvj_person_tests` (3,341 checks), and `--person-selftest` for the same module inside the real engine | An empty scene reports nobody; the mask overlaps the true area (IoU 0.93 to 0.99 at the three sizes); edges follow the softness; the mask flickers less with more stability; crossing people keep their numbers; light changes cause 0.2 percent false foreground or less (a strobe 2.2 percent); a lost camera empties the mask and the signals; a scene that changes completely is learned again (and a person in the picture at that moment becomes background, [KI-24](KNOWN_ISSUES.md)); wrong input is refused without a crash; wrong settings values are read as the defaults. In the real engine the mask lies upright and not mirrored, also for a 4:3 camera on a 16:9 output, the effect is a pass-through while the module is off, and the module costs 0.9 ms of analysis against a budget of 8.3 ms on this machine. Not tested: a real camera, a real graphics card, Windows, VRChat, a scaled camera layer, a projection in the camera picture ([KI-25](KNOWN_ISSUES.md), [KI-26](KNOWN_ISSUES.md), [KI-27](KNOWN_ISSUES.md)). |
| A damaged, empty, binary, wild (positions far off any screen), newer or out-of-range `layout_v8.ini`, `settings.json` or `shortcuts.json`, a damaged or oversized workspace file, `--reset-layout` and `--reset-interface` | `scripts/test_interface_recovery.py`, which starts the real program 15 times (24 checks), and `nvj_interface_tests` for the file checks | The program starts every time. A damaged file is renamed to `.bad` with its content intact, a newer shortcut file stays untouched and is copied before the first change, out-of-range values are brought into range, workspace files are never changed by the start. Not tested: a file that becomes unreadable while the program runs, a disk that is full while a workspace is saved. |
| A Resolume composition that is empty, cut at every third byte, changed in four random bytes (3,000 times), nested too deep, with too many nodes, with a document type declaration that has definitions, with a name that is a path, with more layers or decks than NyrexVJ has, with missing media, with a file type that cannot be played, with an unknown blend name, with a symbolic link named like a media file, with the same movie under two names, two real Resolume files with layer groups (a save of Arena 7.22.4 and a script-made file that names 7.29.0), or with group indexes that are missing, malformed, negative or beyond the two groups of NyrexVJ | `nvj_resoport_tests` (532 checks) and the ResoPort steps of `--interface-uitest` | The file is refused with a reason or read as far as it is sound; nothing is guessed, nothing is changed before Import, and the report counts what was skipped. Every element that was read or not read is accounted for by its path, a link is not a medium, equal media are copied once, the report (JSON and text) and the backup preset are written and the oldest are removed past their limit, one undo brings back the clips, layers and deck names, the imported composition survives saving and loading, and layer groups (membership, blend mode, opacity) and the effects on a group are read from the two real files, with the tempo reported as not stored when the tempo controller is empty. |
| An HDR video whose side data holds MaxCLL, MaxFALL and a mastering display, only one of them, or values that are zero, negative, not a number, above 10000 nits, a minimum above the maximum, a MaxFALL above MaxCLL or broken fractions; a BT.709 file with the PQ curve; an SDR file; text where a flag belongs in `hdrPeakAuto` | `nvj_hdr_meta_tests` (real decoder, three clips of `tests/data`), `nvj_color_tests` (the judging code, 20,000 random inputs) and `--color-selftest` (the picture) | The decoder reports the numbers of the file and nothing for an SDR clip; invalid values are dropped and the peak stays the slider; with Take peak and primaries from the video file off the picture is the one of before, with it on it equals the model with the peak and primaries of the file, and on the processor path nothing changes; the key is written only when on. Not tested: real camera or streaming files, Dolby Vision, HDR10+, a graphics card. |
| A StageLinq announcement that is cut at every length, has an odd, huge or out of range string length, an unpaired surrogate, control characters, more than the size limit, a connection type that is unknown, or arrives 1,000 times in a second, from more than 32 devices, or a device that goes silent | `nvj_stagelinq_tests` (7,316 checks, with a replay of 22 synthetic announcements that is honest about having 0 real captures) and the StageLinq steps of `--interface-uitest` | The frame is refused or ignored and counted, a string is bounded and valid UTF-8, the list never holds more than 32 devices, at most 200 frames a second are taken, a silent device leaves the list after 10 seconds, nothing is allocated from a length in the frame, the listener has no send call, and the port is closed when the setting is off. No frame of a real device was ever read. |

The case "a tenth of the file" is a finding, not a pass: the clip stays silent without telling the user why. It was observed and recorded; the decoder was not changed in this step.

**Monitor hot plugging** (a display or projector unplugged during a show) has no automatic test. A virtual display cannot be unplugged, and the code asks GLFW for the monitor list when it needs it and registers no callback for changes ([OUTPUTS.md](OUTPUTS.md)). It is a manual test (`M-DISP-1`) and open.

## What was run and what was not

What was run is in `tests/hardware/results.json` and in the pull request of the version. In short: the unit tests, the selftests, the soak run and the restart test ran on Linux with software OpenGL (llvmpipe), 2 processor cores, 8 GB of memory. That machine renders the factory looks at about 5 frames per second at 1080p, so its frame times and its "over budget" counts say nothing about a real graphics card.

The interface checks (`--interface-uitest`, `nvj_theme_tests`) ran on a virtual screen with window sizes from 1024x600 to 2560x1440 and injected display scales; no real 125 to 200 percent display, 4K screen or keyboard-only show was involved (`M-UI-1` to `M-UI-5`). Since 0.59.0 the same holds for the new default layout, the sliders with the name on the left and the docking timeline (`M-UI-6` and `M-UI-7`). Since 0.60.0 it holds for the new arrangement after Resolume (grid on top, tabs on the right) and the default theme Arena (including the system font, which was only loaded from the Linux font files) and for the ResoPort dialog as well, and the look was compared with a Resolume screenshot by eye only (`M-UI-8`), and ResoPort was never run on a real Resolume show composition (`M-RP-1` to `M-RP-3`); the minimized and moving window on Windows ran only as compiled code (`M-WIN-1`).

The 3D mapping checks (`nvj_spatial_tests` and the spatial cases of `--output-selftest`) compare the real output window with a CPU model of the same projector and the same surfaces; they ran with software OpenGL only. The calibration was tested on points that a known pose produced, not on points that somebody measured; no real projector, room, pair of projectors or graphics card was involved (`M-SPATIAL-1` to `M-SPATIAL-4`).

The colour checks (`nvj_color_tests`, `--color-selftest` and the display cases of `--output-selftest`) compare the real shaders with a processor model of the same curves, matrices, tone mapping and LUT; the HDR test clips are the five short files in `tests/data` (two for the tone mapping, three for the metadata) made with FFmpeg's encoder. They ran with software OpenGL only, so the measured depths (8/8/8/8 for the window and the master) are those of a virtual screen, and the frame times say nothing about a graphics card. No real HDR file, wide gamut screen, projector, capture card or 10 bit chain was involved (`M-COLOR-1` to `M-COLOR-5`).

The linear light checks (the linear tests of `nvj_color_tests`, the linear cases of `--color-selftest` and the window format case of `--output-selftest`) compare the real shaders with a processor model of the same decode, blend and encode, on flat pictures of known colours; the frame times are processor times of a software renderer and the only graphics memory that is known is the size of the targets. No real graphics card, 10 bit or HDR screen, capture card or Windows machine was involved (`M-LINEAR-1` to `M-LINEAR-3`).

The optical flow checks (`nvj_flow_tests` and `--flow-selftest`) compare the estimate and the synthesis with pictures whose motion is known, and the real player with four clips that were generated from a moving synthetic picture (`scripts/make_flow_test_clips.py`); one run was repeated with all cores of the machine busy as a stand-in for another program. They ran with software OpenGL only, so the frame times and analysis times say nothing about a graphics card, and no real footage, no real graphics card, no Windows run and no VRChat were involved (`M-FLOW-1` to `M-FLOW-4`).

The network stream checks (`nvj_stream_tests`, `nvj_ndi_v3_tests`, `nvj_picture_convert_tests` and `scripts/test_stream_input.py` with `--stream-selftest`) test the address rules, the lag and jitter measures and the settings without any network, and the receiver with real SRT, UDP and RTSP senders (`ffmpeg` and a small RTSP server written for the test) on the loopback address of one computer, with a stand-in NDI runtime for the NDI part. Since 0.137.0 five scenarios cover `rtspt://`, MPEG-TS and HLS over HTTP, a web page instead of a stream and a playlist that points to a file of the computer. Twelve peer scenarios cover an RTSP login with Basic and Digest against a small test server, encrypted SRT in both roles with the right and a wrong passphrase, an input without a server and a measurement of whether the passphrase reaches the console; compile time checks compare the layout of the NDI structures with the numbers of the repository, not with the official header. A real camera, a real server and other SRT implementations were not involved. They ran with software OpenGL only, so the delay from decoding to upload is a number of this container and not of a graphics card, and no real camera, no real network with loss, no Windows run, no real NDI runtime, no SDI card and no VRChat were involved (`M-STREAM-1` to `M-STREAM-6`).

The network output checks (`nvj_stream_output_tests`, `--stream-out-selftest` and `scripts/test_stream_output.py`) test the address rules, the profiles, the record settings and the settings keys without any network, and the output with real receivers on the loopback address of one computer: `ffmpeg` as an SRT listener and caller, a small RTSP record server written for the test (it answers `ANNOUNCE`, `SETUP` and `RECORD` and parses the RTP packets), a receiver that is killed and started again in all three roles, a receiver that stops taking data, the delay of a changing colour from the output to the receiver in the three profiles, and one NyrexVJ that sends to a second NyrexVJ. They ran with software OpenGL on a machine with 2 processor cores and no graphics card, so the capture times, the frame times and the delay say nothing about a graphics card, and no real network, no real streaming server such as MediaMTX, no hardware encoder, no Windows run, no real NDI runtime, no SDI card and no VRChat were involved (`M-STREAMOUT-1` to `M-STREAMOUT-7`). Eleven peer scenarios (encrypted SRT in both roles, an RTSP publish with a login against a test server, a console measurement of the passphrase) were added. Since 0.137.0 ten more cover RTMP and RTMPS against a small RTMP server written for the test (`scripts/rtmp_test_server.py`), a wrong stream key, the sound with a test tone, four targets at once with one that is killed and one that does not exist, a target that reads too slowly and a picture of another aspect ratio; `soak` runs two targets for 30 minutes and is not in the default list. No real streaming service took part (`M-STREAMOUT-7`). The SDI output was run only against FFmpeg's `null` muxer.

The person detection checks (`nvj_person_tests` and `--person-selftest`) use pictures that the tests draw themselves (a textured background with noise and a person-shaped area with known edges), so every result can be compared with the true mask. The selftest feeds such pictures into the real session of the engine through a feed switch instead of a camera and reads the output of the real `Person Key` effect; as a control, the vertical flip of the mask in the shader was tried on purpose and made four checks fail. They ran with software OpenGL on a machine with 2 processor cores and no graphics card, so the times say nothing about a graphics card, and no real camera, no Windows run and no VRChat were involved (`M-PERSON-1` to `M-PERSON-4`).

The checks of the AI model method (`nvj_person_model_tests`, no OpenGL) test the own ONNX executor against naive reference code for convolution (both kernels, tile edges, strides and dilation), max pooling, resizing and the shape arithmetic, every refusal of a file it cannot run, and every shorter prefix and thousands of changed bytes of a small model file without a crash. The model backend is tested with a small synthetic network (mask quality, sensitivity, held memory), with a missing, damaged, garbage, empty and failing file falling back to the background difference with the right notice, with the governor limits, with the worker, with a model that is too slow, and with counters that stay at zero while the method is not chosen. The download is tested with a replacement for the network. With `NYREXVJ_TEST_PERSON_MODEL` set, the real `u2netp.onnx` is compared with ONNX Runtime 1.32 reference values and measured (mask quality on a computer-made scene, an empty scene, median, p95 and p99 of one analysis, working memory, and the whole path through the worker). Those runs were made on a machine with 2 processor cores and AVX2 without a graphics card, a camera or Windows, so the times are an order of magnitude and not a measurement for a stage computer; a real person, a real camera, Windows, a graphics card and VRChat next to the program are `M-PERSON-5` to `M-PERSON-7`. The Linux job of the CI downloads the real file once per run and runs the same checks.

The media manager checks (`nvj_media_manager_tests` and the media manager part of `--interface-uitest`) use files that the tests make in a temporary folder, with names that have accents and Japanese letters, a clip without a file that three cells in two decks use, two files with the same content, and a project that is saved and loaded again. They ran on the local disk of the Linux machine with software OpenGL, so the frame times say nothing about a graphics card. No network drive, no removable drive that is unplugged, no library of tens of thousands of files, no Windows run and no mouse in the window were involved (`M-MM-1` to `M-MM-3`).

Not run, because the hardware was not available: every manual test in the matrix. In particular a real NVIDIA, AMD or Intel graphics card on Windows or Linux, real hardware video decoders, Spout with a real receiver, a real NDI network, cameras and capture cards, several displays and projectors (including unplugging one), MIDI controllers, Art-Net nodes, DJ players, VRChat running next to NyrexVJ, long runs of hours, and the Windows side of `measure_live.py` and of `processThreadCount` and `processHandleCount` (they compile in the Windows build; they were not run on Windows).
