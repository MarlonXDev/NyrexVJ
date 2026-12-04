# ADR 0051: Hardware frame lock and genlock: detect and show what the driver offers, keep the software frame lock, and do not join a swap group yet

- **Status:** Accepted for the detection and the status line (requested by MarlonXDev as prompt 12). Issue [#130](https://github.com/MarlonXDev/NyrexVJ/issues/130). **The use of a swap group, a barrier or a genlock input is not built and needs the maintainer's decision and real hardware.** Nothing was run on a sync board, a professional graphics card, a second system or Windows. An addendum at 0.107.0 adds a measurement of the refresh rate and the swap return times per output; it changes nothing in this decision.
- **Date:** 2026-11-26
- **Owners:** Maintainers (pending assignment)
- **Related:** [GENLOCK.md](../GENLOCK.md), [SYNC.md](../SYNC.md), [OUTPUTS.md](../OUTPUTS.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), [TESTING.md](../TESTING.md), [ADR 0016](0016-show-sync.md)

## Context
The prompt asked to review the software frame lock and the output delay, to look into professional GPU sync hardware and driver interfaces without promising genlock in software, to add detection, status and integration where appropriate, to keep the software frame lock as the fallback, and to treat real hardware tests as a precondition for a release.

## Findings (what existed before)
- **Existed:** the software frame lock and the output delay (0 to 8 frames) with a shared ring of copies, the swap skew measurement and the sync bars test pattern (`src/core/frame_lock.*`, `src/render/output_manager.cpp`, `src/render/output_window.cpp`), the setting `outputFrameLock`, tests (`nvj_frame_lock_tests`, `--output-selftest`) and text in [SYNC.md](../SYNC.md) that says "It is not a hardware genlock".
- **Not found:** any detection or use of swap group, swap barrier or genlock extensions.
- **Not verified:** any behaviour on hardware that supports them.
- The table with code locations is in [GENLOCK.md](../GENLOCK.md).

## Decision
1. **Detect, do not use.** `readHardwareSyncProbe()` (`src/render/hardware_sync_probe.cpp`) reads `GL_VENDOR`, `GL_RENDERER` and asks GLFW whether six names are listed: `WGL_NV_swap_group`, `GLX_NV_swap_group`, `WGL_I3D_genlock`, `WGL_I3D_swap_frame_lock`, `GLX_SGIX_swap_group`, `GLX_SGIX_swap_barrier`. `assessHardwareSync()` (`src/core/hardware_sync.cpp`, no OpenGL, unit tested) turns that into a vendor class and one of three states: `Unknown` (shown as "Not checked"), `NotOffered`, `OfferedByDriver`.
2. **A name is not a board.** The state says what the driver lists. The program cannot see a sync board, a cable, a house signal or a locked state, so no text says "locked", "available" or "genlock" without the qualifier "offered by the driver", and the tooltip says what the line cannot tell.
3. **A software renderer never counts as offering anything**, even when its driver lists a name.
4. **The software frame lock stays the only lock that runs.** It is on by default as before. No code reads the new status to change it, and the output self test checks that it is still on after the status was read.
5. **Where it is shown.** Settings, Output, below the swap skew text; one log line at start-up; the report of `--gpu-diag-selftest` (`summary.hardwareFrameLock`). No new setting, no new file format, no preset key.
6. **Cost.** One probe at start-up (two string reads and six extension queries, no window, no draw call). No per-frame work.
7. **No swap group call.** The functions `wglJoinSwapGroupNV`, `wglBindSwapBarrierNV`, `glXJoinSwapGroupNV` and the genlock functions of `WGL_I3D_genlock` are not loaded or called.

## Why joining a swap group is not built now
- NyrexVJ swaps its output windows one after the other on one thread. A group swaps only when every member has issued its swap, and a forum answer reports that this pattern can deadlock the swap. Making it safe means another swap design. That is a change to the output path for the maintainer to decide, not a small addition.
- The test machine has no sync board, no professional card and no second system. Untested code on the output path is a risk on a live show, where rendering must not stall.
- The sync board, its cables, the timing server and the house signal are set up in the driver's tool, outside the program.
- Whatever is built later must be an explicit switch that is off by default.

## Alternatives considered
- **Join a swap group when the driver offers it.** Rejected for the reasons above; it would also change the behaviour of machines whose owners did not ask for it.
- **Detect through the driver's own query functions (`wglQueryMaxSwapGroupsNV`, `wglQueryFrameCountNV`).** More information (the number of groups, the frame counter), but it means loading and calling driver functions that were never run here. The names are enough for an honest status line. Left for the follow-up.
- **Report "genlock available" for any NVIDIA or AMD card.** Wrong for most cards and for every card without a board. Rejected.
- **Simulate genlock in software (a shared clock, a phase lock between the render loops).** The prompt forbids presenting software as genlock. The existing network sync and frame lock already do what software can do and say what they are not. Not built.
- **A separate settings page or a new setting.** One line below the frame lock is enough while nothing is switchable.

## Consequences
- With a driver that lists nothing, which is the usual case, the line says "Not offered by this graphics driver" and nothing else changes.
- With a driver that lists names, the line says "Offered by the driver, not used by NyrexVJ" and lists them. Nothing changes in the output, and the page says so.
- New tests run in the continuous build: `nvj_hardware_sync_tests` (60 checks) and the checks added to `--gpu-diag-selftest` and `--output-selftest`.
- A few strings were added in all seven languages.

## Open decisions for the maintainer
1. Should a swap group integration be built at all, and for which of NVIDIA (`WGL_NV_swap_group`, `GLX_NV_swap_group`) and AMD (FirePro S400)? Both use the same extension, so one implementation would cover both.
2. Which swap design? One thread per output window with a barrier, one window with several displays (Mosaic), or accept the risk. This is the larger decision.
3. On which hardware is it tested, who tests it, and what counts as passed (a locked state read from the driver, the sync bars photographed on several outputs, several systems with a barrier)?
4. Should `WGL_I3D_genlock` (timing source and rate) ever be driven from the program, or is the driver's control panel the only place for that?
5. Should the status line read the driver's own group and frame counter queries once it is clear that an integration is wanted?

## Validation and open questions
- Manual tests `M-GENLOCK-1` to `M-GENLOCK-4` in [TESTING.md](../TESTING.md) are open. Until they have run on real cards, the claim of this ADR is only: the names are read, the states follow from them, and the software frame lock is unchanged.

## Addendum at 0.107.0: refresh rate and swap timing per output

The open item "test on supported hardware, add real synchronisation only on a confirmed API, fallback and drift measurement" was checked against the code first. Result: the detection, the status and the software fallback exist and are covered by tests; a swap group call, a feature gate, an active state and the driver's own queries do not exist; the drift measurement was only the `SkewTracker` (time between the first and the last swap of a frame); a "multi-PC frame lock" does not exist in the code ([ADR 0041](0041-multi-pc-sync.md) synchronises beat and controls and says it makes no hardware frame sync claim). A roadmap item is an idea until the maintainer decides, so only the part that needs no hardware and no decision was built.

### Decision
1. **Extend the existing measurement, do not add a second one.** `SwapTimingTracker` in `src/core/frame_lock.hpp/.cpp` sits next to `SkewTracker`. It is pure statistics on time stamps (seconds, `double`), has no clock and no OpenGL, and is unit tested on made-up time stamps. `OutputManager::render` takes the time at which each output's swap call returned (the same instants that feed the skew) and hands them over once per frame.
2. **Per output it reports:** the refresh rate the system reports for the screen (`glfwGetVideoMode`, whole hertz, read only), the measured swap rate (a straight line through the last 240 return times, at least 30 needed), the middle spacing, the spread of the spacing, the longest spacing, the number of outliers (spacing above 1.5 or below 0.5 times the middle one), the phase against the reference output (the first output that swaps) and the drift against it in parts per million with the standard error of that estimate.
3. **Two warnings, nothing else changes.** Reported rates that differ by more than 0.5 Hz between open outputs ("the outputs sit on screens with different refresh rates"), and a drift above 250 ppm that is also above three times its own standard error ("the swap times of the outputs drift apart"). The first wins. Neither changes how anything is drawn or swapped.
4. **The screen of a window** for the refresh rate: the window's screen when it is fullscreen, otherwise the screen with the largest overlap of its work area with the window, otherwise the chosen screen. `OutputWindow::updateRefreshRate()` reads it when the window opens, when fullscreen is switched and every 120 frames from `OutputManager`. No call changes a window, a mode or a setting.
5. **Honest labelling.** What is measured is when `glfwSwapBuffers` returned to NyrexVJ. Output windows use swap interval 0 and the swaps of a frame are issued one after the other on one thread, so the return times do not follow the screens unless the driver forces the vertical blank. A drift near zero is not evidence of a lock. The page in Settings, the tooltip, GENLOCK.md, SYNC.md and the manual say so, and name the sync bars filmed with a camera as the evidence.
6. **No new setting, file format, preset key or API.** Old projects, presets and settings load as before; `outputFrameLock` keeps its default and meaning. The statistics start empty, restart when the frame lock is switched and when `resetSkew()` is called, and drop an output's numbers when its window closes.
7. **Cost.** 37 ns per frame to take four time stamps in (scratch program, `-O2`, 2 core test machine), 13.6 us to compute the table for four outputs, only while the Output page is open, and a read of the screen mode every 120 frames per open output. No allocation per frame, no waiting, no extra swap or context switch.

### Not built
- Everything in stage 2: a setting `outputHardwareSwapGroup`, `swap_group_*` files, loading `wglJoinSwapGroupNV` and the other functions, an active or failed state, the driver's own queries. They wait for the decisions below.
- A reaction to a screen that is plugged out or changed while the program runs (KI-2), a different swap interval, a swap thread per output.
- Any claim about a locked state.

### What was run
Linux only, software OpenGL, no graphics card: `nvj_frame_lock_tests` (269 checks, 12 groups for the timing, plus mutation runs of the statistics on a copy outside the tree: 14 deliberate changes of thresholds, signs and conditions were each caught by the final tests; one of them, dropping the significance rule, survived the first version of the tests and led to two more cases), `--output-selftest` (611 checks, six of them new: two real windows sampled, reference, rate, phase and drift, same rate on one screen, no numbers for a closed output), and the screen read on Xvfb with a made-up 75 Hz mode (read as 75; without the mode Xvfb reports 0). Not run: a real graphics card, two screens with different rates, Windows, a plugged out screen, a camera comparison, the table on a screen shot (the settings page could not be scrolled by synthetic input in this environment, so only the drawing code ran, not its look).

### Open decisions (unchanged, repeated here and in GENLOCK.md)
The five questions above still stand and still block stage 2: 1 whether to build it at all, 2 which swap design, 3 which hardware, who tests and what counts as passed, 4 whether `WGL_I3D_genlock` is ever driven from the program, 5 whether the status line reads the driver's own queries. Four more came up while checking the code and belong to the same decision:
6. The output windows use swap interval 0. The extension text lets a group swap only when every window issued its swap and its interval has elapsed and does not discuss interval 0. Whether a group needs interval 1 is not settled, and interval 1 would change every output.
7. `glfwSetWindowMonitor` (fullscreen) can change the window and its drawable and may end a group membership; a join would have to be repeated after it and before a screen is removed.
8. The GLX signatures were not read, and Wayland or EGL list none of the names.
9. The licence of whatever reads the lock state (NVAPI, NV-CONTROL, parts of `nvidia-settings`) was not checked.
