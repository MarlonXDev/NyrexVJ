# Modulation sources

Everything that moves with the music or with the tempo is a **source**: a number between 0 and 1 that is looked up the same way everywhere. A layer slot, the master slot and the reaction of an effect all pick one source from the same list and multiply it by an amount.

## The list of sources

The order is part of the file format, because presets store the name of the source and old presets must keep meaning the same thing.

| # | Source | Value |
|---|--------|-------|
| 0 | Off | always 0 |
| 1 to 5 | Bass, Mid, High, Level, Kick | analysis of the audio input, or the virtual beat when there is no input |
| 6 to 9 | LFO 1 to 4 | tempo synced oscillator, see below |
| 10 to 17 | Macro 1 to 8 | the position of the knob |
| 18 | Beat | rises from 0 to 1 over one beat, then starts again |
| 19 | Bar | rises from 0 to 1 over one bar (2 to 8 beats), then starts again |
| 30 to 35 | Person present, Person X, Person Y, Person size, Person motion, Person count | the biggest tracked person in the picture of the camera chosen for person detection ([PERSON.md](PERSON.md)); 0 while the module is off. X runs from the left, Y from the bottom, size is the height of the person as a part of the picture height, motion is the speed of the person (1 at 0.6 picture lengths per second) and count is the number of people divided by 8. X, Y and size keep their last value when nobody is visible, so gate them with Person present. The numbers 20 to 29 (the timecode and plugin sources) are not listed on this page. |
| 36 to 55 | Audio 1 Bass, Audio 1 Mid, Audio 1 High, Audio 1 Level, Audio 1 Kick, then the same five for Audio 2, Audio 3 and Audio 4 | the bands of each of up to four audio inputs ([ADR 0073](adr/0073-multiple-audio-inputs-with-rate-matching-mixer-and-reconnect.md)); they always follow their own input, whatever input drives the show; 0 while the input is off or lost and in an offline render |
| last five | Snare, Hi-hat, Build-up, Breakdown, Drop | events in the music of the input that drives the show ([AUDIO.md](AUDIO.md#analysis)). Snare and Hi-hat jump up on a hit and fall, Build-up grows from 0 to 1, Breakdown is 1 while the bass is gone, Drop jumps to 1 and falls in about two seconds. Without an input Snare and Hi-hat follow the beat and the others are 0 |

New sources are always appended. Presets store the name of a source (for example `"LFO 2"`), never the number, so reordering would not break them either, but renaming a source would.

## OSC and body motion

OSC 1 to OSC 8 (Settings, Control, OSC and body motion as sources) follow one value from outside each:

- **OSC address**: any address and any argument of it, for example `/avatar/parameters/Dance` or a fader of another program. Floats, integers and true or false count. The messages come in on the OSC input port or on the port for body motion.
- **Body**: height, left and right, forward and back (metres) or movement speed (metres per second) of the head, chest, hips, hands and feet, or of a single tracker. The data is the VMC protocol, which SlimeVR, Warudo, VSeeFace and others send. The bones arrive relative to their parent, NyrexVJ adds them up from the hips.

Two numbers say which incoming value is 0 and which is 1 (Learn fills them in), a time constant smooths the value. A source can also move one control directly; it writes the control only when the value changes after the start. The sources that are off do not appear in the lists. Tested with the packets of `tests/test_remote_inputs.cpp`, not with a real SlimeVR.

## LFOs

Each LFO has a shape, a cycle length and a phase.

- Shapes: Sine, Triangle, Saw (rises, then jumps back), Square (high for the first half of the cycle), Random (a new random value every cycle, held until the next) and Smooth random (glides between those random values). Random is seeded by the LFO number, so LFO 1 and LFO 2 never produce the same sequence, and it is the same sequence every time the show is played.
- Cycle length: 1/4, 1/2, 1, 2, 4, 8, 16 or 32 beats.
- Phase: 0 to 1 of a cycle, where the LFO starts at beat 0.

An LFO is a pure function of the beat position, so it follows Tap, Resync, grid shifting and the BPM, and it stands still while the tempo clock is paused. It has no state of its own that could drift.

## Macros

A macro is a knob that holds a value from 0 to 1. It is saved with the preset but is not part of undo and redo, because it is a performance control like the active column. Every macro is a control target (`macro/1` to `macro/8`), so it can be mapped to a MIDI controller, set over OSC and sent back out as a named OSC parameter.

The Dashboard gives each macro a name and lets it move up to 16 controls through an input range, an output range, Invert and a curve, see [DASHBOARD.md](DASHBOARD.md).

## Beat grid

The beat count is a running number of beats. The transport shows it as `beat/beats per bar`. Clicking it opens the grid settings:

- Beats per bar, 2 to 8 (default 4). Saved with the preset and covered by undo.
- `<<` and `>>` shift the grid by a sixteenth of a beat, for when the detected or tapped beat is slightly off the music.
- Snap to beat rounds the position to the nearest whole beat without changing the count.
- Bar start here shifts the count so that the nearest beat becomes the first beat of a bar.

## For developers

`src/core/modulation.hpp` holds `modulationSource(source, audio, modulators, beat, beatsPerBar)`, the only place that turns a source number into a value, and `lfoValue`. `Engine::sourceValue` calls it with the engine's audio features and beat position. The unit tests in `tests/tests.cpp` (`testModulation`) cover every shape, the periodicity, the source lookup, the preset round trip, old and tampered files and undo.
