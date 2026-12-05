# ADR 0134: ResoPort: one evidence index over all tables, blend modes that no real file shows are approximate, a list of conflicts in the import dialog and a check command for your own show file

- **Status:** Accepted for the evidence index and its test, the table of blend modes, the changed class of the blend mapping, the list of conflicts (the function that builds it, and the block in the real window on a virtual screen, English only), the repeatability tests on the two real files and the command `--resoport-check` (tested on the two real files and on made-up files on Linux). **Not accepted and not claimed:** that any effect, parameter name, unit, blend mode other than Alpha and Add, transform value or automation is what Resolume shows, that the dialog looks right on a real display, in another language or at another scale, that anything runs on Windows, and that any real show of a person has been run through it.
- **Date:** 2026-12-04
- **Owners:** Maintainers (pending assignment)
- **Related:** [RESOPORT_EVIDENCE.md](../RESOPORT_EVIDENCE.md), [RESOPORT_MEASUREMENT.md](../RESOPORT_MEASUREMENT.md), [RESOPORT.md](../RESOPORT.md), [RESOPORT_MAPPING.md](../RESOPORT_MAPPING.md), [RESOPORT_EFFECTS.md](../RESOPORT_EFFECTS.md), [RESOPORT_AUTOMATION.md](../RESOPORT_AUTOMATION.md), [ADR 0093](0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0099](0099-resoport-transactional-import-and-complete-migration-model.md), [ADR 0109](0109-resoport-effect-lists-are-read-and-reported-and-no-effect-is-taken-over-without-evidence.md), [ADR 0110](0110-resoport-automation-is-read-and-reported-and-nothing-is-converted-without-evidence.md), [ADR 0107](0107-resoport-transform-and-transport-mapping-and-a-complete-undo.md), KI-37 in [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), manual test `M-RP-11`

## Context
State at the working tree after prompts 01 to 04 of block 7, read in `src/core/resoport*.{hpp,cpp}`, `src/render/resoport_import.*`, `src/app/ui_resoport.cpp`, `tests/test_resoport*.cpp` and the two real files in `tests/data/resoport/`.

- **Four tables, one claim.** The mapping of transform and transport (ADR 0107), the effect types and settings (ADR 0109), the automation kinds (ADR 0110) and the blend mode names each said "exact", "approximate" or "not supported" and each cited a line of a real file or `none`. Each had its own test, but no test looked at all of them together, and the blend mode names had no table at all: `blendModeFor` in `src/core/resoport.cpp` compared sixteen spellings with a list in the code.
- **What the two real files show of blend modes.** The only blend mixers in them are Alpha (`uniqueTypeId` A006, line 194 of the 7.22.4 file) and Add (A005, line 267 of the same file). The other fourteen spellings in the code (Normal, Over, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge, Linear Burn) come from no file in the repository. The mapping row `mixer.blend` was still marked exact.
- **Values that were dropped without a line.** A tempo outside the range NyrexVJ accepts was not taken over and not mentioned except as "no tempo found". A deck name longer than 40 bytes was cut without a line. Cells that were not placed were counted, but the dialog did not list them.
- **The question "can I run my own show through it".** The only way to see what the importer does with a show was to open the dialog, which needs the window and, to be safe, a composition one is willing to replace.
- **Repeatability.** The rollback tests (ADR 0107) covered one import and its undo. Nothing tested that two imports of the same file give the same composition and the same report, or what the second one does to the history.

## Decision
### The evidence index
1. **One list over all tables.** `src/core/resoport_evidence.*` holds `evidenceEntries()` (81 entries when this was written: 43 cite a line of the 7.22.4 file, 3 cite a line of the 7.29.0 file and 35 cite none, of which 14 are the blend names that no file shows). Each entry has the table it comes from, its id, its accuracy, the short name of the file, the line and the name or type id that must stand there. `docs/RESOPORT_EVIDENCE.md` prints the same list between markers (the test compares the page with the code).
2. **The test opens the real files.** `nvj_resoport_evidence_tests` hashes both files and compares the hash with the README and the page, checks that the licence file exists, and for each entry that cites a line reads that line and looks for the tag, the name and the unique type id. An entry that cites `none` must not be exact. The only entries that may be approximate without a line are the blend names that no file shows. Every blend mixer name in either real file must have a row in the table of blend modes. The test also parses the JSON report of both files and checks the counts of name-only blend modes.
3. **Nothing is matched by guessing.** The index adds no effect, no parameter name and no unit. It makes the claims of the older tables checkable in one place.

