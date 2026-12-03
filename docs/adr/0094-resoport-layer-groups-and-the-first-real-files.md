# ADR 0094: ResoPort reads layer groups and was checked against two real Resolume files

- **Status:** Accepted for reading layer groups (membership, blend mode, opacity) and for listing the effects that sit on a layer group. **Not built, and not claimed: any mapping of Resolume effects, generators, clip transport, transform, triggers, autopilot, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices or fixtures, `.pack` files, Wire files and export.** The two files are not a sample of Resolume versions: one is a real save of Arena 7.22.4, the other is made by a script and only says 7.29.0 in its header.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0054](0054-resoport-glass-effects-transitions-and-minimized-output.md), [ADR 0093](0093-resoport-inventory-report-backup-and-safe-media.md), [RESOPORT.md](../RESOPORT.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), [tests/data/resoport/README.md](../../tests/data/resoport/README.md)
- **Issue:** [#221](https://github.com/MarlonXDev/NyrexVJ/issues/221)

## Context
ADR 0093 ended with "no real file to read" and called that a blocker. Public repositories with an MIT licence turned out to contain Resolume files that may be committed. The search covered public repositories only; Resolume's own example files come with its installer and are proprietary, and the files found without a licence (a Streamdeck profile collection for Arena 6.0.7, a Resolume project of version 3) were not used.

State at main `a0f975b` (0.99.0), read in `src/core/resoport.*`, `tests/test_resoport.cpp` and the two files:

- **VORHANDEN:** the inventory, the classification, the list of cells, the report, the backup, the merge of equal media (ADR 0093).
- **TEILWEISE:** layers carried only blend and opacity. The `Group` elements of a file were counted as unread, and the `layerGroup` attribute of a layer was ignored. The report said a tempo "was not found" for a file that stores none.
- **FEHLEND:** groups, a test with a real file, a statement of what the files show.
- **NICHT VERIFIZIERT even now:** every item in the list of ADR 0093 that no file contains (see Decision 7).

## What the two files show
Verified by reading the files, not by running Resolume:

| Fact | Where it was seen |
| --- | --- |
| A layer names its layer group with the attribute `layerGroup`, the 0-based index of the top-level `Group` elements in the file. A layer without the attribute is in no group. | both files |
| A `Group` has its own `VideoTrack` with a `ChoosableMixer` named `Blend`, whose `RenderPass` has `type` and an `Opacity` parameter, like a layer. | 7.22.4 (blend Alpha), 7.29.0 |
| The opacity of a layer in a real save is the `Opacity` parameter of its blend `RenderPass`. | 7.22.4 (0.5 on layer 2) |
| The `TempoController` is empty: the composition does not store a tempo there. | both files |
| The clip data has name, transport type and transport position, and no speed, direction or loop parameter. | 7.22.4 |
| The only effect types are `TransformEffect`, `TextEffect`, `TextBlock`, `FFGLEffect` (and `DryWetEffect` in a mixer). No built-in effect such as Blur occurs. | both files |
| `TransformEffect` has Position X, Position Y, Scale (100 is the default), Rotation Z and Anchor X, Y and Z, in pixels: a composition scaled by two in a converter has twice the values. | 7.22.4 and a second file of the same repository |
| `Group` elements carry effects, so effects on a group exist. | 7.22.4 (a group with a transform and a text block) |

The 7.29.0 file is made by a script. It shows that the same element names occur in the header of 7.29.0; it does not show what Resolume 7.29 writes.

## Decision
1. **Groups are read.** `Document` has `groups` (blend name and opacity per `Group`, in file order), each `LayerInfo` has `group` (-1 none, otherwise the 0-based index), and `Document::tempoControllerEmpty`. The element and its blend mixer are marked as read, so they leave the list of unread paths.
2. **Groups are mapped to NyrexVJ's two groups.** File group 0 becomes group 1 and file group 1 becomes group 2. A layer of the first four layers whose group is one of these two joins it. A group is taken over (blend mode and opacity into the group of every deck) when at least one of those layers joins it. Anything else is counted: `groupsSkipped` for groups that are not taken, `layersGroupLost` for layers whose group is beyond the second (they stay outside a group). The classification has three lines: layer groups exact, layer groups not supported, layers in a group not supported.
3. **Effects on a group are listed with their group.** The label is `layer group N` (N from 1) in the dialog and the text report, and the JSON has `"group"` (-1 for none, otherwise N). They are not mapped.
4. **The tempo is said as it is.** When the controller is empty the report says "the file stores no tempo, its tempo controller is empty, so the tempo of the open composition stays". The tempo is still taken when a value between 40 and 240 BPM is there.
5. **The fixtures are committed with their licences.** Both files are in `tests/data/resoport/` with the two MIT licence texts, a README that names the origin repositories and the commits, and a line in `THIRD_PARTY_LICENSES.md`. One file has the user name in eight media paths replaced by `example`; the other is unchanged. `*.avc` there is `text eol=lf`.
6. **The tests read the files.** `testRealFiles` and `testGroupEdges` in `tests/test_resoport.cpp` read both files and the built composition (version, size, decks, layers with blend, opacity and group, the group blend, the empty tempo controller, the clips and their source types, effects in a group and on a cell, the classification, the JSON and text report) and test groups with missing, malformed, negative and out-of-range indexes.
7. **Still not mapped, with the reason found.**
   - **Effects and generators:** no built-in effect is in either file, so a table from Resolume names to NyrexVJ effects would still be a guess. The report lists names and values.
   - **Transform:** the units are known (pixels, scale 100 is neutral), but the direction of Position Y and of the rotation, and the anchor model, cannot be told from the files without a picture from Resolume. A wrong sign would move a clip the wrong way and look right in a short test.
   - **Clip transport:** speed, direction and loop modes are not in the files.
   - **Outputs, slices, fixtures, triggers, autopilot, envelopes, dashboard, audio, MIDI, OSC, DMX, `.pack`, Wire, export:** not in the files, or in other files.
8. **No format change.** Groups are written to the project through the fields that already exist.

## Alternatives considered
- **Map group effects as layer effects.** Rejected: that would change what is drawn and nothing says that a group transform acts like the layer transform of NyrexVJ.
- **Take the group index as the name of NyrexVJ's group in order of first use.** Rejected: the order in the file is the only stable rule and the report can say which group became which.
- **Map transform by guessing the Y direction.** Rejected as above.
- **Use the files that have no licence.** Rejected: no licence, no commit.

## Measured
Linux, two cores, software OpenGL. Nothing is drawn, so no GPU or VRAM figure exists for this change. `nvj_resoport_tests` ran 532 checks (448 before), 0 failed. The two files parse in a few milliseconds each (165,647 and 23,609 bytes). Times of a large show composition were not measured: no such file was read.

## Open questions
1. **Where are more real files?** Compositions with built-in effects, clip transport settings, triggers, autopilot, envelopes, outputs and slices, from Resolume 6 and 7.x, with the permission to commit them, are still needed (`M-RP-4`). Without a built-in effect in a file no effect table can be verified.
2. **Transform.** Does Resolume use y up or y down for Position Y, and does Rotation Z turn clockwise? One screenshot with a known transform would settle it.
3. **More than two groups.** NyrexVJ has two groups. Should it have four, since the Kosmik file uses four?
4. **Group effects.** Do the effects of a group go to the effect chain of the NyrexVJ group once the effect mapping exists?

## Addendum (ADR 0110)
- Decision 7 says that envelopes, among others, are "not in the files, or in other files". For the real file of Arena 7.22.4 that is wrong: it holds two parameter envelopes (`ModifierEnvelope`, 8 and 15 points) on parameters of generator clips, and three generator clips (a Wire generator, a `TextGenerator` and a `BlockTextGenerator`). The 7.29.0 file holds 13 FFGL generators and no envelope. The envelopes were counted as unread elements and so they were in the report, but nothing named them, and the text of the report, `RESOPORT.md` and KI-37 said that no file held any. They are now read, listed point by point and reported as not supported ([ADR 0110](0110-resoport-automation-is-read-and-reported-and-nothing-is-converted-without-evidence.md), [RESOPORT_AUTOMATION.md](../RESOPORT_AUTOMATION.md)).
- The rest of the list is unchanged: outputs, slices, fixtures, triggers, autopilot, dashboard content, audio content, MIDI, OSC, DMX, `.pack` and export are in neither real file. Ten areas (advanced output, slices, mapping, masks, warping, dashboard content, MIDI, OSC, DMX and a show timeline) are now looked for by name, and the report says for each whether it was found.
- Open question 1 asks for files with envelopes. One is now there, and it is not enough to convert them: it comes with no picture of the animation, its tempo controller is empty and the unit of its lengths and the meaning of its curve codes are not documented.
