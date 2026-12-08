# ADR 0160: An opt-in hardware swap group for the first output window

- **Status:** Accepted (0.121.0). Run on Linux with Mesa llvmpipe under X11, where the driver lists no swap group. Not run on a professional graphics card, a sync board, two computers or Windows.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0051](0051-hardware-sync-status.md), [ADR 0140](0140-genlock-status-reasons-drift-bench-and-measurement-protocol.md), [GENLOCK.md](../GENLOCK.md), [KI-28](../KNOWN_ISSUES.md)

## Context

Up to 0.120.0 NyrexVJ only read whether the driver lists `WGL_NV_swap_group` or `GLX_NV_swap_group` and never joined a group. ADR 0051 and GENLOCK.md held the integration back until a maintainer answered which swap design to use, because the output windows are swapped one after the other on one thread and the forum report in GENLOCK.md says that pattern can stall a group. The task for this version asks for swap groups and barriers where the driver offers them, with the real states shown and the software lock kept as fallback, and for frame pacing, swap sync and genlock to be named apart.

## Decision

1. **Off by default.** Two settings, `hardwareSwapGroup` and `swapGroupBarrier`, both false. A settings file from 0.120.0 loads both as false, so nothing changes for anyone who does not turn it on.
2. **One window only.** Only the first open output window joins swap group 1. A group with one window cannot wait for a second window of the same program, so the stall described in GENLOCK.md cannot come from NyrexVJ's own swap order. The other output windows keep the software frame lock. Several windows in one group would need one swap thread per window and stay unbuilt.
3. **Barrier on request.** With the second setting the group is bound to barrier 1, so the swaps wait for the other computers on the same sync network. A driver that reports no barrier, or refuses to bind, leaves the window in the group and the page says so.
4. **Real driver answers.** The link checks the extension in the driver's list before it loads any function (`glXGetProcAddress` may return a pointer for a function that does not exist), then asks `QueryMaxSwapGroupsNV`. Joined or bound is shown only after the join or bind call returned true. About once a second (every 60 drawn frames) `QueryFrameCountNV` is read; the barrier is called running only when the counter went up between two reads.
5. **Swap interval 1 for the joined window.** The extension makes a window ready to swap once its swap interval has elapsed; with interval 0 that wait has no meaning. The joined window uses interval 1, the other windows keep 0. This paces the whole output loop to that window's screen, which the page and GENLOCK.md say.
6. **Leave and join again.** The window leaves the group (join group 0, barrier 0) before it closes and when the setting is turned off. When it changes between windowed and fullscreen or to another screen, it leaves and joins again. A window that is moved between screens while windowed is not noticed.
7. **Fallback.** If the driver does not list the extension, reports no group or refuses the join, the state is shown with the reason, it is written to the log once, and the software frame lock runs as before. A refused join is not retried until the setting is turned off and on.
8. **Three kinds named apart.** The page shows frame pacing (the software frame lock or none), swap sync (the driver's group, with or without barrier, or none) and genlock (not controlled by NyrexVJ; the sync board's house sync is set and shown in the driver's tool). `WGL_I3D_genlock` stays unused.
9. **Platforms.** Windows through WGL with the window's device context, Linux only under X11 with GLX. Wayland and EGL show the reason that the functions exist only for X11 with GLX.

## Alternatives considered

- **All output windows in one group.** Rejected for now: with one swap thread it can stall, and one thread per window is a larger change of the output loop.
- **Keep the integration unbuilt.** Rejected: the task asks for it, and with one window and the setting off by default the risk stays with those who turn it on.

## Consequences

- People with a sync board can try the group and the barrier from the program; on every other system the page shows why it is not offered.
- Nothing was run on the hardware it is for. `M-GENLOCK-9` describes the test.
