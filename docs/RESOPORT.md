# ResoPort: what a Resolume composition becomes in NyrexVJ

ResoPort reads a composition saved by Resolume (`.avc`, XML) and builds a normal NyrexVJ composition. This page says what is taken over, what is not and why, how the report reads, and what is safe. It was written for 0.99.0, extended for 0.100.0 and 0.103.0 and belongs to [ADR 0054](adr/0054-resoport-glass-effects-transitions-and-minimized-output.md), [ADR 0093](adr/0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0094](adr/0094-resoport-layer-groups-and-the-first-real-files.md) and [ADR 0099](adr/0099-resoport-transactional-import-and-complete-migration-model.md).

**What this page does not claim.** The importer was checked against two real Resolume files (one saved by Arena 7.22.4, one made by a script that names 7.29.0 in its header), four sample files of Arena 7.22 from ADR 0054 and files made for the tests. It has never read a show composition of another Resolume version, and it makes no claim to open every version. Everything in a file that it was not built to read is listed in the report, not guessed.

## The steps
1. File, Import Resolume composition (ResoPort)..., or drop an `.avc` file on the window. Press **Check file**. Nothing changes. The check runs in the background, shows what it is doing (reading, searching for the media, checking) and can be cancelled.
2. Read what would be taken over and what would not. **Decks to import** lists every deck of the file with its clip count; untick the ones you do not want. The list **Everything in the file that is not imported** shows the effects with their values and every kind of element that is not read. **Save report** writes the full report without importing.
3. Choose what the import does:
   - **Replace the open composition** (default): one step of the edit history, **Undo** brings the clips back.
   - **Add the decks to the open composition**: the chosen decks go into free deck slots. The tempo and the picture size of the open composition stay. When there are not enough free decks the dialog says how many do not fit and nothing is added.
   - **Save as a new preset, keep the open composition**: you give a name, the open composition is not touched.
4. Press **Import**. If **Keep a backup of the open composition as a preset first** is on (it is by default, and it applies to Replace and Add), the open composition is saved as the preset `ResoPort backup <date time>` first. If that fails, nothing happens. Then the media are copied into the library (equal files once), the composition is built and the report is saved. The dialog shows the stage and the number of files, and **Cancel** stops the copy.

A change of the file path or of the extra folder makes the earlier check invalid: **Import** and **Save report** stay disabled and the dialog asks for **Check file** again, so an import never runs on a file that is not the one that was read. The deck choice, the mode, the external folder option and the answers about ambiguous names do not need a new check: the preview (counts, lists, free decks) is built again from the file that was read, and the import is built from that same preview.

The original `.avc` file and the original media are only read. NyrexVJ never writes to them.

## Classification
| Object | State | Why |
| --- | --- | --- |
| Composition name | exact | |
| Tempo (40 to 240 BPM) | exact | outside that range, or when the tempo controller of the file is empty (both real files), the tempo of the open composition stays; also stays when decks are added |
| Picture size | exact when NyrexVJ offers it, otherwise approximate | the nearest size is used; stays when decks are added |
| Decks (up to 16), their names | exact | every deck the file declares is kept with its name, also an empty one; names are cut at 40 bytes without breaking a character; more than 16 are not supported (NyrexVJ has 16) |
| File version | verified for Resolume 7.22.4 and 7.29.0 only | any other version is read with the layout of the verified ones and the report and the dialog say that it was not checked against a real file |
| Layers (up to 4): blend mode, opacity | exact for known blend names, approximate for unknown ones (Normal) | more layers are not supported |
| Media clips (video, image) in layer and column (up to 8) | exact | media not found, ambiguous or outside the allowed folders, file types NyrexVJ cannot play, cells that two clips claim and cells outside the grid are listed with their counts (the dialog shows twelve and **Show all**, the report all) |
| Clip names | exact | the name of the clip in the file is the label on its cell (up to 96 characters), the library keeps the file name |
| Clips whose file was not found | approximate | the cell keeps a placeholder (a missing clip with the recorded file name, up to 256) that plays when the file is linked in the media manager; with more than 256 the remaining cells stay empty and are counted |
| Layer groups (membership, blend mode, opacity), up to 2 | exact | a group is taken when one of the four layers is in it; more groups, and layers of a group beyond the second, are listed and stay outside a group |
| Generators, router clips, other sources | not supported | no verified counterpart |
| Effects with their parameters (also those on a layer group) | not supported | neither real file contains a built-in Resolume effect, so no effect can be mapped; names, values and the layer, cell or group they sit on are listed |
| Transform of layers and clips | not supported | the values are in pixels and scale 100 is neutral, but the direction of Position Y and of the rotation cannot be told from the files; they are listed with their number in the dialog and with every value in the report |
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
- **Where a file is looked for:** next to the `.avc` file, at the path Resolume recorded and in the extra folder. A recorded path is understood as a Windows path (drive letter or `\\server\share`), a macOS or Linux path, a `file://` address with its percent signs, and with `..` steps. The spelling on the disk is used. Names are compared without regard to case (ASCII, Latin-1, Greek and Cyrillic letters), and a letter followed by a combining accent equals the single accented letter for the accents the importer knows. Other Unicode forms are compared as they are.
- **Order.** A file that exists at the recorded path is taken first (it counts as outside the allowed folders when it is not under the `.avc` folder or the extra folder). A relative path is tried next to the `.avc` file. Only then the name is searched.
- **Same name, several files.** The importer scores each candidate by how many trailing folder names of the recorded path it shares. A candidate that beats all others is taken. Files with the same content (same size and SHA-256) count as one. Otherwise the clip is **ambiguous**: the dialog shows up to 16 candidates and you choose; without a choice the cell keeps a placeholder. Nothing is picked by guessing.
- **Files outside the allowed folders.** A medium that lies outside the folder of the `.avc` and the extra folder is **not copied** unless you tick **Also copy media from outside the composition folder** (the dialog shows how many folders that is, the importer takes up to 256). Until then the cells keep placeholders.
- **A symbolic link is not a medium.** A link with the name of a media file is ignored and counted ("links to media files were ignored"). Copy the file to a normal place or put it next to the `.avc`.
- **Search limits.** At most 60,000 directory entries and 6 levels are looked at. When the search stops early the dialog says so and asks for a smaller folder.
- Files with the same size and the same SHA-256 are copied once; every cell that used one of them uses the same library file. Empty files are not merged.
- DXV movies are copied like any file and then handled by the DXV to HAP conversion. This was not tried with a real DXV file from Resolume.
- **Conversion is not tracked.** After the import the library converts media that need another codec in the background, as it does for any added file. ResoPort does not wait for that conversion and does not report its result. The import therefore never claims that a clip is ready to play, only that it is in the library. The report does not contain a conversion state either.