### Blend modes
4. **A table of blend modes.** `src/core/resoport_blend.*` holds sixteen rows (id, the name in the Resolume file, unique type id, NyrexVJ blend, accuracy, evidence, reason). Alpha and Add are exact and cite the line. The fourteen others are **approximate**, cite `none` and say so.
5. **Behaviour is unchanged, labels are not.** A name of the fourteen is still taken over as before (the NyrexVJ blend that the code already used). What changed is that the report counts them separately (`layerBlendsNameOnly`, `blendsNameOnly` in the JSON, a line "layer blend mode (name only)" and a text list), the mapping row `mixer.blend` is approximate with the reason above, and the dialog lists the layers and groups concerned. A name that is in neither list falls back to Normal as before and is listed as "no counterpart".
6. **Why not switch them off.** Switching the fourteen names off would change what an import of an ordinary composition looks like and no file says it should. This is decision 1 below, which keeps them.

### Conflicts in the dialog
7. **A list, not a count.** `src/core/resoport_conflicts.*` builds `conflictLines(document, report)`: blend names that are taken by name only or have no counterpart (per layer and per group), cells that are not placed (outside the grid, two cells in one place, a deck beyond the sixteen NyrexVJ has) up to `kMaxConflictCells` (64) with "N more are in the report", a tempo outside the range (not in a merge), and the number of deck names that are cut to 40 bytes. The reader keeps an out-of-range tempo (`tempoOutOfRange`, `tempoRejected`) so that the line can name it.
8. **The dialog shows the list before Import is pressed.** `ui_resoport.cpp` shows it in its own block with its own line widget id, in all seven languages, and for a Replace import of a composition that is in use one line saying which composition is replaced and that Undo and the restore point bring it back. The text stays in the code of the dialog and in the report; the pure function is what the tests check.
9. **Nothing is approximated without a line.** The list repeats what the report already says, in one place, before the import.

### The check command
10. **`NyrexVJ --resoport-check file.avc [--resoport-media folder]... [--resoport-out folder]`.** It reads the file, searches the media folders, builds the composition in memory with the same code as the import, writes the text and JSON report and prints a summary: the hash, the application and version and whether that version was checked against a real file, the counts of cells, effects, transform values and automation, and the list of conflicts. It imports nothing and changes no preset, no library file and no open composition. Exit code 0 when the report was written, 1 when the file could not be read or the report could not be written.
11. **It is dispatched before the window is created**, like `--pack-info`, so it works without a display. The code is in `src/core/resoport_check.*` (no window, no ImGui) and `src/app/resoport_cli.*` (printing).
12. **A protocol for the person who owns a show.** `docs/RESOPORT_MEASUREMENT.md` describes `M-RP-11` with this command, what to send back and a report sheet whose every field is "not run".

### Repeatability and undo
13. **Tested on the real code path.** `nvj_resoport_rollback_tests` imports each real file twice into the same composition (Replace) and compares the composition, the report and the media folder. The second import adds no history step and one undo leads back to the show that was open before. A merge twice puts two equal sets of decks into free slots, each one undo step. `nvj_resoport_check_tests` runs the check twice and compares the lines and the report content.

## Alternatives considered
- **Call the fourteen blend names exact because they are the usual Resolume names.** Rejected: no file in the repository shows them, and a spelling that is common is not evidence.
- **Take the fourteen names out of the import.** Rejected for now, see 6.
- **A guess at Resolume's unique type ids for the other blend modes.** Rejected: no id is invented.
- **A modal confirmation dialog for conflicts.** Not done: it would add a second step to every import and would not be seen in a test without a window. The list is shown in the existing dialog.
- **A second tool outside the application for the check.** Not done: a separate program would need its own build target and its own reading code, and would drift from the import.
- **Put the evidence index into the test only.** Rejected: the page in `docs/` is what a person reads, and the test keeps it equal to the code.

## Consequences
- The report of every import changes: it counts name-only blend modes in a line of its own and lists them. `version` of the JSON report stays 1; the new keys are additions.
- The mapping row `mixer.blend` changes from exact to approximate. The test that counted exact and approximate rows was changed from 2 and 2 to 1 and 3.
- A deck name cut to 40 bytes and an out-of-range tempo are now listed. Neither changes what is imported.
- Three entries were added to each of the seven translation tables.
- `--resoport-check` is a new command line option. `nvj_resoport_check_cli` and `nvj_resoport_check_cli_refused` start the program with it on Linux (the Windows release program is a GUI program, so no printed text is expected there); `nvj_resoport_check_tests` covers the code on both systems.

## Measured
Linux, software OpenGL, two cores, other jobs running at the same time.

