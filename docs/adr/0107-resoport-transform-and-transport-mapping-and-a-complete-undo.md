# ADR 0107: ResoPort: transform and transport as a table of verified fields, approximate values only on request, and an undo that restores name, tempo and picture size

- **Status:** Accepted for the mapping table, the typed reader, the option for approximate values, the report, the complete undo of an import and the restore point, with tests on the two real files, on made-up files and in the real window on software OpenGL. **Not claimed:** that any transform or transport value is right against a picture from Resolume (no real file comes with one), a composition saved by another Resolume version, a real show, Windows at run time, and everything about Resolume that no real file showed.
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [RESOPORT.md](../RESOPORT.md), [RESOPORT_MAPPING.md](../RESOPORT_MAPPING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-37), [ADR 0090](0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md), [ADR 0093](0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0094](0094-resoport-layer-groups-and-the-first-real-files.md), [ADR 0099](0099-resoport-transactional-import-and-complete-migration-model.md)

## Context
State at main `663d22e` (0.105.0), read in `src/core/resoport.*`, `src/core/edit_history.*`, `src/render/resoport_import.*`, `src/app/ui_resoport.cpp`, `src/app/app.cpp`, `tests/test_resoport.cpp` and the two real files in `tests/data/resoport/`.

- **Transform and transport.** The importer counted the transform passes and listed the values of every effect as text (name, type, up to 16 parameters). It had no typed reading, no table that says what a field means and no way to take a value over. The real 7.22.4 file holds 17 transform passes, 4 of them inserted into an effect list, and eight clips with a transport; the 7.29.0 file holds 14 transform passes without any value.
- **KI-37, the undo and the backup.** (1) Undo of an import did not bring back the name, the tempo and the picture size, because the edit history does not record them. (2) The path where the backup cannot be saved had no test. (3) After an import was applied there was no way back except Undo or loading the backup preset. (4) The documents said that the backup is saved before the media are copied and that an unknown picture size takes the nearest size. The code saves the backup after the copy and takes 1920 x 1080.
- **Size of the code.** `src/core/resoport.cpp` has 2,331 lines and `tests/test_resoport.cpp` more than 1,500. Three other pieces of work were planned in the same files (effects, automation, `.pack`).

## Decision
### The rollback (KI-37)
1. **Undo can restore the project values, but only when it is told to.** `EditHistory` gets three more kinds of part (name, tempo, picture size) and `checkpointProject(comp, before)`. They are not part of what the history compares between frames, so a tap tempo, an automation or a sync source that moves the tempo does not fill the history with steps (ADR 0090 keeps the tempo out of the state for that reason). A caller that changes them on purpose, here the import, records them in one step together with the rest. The picture size is applied by the program (`Engine::setResolutionIndex`) because the history has no engine; `Result::size` carries it. No file format changes: the history lives in memory, and projects and presets load as before.
2. **A Replace import is one step with everything.** The dialog flushes pending edits, remembers the project values, loads the composition and records the step. The test in the window (`--interface-uitest`) changes the name and the size, imports, undoes once and finds name, size and clips back.
3. **A restore point.** Just before a Replace or Add import is applied the dialog keeps a copy of the open composition in memory. **Restore the composition from before the import** loads it, with its real name (a loaded backup preset takes the name of the preset, which the old text did not say), and is a step that Undo takes back. It is dropped when the next import starts, when another file is checked, and at exit; it is never written. Edits made while the media were copied are kept in the restore point because it is taken at the moment of applying, not at the click.
4. **A shortfall is said.** `applyShortfalls(wanted, applied)` compares the composition that was built with the one the engine holds after loading and names a picture size that was not set. The dialog lists it as a problem. The engine can refuse a size, and the old code did not notice.
5. **The backup order stays as the code has it, the documents change.** The backup is saved after the copy. Reasons: a failed or cancelled import then leaves no backup, so five retries of an import that cannot work do not push the real backups out of the five that are kept (`nvj_resoport_rollback_tests` proves that the older five stay); and nothing changes if the backup cannot be saved, because the copy is rolled back (tested with a regular file named `presets` in the data folder, which makes the save fail for real). The cost is a copy that is done and undone when the backup fails. The backup holds the composition as it was at the click. The documents, ADR 0093 and 0099 (addenda) and the text of the check box (now "Save a backup of the open composition as a preset") no longer say "first".
6. **The unknown picture size stays at 1920 x 1080, the documents change.** "Nearest" would need a measure (by area, by aspect ratio) that no evidence supports, and the old code never did it. The dialog and the report name the size that is used.

