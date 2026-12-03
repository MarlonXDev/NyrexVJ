# ADR 0099: ResoPort: a transactional import, a finder that does not guess, versioned adapters and every declared deck

- **Status:** Accepted for the migration model, the finder, the transaction and the dialog, with tests on synthetic files, on the two real files and on a disk. **Not claimed:** a show composition of another Resolume version, a large real show with media on several drives or network shares, Windows at run time, the conversion of imported media (it is not tracked), cancelling the XML read, and any Resolume function that no real file showed (effects, generators, transport, envelopes, audio, MIDI, OSC, DMX, outputs, slices).
- **Date:** 2026-12-02
- **Owners:** Maintainers (pending assignment)
- **Related:** [RESOPORT.md](../RESOPORT.md), [MEDIA.md](../MEDIA.md), [TESTING.md](../TESTING.md), [ADR 0054](0054-resoport-glass-effects-transitions-and-minimized-output.md), [ADR 0093](0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0094](0094-resoport-layer-groups-and-the-first-real-files.md)

## Context
State at main `c75ba16` (0.102.1), read in `src/core/resoport.*`, `src/render/asset_import.*`, `src/app/ui_resoport.cpp` and `tests/test_resoport.cpp`:

- **VORHANDEN:** an XML reader with limits, an inventory of every element (read and not read), a classification (exact, approximate, not supported), layer groups, a backup preset before an import, media copy with content dedupe by SHA-256, links never taken as media, a JSON and text report (newest 20), one undo step for an import, and a dialog with check, report and import.
- **TEILWEISE:** a medium was found by name in a flat folder or by the recorded path, and a name that exists twice took the first hit. Windows paths were handled, `file://` addresses, UNC paths and `..` were not. Decks without clips were dropped. A clip the file could not find left an empty cell. The clip name of the file was not kept. The import ran on the render thread in one go with one success message, could not be cancelled, and copied media before it checked the position of the clip, the capacity of the cell or the free space. The counts in the dialog stopped at twelve.
- **FEHLEND:** a choice of what to import (decks), a way to add to the open composition or to save as a new preset, a rollback of the files the import created, per-kind failure reporting, versioned reading of the file, approval for media outside the composition folder, a progress display and a cancel, and a check that the preview still matches its input.
- **NICHT VERIFIZIERT:** every Resolume version except 7.22.4 (a real save) and 7.29.0 (a file made by a script that names it), and every part of a real show with many decks and media.

The request is the full migration prompt: eight audit findings (same-named media, path forms, external paths, every declared deck, clip names, the transform, import only after the position and capacity check, and honest error reporting with cancel and progress), versioned adapters, a transactional import with a dry run, staging, validation, commit, backup, undo and a rollback of only the new media, import as replace, merge or new, a preview that follows its input, and a final matrix. Formats that cannot be verified must not be declared supported.