| Measurement | Result |
| --- | --- |
| `nvj_resoport_evidence_tests` | 758 checks, 0 failed (81 entries, 46 cite a line, 35 cite none) |
| `nvj_resoport_check_tests` | 125 checks, 0 failed |
| `nvj_resoport_rollback_tests` | 444 checks, 0 failed |
| `nvj_resoport_fields_tests` | 3,400 checks, 0 failed |
| `nvj_resoport_tests` | 651 checks, 0 failed |
| `nvj_resoport_effects_tests` | 895 checks, 0 failed |
| `nvj_resoport_automation_tests` | 698 checks, 0 failed |
| `nvj_resoport_pack_tests` | 71,429 checks, 0 failed |
| `NYREXVJ_UITEST_SECTION=resoport NyrexVJ --interface-uitest` (the ResoPort part only, virtual screen) | 24 checks, 0 failed, among them the conflict block for a made-up file and "no two items shared an ID" (4,720 items in 13 frames); the full interface test was not run |
| `nvj_resoport_check_cli`, `nvj_resoport_check_cli_refused` (the program started with the option, Linux) | 2 of 2 passed |
| `NyrexVJ --resoport-check` on the 7.22.4 file (165,647 bytes) | exit 0, 3 decks, 8 clips, 4 media not found, 0 conflicts, 704 elements not read, 12 ms |
| `NyrexVJ --resoport-check` on the 7.29.0 file (23,609 bytes) | exit 0, 1 deck, 13 clips, 13 not media, 0 conflicts, 267 elements not read, 9 ms |

The unit tests were run with a stack of 1 MiB. The two times are one run each, with the process start included.

## Not tested
- The dialog on a real display, in any language but English and at any scale but the one of the test. The English window on a virtual screen with software OpenGL was run and its screenshot was looked at (the conflict block with six lines, the Replace line, no block for a file without conflicts); the translation tables were only checked for coverage and placeholder order (`scripts/check_i18n.py`). The lines of the block are cut at the right edge of the window and scroll sideways.
- Windows, at build time and at run time, including whether the command prints anything there and paths with non-ASCII characters in `--resoport-media` and `--resoport-out`.
- Any composition that is not one of the two real files: the made-up compositions in the tests have a tempo outside the range, a long deck name, a deck beyond sixteen and cells in one place, but no program wrote them.
- A real show from a person. `M-RP-11` is written and **not run**.
- What the imported composition looks like next to Resolume's output. No picture from Resolume exists in the repository.

## Decisions (closed 2026-12-05)
Taken on the maintainer's request of 2026-12-05 to close open points; the maintainer can change any of them.

1. **The fourteen blend names.** Whether to keep them imported and labelled approximate, or switch them off until a real file shows them. Decision: keep them imported and labelled approximate, as built. Reason: switching them off changes what an import of an ordinary composition looks like and no file says it should; the report counts them separately and the dialog lists the layers and groups, so none is taken over without a line. A real file that holds one of them, committed through `M-RP-2` or `M-RP-11`, gives that row its cited line and settles the spelling; it does not show what Resolume draws, so a row can only become exact after the picture comparison of `M-RP-11` (step 6).
2. **The conflict list as a confirmation.** Whether an import with conflicts needs a second click. Decision: no. Reason: the list is shown in the dialog before Import is pressed, a Replace import names the composition that is replaced, and Undo and the restore point bring it back; a second step would slow every import and nothing in the code or in a test says it is needed.
3. **The check command on Windows.** Whether the command should attach to the console, or write the printed lines to a third file, because the Windows release program is a GUI program. Decision: keep as built. The choice is made after measurement `M-RP-11` on Windows, together with `M-RPK-6`, which asks the same for `--resoport-inspect`, so both commands get one answer; waiting for the measurement. Until then the report files are written either way and the sheet of `M-RP-11` has the line "printed text not seen".
4. **Report file names.** Whether to change the stamp, which has a resolution of one second, so that two runs in the same second into the same folder do not overwrite each other. Decision: keep as built. Reason: a counter would change the names that older documents describe; two runs in the same second with the same composition name into one folder is a scripted case, the tests give each run its own folder, and the protocol of `M-RP-11` uses another `--resoport-out` folder for the second run. If a report is lost that way, a counter that is added only when the name is already taken keeps every existing name; it is built then, not now.

## Waiting for a measurement
These are no longer open decisions. Each stays as built until the measurement exists.

| Was | Title | What is measured | Id | Who |
| --- | --- | --- | --- | --- |
| Open point 3 | The check command on Windows | Whether `--resoport-check` prints anything in a command prompt and in PowerShell, its exit code, the seconds and the counts, and whether the two report files are written; for `--resoport-inspect` where its text goes and the exit codes 0, 2 and 1. | `M-RP-11` (step 2), `M-RPK-6` | The maintainer with a Windows PC and a Resolume composition (a made-up zip is enough for `M-RPK-6`) |