### Transform and transport
7. **The mapping is data.** `src/core/resoport_mapping.*` holds one row per field: id, scopes, XML name and path, unit, NyrexVJ target, accuracy, evidence and reason. Evidence is `7.22.4:<line>` of the real file, or `none`. [RESOPORT_MAPPING.md](../RESOPORT_MAPPING.md) holds the same table between two markers, and `nvj_resoport_fields_tests` compares it row by row with the code. A second test opens the real files and checks that the cited line holds the XML name and the tag of the path, and that no row that says "no field in the files" is contradicted by any clip in either file (including a mixer with a mode, which a clip does not have).
8. **Only fields that stand in a real file are read.** Position X and Y, Scale, Rotation Z and Anchor X, Y and Z of the transform; `TransportType`, `minMax`, `startStop`, `TempoSynced` and `DurationIsScalable` of a clip. Loop, speed, reverse, quantize, trigger, fit, clip opacity and clip blend have rows with the evidence `none`, are not read, and are named in every report ("No field in the files, so nothing was read or guessed"). A test feeds invented names (`Position Z`, `Rotation X`, `Loop`, `Speed`...) and proves that none is read.
9. **Nothing is exact.** Position X (pixels) and Scale (percent) are **approximate**: the unit is known, what it is measured against is not. Position Y, rotation, anchors and everything in the transport are **not supported**: the direction of Y, the turn of the rotation, the anchor model and the meaning of the transport values cannot be told from the files, and a wrong sign looks right in a short test. Only the two opacity and blend rows of layers and groups, which existed before, are exact.
10. **Approximate values are taken over only on request.** The dialog option (off by default, not remembered, `BuildOptions::applyApproximate`) writes `x = value / width of the Resolume composition` and `scale = value / 100`, limited to what NyrexVJ allows (plus or minus 200 percent, 0.05 to 8), into every deck for the composition, a group and a layer and into the placed cell for a clip. A transform is **held back** when its Position Y, rotation or an anchor is set, because the result would not match even with a correct Position X. Animated values, numbers that are not numbers, a scale of zero or below and values of owners that are not in the composition are listed and not taken over. In both real files every transform with a Position X or a Scale also has a Position Y, an anchor or a rotation, so the option takes nothing over from them; the apply path is tested with files made for the test and labelled so.
11. **A transform that was inserted into an effect list is an effect.** It is counted, listed with its number of passes and never added to the built-in transform of its owner. Only the first built-in pass of an owner is read.
12. **The report grows by one key.** `reportJson` keeps `version` 1 and gets `fields` (counts, every value with scope, id, value, accuracy, outcome and reason, the typed values per owner and the list of the fields that are not in the files); the text report gets a section; `classify` gets lines. At most 16,384 owners and 8,192 listed values; the total is counted. A golden file of the `fields` part for the 7.22.4 file (`tests/data/resoport/golden/`) is compared by value, and `--write-golden` writes it again after a deliberate change.
13. **The marking of read elements is not changed.** The list of unread paths is the same as before (704 unread elements in the 7.22.4 file), so the typed values are shown twice: as paths and values in the old list and as typed values in the new section. Moving them out of the unread list would change what "unread" means for the effect and automation work that reads the same nodes.
14. **New code lives in new files.** `resoport_mapping.*`, `resoport_fields.*` and `resoport_apply.*`, a test target of its own (`nvj_resoport_fields_tests`, `nvj_resoport_rollback_tests`) and one marker pair in the mapping page. `resoport.cpp` got 17 changed lines (the hooks: one call in the reader, one in the builder, two in the classification and the report) and was **not** cut apart; the existing 2,300 lines stay where they were.

## Alternatives considered
- **Take Position X and Scale by default.** Rejected: the length they are measured against is not verified, and a layer with a position and an anchor would look wrong without saying so.
- **Take Position Y and the rotation with a guessed sign.** Rejected: nothing in the files shows which way is up or which way is clockwise.
- **Put name, tempo and size into the normal comparison of the history.** Rejected: a tempo that moves with a tap or a sync source would make a step per change and push real edits out of the history.
- **Save the backup before the copy, as the documents said.** Rejected for the reason in 5; it is the safer behaviour for the backups that matter.
- **Round an unknown size to the nearest one.** Rejected, see 6.
- **Cut `resoport.cpp` into several files in this change.** Not done: a mechanical move of 2,300 lines in the same change as new behaviour makes both harder to review, and three other changes touch the new files only.

## Consequences
- Nothing in an old project, preset or report is read differently: the transform fields are new keys, the project format has no new key, and `nvj_compat_tests` passes unchanged.
- A user who ticks the option gets Position X and Scale of simple transforms (no Y, rotation or anchor) as approximations that the report lists with the number that was written. Everything else is listed and left alone.
- The wording of one check box changed, which changed seven translation entries.
- A restore point costs one copy of the composition in memory until the next import.

## Measured
Linux, two cores, software OpenGL, a second job running at the same time, so the times are rough. Nothing is drawn by the reader.

| Measurement | Result |
| --- | --- |
| A made-up composition with 512 clips, each with a transform of seven values: `parseDocument` including the typed reading / the typed reading alone | 8 ms / 1 ms |
| The same with 4,096 clips (5.3 MB, 94,226 elements): `parseDocument` / the typed reading alone / the build with the option on | 68 ms / 8 ms / 7 ms |
| That file: values found / listed | 28,672 / 8,192 (the cap) |
| A made-up composition with 17,024 clips with a transform: owners kept / owners dropped | 16,384 / 640, each counted once |
| `nvj_resoport_fields_tests` | 3,388 checks, 0 failed, 0.6 s |
| `nvj_resoport_rollback_tests` | 75 checks, 0 failed |
| `nvj_resoport_tests` | 647 checks, 0 failed (the literal 704 unread elements is unchanged) |

Not measured: a real show composition, the time of an import with the option on a large real file, a graphics card, Windows at run time.

## Open questions
1. **A picture from Resolume.** One saved composition with a known transform on a known size and a screenshot or an exported frame of what Resolume showed would let Position Y, the rotation, the anchor model and the reference length of the position and the scale be read from facts. Until then the rows stay as they are. The manual test `M-RP-8` describes what to record.
2. **Clip transport.** `TransportType` has the values 0 and 1 and no stored choices, `startStop` is on an axis that is not in seconds, and only one clip of the real files carries tempo sync and duration settings. No NyrexVJ setting can be set from them without guessing.
3. **The restore point is in memory only.** Should it be saved next to the backup preset so that it survives a restart? The backup preset already does that for the click state, with the name of the preset.
4. **Tempo.** Undo and redo of a tempo that an import took over are tested in the edit history test with made-up values. Neither real file stores a tempo, so no import with a real tempo was run.
5. **Cutting `resoport.cpp` apart** is still open and best done on its own.