## Decision
1. **A recorded path is understood in all its forms.** `parseRecordedPath` splits Windows paths (drive letter, UNC), POSIX paths and `file://` addresses with percent decoding, and keeps the `..` steps. A path that exists is taken first; a relative path is tried next to the `.avc`; only then is the name searched. Names are compared without regard to case (ASCII, Latin-1, Greek and Cyrillic) and with a combining accent equal to the accented letter for the accents the code knows.
2. **A name that exists more than once is never guessed.** The candidates are scored by how many trailing folder names they share with the recorded path. A candidate that beats the rest is taken. Candidates with the same size and SHA-256 are one file. Otherwise the clip is **ambiguous**: the dialog lists up to 16 candidates and the user chooses; without a choice the cell keeps a placeholder. The index of a search is capped (60,000 entries, 6 levels) and the dialog says when it stopped.
3. **Media outside the composition folder need approval.** A file found outside the folder of the `.avc` and the extra folder is marked external and is not copied unless the user ticks the option in the dialog. Until then its cells keep placeholders.
4. **Every declared deck is kept**, with its name (40 bytes, cut without breaking a UTF-8 character), also when it has no clip. The user chooses the decks. A cell that two clips claim keeps the first and counts the other as a collision.
5. **Clip names are kept.** The name from the file becomes the label of the cell (`Layer::labels`, up to 96 characters, stored in the preset only where it exists); the library keeps the file name.
6. **Clips whose file is missing get a placeholder.** The cell keeps a missing clip with the recorded file name (limit 256) that plays when the file is linked in the media manager. A real library clip with the same name is never reused for it.
7. **The transform is listed, not hidden.** The count appears in the dialog and every value in the report, as not supported with the reason (the direction of the axes cannot be told from the files).
8. **Adapters are versioned.** `adapterFor` knows 7.22.4 and 7.29.0. Any other version is read with the layout of the verified ones and flagged in the dialog, the report and the classification as not checked against a real file.
9. **The import is a transaction.** (a) Check in the background with progress and cancel. (b) The preview is built from that check and again whenever the deck choice, the mode, the external option or an answer changes; a changed path or extra folder disables Import until a new check. (c) Import: free space (the files that are really copied plus 16 MiB), backup preset, chunked copy with progress and cancel, build, apply, report. (d) A failure or a cancel removes only the files this import created. A file that was in the library before is never touched. (e) A failed backup stops the import; a backup that cannot be saved after the copy rolls the copy back. (f) An exception inside the importer is caught and rolls back.
10. **Three modes.** *Replace* loads the composition as one undo step. *Add* merges the chosen decks into free deck slots and keeps the tempo and the picture size. *New preset* saves a user preset and does not touch the open composition; if saving fails the files created for it are removed.
11. **Errors are reported by kind.** Backup, space, copy, skipped (too large, type not playable, file vanished), mapping, load, cancelled and internal. The dialog and the report show each kind; "Imported N clips" appears only when the composition was built.
12. **Conversion is not tracked.** The library converts media that need another codec after the copy, as for any added file. ResoPort neither waits for it nor reports it. This is a gap, not a design goal; see the open questions.
13. **No format is declared supported without a proof.** Effects, generators, transport, autopilot, envelopes, audio, MIDI, OSC, DMX, outputs, slices, `.pack` and Wire stay "not supported" in the classification, and the report lists every path that was not read.

