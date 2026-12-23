# ADR 0175: Transitions by name, GL Transitions, video transitions, looks and a free picture size

- **Status:** Accepted (0.137.0). Unit tests, shader checks of every shipped transition and interface tests on Linux with software OpenGL. Not run on a graphics card, on Windows, on macOS, with a MIDI controller or a Stream Deck.
- **Date:** 2026-12-23
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [SHADERS.md](../SHADERS.md), [MIXER.md](../MIXER.md), [OUTPUTS.md](../OUTPUTS.md), [ADR 0059](0059-transition-designer-custom-glsl-and-isf-transitions.md), [ADR 0171](0171-nothing-waits-on-the-render-thread-bounded-loading-background-saving-and-a-safety-net.md)

## Context

Own transitions worked for decks only, 32 at most, and only in the two formats of the program. Layers and clips could use the built-in ones. A logo that flies over the change was not possible. The colours, faders and effect values of a show could not be stored and called up without loading another show. The picture had five fixed sizes, all 16:9, while the outputs feed portrait screens and wide LED walls.

## Decision

1. **A transition is a number at run time and a name in every file.** The built-in ones keep 0 to 19. Every other one gets a number from 1000 when its name is met for the first time. Decks, layers and clips store the same kind of value, and one function mixes two pictures for all of them.
2. **Files of GL Transitions are translated, not run by a second player.** The text becomes a shader plan like ISF files do, with its parameters as controls. `getFromColor` and `getToColor` give premultiplied colours, so a layer with transparency stays transparent. A transition that needs a third picture is refused with a message.
3. **215 of them are packed into the program as text.** Only files with a clear MIT or BSD line are taken, the author stands in the window and in the licence file. The plan of a file is made when it is first needed, the program is compiled in the background, and a change before that uses Fade.
4. **A video transition is a small document that names a clip.** The clip belongs to the library, so relinking, packages and the media manager work as for every other clip. Up to eight players are held ready, one for each video transition that the show uses.
5. **A look stores values, never clips.** The values are the list of fields that automation may change without an undo step. They are tied to the number of a layer, not to its row, and to the name of an effect, not to its slot. A plan is made at the moment of the recall; what has no place any more is left out and named.
6. **A recall by hand is one undo step, one by the timeline or a rule is none.** The target is written first, then the start, and the fade runs inside the automation bracket. A value that somebody moves during the fade stays with that person.
7. **The picture size stays one number.** Presets keep 0 to 4, every other size is packed into the same integer. Old shows load unchanged and every place that asked for the size goes on working.
8. **The flash limit counts flashes in the last running second, and all Strobes share it.** A limit on the rate alone lets bursts and random flashes through, and two Strobes on two layers would add up. Every Strobe effect and Strobe clip that reaches the output takes its flash from one list of the last flashes. Flashes at the same moment count once. With different limits the highest one holds for the sum. Previews and hidden layers do not take part. Other things that flash (videos, shaders, other effects, transitions, lights) are not counted.

## Alternatives considered

- **A string instead of a number in every layer and clip.** Simple to read, but the values are copied for every undo step and compared every frame.
- **Compiling all transitions at the start.** Over 200 programs take from seconds to a minute, depending on the driver, for a handful that a show uses.
- **A stinger as a clip on a layer above.** Possible before, but the moment of the change had to be hit by hand.
- **Looks as presets with a fade.** A preset carries clips, decks and outputs. Fading would need two shows in memory, and it would stop the clips that run.
- **A second pair of fields for the width and height.** Every reader of the old field would have needed a change, and two values that disagree are possible.

## Consequences

- Names of shipped transitions are part of the file format. Renaming or removing one breaks shows that use it.
- `resources/transitions/stills.jpg` has to be made again (`--transition-stills`) when the collection changes. `--check-shaders` and `--shader-selftest` check that every transition starts with the first and ends with the second picture.
- A new field that automation may change is stored by looks only when `lookShareOf` and `look_json` know it. The compiler points at the first of the two.
- A picture of 8192 x 8192 pixels needs more than 2 GB of graphics memory. The interface says how much a size needs, nothing refuses it before the limit of the card.
