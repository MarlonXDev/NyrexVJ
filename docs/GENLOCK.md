# Hardware frame lock and genlock

This page says what NyrexVJ does about professional graphics sync hardware (since 0.57.0), what it does not do, and why. It was written for prompt 12 ("Optional: Hardware Genlock"), issue [#130](https://github.com/MarlonXDev/NyrexVJ/issues/130), decision record [ADR 0051](adr/0051-hardware-sync-status.md).

**Short version.** NyrexVJ detects whether the graphics driver lists the swap group extensions and shows that in Settings, Output, below the frame lock. Since 0.121.0 it can put the first open output window into hardware swap group 1 and bind it to barrier 1, when **Join a hardware swap group** is turned on (off by default, [ADR 0160](adr/0160-an-opt-in-hardware-swap-group-for-the-first-output-window.md)). It changes no driver setting and does not control a genlock. Everywhere else the software frame lock ([SYNC.md](SYNC.md), [OUTPUTS.md](OUTPUTS.md)) keeps the outputs together. Nothing here was run on a sync board, a professional graphics card or any real hardware.

After 0.111.0 the line in Settings, Output reads `Genlock: Not active` and always gives the reason, so a missing hardware lock is never left to guesswork and a success is never shown: there is no state in which the program says "active". Section "What the program shows" lists the six reasons; sections "Several computers: the drift bench", "Frame pacing and different display rates" and "Measurement protocol for real sync hardware" cover the rest of this page's work, and say what was simulated and what is still not run.

After 0.106.0 the same page of the settings also shows, for every open output, the refresh rate the system reports for its screen and the times at which its swap call returned (drift, phase, outliers). That is measurement and a warning text, nothing more: it joins nothing and switches nothing, and it measures when the swap call returns to the program, not what the screens do. Details in "Refresh rate and swap timing" below.

## What was decided

| Question | Decision |
|---|---|
| Is genlock promised in software? | No. The software frame lock draws all outputs first and swaps them one after the other; it is not a genlock and the program says so. |
| Is anything detected? | Yes. The names of the swap group and genlock extensions the driver lists, the kind of graphics (NVIDIA, AMD, Intel, software renderer, other) and one of five states: not checked, detection impossible (Wayland, EGL), read failed, not offered, offered by the driver. The page shows every one of them as `Genlock: Not active` with its reason. |
| Is anything joined or switched on? | No. Joining a swap group is held back until the maintainer approves it and real hardware exists (see "Why joining is not built"). |
| What is the fallback? | The software frame lock. No code reads the new status to change it, so it behaves as before on every machine; the output self test checks that it is still on after the status was read. |
| Can the program tell that a sync board is connected or locked? | No. The extension names say what the driver can do, not what is plugged in. The text on the page says so. |

## What existed before (inventory)

Checked at commit `36d9c5f` (0.56.0). **Existing**, **Partial**, **Not found**, **Not verified**.

| Item | State | Where |
|---|---|---|
| Software frame lock: draw all outputs, then swap them one after the other | Existing | `src/render/output_manager.cpp` (`OutputManager::render`, `setFrameLock`), `src/render/output_window.cpp` (`OutputWindow::swap`) |
| Output delay of 0 to 8 frames from a shared ring of copies | Existing | `src/core/frame_lock.hpp` (`kMaxDelayFrames`, `FrameHistory`), `src/render/texture_history.*` |
| Swap skew measurement, sync bars test pattern | Existing | `src/core/frame_lock.hpp` (`SkewTracker`, `syncBarValue`), `src/render/output_manager.cpp` |
| Setting `outputFrameLock` (default on) and its checkbox | Existing | `src/core/settings.cpp`, `src/app/ui_outputs.cpp` ("Show the same frame on all outputs") |
| Tests of the software lock | Existing | `tests/test_frame_lock.cpp` (`nvj_frame_lock_tests`), `--output-selftest` (`caseFrameLock`) |
| The statement that this is not a hardware genlock | Existing | [SYNC.md](SYNC.md) "Output frame lock", [OUTPUTS.md](OUTPUTS.md), the manual |
| A list of which swap group extensions the driver offers | Not found before 0.57.0 | a search for `swap_group`, `genlock` and `swap_barrier` in `src`, `tests` and `CMakeLists.txt` found nothing |
| A call of any swap group, barrier or genlock function | Not found | none exists, before or after this change |
| Behaviour with a sync board, a professional card or several systems | Not verified | no such hardware was available |

New with 0.57.0: `src/core/hardware_sync.hpp/.cpp` (the assessment, no OpenGL), `src/render/hardware_sync_probe.hpp/.cpp` (reads the driver names), `Engine::hardwareSync()`, one log line at start-up, one status line and a tooltip in Settings, Output, and tests.

## What is known about the hardware and the drivers

Taken from the public documents listed under "Sources". Nothing in this table was run here.

| Fact | Source |
|---|---|
| `WGL_NV_swap_group` (Windows) and `GLX_NV_swap_group` (Linux) let the windows of a group swap their buffers together, and a swap barrier can synchronise groups on different systems. The registry text says it has shipped on Quadro GPUs with framelock support since 2003. Functions: join a group, bind a barrier, query, reset and read a frame counter. | OpenGL registry, NVIDIA |
| The specification says a swap takes place only when every window of the group is ready (a swap was issued for it and its swap interval has elapsed). | OpenGL registry |
| Frame lock and genlock work on specific hardware only. On NVIDIA they need a sync board (Quadro Sync) and a setup of the board and the displays in the driver's tool (`nvidia-settings` on Linux, the control panel on Windows); swap sync across systems requires that the systems are frame locked. | NVIDIA README, NVIDIA control panel help |
| On AMD the FirePro Framelock sample uses `WGL_NV_swap_group` as well, on systems whose FirePro GPUs are connected to an S400 board. | AMD GPUOpen |
| `WGL_I3D_genlock` is listed by NVIDIA next to the swap group extension for Windows. | NVIDIA |
| A developer reported that the application hung in the buffer swap after `wglJoinSwapGroupNV`; a reply says that swapping several windows of one group one after another on one thread can deadlock, because the group is ready only when all its windows have issued their swap. This is a forum report, not a specification. | NVIDIA developer forum |

Two consequences for this program:

1. **Extensions are not hardware.** A driver can list `WGL_NV_swap_group` on a card without a sync board, and the listing says nothing about a cable, a house sync signal or a locked state. The status line therefore says "offered by the driver", never "locked" or "genlock available".
2. **GeForce and integrated graphics are expected to list nothing.** The line then reads "Not offered by this graphics driver". That is the normal case for most machines that run NyrexVJ.

## What the program shows

Settings, Output, below the frame lock and its swap skew text, the line **Genlock** always reads `Not active`, followed by the reason in words. There is no second wording and no state in which it says that a hardware lock is on: NyrexVJ joins no swap group, so it never has one to report. A test goes through every combination of the status the program can produce and checks that no text says active, locked or available (`nvj_genlock_status_tests`).

| Reason shown | When | Colour |
|---|---|---|
| The graphics driver was not asked, because no graphics context was available when the program started. | state `Not checked` | orange |
| It cannot be detected here: this window system (Wayland or EGL) does not list the swap group extensions, so the program cannot tell whether the graphics card offers them. | the driver names cannot be read: GLFW reports Wayland, or the context was not made by the native API (EGL, OSMesa) | orange |
| Reading the graphics driver failed (reason), so the program cannot tell whether the graphics card offers hardware frame lock. | GLFW reported an error while the names were read, or the driver returned no vendor or renderer string; the text of the error is shown | orange |
| This computer draws with a software renderer, so there is no sync hardware to use. | llvmpipe, softpipe, swrast, GDI Generic, Microsoft Basic Render Driver; wins over any listed name and over unreadable names | grey |
| The graphics driver lists no swap group or genlock extension, so this graphics card offers no hardware frame lock. | the six names are not listed | grey |
| The driver lists swap group extensions, but NyrexVJ does not use them: it joins no swap group and changes no driver setting. | at least one of the six names is listed | grey |

Below the reason the page shows **Driver extensions** (the names found, only when there are any) and one line about the software frame lock: `Outputs are kept together by the software frame lock only. It is not a genlock.` when it is on, or `The software frame lock is off: each output swaps as soon as it is drawn, and nothing keeps the outputs together.` when it is off. The tooltip of the line explains the three limits: a sync board, cables and a driver setup are needed; the line cannot see a board or a lock; NyrexVJ joins no group and changes no setting.

Before this change the page showed three states (`Not checked`, `Not offered`, `Offered by the driver`) without a reason, and under Wayland or EGL it said `Not offered` although the names cannot be read there. That case is now its own reason, and a failed read is another. An error the driver or GLFW raised before the probe is not mistaken for a failure of the probe: the error queue is cleared first.

The same result is written once to the log at start-up (`Hardware frame lock: ... the software frame lock is the one in use`) and to the report of `--gpu-diag-selftest` (`summary.hardwareFrameLock`, with the reason under `genlock`).

The probe runs once in `Engine::init()` on the main window's context. It reads `GL_VENDOR`, `GL_RENDERER` and asks GLFW for six names (`WGL_NV_swap_group`, `GLX_NV_swap_group`, `WGL_I3D_genlock`, `WGL_I3D_swap_frame_lock`, `GLX_SGIX_swap_group`, `GLX_SGIX_swap_barrier`). It does not create a window, call any swap group function or touch the render loop; the cost is a few string reads at start-up. The questions it asks the driver go through a small set of functions (`DriverQueries` in `src/core/hardware_sync.hpp`), so the decision logic runs in a test with made-up answers, and the real functions (`src/render/hardware_sync_probe.cpp`) run in `--gpu-diag-selftest`.

## Refresh rate and swap timing

Added at 0.107.0, as measurement only. It extends the swap skew measurement that exists since 0.24.0 and needs no special hardware. Settings, Output, Frame lock, below the swap skew text, shows one row for every open output:

| Column | What it is |
|---|---|
| Display | The refresh rate the system reports for the screen the output window is on, in whole hertz (`glfwGetVideoMode`, read only). A fullscreen window uses the screen it was put on; a window on the desktop uses the screen with the largest overlap with it, and the chosen screen when none overlaps. It is read when the window opens, when fullscreen is switched, and again every 120 frames. `-` means that the system reported nothing (0). 59.94 Hz and 60 Hz both show as 60 |
| Measured | How often the swap call returned per second, a straight line fitted through the return times of the last 240 swaps (at least 30 are needed). A frame that was missed lowers it |
| Drift | How fast the return time of this output moves away from the first output, in parts per million, as `+120 +/- 40 ppm`: the slope of a straight line through the time differences of the last 240 frames, with its own standard error (at least 30 paired frames). The first output is the reference and shows `Reference` |
| Phase | The average time the swap call of this output returned after the one of the reference, in milliseconds (negative: before) |
| Outliers | Swaps in the window whose spacing to the previous swap of the same output was more than 1.5 times or less than 0.5 times the middle spacing, so a frame that came more than half a frame late or early |

**Reference output.** The first output that delivers a swap after the statistics were reset, the lowest number when several start together. It stays the reference while it is open. When it is closed the numbers against it are dropped and the next output that delivers becomes the reference. Closing any output drops its own numbers at once. A frame in which the reference did not swap does not count for the phase and the drift of the others.

**Two warnings, both orange, below the table.**

- *The outputs sit on screens with different refresh rates.* Shown when two or more open outputs report rates that differ by more than 0.5 Hz (so 60 against 59 or 144, not 59.94 against 60: whole hertz hides that). The software frame lock cannot keep screens with different rates in step; the text says so.
- *The swap times of the outputs drift apart.* Shown when the drift of an output is larger than 250 ppm and larger than three times its own standard error, so that noisy times do not raise it. The first warning wins when both apply.

**What this is, and what it is not.** The numbers are the times at which `glfwSwapBuffers` returned to NyrexVJ. They are not the times at which a screen changed its picture. The output windows use swap interval 0, and the swaps of one frame are issued one right after the other on one thread, so with most drivers the return times differ by a few tenths of a millisecond and the drift stays near zero whether or not the screens are in step. A driver that forces the vertical blank makes the return times follow the screens, and then the numbers say more; the program cannot tell which case it is in. **A drift near zero is therefore no proof that the screens are locked.** Real display drift shows only in the sync bars filmed with a camera, as before. The text in Settings says the same.

**Cost.** One entry of four time stamps per frame, 37 ns (compiled with `-O2` in a scratch program on the 2 core test machine, outside the program). The table is computed only while the Output page is open, 13.6 us for four outputs with 240 samples each. No allocation, no driver call per frame except the refresh read every 120 frames (a read of the screen mode, once per 2 seconds at 60 frames per second).

**Where the code is.** `src/core/frame_lock.hpp/.cpp` (`SwapTimingTracker`: pure statistics on time stamps, no clock and no OpenGL, next to `SkewTracker`), `src/render/output_window.*` (`refreshRate()`, `updateRefreshRate()`, read only), `src/render/output_manager.*` (feeds the tracker, `timing()`), `src/app/ui_outputs.cpp` (the table). Nothing was added to the settings, to project files or to the presets, so old files load as before.

## Several computers: the drift bench

This part is about the network sync of two computers ([SYNC.md](SYNC.md), Network sync), not about a sync board. It was measured in a test bench with **simulated clocks**: no second computer, no real network and no real crystal was involved. `tests/test_netsync_drift.cpp` (`nvj_netsync_drift_tests`, 211 checks, about 1.3 s) runs the real `Master`, the real `Follower` with its `ClockEstimator`, the real `BeatClock` fed with the observation of source `Network`, the real `TimecodeTracker` and the real `failover::evaluateReadiness`. Only these are made up: the wall clock of each computer (a rate error in ppm, optionally a ramp), the frame loops (a packet is sent and read at a frame boundary, as `Transport::pump(now)` does), and the network (a delay range per direction, loss, a path that is down).

The error is the beat of the follower's `BeatClock` against the beat of the master at the same real time, converted to milliseconds. Every row runs 600 s after a warm-up. **Bias** is the mean of the signed error. **Correction** is the rate by which the follower's beat clock had to run faster or slower than its own clock, in ppm, against the difference that was put in. **Pumping** is the spread of the means of 2 s blocks of the error, so a correction that swings up and down shows here and a steady offset does not.

| Scenario (master and follower frame rate, injected clock difference) | Mean error | Worst error | Bias | Correction (injected) | Pumping |
|---|---|---|---|---|---|
| no drift, 60 and 60 fps | 1.01 ms | 2.94 ms, 0.18 frame | -0.24 ms | +0.7 ppm (0) | 0.75 ms |
| follower +50 ppm | 1.23 ms | 4.61 ms, 0.28 frame | +1.12 ms | -40.0 ppm (-50) | 1.34 ms |
| follower -50 ppm | 1.58 ms | 5.65 ms, 0.34 frame | -1.18 ms | +50.3 ppm (+50) | 0.78 ms |
| follower +100 ppm | 2.23 ms | 6.17 ms, 0.37 frame | +2.00 ms | -90.8 ppm (-100) | 1.53 ms |
| follower -100 ppm | 2.34 ms | 5.17 ms, 0.31 frame | -2.16 ms | +107.3 ppm (+100) | 1.83 ms |
| follower +200 ppm | 3.36 ms | 8.18 ms, 0.49 frame | +3.22 ms | -192.4 ppm (-200) | 1.94 ms |
| follower -200 ppm | 3.85 ms | 8.17 ms, 0.49 frame | -3.79 ms | +215.8 ppm (+200) | 2.22 ms |
| master +80 ppm, follower -60 ppm | 3.10 ms | 6.11 ms, 0.37 frame | -2.59 ms | +143.4 ppm (+140) | 1.73 ms |
| follower 30 fps, +80 ppm | 5.62 ms | 12.54 ms, 0.38 frame | -5.62 ms | -80.2 ppm (-80) | 1.96 ms |
| follower 120 fps, +80 ppm | 1.67 ms | 3.20 ms, 0.38 frame | +1.42 ms | -68.7 ppm (-80) | 0.71 ms |
| follower 144 fps, +80 ppm | 1.63 ms | 3.27 ms, 0.47 frame | +1.22 ms | -76.3 ppm (-80) | 1.47 ms |
| follower 59.94 fps against master 60 fps (+60 ppm) | 1.57 ms | 5.10 ms, 0.31 frame | +1.12 ms | -65.0 ppm (-60) | 1.15 ms |
| follower 60 fps against master 59.94 fps (-60 ppm) | 2.23 ms | 4.78 ms, 0.29 frame | -1.95 ms | +66.8 ppm (+60) | 1.22 ms |
| wireless: 2 to 40 ms, 5 % loss, +80 ppm | 3.58 ms | 8.88 ms, 0.53 frame | +3.23 ms | -80.8 ppm (-80) | 1.30 ms |
| bad network: 5 to 120 ms, 10 % loss, -80 ppm | 4.44 ms | 14.31 ms, 0.86 frame | +0.50 ms | +72.3 ppm (+80) | 2.68 ms |
| asymmetric path: 1 to 3 ms up, 10 to 14 ms down | 4.77 ms | 8.83 ms, 0.53 frame | -4.77 ms | -1.7 ppm (0) | 0.31 ms |
| follower misses 1 frame in 20, +80 ppm | 1.84 ms | 5.08 ms, 0.30 frame | +1.65 ms | -79.7 ppm (-80) | 1.56 ms |

The frames are frames of the follower at its own rate (so 0.38 frame at 30 fps is 12.5 ms). Reading the table:

- **The beat error stays under 15 ms (0.9 frame) in every row.** With a follower at 60 fps or more it is under 9 ms (0.5 frame) on a wired or a wireless network; a follower at 30 fps reads 12.5 ms (0.38 of its frames). The error grows slowly with the injected drift: 1.0 ms at 0 ppm, 2.2 ms at 100 ppm, 3.4 ms at 200 ppm.
- **No pumping.** The 2 s block means vary by 0.3 to 2.7 ms; the correction does not swing.
- **No permanent correction beyond the drift.** With no injected drift the average correction is +0.7 ppm. With a drift it equals the injected difference to within 16 ppm. A real difference between two quartz clocks has to be followed all the time, so a correction in the size of the drift is expected; one beyond it would show as a bias or as pumping.
- **59.94 against 60 fps is no drift of the beat clock.** The beat clock runs on the wall clock of each computer, so the frame rate of a screen does not enter; it only changes when packets are sent and read. In the two rows with 59.94 and 60 fps the frame loops differ and a clock difference of 60 ppm was injected on top; the error is of the size of the 50 and 100 ppm rows.
- **A constant offset of 1 to 6 ms remains.** It is not drift: a datagram carries the time of the frame in which it was sent and is read in the frame in which it arrives, so both ends add up to one frame period of quantisation, and the follower's estimate is biased by a part of the difference of the two frame periods. It is largest when the follower is the slower computer (-5.62 ms at 30 fps) and smallest at equal rates. An asymmetric path biases any two-way estimate by half the difference of the two ways: the row with 2 ms up and 12 ms down on average gives -4.77 ms (half of -10 is -5).
- The follower's own drift estimate (`ClockEstimator`) stays at 0 ppm in almost every row (it reads +200 ppm, the clamp, in the -200 ppm row). The drift is followed by the loop of the beat clock, not by the estimate, because the estimate only takes a value when it is significant.

**One hour with events** (`testLongRun`, 3600 s simulated, 213,812 frames): a follower whose clock difference ramps from +30 to +130 ppm over the hour, paths of 0.5 to 6 ms, 1 % loss, 0.5 % of the frames late, and five events. Whole run: mean error 2.18 ms, 99th percentile 4.70 ms, correction -128.6 ppm against -126.7 injected at the end, pumping 1.00 ms, locked 99.82 % of the frames, one jump of the beat clock after the warm-up (the injected one).

| Event | Worst error | Back under 5 ms after |
|---|---|---|
| master beat jumps by 16 beats (at 630 s) | 7499 ms (the jump itself) | 0.07 s |
| master tempo 128 to 140 BPM (at 1230 s) | 3.15 ms | 0.00 s |
| delay spike of 80 to 200 ms for 8 s (at 1830 s) | 4.26 ms | 0.00 s |
| network outage of 4 s (at 2430 s) | 4.37 ms | 0.00 s |
| master tempo 140 to 128 BPM (at 3030 s) | 12.56 ms | 0.13 s |

The 12 windows of 5 minutes (events left out) have mean errors of 1.26 to 3.19 ms; the last two (2.78 and 3.19 ms) are the largest, which fits the injected drift, grown to between 113 and 130 ppm in those windows. During the outage the beat clock left the network source and came back to it after the network returned (both are checked). The timecode of the follower over the network, outside the events, is off by 1.98 ms on average (worst 5.56 ms).

**What the bench shows that is not a pass.** After the 4 s outage the network timecode of the follower stopped at the last fix plus 0.15 s (`TimecodeTracker`, by design) and was off by up to 7845 ms in the 10 s after the outage began, more than the 4 s of the outage itself: it did not follow the master again until the follower had a new clock fix after the network was back. The cause was not examined further. The beat clock does not have this: it runs on the local clock and was back under 5 ms at once. Nothing was changed for this; if a show uses the network timecode, an outage of a few seconds shows as a stopped timecode that needs a few more seconds to return.

**Hot standby clock check** (`testStandbyClockCheck`): the readiness check "clock" of the failover warns above 50 ms round trip or 15 ms jitter. A real follower in the bench measured:

| Network | Best round trip | Jitter | Check |
|---|---|---|---|
| wired LAN | 15.7 ms | 3.93 ms | ok |
| wireless, 2 to 40 ms, 5 % loss | 32.8 ms | 9.37 ms | ok |
| bad network, 5 to 120 ms, 10 % loss | 33.5 ms | 15.24 ms | warn |
| far away, 30 to 60 ms each way | 82.7 ms | 7.84 ms | warn |

The round trip includes the quantisation by the frame loops of both ends, so a wired LAN already reads 15.7 ms at 60 fps; the 50 ms limit is meant for the whole path, not for the cable.

**What this does not show.** Real quartz clocks drift by the temperature and by their age, so the steady ppm of the model is a simplification. Operating system timers, scheduling delays of a loaded machine, the sockets, a firewall, a real router and real wireless are not in the bench; the only real network run is the two-process test over loopback (`scripts/test_netsync_two_instances.py`, one computer). The bench does not know the wall clocks of two real computers: the beat samples in a `--netsync-report` are stamped with the system clock, so a real two-computer measurement needs the clocks of both set by NTP or PTP and the remaining offset measured (see the protocol below).

## Frame pacing and different display rates

`tests/test_frame_pacing.cpp` (`nvj_frame_pacing_tests`, 39 checks) runs the real `FramePacer` and the real `clampFpsLimit` inside a model of the main loop with a model of the display: with vsync the swap returns at the next vertical blank, without it at once. Time is simulated, 600 s per row. The numbers are what a display model gives, not what a real driver does.

| Limit and display | Pictures per second | Vertical blanks per picture |
|---|---|---|
| 60 on 60 Hz | 59.998 | always 1 |
| 60 on 59.94 Hz | 59.938 | always 1 (the display sets the rate) |
| 59 on 60 Hz (the limit is clamped to 60) | 59.998 | always 1 |
| 144, 90 or no limit on 60 Hz | 60.000 | always 1 |
| 30 on 60 Hz | 30.000 | always 2 |
| 60 on 144 Hz | 60.000 | 2 and 3, 40 % of the pictures are held 3 blanks |
| 120 on 144 Hz | 115.200 | 1 and 2, every fourth picture is held 2 blanks |
| 144 on 144 Hz | 143.998 | always 1 |
| 30 on 144 Hz | 30.000 | 4 and 5, 80 % of the pictures are held 5 blanks |
| 60 on 75 Hz | 60.000 | 1 and 2, 25 % of the pictures are held 2 blanks |

- **A limit that is not a divisor of the display rate gives an uneven cadence** (60 on 144 Hz, 60 on 75 Hz, 30 on 144 Hz): the picture rate is right, but some pictures stay longer than others, which can be seen as judder in a slow movement. A limit of 120 on a 144 Hz display delivers 115.2 pictures per second, not 120. The program does not choose a limit for the display; the limit is set by the person.
- **Missed frames.** With vsync on, one frame in 50 taking 25 ms on a 60 Hz display gives 58.82 pictures per second: each late frame is shown for 2 blanks (705 of them), and no picture is held for 0 or 3 blanks; the pacer starts the next deadline from the late end and does not run ahead to catch up. Ten frames of 40 ms in every 100 give 50.00 pictures per second, 1 blank for most pictures and 3 for the slow ones, never 0. With vsync off, one frame in 100 taking 40 ms gives 59.17 pictures per second, the late frame is followed by exactly one short interval, never two in a row, and the present interval equals the period plus the change of the work time to within 1e-9 s (so the picture spacing follows the work time; only vsync evens it out).
- **The limit can change while it runs:** 144 to 30 at frame 150 gives the new spacing within two frames and an exact mean of 1/30 s afterwards.

**Two screens with different rates.** The outputs swap with interval 0 and are not tied to the vertical blank of their screens, so two screens that really differ in rate drift against each other whatever the program does. The slip is the difference of the two rates, as a calculation (not a measurement; no code of the program is involved): 60 and 59.94 Hz slip by 3.6 pictures per minute (a picture is repeated or lost about every 17 s); 60 and 75 Hz by 900 per minute; 60 and 144 Hz by 5040 per minute, so there is no pairing at all. The refresh rate of Settings, Output is whole hertz, so 59.94 and 60 both show as 60 and raise no warning (see above). Measure it with the sync bars and the evaluation script below: a pair that slips shows as `not in step` with its slips per minute.

## Measurement protocol for real sync hardware

**Status: not run.** Nothing in this section was done on a sync board, a professional graphics card, two computers or Windows. It says how to do it and how to read the result, so that a person with the hardware can run the cells below and fill in the results in [TESTING.md](TESTING.md) (`M-GENLOCK-6` to `M-GENLOCK-8` and `M-MS-6`, status open in `tests/hardware/matrix.json`).

**What is measured.** Because NyrexVJ joins no swap group and drives no genlock input, a lock that holds in any cell below comes from the driver's own settings or from the display chain, not from NyrexVJ. The program says so: its line reads `Genlock: Not active` in every cell. What the cells find out is what the hardware does with the outputs NyrexVJ draws, and what the status line says next to it.

**Tools in this repository.**

- Test pattern `Sync bars` in Settings, Output: a 12 bit frame counter on every open output (`syncBarValue`).
- `python3 scripts/genlock_evaluate.py bars FILE.csv [--bits 12] [--json OUT.json] [--strict]` evaluates counters read from camera pictures: the file has a header `time_s,left,right,...` and one line per camera picture with the counter value of each screen (0 to 4095). The counter wraps at 4096. It reports for each screen against the first: the share of pictures with equal counters, the most common difference in frames, how often the difference changed (slips per minute) and a verdict `in step`, `constant offset of N frames` or `not in step`. `--strict` exits with 1 for `not in step`; 2 means the file could not be read. At least 20 readings are needed. The counters have to be read off the pictures by a person or with a program of their own; nothing here reads video.
- `python3 scripts/genlock_evaluate.py netsync MASTER.json FOLLOWER.json [--clock-offset-ms X] [--window-minutes 60] [--json OUT.json] [--strict]` evaluates two reports written by `NyrexVJ --netsync-report` and reports mean, 99th percentile and worst beat error in ms, the mean signed error, the slope of the error in ppm, the mean per window (default hourly), the creep per hour and a verdict `steady` or `the error moves over time` (steady means: slope within 5 ppm and creep within 1 ms per hour). `--clock-offset-ms` is the follower's wall clock minus the master's, measured, and is removed from the error.
- The program's own `--netsync-report FILE --run-seconds N` and the settings `netSyncRole`, `netSyncHost`, `netSyncPort`, `netSyncName` (see [INTERFACES.md](INTERFACES.md)).
- The swap timing table in Settings, Output and `--gpu-diag-selftest --bench-out FILE` (`summary.hardwareFrameLock`) for the status.

**Before every cell.** Write down the computer, graphics card and driver version, operating system, window system (X11 or Wayland on Linux), the screens and the refresh rate set for each, the cables, and what the driver's tool says about the lock (on NVIDIA the panel of the driver; the exact commands of a vendor tool were not checked here and are not given). Start NyrexVJ with `--no-update-check` and an own `NYREXVJ_DATA_DIR`. Open all outputs, set the test pattern to Sync bars, and note the text of the line `Genlock`.

**Cells for one computer with several outputs** (a new line in the result table for each):

| Cell | Hardware and set-up | What to do | What the line should say | What is read |
|---|---|---|---|---|
| G1 | consumer graphics card, two screens, same rate | frame lock on, Sync bars, film both screens for 5 minutes at a camera rate of at least twice the screen rate | `Not active`, reason "The graphics driver lists no swap group or genlock extension" | `bars`: verdict, slips per minute |
| G2 | as G1 | frame lock off | same | `bars`, to see what the software lock adds |
| G3 | two screens with different rates (59.94 or 60 against 75, 120 or 144) | as G1 | `Not active`, same reason; the swap timing table warns when the rates differ by more than 0.5 Hz | `bars`: slips per minute against the arithmetic in the previous section |
| G4 | professional card with a sync board (NVIDIA Quadro Sync or AMD FirePro S400), the lock set up in the driver's tool, no house signal | as G1, with the driver's lock on and then off | `Not active`, reason "The driver lists swap group extensions, but NyrexVJ does not use them" | `bars`, and the state the driver's tool shows |
| G5 | as G4 with a house signal at 59.94 and at 60 Hz | as G4 | as G4 | `bars` for both rates |
| G6 | the same machine and card under Windows and under Linux | as G1 | the reason for the driver of each system | `bars` on each |
| G7 | a Linux session on Wayland | start, read the line | `Not active`, reason "It cannot be detected here" in orange | the screenshot of the line |
| G8 | a graphics card with a driver in a state that makes the query fail (if one can be found) | start, read the line | `Not active`, reason "Reading the graphics driver failed (...)" with the driver's text | the screenshot of the line |

**Cells for two computers (network sync).** Both computers run the same version of NyrexVJ. Set the clocks of both with NTP or PTP and measure the remaining offset before each run (on Linux with chrony: `chronyc tracking` on both; on Windows: `w32tm /stripchart /computer:OTHER /samples:30 /dataonly`), and pass the offset to `--clock-offset-ms`. A clock offset of 1 ms or more limits what the beat error can say, since the samples are stamped with the system clock; for less, film a click and a flash on both computers instead.

| Cell | Set-up | Run | Read |
|---|---|---|---|
| N1 | two computers, wired LAN, both 60 fps | master with `--run-seconds 600 --netsync-report master.json`, follower with `--run-seconds 600 --netsync-report follower.json`, started within a few seconds, the master with tempo changes and one jump | `netsync` with `--clock-offset-ms`; compare with the bench rows "no drift" and "follower +50 ppm" |
| N2 | as N1 over wireless | as N1 | compare with the wireless and bad network rows |
| N3 | follower on a screen of 59.94 Hz, master 60 Hz; also 30, 120 and 144 fps | as N1 | compare with the rows of the same rates |
| N4 | as N1, long-term drift | `--run-seconds 3600` | `netsync --window-minutes 60`: slope, creep per hour, verdict |
| N5 | as N1, long-term drift | `--run-seconds 28800` (8 hours) with the machines left alone | the same with 8 hourly windows; a creep above 1 ms per hour or a slope above 5 ppm is a finding, not a fail of the program until the cause (clock offset, thermal drift, a sleeping network card) is known |
| N6 | hot standby on two computers | the failover with a standby that follows the master | the readiness check "clock" and the round trip it shows, compared with the table above |

In [TESTING.md](TESTING.md) cells G1 to G3 are `M-GENLOCK-6`, G4 and G5 are `M-GENLOCK-7`, G6 to G8 are `M-GENLOCK-8` and N1 to N6 are `M-MS-6`.

**Long-term drift (1 h and 8 h).** Run N4 and N5 with nothing else touching the machines (no sleep, no update, the same power plan), the master at a fixed tempo and the transport running. Save both report files, the clock offset before and after the run (the offset itself moves over 8 hours, so measure it at both ends and use the mean, and say so in the result), the room temperature if it is known, and the output of `genlock_evaluate.py netsync`. A drift of the clock offset over the run is not a drift of NyrexVJ: report both numbers. The same cells are the way to catch the case where the correction runs permanently in one direction (the slope) or where the error grows by the hour (the creep).

**What counts as passed.** There is no pass for hardware frame lock: the program does not use it. A result is recorded as measured, per cell, with the numbers of the evaluation, the set-up lines above and the date; a cell is `passed` for the status text when the line says what the table above says for that cell, and for a camera run when `bars` gives `in step`; the beat error and the long-term values are compared with the bench rows and the limits are the person's to set, since the bench makes no promise about real networks.

**Result so far for every cell: not run.**

## Joining a swap group (0.121.0)

The questions below were answered for 0.121.0 in [ADR 0160](adr/0160-an-opt-in-hardware-swap-group-for-the-first-output-window.md):

- **Built, as an explicit switch that is off by default** (question 1). Settings, Output, Frame lock: **Join a hardware swap group** and **Bind the group to the barrier of the sync board**.
- **Swap design** (question 2): only the first open output window joins, so a group never holds two windows that NyrexVJ swaps one after the other. The other windows keep the software frame lock.
- **Driver queries** (question 5): the extension must be in the driver's list before any function is loaded; then `QueryMaxSwapGroupsNV`, the join and bind calls and, about once a second, `QueryFrameCountNV` decide the state. The barrier is called running only when the counter goes up.
- **Swap interval** (question 6): the joined window uses interval 1, the others keep 0. The output loop then follows that window's screen.
- **Moving between screens** (question 7): the window leaves and joins again when it goes fullscreen, back to a window, or to another screen through the program; before it closes it leaves the group and the barrier. Moving a window by hand while it is windowed is not noticed.
- **GLX signatures** (question 8): read in the Khronos text of `GLX_NV_swap_group` and `WGL_NV_swap_group` for this change. Wayland and EGL do not offer the functions and the page says so.
- **`WGL_I3D_genlock`** (question 4) stays unused, and the licence questions (9) stay open because no vendor tool or library is used.

The page now shows three lines apart: **Frame pacing** (software frame lock or none), **Swap sync** (the driver's group, with or without barrier and whether its frame counter runs, or none) and **Genlock** (not controlled by NyrexVJ). Whether the board follows a house sync is only shown in the driver's own tool. The test on real hardware is `M-GENLOCK-9`.

## Decisions for the maintainer before anything joins a swap group (up to 0.120.0)

The use of a swap group or barrier is **not built**. [ADR 0051](adr/0051-hardware-sync-status.md) says it needs these decisions first; this page repeats them because they decide whether the next step exists at all. Until they are answered, no swap group, barrier or genlock function is loaded or called, and no setting for it exists.

1. **Should a swap group integration be built at all?** For NVIDIA (`WGL_NV_swap_group`, `GLX_NV_swap_group`) and AMD (FirePro S400), which use the same extension, so one implementation would cover both. If no, this page and KI-28 stay as they are.
2. **Which swap design?** One thread per output window with a barrier, one window over several screens (Mosaic or Eyefinity), or accept the deadlock risk of swapping one after the other. This is the large decision: the forum report says the current pattern can deadlock a group.
3. **On which hardware, who tests it, and what counts as passed?** A locked state read from the driver, the sync bars filmed on several outputs, or several systems with a barrier. `M-GENLOCK-1` to `M-GENLOCK-4` and the new `M-GENLOCK-5` stay open until a person with the hardware has run them.
4. **Should `WGL_I3D_genlock` (timing source and rate) ever be driven from the program,** or is the driver's control panel the only place for that?
5. **Should the status line read the driver's own queries** (`wglQueryMaxSwapGroupsNV`, `wglQueryFrameCountNV`) once an integration is wanted? Only a count above zero and a successful join would be evidence; the extension name alone is not.

Questions found while checking the code for this step, which belong to the same decision:

6. **Swap interval of the output windows.** They use interval 0. The text of `WGL_NV_swap_group` makes a swap wait until every window of the group has issued it and its swap interval has elapsed, and does not discuss interval 0 (read in the text, not tried). Whether a group needs interval 1 is open; changing it would change the behaviour of every output and needs its own decision.
7. **Moving a window between screens.** `glfwSetWindowMonitor` (fullscreen, F11) can change the window and its drawable, which may end a membership of a group. A join would have to be repeated after every such call, and a screen that is plugged out (KI-2) would have to leave the group first.
8. **The GLX signatures** (`glXJoinSwapGroupNV` and the others) were not read, only the WGL text. Wayland and EGL list none of the names.
9. **Licences.** `nvidia-settings` and NV-CONTROL for the lock state were not checked; part of `nvidia-settings` is probably GPL, which is not verified. NVAPI was not looked at either.

## Why joining was not built up to 0.120.0

The prompt asks for detection, status and integration "where appropriate". Detection and status are built. The integration is held back, on purpose:

- **It can hang the output.** NyrexVJ swaps its output windows one after the other on the render thread (`OutputManager::render`). The forum report above describes exactly that pattern as a way to deadlock a swap group. A fix would mean a different swap design (one thread per window, or one window), which is an architecture change for the maintainer to decide on.
- **It cannot be tried here.** There is no sync board, no professional card and no second system in the test machine. Code that joins a group and has never run once is a risk on a live show, and the hard rule of this project is that rendering must not stall.
- **It needs set-up outside the program.** The board, the cables, the timing server and the house sync are configured in the driver's own tool. The program cannot check them.
- **It would change behaviour for people who have not asked for it.** Every use of a swap group changes when a swap happens. It would have to be an explicit switch that is off by default.

What a later integration would have to contain is in [ADR 0051](adr/0051-hardware-sync-status.md), "Open decisions".

## Tests

Automated (run for this change, Linux, 2 cores, no graphics card, Mesa llvmpipe, software OpenGL):

| Test | What it checks |
|---|---|
| `nvj_genlock_status_tests` (`ctest`, no OpenGL, 36,147 checks) | every state through the real function that writes the text of the page: no context, detection impossible (Wayland, EGL), read failed with a stale error from before and with an error during the read, software renderer with and without listed names (wins over unreadable names), no extension, extensions not used, the error text is cut to a safe length, missing query functions, the software lock line on and off, **an exhaustive loop over 5120 combinations of the inputs that never produces a text that says active, locked or available**, the mapping to reasons, and the texts in all seven languages |
| `nvj_hardware_sync_tests` (`ctest`, no OpenGL) | the name lists of software renderers, the vendor from `GL_VENDOR` and `GL_RENDERER`, no context gives `Not checked`, a consumer card gives `Not offered`, a card that lists names gives `Offered by the driver` with the names in a fixed order, a software renderer is never `Offered`, text of any length and text with a null character, the same input gives the same result (60 checks) |
| `NyrexVJ --fresh --no-update-check --no-welcome --gpu-diag-selftest` | the real engine reads the status, a software renderer is not reported as offering anything, the state agrees with the listed names |
| `NyrexVJ --fresh --no-update-check --no-welcome --output-selftest` | the status is read from the driver and the software frame lock is still on afterwards (the existing frame lock checks run as before) |
| `nvj_frame_lock_tests` (`ctest`, no OpenGL) | at 0.107.0 also the timing statistics on made-up time stamps (269 checks in the file, 12 groups for the timing): an empty tracker, a steady output at 60 Hz (rate, middle spacing, window of 240), phase and sign, drift of +600, -600 and +100 ppm, noise with and without drift and the significance rule (a seed whose estimate lies above 250 ppm but inside three standard errors does not warn, another one does), differing reported rates and their priority over the drift warning, outliers (a late frame, a missed frame), bad input (equal, backwards, NaN and infinite times, bits outside the outputs, wrong indexes, a rate of 5000 clamped to 1000), recovery (an output closed and opened again, the reference closed and handed on, `reset`), a reference that misses 100 frames, a window that slides from 30 to 60 Hz, four outputs, the same input gives the same result |
| `NyrexVJ --fresh --no-update-check --no-welcome --output-selftest` (again) | at 0.107.0 six more checks with two real output windows: both are sampled, the first is the reference, the rate of both is measured, the second has a phase and a drift, two windows on one screen report the same rate and no rate warning, a closed output has no numbers. 611 checks, 0 failed |
| `nvj_netsync_drift_tests` (`ctest`, no OpenGL, 211 checks, about 1.3 s) | the drift bench of the section "Several computers": 17 rows of 600 s, the one hour run with five events, the readiness check of the failover with a real follower on four networks |
| `nvj_frame_pacing_tests` (`ctest`, no OpenGL, 39 checks) | the table of "Frame pacing and different display rates": the real `FramePacer` against display models, missed frames with and without vsync, a limit that changes while running |
| `NyrexVJ --fresh --no-update-check --no-welcome --gpu-diag-selftest` (again) | five more checks: the genlock line says `Not active` with the reason that fits the driver, the real query for the names says readable exactly when the window system is not Wayland, reading again gives the start-up answer, a read without a graphics context gives `Not checked` with the warning, and the context is current again afterwards. 25 checks passed, 1 failed: `the driver readout is plausible`, because Mesa 25.2.8 llvmpipe lists `GL_NVX_gpu_memory_info` and reports 0.0 MB free. That check and the code behind it were not changed by this work |
| `python3 scripts/test_genlock_evaluate.py` (stdlib `unittest`, 13 tests) | the evaluation script on made-up data: counters in step, a constant offset, 59.94 against 60 Hz slipping, a counter that wraps at 4096, three screens, bad input and files, the beat error of a steady follower, a follower that runs away, a known clock offset that removes a constant error, paused frames and gaps, no overlap, report files. The CI Linux job does not run it yet |
| `python3 scripts/check_i18n.py` | every new text has a translation in all seven tables |
| `nvj_swap_group_tests` (`ctest`, no OpenGL, 0.121.0) | the names of the swap group states, the three lines for frame pacing, swap sync and genlock in every state: no hardware swap sync without a join, a barrier whose counter was not read yet, does not run or runs, genlock never claimed, and the rule for a running counter |
| `NyrexVJ --output-selftest` (0.121.0) | with the swap group turned on, the first output asks the real driver: under Xvfb with llvmpipe the state is not offered because the driver does not list `GLX_NV_swap_group`, the output keeps drawing with the software frame lock, and turning it off leaves the state off. 633 checks, 0 failed |

None of this proves that a sync board works. The mapping from extension names to states is covered; whether real drivers list what the table above says is not.

**Manual tests on real hardware** are listed in [TESTING.md](TESTING.md) as `M-GENLOCK-1` to `M-GENLOCK-8` and `M-MS-6`: what a consumer card, a professional card and a card with a sync board say; the status next to an NVIDIA or AMD control panel with and without a lock; a second graphics vendor on the same machine; and Windows against Linux; `M-GENLOCK-5` is the table of refresh rates and swap times on screens that really differ; `M-GENLOCK-6` to `M-GENLOCK-8` and `M-MS-6` are the cells of the measurement protocol above. They are open. A release that claims hardware frame lock needs them, and a first version of the integration needs them even more.

## Not tested and not done

- Any real graphics card of any vendor. The probe was only run on a software renderer.
- A professional card, a sync board, genlock to a house signal, several systems, swap barriers.
- Windows. The probe uses GLFW's extension query, which also reads the WGL list, but no Windows run was made.
- Wayland or EGL on a real session: the status `detection impossible` follows the window system and the context API that GLFW reports, and was tested with made-up answers; no Wayland or EGL session was started here.
- A driver that makes the read fail: the error path was tested with made-up answers only, a real error could not be provoked.
- Everything in the measurement protocol, the long-term runs of 1 h and 8 h on two real computers, and the drift bench against real quartz clocks and a real network.
- The calls of `WGL_NV_swap_group` and `GLX_NV_swap_group` that 0.121.0 adds: the join, the barrier, the frame counter, leaving before close and joining again after fullscreen. They were only compiled for Windows with MinGW and run on Linux with a driver that does not list the extension, so only the refusal path ran. `WGL_I3D_genlock` and a read of the lock state of the board are still not written.
- Output windows on another graphics card than the main window. Only the main window's context is asked.
- More than one output window in a swap group, and any use of `WGL_I3D_genlock` (timing control).
- The refresh rate and swap timing table on real screens: two screens with different refresh rates, a screen that is plugged out, Windows (the read of the screen mode was only run on Linux under X11, on Xvfb with a made-up 75 Hz mode, where it read 75; without that mode Xvfb reports 0), a screen mode that changes while the program runs, the choice of the screen for a window that lies on two screens, and the numbers next to the sync bars filmed with a camera (`M-GENLOCK-5`). The test machine renders on the processor, so no number of the table says anything about a real graphics card.

## Sources

Read in November 2026. The program uses none of the code behind them.

- OpenGL registry: [WGL_NV_swap_group](https://skia.googlesource.com/external/github.com/KhronosGroup/OpenGL-Registry/+/master/extensions/NV/WGL_NV_swap_group.txt) and [GLX_NV_swap_group](https://developer.download.nvidia.com/opengl/specs/GLX_NV_swap_group.txt) (the registry mirror and NVIDIA's copy of the text).
- NVIDIA: [Genlock/Frame lock extensions](https://www.nvidia.com/en-us/drivers/IO-10753) and [Frame lock](https://www.nvidia.com/en-us/drivers/IO-10794).
- NVIDIA driver README, [Configuring Frame Lock and Genlock](https://http.download.nvidia.com/solaris/470.103.01/README/framelock.html), and the [Quadro Sync II user guide](https://images.nvidia.com/content/quadro/product-literature/user-guides/Quadro-Sync-II-User-Guide.pdf).
- AMD GPUOpen, [FirePro Framelock OpenGL sample](https://gpuopen.com/learn/framelock-opengl-sample).
- NVIDIA developer forum, [wglJoinSwapGroupNV](https://forums.developer.nvidia.com/t/wgljoinswapgroupnv/30884) (a user report, not a specification).
