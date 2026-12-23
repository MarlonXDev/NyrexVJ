# ADR 0080: Dashboard with named knobs, several controls per knob and curves

- **Status:** Accepted for eight named knobs on the existing macros, each moving up to 16 controls through an input range, an output range, Invert and a curve, with scopes, a source, the priority hand, timeline, knobs and a refusal of loops. **Not built:** knobs in the undo history, knobs in a collaboration session, more than eight knobs, a control moved by two knobs, a curve on the source itself.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [DASHBOARD.md](../DASHBOARD.md), [MODULATION.md](../MODULATION.md), [TIMELINE.md](../TIMELINE.md), [TESTING.md](../TESTING.md), [ADR 0079](0079-transform-and-slice-transform.md) (state at the start of this work)
- **Issue:** [#192](https://github.com/MarlonXDev/NyrexVJ/issues/192)

## Context
- State at main `52cdeb3` (0.85.0), as an inventory:
  - **VORHANDEN:** eight macros (`Modulators::macros`) that MIDI, OSC (`/nyrex/macro/N`) and the Show timeline move through the control ids `macro/1` to `macro/8`; four LFOs; the control router with normalized values and ids such as `layer/2/opacity`, `master/level` and `mixer/crossfader`; the Show timeline with lanes of keyframes (Hold, Linear, Smooth) evaluated by `evaluateKeys`; the priority hand, timeline, script (`WriteSource`, the hand-over rules in `TimelineRunner` and `EventRunner`); the event automation that writes controls; and the modulation slots of layers, the master and effects, which take a band, an LFO or a macro as a source. A macro is also a value in the node shader (`uMacros`).
  - **TEILWEISE:** one macro can drive many places, but each place is a slot of its own with a target from a fixed list (opacity, scale, speed, hue, brightness, saturation) and an amount. There is no output range, no direction, no curve, no name, and a macro cannot move a control that is not in that list, such as the crossfader or a control of another layer.
  - **NICHT GEFUNDEN:** a name for a macro, a scope, a list of controls with an output range, Invert and a curve for each, an input range, a curve editor, a window that shows all of it, and a check against loops.
  - **NICHT VERIFIZIERT:** a real controller with the knobs, the cost on a real graphics card (the knobs write controls and draw nothing), the Windows build of the new window, and an offline render on a real machine.
- The prompt asks for no second keyframe interpreter and for the control ids and the easing that exist. The curve therefore uses the keyframe type of the Show timeline and `evaluateKeys`, and every target is a control id.

### Function matrix (before and after)

| Function | Before (0.85.0) | After (0.86.0) | Code |
| --- | --- | --- | --- |
| Named macro | number only | name up to 24 characters | `Knob::name` |
| Controls per knob | none directly, slots per place | up to 16, any usable control id | `Knob::bindings` |
| Input range | none | Input from, Input to (minimum distance 0.01) | `knobInput` |
| Output range and direction | amount only | Output from, Output to, Invert | `bindingValue` |
| Curve | none | up to 8 keys, Hold, Linear, Smooth, the same type and evaluator as the timeline | `curveValue`, `evaluateKeys` |
| Source | by hand, MIDI, OSC, timeline | and a band, an LFO, the beat or the bar | `Knob::source`, `ControlKnobHost::source` |
| Scope | none | Project, Deck, Layer, Master | `KnobScope`, `scopeAllowsTarget`, `scopeActive` |
| Manual priority | n/a | a control moved by hand stays with the hand until Give back | `KnobRunner::drive` |
| Timeline priority | n/a | a control that a lane holds is skipped | `timelineHolds`, `KnobHost::heldElsewhere` |
| Loops | n/a | refused before they run (reach matrix and topological order) | `knobReach`, `knobOrder`, `reachLoops` |
| Saving | macros only | `knobs` under `modulators`, only when not default | `knobToJson`, `knobFromJson` |
| Window | none | Dashboard (Timeline menu) | `App::drawDashboardWindow` |
| Offline render | n/a | the knobs run before each frame with the timeline | `OfflineSystem::renderFrame` |

## Decision
1. **A knob is a macro.** `Knob` belongs to the existing macro slot with the same number (`kKnobCount = kMacroCount = 8`), so a macro that is used as a source somewhere, mapped to MIDI or set over OSC keeps working. The value of the knob is the value of `macro/N`; it is not stored twice.
2. **The transfer function.** The input `x` is the macro value put into 0 to 1 between Input from and Input to (a width of at least 0.01). The curve maps `x` to 0 to 1, Invert turns it around, Output from and Output to map it into the range of the control, and the result is clamped. A switch goes on at one half. An empty curve is a straight line and is not saved.
3. **The curve is a list of timeline keyframes.** `Keyframe {seconds, value, shape}` is used with `seconds` as the position from 0 to 1, evaluated by the existing `evaluateKeys`, so there is no second interpreter. A curve has at most 8 keys, the first at 0 and the last at 1, a distance of at least 0.02 between keys, and a curve that is a straight line is stored as empty.
4. **Targets are control ids.** A knob writes through `ControlSystem::setTarget`, marked as a script write (`WriteScope`), the same path as the timeline and the event automation. Triggers and the tempo (`master/bpm`) are refused because a continuous value cannot press a button and the tempo has its own owners. A toggle goes on at one half.
5. **Who wins.** Hand, then the Show timeline, then the knobs. The runner remembers what it wrote. If the control later differs by more than 0.004, something else moved it and the control is Overridden: the knob stops writing until Give back. A target that a timeline lane holds is skipped (Held), using one function (`timelineHolds`) that the event automation now uses too. Changing the shown deck or editing any knob gives everything back, so a hand move never stays hidden for long. Writes stop while the network sync suppresses automation (Paused).
6. **Loops are refused, not run.** An edge exists from knob A to knob B when A moves `macro/B` or B takes the macro of A as its source. A binding or a source that would close a circle is refused (Would loop), and the rest runs in topological order so a chain of knobs gives the same result in every frame.
7. **One control, one knob.** Two knobs on one control would fight every frame. The lower numbered knob keeps it and the other shows Another knob moves it. The same control cannot be added twice to a knob.
8. **Scope.** Project is every control. Deck is every control, but only while that deck is shown (the knob waits otherwise). Layer is only `layer/N/...` of one layer, Master only `master/...` and `mixer/...`. The scope is checked when a control is added and again when the knobs run, so a file cannot put a control outside its scope.
9. **Files.** `knobs` is written under `modulators` only when at least one knob differs from the defaults, and `knobFromJson` normalizes everything it reads (names, scope, ranges, curve keys, at most 16 controls). A preset or project without `knobs` loads with default knobs, which is the migration. Old programs ignore the key. The frozen compatibility files are unchanged.
10. **Offline render.** `OfflineSystem` runs the same runner with the timeline of the render before each frame, so a rendered show has the knobs.
11. **Window.** One window with eight collapsing knobs and a popup with a search field to add a control, where controls that are refused are listed with the reason as a tooltip. The curve editor drags, adds and removes points, shows the live input and the result.

## Alternatives considered
- **More knobs than the macros.** It would need new control ids, new OSC addresses and new sources in every modulation slot. Eight knobs on the eight macros keep everything that exists.
- **A second envelope system next to the timeline.** The prompt forbids a second keyframe interpreter. A curve is a list of the same keyframes.
- **Knobs writing as the hand.** The timeline and the event automation would then treat a knob as the user and give way to it, or the knob would fight them. A script write is what the other two already ignore or respect.
- **Allow two knobs on one control and sum them.** It needs a rule for ranges and toggles, and a controller cannot show it. A refusal with a reason is easier to understand.
- **Run loops with a delay of one frame.** It would work but the result depends on the order of the frame and makes a show hard to repeat. A refusal is safe.
- **Store knobs per deck.** Macros are global, and a knob is a macro. The scope Deck covers the case where a knob should act only on one deck.

## Measured
All values come from a shared machine with two processor cores, software OpenGL (Mesa llvmpipe).
- `nvj_knob_tests`: 279 checks, 0 failed. They cover the defaults, the end points of curves (first at 0, last at 1, gaps, a straight line stored as empty), the range of input and output, several controls on one knob, the priority of the hand (a moved control stays until Give back and the others keep following), a source together with a hand move, loops (a knob that moves itself, two knobs that move each other, a chain), the order of a chain, two knobs on one control, the four scopes, held and unusable controls, pause and a change of the deck, normalization of damaged knobs, the JSON round trip, a preset of an earlier version, and damaged files.
- Cost of the runner: 8 knobs with 16 controls each (128 controls, all written every frame) take 31 microseconds per frame in `nvj_knob_tests` with a fake host, and 35 microseconds per frame on the real control system in the interface test. A knob without controls takes no time, because the runner is skipped when nothing is in use. No extra render pass runs.
- `Knob` is 80 bytes, so `Composition` is 640 bytes larger and 146,952 bytes in total.
- The interface test (`--interface-uitest`): 198 checks, 0 failed, among them the Dashboard window inside the main window with three knobs filled, one knob moving three controls through their own curve, direction and range (0.45, 0.75 and 0.30), a control moved by hand that stays with the hand while the others keep following, Give back, and a cleared knob that leaves nothing running.
- ctest: all 89 tests pass, among them the frozen compatibility files, also with a stack of 1 MB (`ulimit -s 1024`, the Windows default).

## Not tested
A real controller on a knob, a real graphics card (the knobs do not draw, but the controls they move do), an offline render of a real show with knobs, the Dashboard with a mouse and touch (the interface test fills the window and checks it, but does not click or drag in the curve), and the Windows build before the continuous build ran. The manual test M-DB-1 in [TESTING.md](../TESTING.md) is open.

## Consequences
- No change for existing presets, decks, shows and controllers: without knobs the runner does nothing and nothing is written to a file.
- `ControlEventHost` now asks the shared `timelineHolds` function, so there is one rule for "a lane holds this control".
- `Composition` carries eight knobs (about 0.6 KB).
- A hand move of a control that a knob moves has a visible state (Moved by hand) and needs a click on Give back. This is what keeps the hand first.
- The Unreal plugin and the network sync do not know the knobs, and the knobs are not shared in a collaboration session (only the LFOs are, as before). A PC that follows another PC does not write knobs.

## Open questions
1. **Undo.** Knobs are not in the undo history. Should an edit of a knob, a control or a curve be undoable like the layers?
2. **Collaboration.** Should the knobs be shared like the LFOs? It needs a decision about who owns a knob while two people edit.
3. **Number of knobs.** Eight knobs may be few for a large show. More need new control ids and OSC addresses.
4. **One control on two knobs.** Some users may want a sum or a maximum. It needs a rule that a controller can show.
5. **Release of a hand move.** A hand move stays until Give back. A time out or a release when the control is moved back to the value of the knob could be friendlier.
6. **Curve on the source.** A band of the music goes to the macro as it is. A curve before the macro would help with audio, but a curve on each control already does it per control.
7. **Controls that are not control ids.** Parameters that have no control id (such as the values of Transform from ADR 0079) cannot be moved by a knob until they get ids. **Since 0.137.0** the transform values and the controls of shader clips have ids.
8. **Real hardware.** A controller with soft take-over and the feel of a curve on a real knob.
