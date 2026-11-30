# Dashboard

The Dashboard turns the eight macros into named knobs. One knob moves up to 16 controls at once, and each control has its own output range, direction and curve. The decision and the alternatives are in [ADR 0080](adr/0080-dashboard-knobs-with-curves.md).

Nothing is changed for a composition that does not use it. A knob that has no control and no name does nothing, no control is written, and presets without knobs are saved and loaded as before.

## What there is

| Part | Where | What it does |
| --- | --- | --- |
| Knob | Timeline, Dashboard... | one of the eight macros with a name, a scope, a source and an input range |
| Control of a knob | the knob, Moves these controls | an output range, Invert and a curve for one control |
| Curve | the knob, a control, Curve | keys from 0 to 1 that shape how the knob maps to the control |
| Give back | the knob or the top of the window | gives a control that you moved by hand back to the knob |

The value of a knob is the macro with the same number. The control `macro/1` to `macro/8`, MIDI, OSC (`/nyrex/macro/1`) and the Show timeline move it as before. Choosing Macro 1 as the source of a modulation slot still works.

## The transfer function

For every control of a knob, in this order:

1. The input is the value of the knob, which is the macro. With a source other than Hand, MIDI, OSC or timeline, the knob writes the value of the audio band, the beat or the LFO into its macro every frame, so the slider shows it. Hand, MIDI, OSC or the timeline then move the macro as before.
2. Input from and Input to cut out the part that counts: the input is put into 0 to 1 between the two values. Below the first value it is 0, above the second it is 1. The two values keep a distance of at least 0.01.
3. The curve maps 0 to 1 to 0 to 1. A curve without keys is a straight line.
4. Invert turns the result around.
5. Output from and Output to map the result into the range of the control. Output from may be above Output to.
6. The result is clamped to 0 to 1. Switches go on at one half or more, triggers and the tempo cannot be moved.

Control ids and values are the normalized ones of the control router (`layer/2/opacity`, `master/level`, `mixer/crossfader` and so on), so a knob moves what a controller or the timeline moves.

## The curve

A curve has 2 to 8 keys. The first key is always at 0 and the last at 1, the keys keep a distance of 0.02, and every key has a shape for the way to the next one: Hold (a step), Linear or Smooth. The keys are the same type as the keyframes of the Show timeline and the curve is evaluated by the same function (`evaluateKeys`), so Hold, Linear and Smooth behave exactly as they do there. A curve that is a straight line is not saved.

In the editor: drag a point to move it, double-click to add one, right-click a point to remove it. The first and last point only move up and down. A marker shows the input of the knob right now and the readout gives the result.

## Scope

| Scope | Controls | Active |
| --- | --- | --- |
| Project | any | always |
| Deck | any | only while that deck is the shown deck |
| Layer | `layer/N/...` of one layer | always |
| Master | `master/...` and `mixer/...` | always |

A control outside the scope is refused when it is added and ignored (Outside the scope) if a file contains one. A control of a deck that is not shown waits and is released.

## Who wins

1. **Your hand** wins over everything. If a control that a knob moves is changed by something else (a slider, MIDI, OSC) by more than a small step, the knob stops moving it and the control shows Moved by hand. It stays with you until you press Give back or Give back all.
2. **The Show timeline** comes next. A control that a lane of the timeline holds is not moved by a knob and shows The timeline moves it.
3. **The knobs** come last. Their writes are marked as script writes, so the event automation ignores them as it ignores its own.

A change of the shown deck or an edit of the definition of a knob (a control, a range, a curve, the source) gives all controls back. Loading a preset with different knobs does too.

## What a knob refuses

- A knob cannot move itself or another macro (`macro/N`).
- A knob cannot close a circle. A knob that moves the macro of another knob is allowed, and the knobs then run in the order of the chain, but a chain that leads back to the first knob is refused (Would loop). This holds for a macro as the source of a knob as well, which only a file can contain, as the list in the window offers bands, LFOs, the beat and the bar.
- Two knobs cannot move the same control. The lower numbered knob keeps it and the other shows Another knob moves it.
- A control can be added once to a knob, a knob has at most 16 controls.
- Triggers and the tempo cannot be moved.
- While the network sync of this PC follows another PC, knobs do not write (Paused).

## Saving

The knobs are saved with the macros under `modulators` in presets and in the project, only when at least one knob is not at its defaults. Names are cut to 24 characters, a control that does not exist is kept and shows as Cannot be moved, damaged values are clamped, and the keys of a curve are put in order with the first and last key fixed at 0 and 1. A preset from an earlier version has no knobs and loads as before.

The knobs are not part of the undo history and not shared in a collaboration session (only the LFOs are). The offline render runs the knobs before every frame with the timeline.

## What it costs

A knob without controls costs nothing. Eight knobs with 16 controls each and a three key curve on every control cost 31 microseconds per frame in the unit test and 35 microseconds on the real control system (measured in the interface test). The controls that are written are written once per frame and only when the value changes.

## What is not there

- Knobs are not in the undo history and not shared in a collaboration session.
- A control can be moved by one knob only.
- The source of a knob is a band of the music, an LFO, the beat or the bar. There is no curve on the source itself, only on the controls.
- No extra knobs: there are eight, the number of the macros.
- Not tested with a real controller or with a real graphics card.
