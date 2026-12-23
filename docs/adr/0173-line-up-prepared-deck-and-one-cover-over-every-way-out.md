# ADR 0173: Line-up, a prepared deck seen through a view, and one cover over every way out

- **Status:** Accepted (0.137.0). Covered by unit tests, a section of the interface test and the recording self test, all with software OpenGL on Linux. Not run on a graphics card, with VRChat or with a real remote DJ.
- **Date:** 2026-12-23
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [EVENT_NIGHT.md](../EVENT_NIGHT.md), [ADR 0028](0028-live-recording.md), [ADR 0033](0033-live-workflow.md), [ADR 0066](0066-event-graph-visual-scripting-on-control-targets.md), [ADR 0089](0089-live-stability-matrix-4k-composition-and-schedule-drift.md), [ADR 0171](0171-nothing-waits-on-the-render-thread-bounded-loading-background-saving-and-a-safety-net.md)

## Context

A club evening has several DJs, often remote ones that come in as a stream. Between two of them the deck, the colours, the logo, the name and the recording change at the same moment, by hand and in the dark. A deck could only be edited by playing it. There was no way to hold the picture for all outputs, streams and senders at once, and no picture for the case that something fails. The planned times of the columns were only shown.

## Decision

1. **The line-up is part of the composition.** Show files, presets, autosave and undo carry it without a second store. Who plays is saved too and forgotten after 12 hours.
2. **A change of DJ is a normal deck change with things that follow it.** The engine is asked for the deck and the rest is set when the deck is there. There is one way to change a deck, and it keeps quantising, transition and kept layers.
3. **The deck on air stays where it is; only the interface sees the prepared deck.** A scope swaps the prepared deck into the composition while one panel is drawn and swaps it back. The engine, controllers, the timeline, rules and network sync never run inside the scope, so nothing about the picture on air had to change.
4. **One cover stage after the overlay and before the strip.** It knows every picture that leaves the program, so the still picture and the emergency picture cannot miss one. The light strip is drawn after it.
5. **The emergency picture is loaded ahead and comes without a fade.** It has an own player and does not depend on layers, effects or decks.
6. **Loading a show uses the same stage.** The old picture is held as a texture until the first clips of the new show are ready. A second composition in memory was not needed.
7. **Nothing starts by itself unless it is switched on.** One clock for planned starts serves the line-up and the columns, with Off, Ask and Auto, a notice, a grace time and a memory of what was done.
8. **A second recorder for the overlap.** The next file runs before the last one is closed, so a slow encoder start or a full disk never leaves a gap.

## Alternatives considered

- **A second engine for the prepared deck.** Clean, but twice the memory for clips, programs and feedback, and every part of the interface would need to know which engine it talks to.
- **Editing through an index into the stored decks.** Every panel, the clipboard, the media manager and undo use the active deck. Changing all of them to a deck index would have touched far more code than a view that is swapped in for a panel.
- **Freezing the output windows only.** This existed per output. It missed Spout, NDI, the stream, the webcam and SDI.
- **Fading into the emergency picture.** When it is needed the picture under it is broken, so a fade would show the fault longer.

## Consequences

- Code that runs while a panel is drawn may only change the live deck through the engine, which refuses it inside the view. New panels that edit a deck open the scope themselves.
- The preview of the prepared deck costs one more small render at up to 30 pictures a second while it is shown.
- The cover needs a copy of each picture that leaves the program while it is on, in the size of that picture.
- `output/freeze` holds every way out now. The freeze of one output is still `output/N/freeze`.