## The import is a transaction
Order: check the free space (the size of the files that are really copied plus 16 MiB), save the backup, copy the media, build the composition, apply it, save the report. The copy runs in chunks, shows its progress and checks for **Cancel** between chunks.
- **Cancel** or a copy error removes **only the files this import created**. A file that was already in the library is never touched.
- A failed backup stops the import before anything is copied. A backup that cannot be saved after the copy rolls the copy back.
- **New preset** that cannot be saved removes the files that were copied for it. The open composition is never changed in that mode.
- An unexpected error in the importer is caught, counted as an internal failure and rolls back like any other.
- Files that do not belong to the import are **skipped, not failed**: a file that is too large, a type that cannot be played, a medium that vanished. The cell then keeps a placeholder.
- The result is **not one success sentence.** The dialog and the report list each failure kind separately: backup, space, copy, skipped, mapping, load, cancelled, internal. "Imported N clips" is shown only when the composition was built, and the number counts the clips that were placed.
- The XML read itself (the first step) is not cancellable. Cancel acts between the phases and while indexing and resolving media. A very large file therefore finishes its read before a cancel is seen.

## What the real files show
Details and the list of what was not verifiable are in [ADR 0094](adr/0094-resoport-layer-groups-and-the-first-real-files.md); the files are in `tests/data/resoport/` with their MIT licences.
- A layer belongs to a layer group through `Layer@layerGroup`, the 0-based index of the top-level `Group` elements. A group has its own blend mode and opacity, in a blend mixer like a layer's.
- The tempo controller of both files is empty: the files store no tempo.
- The opacity of a layer in a real save is the `Opacity` parameter of its blend mixer.
- Effects in the files are transform, text and FFGL effects. Clip data has a name and a transport position, not a speed, direction or loop mode.
- The 7.29.0 file is made by a script, so it shows which element names Resolume 7.29 accepts, not what it writes.

## Undo and backup
A **Replace** or **Add** import is one step of the edit history. **Undo** brings back the clips, layers, groups, cell labels and deck names. It does **not** bring back the name, the tempo or the picture size of the composition. The backup preset restores everything: load it from the presets. The newest five backups are kept. **New preset** leaves the open composition alone, so there is nothing to undo; delete the preset to remove it. Media copied into the library stay there after an undo, because other compositions may use them.

## Limits
File at most 192 MiB, 3,000,000 elements, depth 96, 256 attributes per element, values up to 8,192 characters. A file with a document type declaration that has definitions is refused. Only UTF-8 files are read. The reader never loads another file named in the XML and never runs anything. At most 4,096 paths are tracked and 64 listed. Per clip at most 16 candidates are offered, at most 256 external folders are listed, and at most 256 placeholders are made.

## What is not built or not verified
These are the honest limits of this version; the full matrix is in [ADR 0099](adr/0099-resoport-transactional-import-and-complete-migration-model.md).
- **Real files.** Two. Formats of other Resolume versions are read with the layout of 7.22.4 and 7.29.0 and flagged as unchecked. The 7.29.0 file was made by a script.
- **Unchecked on a real computer:** the import with a real Resolume show on Windows, a medium on another drive, a network share path, and what Resolume writes for cells that are empty, disabled or linked.
- **Conversion** after the import is not tracked (see Media).
- **Cancelling the XML read** is not possible.
- **Effects, generators, transport, autopilot, envelopes, audio, MIDI, OSC, DMX, outputs, slices, `.pack` and Wire** are not imported; unknown formats are never declared supported.
- **Preview of the result** is a count and a list, not a rendered picture of the composition.

## What would make the migration complete
More real files. A list of what is needed is in the open questions of ADR 0093, ADR 0094 and ADR 0099 and in the manual tests `M-RP-1` to `M-RP-6` of `tests/hardware/matrix.json`: compositions saved by several Resolume versions with effects, groups, transport settings, triggers, autopilot, envelopes, dashboard links, audio, MIDI, OSC and DMX settings, and output and slice files, which may be committed in a trimmed form and under a licence that allows it. With them the report shows the real element names, and a table of mappings can be made from facts. Until then those objects are reported as not supported, and none of them is ever mapped by guessing.