## Alternatives considered
- **Take the first file with a matching name.** Rejected: it silently picks the wrong clip when a show has `intro.mov` in two folders.
- **Copy first, then check the grid.** Rejected: media of clips that do not fit would stay behind.
- **One progress bar and one success sentence.** Rejected: a copy error, a missing file and a failed load are different problems.
- **Resolve names with the operating system's own folding.** Rejected: the result would differ between Windows and Linux and could not be tested the same way.
- **Convert during the import.** Not done: it needs the converter's queue and a progress model that does not exist for a batch of imports.

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Same-named media: choose, never guess | Done | `MediaFinder::lookup`, `ui_resoport.cpp` | `testSameNameFiles`, `testFinder`; the choice list of the dialog is not clicked by a test |
| Path forms: Windows, UNC, `file://`, percent decoding, `..`, case and accents | Done for the forms tested | `parseRecordedPath`, `foldName` | `testPathForms` |
| External paths need approval | Done | `MediaFinder`, `BuildOptions::allowExternal`, dialog option | `testExternalFiles`; the dialog option is not clicked by a test |
| All declared decks kept, also empty ones; deck choice | Done | `buildComposition`, `BuildOptions::deckSelected` | `testBuild`, `testMergeDecks`; the deck list of the dialog is not clicked by a test |
| Clip names in the cell labels | Done | `Layer::labels`, `preset.cpp`, `ui_deck.cpp` | `testClipNamesSurviveSaving`, `testPlaceholdersLabelsAndCollisions` |
| Placeholders for missing files | Done | `clipIndexOrMissing`, `BuildOptions::placeholderFor` | `testPlaceholdersLabelsAndCollisions`, interface UI test |
| Transform listed, not hidden | Done as a report, **not imported** | `resoport.cpp` classification | `testTransformIsReported` |
| Import only after position, capacity and selection checks | Done | `buildComposition`, `stageMedia` | `testBuild`, `testStagingTransaction` |
| Errors by kind, no unconditional success | Done | `resoport_import.*`, `ui_resoport.cpp` | `testStagingTransaction`, `testReportFiles` |
| Progress and cancel | Done for check, search, copy; **not for the XML read** | `ImportControl`, `asset_import.cpp`, `resoport_import.cpp` | `testChunkedCopy`, `testStagingTransaction`, interface UI test |
| Counts not capped at twelve | Done (the dialog shows twelve and **Show all**; counts and report are complete) | `ui_resoport.cpp`, `reportJson` | `testReportFiles`, `testInventory` |
| Versioned adapters | Done for 7.22.4 and 7.29.0; other versions flagged | `adapterFor` | `testAdapters`, `testRealFiles` |
| Dry run, staging, validation, commit | Done | `resoport_import.cpp` | `testStagingTransaction` |
| Backup and undo | Done (backup default on, newest 5 kept; one undo step in Replace and Add) | `resoport_import.cpp`, `ui_resoport.cpp` | `testBackups`, `testImportIsOneUndoStepAndSurvivesSaving` |
| Rollback of only new media | Done | `stageMedia`, `rollbackCreated` | `testStagingTransaction` |
| Replace, add, new preset | Done | `ResoPortMode`, `mergeDecks` | `testMergeDecks`, interface UI test (add into the next free deck, save as new preset) |
| Preview follows its input | Done | `rebuildResoPortPreview`, stale check on path and folder | interface UI test (changing the folder after the check stops the import); no test changes the deck choice and compares the preview |
| Conversion of imported media | **Not tracked** | library background converter | not tested |
| Cancel of the XML read | **Not built** | | |
| Effects, generators, transport, autopilot, envelopes, audio, MIDI, OSC, DMX, outputs, slices, `.pack`, Wire | **Not supported, not verified** | | reported in the classification and the inventory (`testCellsAndClasses`, `testInventory`) |
| Real show from other versions, other drives, network paths, Windows run time | **Not verified** | | `M-RP-1` to `M-RP-6` |

## Measured
Linux, two cores. `nvj_resoport_tests` ran 647 checks, 0 failed, with `ulimit -s 1024`. The interface test runs the whole dialog in the real window on software OpenGL. **Not measured:** the time of a check and an import on a large real show with media on slow disks, and the memory of the index with 60,000 entries on Windows.

## Open questions
1. **Conversion.** Should the import follow the converter's queue and report when every imported clip can play?
2. **Cancelling the XML read.** It needs a reader that checks a flag every few thousand nodes; the cost is a slower reader.
3. **More real files.** Each new version needs a real save to be listed as verified. Is there a place to collect them?
4. **Copy or link.** Media could be linked in place (the media manager has a link mode) instead of copied. Which should be the default for large libraries?
5. **Add mode and tempo.** The tempo and size of the open composition stay. Should the dialog offer to take them?
6. **Same name, different content, no scoring winner.** The user chooses per clip. A "use this folder for all" choice would save clicks.
7. **Accent folding** covers the accents the code lists. A complete Unicode normalisation would add a table.
8. **Placeholder limit** of 256; a show with more missing files keeps the rest empty and says so.

## Addendum (ADR 0107)
- Decision 7 (the transform is listed, not hidden) is extended: Position X and Scale can be taken over as approximations when the user ticks an option, Position Y, rotation, anchors and the transport values stay listed and not supported, and a transform inserted into an effect list is never added to the built-in one. See [RESOPORT_MAPPING.md](../RESOPORT_MAPPING.md).
- Decision 9 (c) and (e) name the backup before the copy. The order in the code is: free space, copy, backup, build, apply, report. A backup that cannot be saved rolls the copy back before the composition is touched. The documents are corrected, not the code.
- Decision 10 says Replace is one undo step. It now also restores the name, the tempo and the picture size, and the dialog keeps a restore point in memory until the next import. A picture size that the engine refuses is listed as a problem.
