# Hardware frame lock and genlock

This page says what NyrexVJ does about professional graphics sync hardware (since 0.57.0), what it does not do, and why. It was written for prompt 12 ("Optional: Hardware Genlock"), issue [#130](https://github.com/MarlonXDev/NyrexVJ/issues/130), decision record [ADR 0051](adr/0051-hardware-sync-status.md).

**Short version.** NyrexVJ detects whether the graphics driver lists the swap group extensions and shows that in Settings, Output, below the frame lock. It does not use them. It does not join a swap group, does not bind a barrier, and changes no driver setting. The software frame lock ([SYNC.md](SYNC.md), [OUTPUTS.md](OUTPUTS.md)) is the only frame lock that runs, on every machine. Nothing here was run on a sync board, a professional graphics card or any real hardware.

After 0.106.0 the same page of the settings also shows, for every open output, the refresh rate the system reports for its screen and the times at which its swap call returned (drift, phase, outliers). That is measurement and a warning text, nothing more: it joins nothing and switches nothing, and it measures when the swap call returns to the program, not what the screens do. Details in "Refresh rate and swap timing" below.

## What was decided

| Question | Decision |
|---|---|
| Is genlock promised in software? | No. The software frame lock draws all outputs first and swaps them one after the other; it is not a genlock and the program says so. |
| Is anything detected? | Yes. The names of the swap group and genlock extensions the driver lists, the kind of graphics (NVIDIA, AMD, Intel, software renderer, other) and one of three states: not checked, not offered, offered by the driver. |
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

Settings, Output, below the frame lock and its swap skew text:

- **Hardware frame lock:** `Not checked` (no graphics context was available), `Not offered by this graphics driver`, or `Offered by the driver, not used by NyrexVJ`.
- **Driver extensions:** the names found, only when there are any.
- A tooltip that explains the three limits above: it needs a sync board, cables and a driver setup; the line cannot see a board or a lock; NyrexVJ joins no group and changes no setting.

The same result is written once to the log at start-up (`Hardware frame lock: ... the software frame lock is the one in use`) and to the report of `--gpu-diag-selftest`.

A software renderer (llvmpipe, softpipe, swrast, GDI Generic, Microsoft Basic Render Driver) is never reported as offering anything, even if its driver lists a name. Without a graphics context the state is `Not checked`.

The probe runs once in `Engine::init()` on the main window's context. It reads `GL_VENDOR`, `GL_RENDERER` and asks GLFW for six names (`WGL_NV_swap_group`, `GLX_NV_swap_group`, `WGL_I3D_genlock`, `WGL_I3D_swap_frame_lock`, `GLX_SGIX_swap_group`, `GLX_SGIX_swap_barrier`). It does not create a window, call any swap group function or touch the render loop; the cost is a few string reads at start-up.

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

## Decisions for the maintainer before anything joins a swap group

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

## Why joining is not built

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
| `nvj_hardware_sync_tests` (`ctest`, no OpenGL) | the name lists of software renderers, the vendor from `GL_VENDOR` and `GL_RENDERER`, no context gives `Not checked`, a consumer card gives `Not offered`, a card that lists names gives `Offered by the driver` with the names in a fixed order, a software renderer is never `Offered`, text of any length and text with a null character, the same input gives the same result (60 checks) |
| `NyrexVJ --fresh --no-update-check --no-welcome --gpu-diag-selftest` | the real engine reads the status, a software renderer is not reported as offering anything, the state agrees with the listed names |
| `NyrexVJ --fresh --no-update-check --no-welcome --output-selftest` | the status is read from the driver and the software frame lock is still on afterwards (the existing frame lock checks run as before) |
| `nvj_frame_lock_tests` (`ctest`, no OpenGL) | at 0.107.0 also the timing statistics on made-up time stamps (269 checks in the file, 12 groups for the timing): an empty tracker, a steady output at 60 Hz (rate, middle spacing, window of 240), phase and sign, drift of +600, -600 and +100 ppm, noise with and without drift and the significance rule (a seed whose estimate lies above 250 ppm but inside three standard errors does not warn, another one does), differing reported rates and their priority over the drift warning, outliers (a late frame, a missed frame), bad input (equal, backwards, NaN and infinite times, bits outside the outputs, wrong indexes, a rate of 5000 clamped to 1000), recovery (an output closed and opened again, the reference closed and handed on, `reset`), a reference that misses 100 frames, a window that slides from 30 to 60 Hz, four outputs, the same input gives the same result |
| `NyrexVJ --fresh --no-update-check --no-welcome --output-selftest` (again) | at 0.107.0 six more checks with two real output windows: both are sampled, the first is the reference, the rate of both is measured, the second has a phase and a drift, two windows on one screen report the same rate and no rate warning, a closed output has no numbers. 611 checks, 0 failed |
| `python3 scripts/check_i18n.py` | every new text has a translation in all seven tables |

None of this proves that a sync board works. The mapping from extension names to states is covered; whether real drivers list what the table above says is not.

**Manual tests on real hardware** are listed in [TESTING.md](TESTING.md) as `M-GENLOCK-1` to `M-GENLOCK-5`: what a consumer card, a professional card and a card with a sync board say; the status next to an NVIDIA or AMD control panel with and without a lock; a second graphics vendor on the same machine; and Windows against Linux; `M-GENLOCK-5` is the table of refresh rates and swap times on screens that really differ. They are open. A release that claims hardware frame lock needs them, and a first version of the integration needs them even more.

## Not tested and not done

- Any real graphics card of any vendor. The probe was only run on a software renderer.
- A professional card, a sync board, genlock to a house signal, several systems, swap barriers.
- Windows. The probe uses GLFW's extension query, which also reads the WGL list, but no Windows run was made.
- Wayland or EGL: the GLX and WGL names are not listed there, so the state is `Not offered` even if the card could do it through another API.
- Output windows on another graphics card than the main window. Only the main window's context is asked.
- A switch to join a swap group, and any use of `WGL_I3D_genlock` (timing control).
- The refresh rate and swap timing table on real screens: two screens with different refresh rates, a screen that is plugged out, Windows (the read of the screen mode was only run on Linux under X11, on Xvfb with a made-up 75 Hz mode, where it read 75; without that mode Xvfb reports 0), a screen mode that changes while the program runs, the choice of the screen for a window that lies on two screens, and the numbers next to the sync bars filmed with a camera (`M-GENLOCK-5`). The test machine renders on the processor, so no number of the table says anything about a real graphics card.

## Sources

Read in November 2026. The program uses none of the code behind them.

- OpenGL registry: [WGL_NV_swap_group](https://skia.googlesource.com/external/github.com/KhronosGroup/OpenGL-Registry/+/master/extensions/NV/WGL_NV_swap_group.txt) and [GLX_NV_swap_group](https://developer.download.nvidia.com/opengl/specs/GLX_NV_swap_group.txt) (the registry mirror and NVIDIA's copy of the text).
- NVIDIA: [Genlock/Frame lock extensions](https://www.nvidia.com/en-us/drivers/IO-10753) and [Frame lock](https://www.nvidia.com/en-us/drivers/IO-10794).
- NVIDIA driver README, [Configuring Frame Lock and Genlock](https://http.download.nvidia.com/solaris/470.103.01/README/framelock.html), and the [Quadro Sync II user guide](https://images.nvidia.com/content/quadro/product-literature/user-guides/Quadro-Sync-II-User-Guide.pdf).
- AMD GPUOpen, [FirePro Framelock OpenGL sample](https://gpuopen.com/learn/framelock-opengl-sample).
- NVIDIA developer forum, [wglJoinSwapGroupNV](https://forums.developer.nvidia.com/t/wgljoinswapgroupnv/30884) (a user report, not a specification).
