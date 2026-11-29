# ADR 0077: Clip and layer autopilot, trigger modes, continue, quantize per clip and ignore column trigger

- **Status:** Accepted for the follow action per clip and per layer (`FollowAction`, `AutopilotScheduler`), the transport settings per clip (`ClipTransport`), the pass counter of the play head, the release path for the piano mode and the quantize grid per launch request. **Not built:** clip target routing to an output (see the open questions).
- **Date:** 2026-11-29
- **Owners:** Maintainers (pending assignment)
- **Related:** [WORKFLOW.md](../WORKFLOW.md), [MEDIA.md](../MEDIA.md), [SYNC.md](../SYNC.md), [TESTING.md](../TESTING.md), [ADR 0033](0033-live-workflow.md) (launch quantize, the one door for starts), [ADR 0016](0016-show-sync.md) (the beat clock), [ADR 0024](0024-video-pipeline-audit-and-measurement.md) (the play head and its limits)
- **Issue:** [#186](https://github.com/MarlonXDev/NyrexVJ/issues/186)

## Context
- State at main `8a3171d` (0.81.0), as an inventory:
  - **VORHANDEN:** per cell playback with in and out point (the start position), loop mode, speed and clip length in beats (`ClipPlayback`, `src/core/playhead.*`); a trigger restarts the clip at its In point because `Engine::trigger` resets the layer clock; one launch quantize grid for clips, columns and decks with the beat clock, replacement of a waiting launch of the same layer, an immediate start when the clock is lost and a 30 second limit (`LaunchQuantizer`); the engine update that runs the quantizer and the deck auto cycle in beats; `ControlRouter` with rising edge detection for triggers; the DJ show commands next, previous and restart for songs (not for clips); a network sync that can follow the clips of a master.
  - **TEILWEISE:** the end of a clip. `Playhead::finished()` is true for the modes hold and stop only. A loop or a ping-pong never finishes and nothing counted its runs, so "the clip reached its end" could not be asked.
  - **NICHT GEFUNDEN:** a follow action per clip or layer; a trigger mode toggle or piano (the cell button reacts to the click only, nothing releases a clip); continue instead of restart; a quantize grid per clip; ignore column trigger; a deterministic random choice; a way for a launch that came from the autopilot to be told from one by hand.
  - **NICHT VERIFIZIERT:** a clip that runs in two layers at once (one decoder, documented limit in MEDIA.md); the follow action next to a real controller and a real show.
- **Clip target routing.** The prompt names it without saying what is routed. The only target routing in the program is the slice mapping of an output (`src/core/output_map.hpp`), and it has no link to a layer or a clip. A link from a clip to an output belongs to the output work (prompt 57) and was not guessed here. The word was read as the target of a follow action (decision 3).

### Function matrix (before and after)

| Function | Before (0.81.0) | After (0.83.0) | Code |
| --- | --- | --- | --- |
| Follow action per clip | none | next, previous, random, first, last, a numbered clip, nothing | `FollowAction`, `src/core/clip_transport.*` |
| Autopilot per layer | none | the same actions for every clip without its own | `Layer::autopilot`, `resolveFollow` |
| When | none | at the end of the clip, after a number of beats, after a number of frames, with repeats | `AutopilotScheduler::update` |
| Empty slots | not asked | skipped by every choice | `chooseFollowTarget` |
| Seed | none | one seed in the preset, the choice depends on seed, layer and the step since the last start by hand | `followRandom` |
| Runs through a clip | none | `Playhead::passes()` for loop, ping-pong and once, in both directions | `src/core/playhead.*` |
| Trigger mode | click starts | Normal, Toggle, Piano per clip | `ClipTransport::mode`, `Engine::requestTrigger`, `requestRelease` |
| Release | none | piano clips end on mouse release, MIDI note off or an OSC value below 0.5 | `ControlRouter::set`, `ControlHost::releaseClip` |
| Start mode | restart | Restart or Continue per clip | `Engine::trigger` |
| Quantize | one grid for everything | a grid per clip or the deck setting | `LaunchQuantizer::request(..., gridOverride)` |
| Ignore column trigger | none | per clip | `Engine::triggerColumn` |
| Network sync follower | would run its own actions | does not, follows the master | `Engine::autopilotSuspended` |
| Start position | In point | unchanged | `ClipPlayback::in` |

## Decision
1. **The existing scheduler, no second engine.** The autopilot is checked in `Engine::update` next to the quantizer. `AutopilotScheduler` is a core class without OpenGL that gets the beat, the layer clocks, the pass counters and the cells, and returns which clip to start; the engine starts it through the same launch door as a click (`LaunchQuantizer`, `runLaunch`), so quantize, the replacement of a waiting launch and the control paths stay one thing.
2. **Data per cell and per layer.** `ClipTransport` (trigger mode, start mode, quantize grid, ignore column, follow action) sits in `Layer::transport[column]` next to `playback[column]` and is reset when another clip is put into the cell, kept when the clip is replaced everywhere with the playback kept. `Layer::autopilot` is one follow action for the layer, off by default. The seed is `Composition::autopilotSeed`. The preset has the optional entries `transport`, `autopilot` and `autopilotSeed`, written only when something differs from the default, so old presets load as before and a preset without these values is written as before (the frozen compatibility files are unchanged).
3. **Follow actions.** Kinds: Layer setting (inherit), Do nothing, Next, Previous, Random, First, Last and Clip number. Next and previous wrap around and skip empty cells. Random never picks the clip that plays when another one exists. Clip number takes the next filled cell when its own is empty. A layer with a single clip follows itself. Repeats multiply the time (or the number of runs).
4. **Time.** Beats are measured on the beat clock from the moment the clip started, frames on the layer clock (the frame rate of a video, 30 a second for the others, so layer speed and pause count), the end as runs through the range from In to Out (a loop wrap, a ping-pong turn and the finish of hold and stop each count as one run, in either direction). Only video clips have an end; for the others the end never fires, and the panel says so.
5. **Determinism.** The random value is a pure function of the seed, the layer and the step (the number of follow starts since the last start by hand). The same seed and the same start give the same order on every machine.
6. **No double starts.** A follow launch carries the trigger counter of its layer; if the layer was started by something else before it runs, it is dropped. The scheduler holds the layer in a waiting state until the new start arrives and tries again after 35 seconds if it never does (the quantizer's own limit is 30). A launch by hand on a layer cancels a waiting launch of that layer, and clearing a layer does the same.
7. **Jumps.** If the beat or a layer clock goes backwards the interval starts again from the new position, if it jumps forwards the action fires once. If the beat clock is not usable (paused, searching, lost) the beat based actions wait, frames and runs go on. A deck switch, a look or a cleared deck starts the scheduler again.
8. **Manual intervention.** Any start of the layer by hand starts the interval and the random step again, a clear stops it. Scrubbing, stepping and pausing the clip change no counter; a paused clip never reaches its end, but its beat based action still fires.
9. **Piano and toggle.** Toggle acts on the cell itself (a second press clears the layer); a column trigger or an action of the autopilot only starts. Piano needs a release: the cell button reports press and release, and the control router reports a falling edge of a trigger target (a MIDI note off or an OSC value below 0.5) to `ControlHost::releaseClip`. The web interface and cues only start.
10. **Continue.** A start of the clip that already plays on the layer changes nothing (no restart, no new count), unless it came from the autopilot, which starts its interval again.
11. **Quantize.** `LaunchQuantizer::request` takes an optional grid. A request without one follows the grid of the toolbar even if that changes while it waits, a request with its own grid keeps it.
12. **Network sync.** A follower that follows the clips runs no autopilot (`NetSyncSystem::suppressesClipAutopilot`), so it follows the clip changes the master sends and nothing starts twice.

## Alternatives considered
- **Put the follow action into `ClipPlayback`.** It is saved already, but it is only used for video clips (the panel, `MediaPlayer`, the shader controls) and the follow action must work for every clip kind, so it would have mixed two things and changed what Reset playback does.
- **A timeline or cues per layer.** The show timeline and cues exist (ADR 0033, timeline), but they are one absolute sequence per show; a follow action is relative to the clip that plays.
- **Count a pass for ping-pong only once for the whole there-and-back.** Simpler to explain, but "end at reverse" and "end at ping-pong" are then two different things; one run per direction is the same rule for all modes.
- **A follow time in seconds.** Not in the prompt, and it would not follow the tempo.
- **Run the autopilot on the render thread inside the draw.** The play head advances there, but the decision belongs next to the quantizer and has to run with nothing drawn.

## Measured
All values come from a shared machine with two processor cores; the interface was drawn on a software renderer.
- `nvj_transport_tests`: 447 checks, 0 failed (names and clamping, the choice for every kind with empty cells, a single clip and an empty layer, the random function and its spread, the pass counter for loop, reverse loop, ping-pong in both directions, hold, stop, a clock jump, restart and scrub, the scheduler with beats, repeats, frames, the end, jumps forwards and backwards of the beat and the clock, manual intervention, a cleared layer, a layer without clips, retry after 35 seconds, a reset, the sequence for a seed, the layer and the clip setting, the quantizer with an own grid, cancel and a changed global grid, the preset round trip, clamping of wrong values and old files, the cell reset, replace everywhere, the deck copy, the release edge of the router).
- `NyrexVJ --transport-selftest`: 69 checks on the real engine with a free beat clock at 120 BPM and simulated time, 0 failed. Follow starts came 4 beats apart within 0.1 beat, landed on the bar line within 0.2 beat with a grid, and the start counter of the layer equals the number of changes, so no start was doubled. An update with three layers on autopilot took 5.23 microseconds against 5.18 microseconds without (software renderer, two shared cores).
- The interface test (186 checks, 0 failed) draws the Clip window with a selected clip and the Transport section changes no value by being drawn.
- All 86 ctest tests pass, among them the frozen compatibility files.

## Not tested
A real show with a controller (pads with piano mode and note off), the network sync with two computers and the autopilot on the master, a video that runs on two layers at once with a follow action, timing on a real graphics card and a long run (hours) of random follow actions. The end of a clip was tested on the play head and the scheduler with fake numbers; the whole path from a decoded video to a follow start was tested by the interface test only for the controls, not for a real video.

## Consequences
- No change of behaviour for existing presets or shows: every new value has a default that does what the program did.
- Clearing a layer now cancels a start that is still waiting for the grid (before, the clip started later).
- `LaunchRequest` has two more fields and `ControlHost` one more function with an empty default.

## Open questions
1. **Clip target routing.** What should a clip be routed to: an output, a slice, a group of layers? It needs the output work (prompt 57) first.
2. **Ends of non-video clips.** Should a shader or 3D clip with a length (a loop of its own) report an end? Today they have none.
3. **Next on a column or on a deck.** The prompt asks for clips and layers; follow actions that start a whole column or a deck are not built.
4. **Quantize for the follow start.** A follow start uses the grid of the clip it starts. If the maintainer wants it exact (no grid) for the autopilot, the call is one line in `Engine::serviceAutopilot`.
5. **Continue from the last position.** Continue only keeps a clip that already plays; resuming a clip at the position where it was stopped needs one play head per cell and was not built.
