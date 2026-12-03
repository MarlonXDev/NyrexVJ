# ADR 0093: ResoPort lists every object, ignores links, merges equal media, keeps a backup and saves a report

- **Status:** Accepted for the inventory of the whole file, the classification of what was and was not taken over, the list of cells, the refusal of symbolic links as media, the merge of media with the same content, the backup of the open composition and the report files. **Not built, and not claimed: any mapping of Resolume effects, generators, groups, clip transport, triggers, autopilot, transform, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices or fixtures, `.pack` files, Wire files and export.** The importer was checked against the four sample files of ADR 0054 and against files made for the tests, never against real show compositions of several Resolume versions.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0054](0054-resoport-glass-effects-transitions-and-minimized-output.md), [ADR 0090](0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md), [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md), [RESOPORT.md](../RESOPORT.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md)
- **Issue:** [#219](https://github.com/MarlonXDev/NyrexVJ/issues/219)

## Context
Prompt 50 asks for a complete migration of Resolume files: versions of the format analysed from legally available real files, a dry run with the full inventory and a mapping per object, safe media handling, inert metadata for what is unknown, a transactional migration with undo and backup, and a report. State at main `86ea131` (0.97.0), read in `src/core/resoport.*`, `src/app/ui_resoport.cpp`, `tests/test_resoport.cpp` and ADR 0054:

- **VORHANDEN:** a bounded XML reader (192 MiB, depth 96, 3,000,000 nodes, 256 attributes, values to 8,192 characters, hostile and cut files tested), a document with decks, layers, columns and clips, media clips at their cell, layer blend and opacity, deck names, the composition name, tempo and picture size, the media finder (next to the file, recorded path, extra folder, Windows and macOS paths made normal, spelling on disk), a check and an import on worker threads, and nothing changes before Import (`src/core/resoport.cpp`, `src/app/ui_resoport.cpp`). The import is one step of the edit history of ADR 0090 (`EditHistory`, `testLoadingAProjectIsOneStep`); ADR 0054 and the manual still said it could not be undone.
- **TEILWEISE:** the dry run counted clips by kind, missing media, unsupported file types and effect passes, and listed the first twelve names; there was no list per object and nothing about the rest of the file. Only unknown blend names were named as an approximation. The media finder took a symbolic link named like a media file for the file itself, so a link `x.mp4` that points to another file was found and copied into the library. Only the same recorded path was remembered, so the same file under two names was copied twice.
- **FEHLEND:** a backup of the open composition before it is replaced, a report that stays after the window is closed, a list of every cell with its result, a list of everything in the file that was not read, a classification (exact, approximate, not supported) with a reason, a merge of media with the same content, a test of undo and of saving and loading an imported composition.
- **NICHT VERIFIZIERT, no real file to read:** the element layout of effects with their parameters, generators, groups, clip transport, triggers, autopilot, transform, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices and fixtures; the blend names other than Alpha and Add and the place of the tempo in a real file (already open in ADR 0054); `.pack` files; what changed between Resolume versions. Resolume's example files come with its installer and are proprietary, files in the forum have no licence, and no permissively licensed fixture could be read in this session. This is a blocker for the full prompt, and not something code can remove.

## Decision
1. **The inventory covers the whole file.** `parseDocument` marks every element it read (the root, version, size, tempo, layers with their blend mixer and opacity, decks with their name, clips with their source and name). Every other element is counted by its path (`Composition/Layer/VideoTrack/RenderPass/RenderPass`), with the attribute names that occur and up to three sample values (a value is cut at 40 characters, control characters are removed). It keeps at most 4,096 paths in memory and lists the 64 most frequent; more paths are counted in a last group and the report says so. Nothing in the file is executed, loaded or followed.
2. **Effects are listed, not mapped.** Every render pass with the base type `Effect` is listed with its layer, deck and column, its name and type and up to 16 parameters with their values (512 effects at most; the total is counted). The types of video sources are counted. Without real files a mapping table would be a guess that looks like a mapping, so every effect is reported as not supported with this reason.
3. **Every object is classified.** `classify` returns lines such as "media clips, exact, 12", "layer blend mode, approximate, 1 (Normal is used)", "effects, not supported, 40 (the parameter layout is not verified)". A not supported or approximate line always has a reason.
4. **Every cell has a result.** For each clip: deck, layer, column, name, recorded path, the file that was found and one of imported, media not found, file type cannot be played, generator, router, other source, or outside the decks, layers and columns of NyrexVJ (8,192 cells at most, the total is counted). This is the mapping comparison.
5. **A link is never a medium.** The media finder rejects a file that is a symbolic link, in the recorded path, in the folders searched and in the index, and counts them. A directory link is not followed by the search (`recursive_directory_iterator` without the follow option). Windows junctions and shortcut files were not tried.
6. **Equal media are copied once.** The import groups the files by size and hashes only groups with more than one file with SHA-256, one block at a time. The first path in sorted order is kept, and all cells that point at an equal file use its library entry. Empty files are never merged. An unreadable file is kept as it is. The report counts the merged files and the bytes saved.
7. **A backup comes first.** Before anything else the import saves the open composition as the preset `ResoPort backup <date time>` (on by default, a check box in the dialog). If that fails nothing is changed and no media are copied. The newest five of these presets are kept and older ones are removed; presets with other names are never touched.
8. **Undo is the edit history, and it is only partial.** An import is one step of the edit history of ADR 0090. Undo brings back the clips, layers, groups and deck names. It does not bring back the name, the tempo or the picture size of the composition, because the edit history does not record them. The backup preset restores everything. The manual now says so.
9. **A report is a file.** `resoport-reports/<date time> <name>.json` and `.txt` in the data folder, written on a worker thread, after an import (with the library file of every cell) or on a click on Save report (the dry run). The newest 20 pairs are kept and files that do not follow the naming are never touched. The JSON holds the version of the Resolume file, the SHA-256 of the file, the counts, the classification, the cells, the effects, the types of sources, the unread paths with sample values and the media lists. A file with bytes that are not UTF-8 is written with replacement characters.
10. **Unknown properties stay inert and outside the project.** They are in the report, not in the project file. The project format is not changed, so projects stay readable by older builds. Whether a project should carry them is an open question.
11. **No new dependency, no second engine.** Everything is in `src/core/resoport.*` (no OpenGL), the dialog in `src/app/ui_resoport.cpp`, SHA-256 and presets are the existing ones.

## Alternatives considered
- **A table that maps Resolume effect names to NyrexVJ effects.** Rejected: the effect names and the parameter layout were not read from real files, so any entry would be an assumption. The report lists names and values so that a later table can be made from real files.
- **Mark every element as read or unread by tag name only.** Rejected: `Layer` and `RenderPass` appear in read and in unread places. Marking the exact elements the reader used is precise.
- **Follow links but check that the target stays inside a folder.** Rejected: a symbolic link to a media file in another folder is legitimate in a Resolume setup, but a link is exactly what cannot be told apart from an attack without resolving it, and the rule "a link is not a medium" is easy to explain. The cost is that a user who keeps media behind links must copy them.
- **Hash every file.** Rejected: a show with many large movies would be read once for the hash and once for the copy. Files with a different size cannot be equal.
- **Store the backup in a new folder with its own list.** Rejected: presets already have a list, a load button and a delete, and the existing code saves them.
- **Put the unread properties into the project file.** Rejected for now: it changes the project format and the clipboard, collaboration and network sync that read it, and a project could grow by hundreds of kilobytes.
- **Ask before replacing an unsaved composition.** Not built: the backup makes it recoverable, and the dialog says "replaces the current composition".

## Measured
Linux, two cores, software OpenGL, the same machine that ran a second job at the same time, so the times are rough. No graphics card was involved, the import has no drawing.

| Measurement | Result |
| --- | --- |
| A made-up composition of 12 MB, 322,895 elements, 2,048 clips, 51,360 effects (`parseXml` alone / `parseDocument` with the inventory, mean of five) | 105 ms / 206 ms |
| The same file, peak memory of the process | about 117 MB |
| The same file, report as JSON and as text | 593,167 and 206,868 bytes, built in 6 ms |
| `nvj_resoport_tests` | 448 checks (174 before), 0 failed |

Not measured: a real show composition, the time of the hash of large media (the reading speed of the disk decides), a graphics card (nothing is drawn), Windows at run time (only the CI), and a second computer.

## Open questions
1. **Fixtures.** Who supplies real `.avc` files of several Resolume versions that may be committed (trimmed to the structure), and under which licence? Without them the formats of ADR 0054's "not done" list cannot be verified.
2. **Project metadata.** Should the unread properties go into the project file (a format change) instead of a report next to the data folder?
3. **Effect and generator mapping.** Which Resolume effects first, and what counts as exact (the same function with the same parameter meaning) and what as approximate? The report now lists the real names and values for it.
4. **Outputs, screens, slices, fixtures.** Resolume saves these in separate files that were not read.
5. **`.pack`, Wire and export.** Only after a format proof and a licence check.
6. **Undo scope.** Should the edit history record the name, tempo and picture size so that undo of an import is complete?
7. **Visual comparison.** A comparison of pictures against Resolume needs Resolume and the same media; it was not done.
8. **Backup defaults.** Keep five, on by default? Should the backup also be made for a composition that was never changed?

## Addendum (ADR 0107)
- Decision 7 says the backup is saved before anything else. The code saves it **after** the media are copied, and a backup that cannot be saved rolls the copy back; the documents were wrong, not the code. The reason is given in [ADR 0107](0107-resoport-transform-and-transport-mapping-and-a-complete-undo.md): a failed or cancelled import leaves no backup. The backup holds the composition as it was at the click.
- Decision 8 says Undo does not bring back the name, the tempo and the picture size. For a Replace import it now does (ADR 0107), and the dialog offers a restore point. Loading a backup preset gives the composition the name of the preset, so it did not bring back "everything" either.

## Addendum (ADR 0110)
- Decision 1 says the inventory keeps at most 4,096 paths and lists the 64 most frequent. The list is now as long as the number that is kept (4,096), so every kind of unread element is named: for the real 7.22.4 file all 171 kinds, where the list of 64 had left 107 unnamed. More kinds than that are still counted in a last group, and the report and the dialog say so. The count of unread elements and the marking of what was read are unchanged ([ADR 0110](0110-resoport-automation-is-read-and-reported-and-nothing-is-converted-without-evidence.md)).
