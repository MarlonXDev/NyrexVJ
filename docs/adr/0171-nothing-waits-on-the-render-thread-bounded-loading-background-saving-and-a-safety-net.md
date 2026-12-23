# ADR 0171: Nothing waits on the render thread, bounded loading, background saving and a safety net

- **Status:** Accepted (0.137.0). Unit tests, self tests and measurements on Linux with software OpenGL. Not run on a graphics card, on Windows, on macOS or next to VRChat.
- **Date:** 2026-12-23
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0028](0028-live-recording.md), [ADR 0087](0087-network-output-srt-and-rtsp-publisher-with-the-recording-encoder.md), [ADR 0130](0130-live-failure-detection-picture-watch-stall-watchdog-memory-watch-and-display-claims.md), [PERFORMANCE.md](../PERFORMANCE.md), [LIVE_RELIABILITY.md](../LIVE_RELIABILITY.md)

## Context

Interface, engine and output windows are drawn by one thread. Everything that thread waits for stops the picture on every output at once. A review of the code found such waits in many places: NDI and OMT sent inside the frame, readbacks with two buffers that were mapped whether or not the graphics card had finished, an encoder opened by the click on Start, a decoder closed while its drive did not answer, folders read once a second, the show turned into text twice for every autosave, shaders compiled at the moment an effect first drew, and pictures of any size decoded in any number and handed to the card in one piece. An exception in a frame or in a thread ended the program.

## Decision

1. **One kind of readback.** `ReadbackRing` has three buffers with a fence each. A buffer is asked once per frame with a timeout of zero and never waited for; when all are busy the picture is left out and counted. NDI, OMT, SDI, the webcam, depth effects, scopes, snapshots and the monitor pictures of the control API use it.
2. **Senders have a thread and a mailbox for one picture.** The mapped buffer is lent to the sender (`FrameLease`), so nothing is copied on the render thread. A newer picture replaces the one that waits. Stopping does not wait for the network; the program collects stopped senders when it ends.
3. **Job pools with a limit instead of a thread per file.** Pictures and scenes: two threads, two jobs in line. Videos: six threads, sixteen in line. Closing decoders: four threads of its own. A full line means "ask again next frame", so nothing piles up. Loads can be cancelled, and a result nobody wants is thrown away on a background thread.
4. **Portions on the way to the card.** 8 MiB per frame for pictures, meshes and morph data together. Pictures are shown with at most 4096 pixels on the longer side, scaled once while they load. Model textures up to 8192 pixels are scaled to the limit instead of being left out.
5. **Programs are prepared before they are needed.** Effects, generated clips, transitions, mixers and material shaders are handed to the driver ahead of time and taken over when `GL_COMPLETION_STATUS` says so, with one to four compiler threads. Without that extension compiling, linking and checking are spread over frames. Offline rendering, tests with a frame count and benchmarks of single scenes keep the immediate way, so their pictures do not change.
6. **Saving happens elsewhere.** The render thread copies the show or the settings, a thread turns them into text and writes them. Settings are written once 0.3 seconds after the last change. Loading settings and closing the program write what still waits first.
7. **Folders and disk questions have one watcher and one cache.** The interface shows the last answer.
8. **A safety net at every entry.** The frame and every thread catch exceptions, write them to the log and go on or end alone. The frame also restores the state of the interface library and saves the show, at most every ten seconds.
9. **The rest of the computer comes first where it can.** Decoding, encoding, loading and model threads run below normal priority. The process stays at normal priority. The memory guard can follow the free memory the driver reports, so clips that do not play make room for VRChat (off by default).

## Alternatives considered

- **An own cache of compiled programs on the disk.** `glGetProgramBinary` would allow it. The drivers of NVIDIA, AMD, Intel and Mesa keep such a cache themselves, a binary that fits the driver only by its version text can end inside the driver where nothing can catch it, and the cost it would save is hidden by point 5. Not built.
- **A second thread that draws the outputs.** It would keep an output alive while the engine waits, but every resource would have to be shared between contexts and the frame lock would lose its meaning. Taking away the waits is simpler and helps the interface too.
- **Waiting with a short limit instead of never.** A limit of a few milliseconds per sender adds up with four outputs, and at 144 frames per second there is no room for it.
- **Vertical sync on every output.** Each swap would wait for its own screen and the waits add up. The outputs swap without waiting and only the main window follows its screen, as in [ADR 0051](0051-hardware-sync-status.md) and [ADR 0160](0160-an-opt-in-hardware-swap-group-for-the-first-output-window.md). A hardware swap group is the exception.

## Consequences

- Pictures sent over NDI and OMT are one to two frames older than the output, before it was one.
- A sender needs three buffers instead of two (100 MB at 3840 x 2160, twice that in 16 bit). It counts against the output budget.
- An effect used for the first time in a show can appear a few frames later, and a recording begins when its encoder is open, not at the click.
- Settings changed in the last second before a crash are lost.
- What stays on the render thread is listed in [LIVE_RELIABILITY.md](../LIVE_RELIABILITY.md#what-must-never-wait).
