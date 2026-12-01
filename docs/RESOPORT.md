# ResoPort: what a Resolume composition becomes in NyrexVJ

ResoPort reads a composition saved by Resolume (`.avc`, XML) and builds a normal NyrexVJ composition. This page says what is taken over, what is not and why, how the report reads, and what is safe. It was written for 0.99.0, extended for 0.100.0 and belongs to [ADR 0054](adr/0054-resoport-glass-effects-transitions-and-minimized-output.md) and [ADR 0093](adr/0093-resoport-inventory-report-backup-and-safe-media.md) and [ADR 0094](adr/0094-resoport-layer-groups-and-the-first-real-files.md).

**What this page does not claim.** The importer was checked against two real Resolume files (one saved by Arena 7.22.4, one made by a script that names 7.29.0 in its header), four sample files of Arena 7.22 from ADR 0054 and files made for the tests. It has never read a show composition of another Resolume version, and it makes no claim to open every version. Everything in a file that it was not built to read is listed in the report, not guessed.

## The steps
1. File, Import Resolume composition (ResoPort)..., or drop an `.avc` file on the window. Press **Check file**. Nothing changes.
2. Read what would be taken over and what would not. The list **Everything in the file that is not imported** shows the effects with their values and every kind of element that is not read. **Save report** writes the full report without importing.
3. Press **Import**. If **Keep a backup of the open composition as a preset first** is on (it is by default), the open composition is saved as the preset `ResoPort backup <date time>` first. If that fails, nothing happens. Then the media are copied into the library (equal files once), and the composition is built. The report is saved.

The original `.avc` file and the original media are only read. NyrexVJ never writes to them.

## Classification
| Object | State | Why |
| --- | --- | --- |
| Composition name | exact | |
| Tempo (40 to 240 BPM) | exact | outside that range, or when the tempo controller of the file is empty (both real files), the tempo of the open composition stays |
| Picture size | exact when NyrexVJ offers it, otherwise approximate | the nearest size is used |
| Decks (up to 16), their names | exact | more are not supported (NyrexVJ has 16) |
| Layers (up to 4): blend mode, opacity | exact for known blend names, approximate for unknown ones (Normal) | more layers are not supported |
| Media clips (video, image) in layer and column (up to 8) | exact | media not found, file types NyrexVJ cannot play and cells outside the grid are listed |
| Layer groups (membership, blend mode, opacity), up to 2 | exact | a group is taken when one of the four layers is in it; more groups, and layers of a group beyond the second, are listed and stay outside a group |
| Generators, router clips, other sources | not supported | no verified counterpart |
| Effects with their parameters (also those on a layer group) | not supported | neither real file contains a built-in Resolume effect, so no effect can be mapped; names, values and the layer, cell or group they sit on are listed |
| Transform of layers and clips | not supported | the values are in pixels and scale 100 is neutral, but the direction of Position Y and of the rotation cannot be told from the files; they are listed |
| Clip transport, triggers, autopilot, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices, fixtures | not supported, not verified | no real file with these elements was available to read; whatever is in the file shows up in the list of paths that were not read |
| `.pack`, Wire, export | not built | no format proof and no licence check |

## The report
Two files in the data folder under `resoport-reports`, named `<date time> <composition>.json` and `.txt`. The newest 20 pairs are kept.
- **source:** the file, its SHA-256, application, version, name, size, tempo and the numbers Resolume declares.
- **counts** and **classification:** every object class with its state, count and reason.
- **cells:** deck, layer, column, name, the recorded path, the file that was found, the library file after an import, and one result: imported, media not found, file type cannot be played, generator, router, other source, outside the decks, layers and columns of NyrexVJ (up to 8,192, the total is counted).
- **effects:** layer, deck and column, name, type and up to 16 parameters (up to 512, the total is counted).
- **sourceTypes:** the kinds of video sources and how many clips use each.
- **notMigrated:** the number of elements that were not read and the 64 most frequent paths (`Composition/Layer/VideoTrack/RenderPass/RenderPass`) with their attribute names and three sample values each. These are the inert metadata: they are kept as text, nothing in them is run.

## Media
- A medium is looked for next to the `.avc` file, at the path Resolume recorded (Windows and macOS paths are made normal, the spelling on the disk is used) and in the extra folder.
- **A symbolic link is not a medium.** A link with the name of a media file is ignored and counted ("links to media files were ignored"). Copy the file to a normal place or put it next to the `.avc`.
- Files with the same size and the same SHA-256 are copied once; every cell that used one of them uses the same library file. Empty files are not merged.
- DXV movies are copied like any file and then handled by the DXV to HAP conversion. This was not tried with a real DXV file from Resolume.

## What the real files show
Details and the list of what was not verifiable are in [ADR 0094](adr/0094-resoport-layer-groups-and-the-first-real-files.md); the files are in `tests/data/resoport/` with their MIT licences.
- A layer belongs to a layer group through `Layer@layerGroup`, the 0-based index of the top-level `Group` elements. A group has its own blend mode and opacity, in a blend mixer like a layer's.
- The tempo controller of both files is empty: the files store no tempo.
- The opacity of a layer in a real save is the `Opacity` parameter of its blend mixer.
- Effects in the files are transform, text and FFGL effects. Clip data has a name and a transport position, not a speed, direction or loop mode.
- The 7.29.0 file is made by a script, so it shows which element names Resolume 7.29 accepts, not what it writes.

## Undo and backup
An import is one step of the edit history. **Undo** brings back the clips, layers, groups and deck names. It does **not** bring back the name, the tempo or the picture size of the composition. The backup preset restores everything: load it from the presets.

## Limits
File at most 192 MiB, 3,000,000 elements, depth 96, 256 attributes per element, values up to 8,192 characters. A file with a document type declaration that has definitions is refused. Only UTF-8 files are read. The reader never loads another file named in the XML and never runs anything. At most 4,096 paths are tracked and 64 listed.

## What would make the migration complete
More real files. A list of what is needed is in the open questions of ADR 0093 and ADR 0094 and in the manual tests `M-RP-1` to `M-RP-6` of `tests/hardware/matrix.json`: compositions saved by several Resolume versions with effects, groups, transport settings, triggers, autopilot, envelopes, dashboard links, audio, MIDI, OSC and DMX settings, and output and slice files, which may be committed in a trimmed form and under a licence that allows it. With them the report shows the real element names, and a table of mappings can be made from facts. Until then those objects are reported as not supported, and none of them is ever mapped by guessing.
