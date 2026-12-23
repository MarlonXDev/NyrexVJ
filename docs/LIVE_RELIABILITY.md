# Live reliability: what the program notices during a show, what it tells you, and what is saved

This page is about the case where something goes wrong while the show runs: the picture goes black or stands still, the program stops drawing, a projector loses power, a driver resets, a file or a camera fails, memory runs out. It lists every case with what the program does, how that was tested and what was never tested. It belongs to [ADR 0130](adr/0130-live-failure-detection-picture-watch-stall-watchdog-memory-watch-and-display-claims.md). What keeps the program itself from holding up the picture is listed under [What must never wait](#what-must-never-wait). The older decisions it builds on are [ADR 0117](adr/0117-display-hot-plug-and-graphics-driver-reset-detection.md) (displays, driver reset), [ADR 0118](adr/0118-media-failures-time-based-trails-and-effect-bound-feedback.md) (damaged media), [ADR 0085](adr/0085-optional-plugin-worker-process.md) (plugin process) and [ADR 0123](adr/0123-release-regression-gates-evidence-list-baseline-and-frozen-plugin-headers.md) (release gates).

**What was run for this page.** Everything here was run on a Linux computer with software OpenGL (Mesa llvmpipe) on a virtual display. No graphics card, no real projector, no real camera, no Windows. Where a line says "not run", nobody has seen it happen on real hardware, and the protocol at the end of this page says how to do it.

**The rule for all new watches.** They detect and they tell you. They never act: no restart, no switch of an output, no fade, no cleared layer. Both switches (Settings, Performance, Output and memory watch) are off by default, and a project or a settings file from an older version behaves as before.

## The failure cases

Columns: what notices it, where you are told, whether the show is saved at that moment, and how it was tested. "Autosave" means the session file written every 30 seconds when the project changed and the rotating copy every 120 seconds (`App::autosaveTick`); no case below changes that. The main thread takes the copy of the show, a worker thread turns it into text and writes it, so a slow drive does not hold the picture; while the main thread is stuck no new copy is taken.

| Case | Noticed? | Told where? | Show state saved? | Tested how | Not tested |
| --- | --- | --- | --- | --- | --- |
| A display or projector is unplugged or loses power | Yes. A monitor callback sets a flag, the frame reconciles the displays (`OutputManager::reconcileDisplays`) | Toast "An output display was disconnected. The window waits for it.", log lines, Display missing in the output list and the status bar | Nothing is lost; the output waits in a window and never moves to another display by itself. The fullscreen wish and the display identity stay in `settings.json`; autosave as usual | `nvj_output_tests` with made-up display lists, `scripts/test_display_hotplug.py` (virtual X display switched off and on through RandR) | A real unplug (`M-DISP-1`, `M-LIVE-6`), where a real window manager puts the waiting window, Windows |
| The display comes back | Yes, same path | Toast "An output display is connected again", log line; the output goes fullscreen again | as above | as above | as above |
| Two displays of one model (same name and size), only one connected | Yes, since this block. An output that was set up for one twin is no longer taken to the other twin when the other output has the exact match (`resolveDisplayClaims`) | The output without its display waits and says Display missing; if no output has the exact match, both are flagged "Two outputs are on the same display. Check the display of each output." and the program does not overwrite their identities | as above | `nvj_live_failure_tests` (32 checks: twins with one or both connected, swapped order, three twins, different models, old files without identity, deliberate same display) | Two real displays of one model |
| A fullscreen output starts while its display is not there | Yes, since this block it counts as a loss | Toast as for an unplug, log line, Display missing | as above | the pure part in `nvj_live_failure_tests`; `scripts/test_display_hotplug.py` for the output whose display never existed | The toast itself was not seen (Oberfläche nicht gesehen) |
| The graphics driver resets | Only with Detect graphics driver resets on (off by default) and only if the driver gives the context a reset notification. Otherwise the picture watch sees the consequence (black, frozen or stuck) when it is on | Log line; the picture watch adds OUTPUT BLACK or OUTPUT FROZEN and toasts | With the setting on: session saved, rotating autosave written, then the program restarts itself (ADR 0117). Without it nothing is done | `nvj_gpu_health_tests` (46 checks) with injected status values; the picture watch with injected black, frozen and stuck pictures | A real reset (`M-LIVE-7`, `M-RQ-3`), whether NVIDIA, AMD and Intel give the notification with several windows, Windows. On llvmpipe the notification does not exist |
| A video file is damaged or cut short | Yes, at open and at the end of the file in forward play (ADR 0118) | Log line, the clip is marked failed or shows an orange note in the Video monitor | The show goes on; autosave as usual | `nvj_media_tests`, `--video-selftest`, files cut with `head -c` | A hole in the middle of a file, a drive that goes away while it plays (KI-1) |
| A plugin crashes, in the program | No: a crash in the program ends the program, nothing can catch it reliably. The crash report names the plugin | The crash report names the plugin; at the next start the plugin is in safe mode (`plugins/disabled.json`, Settings, Plugins shows Safe mode) | The last autosave (up to 30 seconds old) can be restored at the start | `nvj_plugin_tests`; `--crash-test` writes a crash report (the smoke run `--crash-control`) | A crash of a real third party plugin, and whether the report names the plugin in a real crash |
| A plugin crashes, isolated (`isolated` in `plugins/config.json`, off by default) | Yes: the worker process ends, the program does not | The plugin shows Process stopped after three restarts within 60 seconds, log lines | Nothing is lost | `nvj_plugin_tests`, `--plugin-selftest ... --plugin-isolated` | A real plugin that does real work, Windows |
| A camera, NDI or stream source is lost | Yes, after 1.5 seconds without a picture (`LiveState::SignalLost`), then reconnecting after 0.5, 1, 2, 4, 8 and then every 10 seconds | The state in the Clip window. The layer keeps the last picture (a still frame) and shows no warning. Since this block, if that still frame is the only moving thing on the output, the picture watch reports OUTPUT FROZEN after the freeze time (5 seconds by default) | Nothing is lost | `nvj_live_tests`, `nvj_ndi_receive_tests` with stand-in sources; the picture watch with a frozen picture | A real camera or NDI sender that goes away |
| Graphics memory runs low | Yes: eight warnings with hysteresis and an optional budget that releases only idle clips (`src/core/gpu_diag.*`, `MemoryPolicy`); a failed allocation is checked where shader buffers and meshes are created | In the Performance window and the log | Nothing is saved or changed except the release of idle clips when the budget is on | the GPU diagnostics tests (see `docs/PERFORMANCE.md`) | Readings of a real driver |
| System memory runs low | Yes, since this block, with Warn when memory runs low on (off by default): free memory of the computer is read every 2 seconds (Linux `MemAvailable`, Windows the physical memory still available) and compared with a limit of 5 percent of the memory, but not below 512 MiB and not above 4 GiB; the warning ends at 1.5 times the limit | Menu bar text LOW MEMORY, toast "Free memory is low: N MiB", log line; a toast when it is back to normal | Nothing is done and nothing is stopped; autosave as usual | The rules with made-up values in `nvj_frame_watch_tests`; the Linux reading ran on this computer | Running a computer short of memory on purpose; the Windows reading was never compiled or run (`platform_win.cpp`) |
| The output picture is black without a reason | Yes, since this block, with Watch the output picture on (off by default) | Menu bar text OUTPUT BLACK, toast, log line, and a toast when it is back | Nothing is done | Injected black pictures in `nvj_frame_watch_tests` and in the real program (`scripts/test_soak_watch.py`) | The runtime guard in the interface: Oberfläche nicht gesehen |
| The output picture stands still while moving clips play | Yes, same switch | OUTPUT FROZEN, toast, log line | Nothing is done | as above, including a frozen render and a still picture on purpose | as above |
| The program stops drawing for a while (render thread stuck) | Yes, same switch. A watchdog thread writes one log line when the gap has reached 2.5 seconds (even if the thread never comes back) and the program toasts when it draws again | Log lines "the program has not finished a frame for N s", toast after it returns | Nothing; the copy for the autosave is taken on the same thread, so it waits as well | An injected stall of 4 seconds in the real program (`scripts/test_soak_watch.py`), a watchdog test with real short sleeps | A driver that hangs for minutes |

Two things to know about the picture watch. It looks at the final picture of the engine, before the output windows slice, warp, blend and colour it. A black output window because its display or its window failed is therefore reported by the display messages above, not by the picture watch. And it cannot tell a picture that is black or still on purpose of the show itself from one that failed unless the engine knows about it; the rules for that are below.

| An error inside the program (an exception, for example not enough memory for one file) | Yes, since 0.137.0. The main loop catches it, writes it to the log, brings the interface back to a clean state and goes on with the next frame; every thread the program starts has the same net and ends alone instead of ending the program | Log line and a message, at most every 10 seconds | The session is saved once more when it happens, at most every 10 seconds | The section `background` of the interface test throws an error inside a window and inside a greyed out block and checks that the next frames are drawn whole; the job pool, sender and settings tests throw on purpose; `--stress` counts `caughtErrors` | A crash (a wrong memory access, in the program or in a driver) is not an exception and still ends the program; the restart and the saved session are what is left then |

## Finding the place of a crash

`recovery/crash-report.txt` in the data folder holds the version, the reason, the plugins that were running and, since 0.137.0, the places of the last calls, the newest first: `frame: NyrexVJ.exe+0x1a2b3c`. On Windows `access:` says which address was read or written. The recovery window and the problem report (Settings, Problem report) show it.

The function names are not in the program. Every build keeps them for 90 days as `NyrexVJ-symbols-windows` and `NyrexVJ-symbols-linux` in its GitHub Actions run. Take the file of the same version:

```
python3 scripts/crash_places.py crash-report.txt NyrexVJ.map
python3 scripts/crash_places.py problem-report.txt NyrexVJ-linux-symbols.txt.gz
```

A line outside the program (`nvoglv64.dll`, a plugin, a codec) keeps its number. If such a line is the newest one, the crash happened there; the first line of NyrexVJ below it is the call that led to it.

## What must never wait

Drawing the interface, rendering the show and presenting the output windows happen on one thread. Whatever waits there makes everything stand still. Since 0.137.0 these run somewhere else:

| Work | Where it runs | What happens when it is slow |
| --- | --- | --- |
| Reading the picture back for NDI, OMT, SDI, webcam, recording, stream, depth effects and scopes | Three buffers with a fence each, asked once per frame, never waited for | The sender or the effect gets an older picture, the show does not notice |
| Converting and sending NDI and OMT | One thread per sender | Only the newest picture waits, older ones are left out and counted |
| Opening an encoder, a file or a server for a recording or a stream | The thread of the recorder | The page shows that it is starting |
| Reading and decoding pictures, GIFs and 3D scenes | Two threads with a short waiting line | The clip appears later |
| Handing pictures and models to the graphics card | Render thread, at most 8 MiB per frame | A large picture arrives over several frames |
| Opening and closing videos | Threads of their own, with a limit of 20 seconds for opening | A drive that hangs holds one of these threads and nothing else |
| Building effects, transitions, generated clips and the material shaders of 3D objects | The driver, in the background where it offers `ARB_parallel_shader_compile` or `KHR_parallel_shader_compile`; otherwise one step per frame. Effects of all decks are built ahead, one after the other | An effect starts a few frames later, the picture without it is shown until then |
| Looking for new files in the shader, media and other folders, once a second | One thread | New files appear later |
| Writing the session and the autosave | One thread; only the copy of the show is taken on the render thread | The next save waits for the last one |
| Writing `settings.json` | One thread, 0.3 seconds after the last change and at most 1.5 seconds after the first; closing the program waits for it | A change made in the last second before a crash is lost |
| Free disk space, whether a folder or file is there, the check sums of the model files | Two threads, the interface shows the last answer | The number in the interface is older |
| Snapshots and the pictures for the web interface | The same kind of read buffers and a thread | The picture comes later |

What still runs on the render thread on purpose: Spout (it shares a texture and needs the OpenGL context), loading a show (the text is read and checked at once, its media in the background), and what a click asks for directly, such as saving under a new name.

**The computer around it.** While an output window, a sender, a recording or a stream runs, NyrexVJ asks the system not to switch the screen off and not to go to sleep (Windows: `SetThreadExecutionState`; Linux: `systemd-inhibit`; macOS: an activity). On Windows it also asks not to be slowed down for saving power (`ProcessPowerThrottling`) and for the finer timer. The process keeps the normal priority. Decoding, encoding, loading and model threads run below it, so a game such as VRChat next to it and the picture of NyrexVJ come first. The Windows and macOS calls were compiled for or read against their documentation, not run.

## The picture watch

**What it measures.** Ten times a second the engine's output texture is reduced on the graphics card to a picture of 32 x 18 cells (a shader with 8 x 8 samples per cell), written to one of three pixel buffers and read back without waiting: a fence per buffer is asked once per frame and a buffer that is not ready is simply read in a later frame. 576 bytes of brightness (Rec. 709 weights) arrive per sample. Nothing blocks the render thread; when all three buffers are busy the sample is skipped and counted (`skipped`).

**Black.** The mean brightness is at or below `blackLuma` (2 of 255) and the brightest cell at or below `blackPeak` (12 of 255), for `blackSeconds` (3 seconds) in a row, and nothing explains it.

**Frozen.** The picture differs from the last picture that counted as changed by less than `freezeDifference` (0.02 brightness levels on average) for `freezeSeconds` (5 seconds) while the engine says that something moving is playing, and the show clock has moved for at least `freezeClockFraction` (0.5) of that time. The clock rule is there for the soak: `--soak` advances the show by a fixed 1/60 second per frame, so a renderer that is slower than the target (software OpenGL draws about one and a half frames a second at 1920 x 1080) moves the show much less than the wall clock and a look is almost still between two frames. In the running program the show clock follows the wall clock. A gap of at least `stallSeconds` (1 second) between two finished frames is a stall; a single gap of at least `freezeSeconds` is also reported as a freeze with the cause stall, so a stuck render thread and a still picture end up in the same message.

**What counts as black or still on purpose.** The engine state is read for every sample (`frameWatchContext`, `src/app/frame_guard.cpp`). The black is explained, and no alarm is raised, when any of these holds: Blackout or Hold output is on; the master level or the master mix is at 0.01 or below; no layer shows anything (every layer is stopped, in bypass, at an opacity or mix of 0.01 or below, or not soloed while another is); playback is paused. Movement is expected only for clips that move: shaders, shader files, NDI, camera, stream, Spout and plugin sources, particle clips, route clips, and video files only in the loop modes Loop and PingPong, all at a layer speed above 0.001. A still image, a model without animation or a video at its end does not expect movement. After an explained black or a pause ends there are `graceSeconds` (1 second) before a new alarm can start, so a fade from black does not alarm at its first dark frame.

**False alarms that are known.** Black on purpose that the engine cannot know: a video or a solid clip that is black itself; a shader that draws nothing; a look that is dark for more than 3 seconds; a crossfader or group routed to an empty bus. A static shader (nothing moves in it) while it counts as moving. A video clip in a loop that is a still frame. For all of these the alarm is true to what is on the screen and the message says so; the thresholds are parameters because of them.

**Cost.** Measured in the soak runs below: the time on the render thread for one capture plus one collect, as a histogram (`picture.probe.costMs`). On a graphics card it is not known.

**The switch.** Settings, Performance, Output and memory watch, Watch the output picture (`outputWatch` in `settings.json`, written only when on). Off by default; with it off no shader, no buffer and no thread exists. If the probe cannot be created (no framebuffers), the program says so with a toast and the log and goes on without it.

## Soak runs

`--soak` runs the picture watch by default. It changes neither `passed` nor the exit code, except with `strict`:

| Option | Meaning |
| --- | --- |
| `--soak-watch off` | Switch the watch off for this run (`picture.enabled` is false) |
| `--soak-watch strict` | An alarm ends the run with exit code 2 and `passed` false |
| `--soak-watch black-luma=2,black-peak=12,black-seconds=3,freeze-diff=0.02,freeze-seconds=5,freeze-clock=0.5,stall-seconds=1,grace-seconds=1,interval=0.1` | Thresholds; any subset, comma separated, and `strict` may be one of the items |
| `--soak-fault KIND@START[:SECONDS],...` | Inject a fault to prove the watch. Kinds: `stall` (the loop sleeps), `black` (the output texture is cleared after each render), `freeze` (no render), `blackout` (the engine blackout key), `fade` (the master level glides to 0 and back), `still` (the engine pause). Default lengths 3, 5, 5, 4, 6 and 5 seconds, at most 32 faults, 600 seconds each |

A run with injected faults is a test of the watch and says nothing about the program, and `scripts/release_gate.py` says so. The report gets a `picture` block and `pictureOk` on the top level. `scripts/release_gate.py` reads the block for the gate `G-PICTURE` ([ADR 0131](adr/0131-known-issues-matrix-picture-gate-and-same-renderer-baselines.md)); the field names are fixed:

| Field | Meaning |
| --- | --- |
| `pictureOk` and `picture.ok` | No unexplained black and no freeze at or above the thresholds |
| `picture.enabled`, `picture.available`, `picture.error`, `picture.strict` | Whether the watch ran, whether the probe could be created and why not |
| `picture.params.*` | `blackLuma`, `blackPeak`, `blackSeconds`, `freezeDifference`, `freezeSeconds`, `freezeClockFraction`, `stallSeconds`, `graceSeconds`, `intervalSeconds` |
| `picture.probe.*` | `columns`, `rows`, `captures`, `collected`, `skipped` and `costMs` with `count`, `avg`, `min`, `p50`, `p95`, `p99`, `max` |
| `picture.samples`, `picture.meanLuma.{min,avg,max}` | Samples judged, brightness over the run |
| `picture.blackAlarms`, `blackSeconds`, `longestBlackSeconds`, `intendedBlackSeconds` | Unexplained black and explained black |
| `picture.freezeAlarms`, `frozenSeconds`, `longestFreezeSeconds` | Freezes (a stall of at least the freeze time counts here too) |
| `picture.stalls`, `longestStallSeconds`, `watchdogAlarms` | Gaps between frames, and alarms of the watchdog thread while one lasted |
| `picture.recoveries`, `recoverySecondsMax`, `recoverySecondsAvg` | Phases that ended with the picture back and how long they took |
| `picture.events[]` | `kind` (black, freeze, stall), `startSeconds`, `durationSeconds`, `ended` (recovered, explained, open), `cause` (picture, stall), `alarmed` |
| `picture.injected[]` | `kind`, `atSeconds`, `seconds`, `applied`, `startedSeconds` |

## Measured here

Linux x86-64 container, 2 cores shared with other builds, a virtual display (Xvfb), software OpenGL (Mesa llvmpipe), no graphics card, 2026-12-04, release build, one run per row unless a row says otherwise. Times of software rendering say nothing about a graphics card.

| What | Result |
| --- | --- |
| `nvj_frame_watch_tests` | 258 checks, 0 failed, 2 seconds (probe arithmetic, the option text, a normal scene, unexplained black, black below the threshold, the blackout key and its release, a fade to black, an empty deck, a frozen picture, stalls, paused and still pictures, a dim scene, a slow fade, the show clock rule, one long gap, a clock that jumps back, rebase, episodes still open at the end, repeated episodes, the event lists, the field names of the JSON, the fault text, the memory warning and the watchdog thread with real short sleeps) |
| `nvj_live_failure_tests` | 32 checks, 0 failed (twin displays with one or both connected, swapped order, three twins, different models, old files, a deliberate share, inactive and missing outputs) |
| `nvj_output_tests` | 25,145 checks, 0 failed (23 of them new: the two switches written only when on, read as off from old files and from wrong types) |
| `nvj_soak_tests`, `nvj_gpu_health_tests` | 1,256 and 46 checks, 0 failed (unchanged) |
| `python3 scripts/test_soak_watch.py build/NyrexVJ` | 11 cases, 0 problems, 138 to 139 seconds, run three times (before and after the show clock rule, and with the final program): a normal run raises nothing; black raises one alarm and recovers; frozen raises one; a stuck render thread raises one freeze with the cause stall and one watchdog alarm; the blackout key, a fade to black and a still picture raise nothing; strict ends with exit code 2; off writes `enabled` false; a bad fault and a bad option end with exit code 1 and no report |
| Five minutes, six faults, default thresholds (`--soak 300,60,baseline,540 --soak-fault black@30:6,freeze@80:8,stall@130:7,blackout@180:5,fade@220:10,still@270:6`) | 41.3 frames a second, 2,521 samples, 0 skipped. `pictureOk` false and `passed` true. One black alarm (5.95 s, recovered), two freeze alarms (8.10 s for the frozen picture, 7.03 s for the stuck thread, cause stall), one watchdog alarm, three recoveries, longest recovery 8.10 s, average 7.02 s. Every fault `applied`. The blackout, the fade and the still picture raised no alarm; the report counts 10.0 s of explained black |
| Five minutes of factory looks, no fault, default thresholds (`--soak 300,60`) | 2.70 frames a second at 1920 x 1080, 809 samples, `pictureOk` true, no black and no freeze alarm, 27 stalls (the longest 1.77 s), no watchdog alarm, no OpenGL error |
| The same before the show clock rule | 1.56 frames a second, 468 samples, 79 stalls, 8 watchdog alarms and **2 freeze alarms of 5.1 s with no fault injected**: the soak moves the show by 1/60 second per frame whatever the speed, so at that speed a look hardly changes between two frames. That is why the freeze rule asks for the show clock (Decision 4 of the ADR) |
| Two minutes of factory looks at 960 x 540 | 3.31 frames a second, 398 samples, `pictureOk` true, no stall |
| 40 seconds at 3840 x 2160, baseline | 2.79 frames a second (work time P50 359 ms), no stall, no alarm; probe cost average 0.38 ms, P99 0.95 ms |
| Cost of the probe (`picture.probe.costMs`, one capture and one collect each per probe, two entries per probe) | Average 0.15 to 0.26 ms, P50 0.04 to 0.14 ms, P95 0.33 to 0.59 ms, P99 0.41 to 0.74 ms in the runs above; the largest entry, 4.4 to 5.7 ms, is the first capture (the program of the probe is compiled then). At ten probes a second that is 0.3 percent of one core and about 0.3 ms per probe on the render thread |
| Cost against the frame time (baseline, 540p, 60 s, the watch on and off, two pairs) | Pair one, disturbed by other builds: on 34.7 frames a second, P50 23.97 ms, P95 42.7 ms; off 40.95 frames a second, P50 23.74 ms, P95 30.4 ms. Pair two: on 42.0 frames a second, P50 23.50 ms, P95 25.2 ms, P99 29.5 ms; off 42.08 frames a second, P50 23.50 ms, P95 26.2 ms, P99 34.6 ms. The difference of the medians is 0.0 to 0.2 ms and is smaller than the difference between two runs of the same setting |
| The program itself with both switches on (`--clip Plasma --frames 600` under Xvfb, a scratch data folder) | exit code 0, the log has "Output watch is on: a 32 x 18 probe of the output picture ten times a second, it only reports", and `settings.json` written at exit keeps both switches. No alarm path was driven in the program (only in the soak), and the interface was not seen |
| Reading of free memory on Linux | 7,320 MiB of 8,023 MiB, the same as `MemAvailable` of `/proc/meminfo` (7,495,972 kB) at that moment |

**What the numbers do not say.** They were made on software OpenGL, where the probe is cheap because the "graphics card" is a processor and the readback does not cross a bus. On a graphics card the cost of the readback with three buffers and fences is not known (`M-LIVEFAIL-1` measures it). The false alarms listed above were not measured on real shows; one soak of the factory looks is all there is.


## Protocol for real hardware

Nothing in this block was run on a graphics card, a real display or Windows. These are the runs that are needed. Every one needs a scratch data folder (`NYREXVJ_DATA_DIR`), and the results go into the matrix as hardware results only when they were run on real hardware and say so ([TESTING.md](TESTING.md)).

**1. Proof of the watch on the card (5 minutes, once per card).** Run the faults on the real card, so that the numbers of the thresholds are checked against it.

```
NyrexVJ --fresh --no-update-check --no-welcome --resolution 2 --soak 300,60,baseline --soak-fault black@30:6,freeze@80:8,stall@130:7,blackout@180:5,fade@220:10,still@270:6 --bench-out fault-proof.json
```

Expected: `pictureOk` false, `blackAlarms` 1, `freezeAlarms` 2 (the freeze and the stall), `picture.injected[]` all with `applied` true, nothing alarmed for the blackout, the fade and the still picture, `recoveries` 3. Write down `picture.probe.costMs`.

**2. Soak of 2 hours and of 8 hours (`M-LIVE-2`, `M-LIVE-3`).** The picture watch is on by default, so the normal command already measures it. Then judge with the gate:

```
NyrexVJ --fresh --no-update-check --no-welcome --resolution 2 --soak-media FOLDER --soak 7200,60 --bench-out soak-2h.json
python3 scripts/measure_live.py --seconds 7200 --system SYSTEM --driver DRIVER --resolution 1920x1080 --out device-2h.json
python3 scripts/release_gate.py soak-2h.json --profile hardware-release --live device-2h.json --exit-code 0
```

For 8 hours use `--soak 28800,60`, `--seconds 28800 --interval 5` and write `soak-8h.json`. Read `picture.blackAlarms`, `picture.freezeAlarms`, `picture.watchdogAlarms`, `picture.longestBlackSeconds`, `picture.longestFreezeSeconds`, `picture.probe.skipped` and `picture.probe.costMs.p99`. Use `--soak-watch strict` if the run should end with exit code 2 at the first alarm. The media run starts from an empty composition and clears a layer every 9 seconds; black while no layer shows anything counts as explained (a media run of 90 seconds made here, with one video and one image, reported `pictureOk` true, no alarm and 1.9 seconds of explained black), so a black phase in the report is one that the engine could not explain.

**3. Unplug and plug a display (`M-DISP-1`, `M-LIVE-6`).** With two outputs open on two displays: unplug the second one for 30 seconds, plug it in, wait 60 seconds. Write down the toasts, the log lines, where the waiting window lay, and whether the output went fullscreen on its display again. Repeat with two displays of one model: unplug one of them, plug it in again, and write down which display each output used (with `settings.json` from before and after: `monitorId` of each output). Repeat with the program started while the second display is unplugged. Run `scripts/measure_live.py --seconds 600` next to it.

**4. Reset the graphics driver (`M-LIVE-7`, `M-RQ-3`, Windows).** Switch on Detect graphics driver resets and Watch the output picture, start a show with an output window and press Win+Ctrl+Shift+B once. Read the log for the reset line and the saved session, and the menu bar for OUTPUT BLACK. Run it again with Detect graphics driver resets off, to see whether the picture watch alone notices. Write down whether the program restarted and what the autosave held.

**5. Low memory.** Switch on Warn when memory runs low. On Linux fill the memory with a tool such as `stress-ng --vm 1 --vm-bytes 90% --vm-keep -t 120` while the show runs; on Windows use a tool that allocates and touches memory. Write down the free memory at the first toast (it should be below 5 percent of the memory, between 512 MiB and 4 GiB), whether LOW MEMORY goes away at 1.5 times the limit, and what the program did (it should do nothing).

**6. Lose a source.** Show a camera or an NDI sender alone on a layer with Watch the output picture on, pull the cable and wait 10 seconds. Expected: the state Signal lost in the Clip window and OUTPUT FROZEN after 5 seconds; with a second moving layer there is no OUTPUT FROZEN. Plug it in again and write down how long the picture takes to return.

**7. Plugin that crashes.** With a plugin set to `isolated`, end its worker process from outside (find it with `pgrep -af plugin-worker`) three times within a minute and watch the plugin's state; then once in the program, to see the safe mode at the next start.

**8. Windows.** `python scripts/smoke_run.py --binary NyrexVJ.exe --work smoke --out smoke-report.json --crash-control` (`M-LIVE-1`), and the commands above with `NyrexVJ.exe`. The Windows reading of free memory (`GlobalMemoryStatusEx`) has to be compared with the Task Manager once.

## Decisions

They were closed on 2026-12-05 and are listed in [ADR 0130](adr/0130-live-failure-detection-picture-watch-stall-watchdog-memory-watch-and-display-claims.md).
