# ADR 0090: Undo and redo of the project in parts with batches, a clipboard for cells, layers and effects, a new order of the effects, focus rules for the shortcuts and shortcut presets

- **Status:** Accepted for an edit history that records groups, LFOs, deck settings and decks next to the layers and the master and puts back only the parts that a step changed, one step for every action that changes many things, a clipboard of text for a cell, a layer and an effect, a new order of the effects by drag and by menu, a move of a cell with its settings, focus rules for Undo, Redo, Copy, Paste and Tap, and shortcut presets (two built in, up to 64 of the user in files). Mapping, preset and library edits do not get an undo of their own: that needs the approval of the maintainer. A history that survives a restart and a history for fields inside a layer are **not built**.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [COLLAB.md](../COLLAB.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), [ADR 0027](0027-live-stability-and-hardware-test-matrix.md), [ADR 0044](0044-interface-workspaces-shortcuts-accessibility.md), [ADR 0089](0089-live-stability-matrix-4k-composition-and-schedule-drift.md)
- **Issue:** [#213](https://github.com/MarlonXDev/NyrexVJ/issues/213)

## Context
- State at main `33bba0e` (0.94.0) with the branch of ADR 0089 below it, as an inventory. The prompt names 0.78.0 as its base; the code was read again.
  - **VORHANDEN:** `EditHistory` (`src/core/edit_history.cpp`, 64 steps) for the master and the four layers of the deck that is shown, with a settle time of 0.35 seconds; Undo, Redo and `Ctrl+Shift+Z` in the Edit menu and as configurable shortcuts (`src/core/shortcuts.cpp`, thirteen actions, a file `shortcuts.json`); the drag of a clip from the library or from a cell onto a cell (copies the clip only); batch actions in the media manager (settings for all selected clips, move and copy of cells, replace a clip everywhere, merge duplicates), in the browser and in the chain generators; a separate undo of the shared session (`collab::Bridge`, 64 path based entries); the control registry (`src/control/control_targets.hpp`) that MIDI, OSC, DMX and the control interface use.
  - **TEILWEISE:** the history looked at the layers and the master of the deck in use only, a change of a group, an LFO, the deck settings or a deck name was not a step; a batch action was one step only when it happened inside one settle time, a large one that took several frames could become several steps; an undo wrote the whole old state back, so a value that someone else (a controller, a person in a shared session) changed after the step was lost; Undo and Redo had no rule for the focus except the text fields; Tap tempo worked in the timeline where `Space` plays.
  - **FEHLEND:** copy and paste of anything but a clip in a drag, a new order of the effects, a move of a cell with its settings, a copy of a layer, groups in the history, a message that says what an undo did and did not do, shortcut presets, a test that no control target can undo.
  - **NICHT VERIFIZIERT:** every use with a real controller during a show, a shared session of two computers with an edit that arrives during an undo, Windows with its stack of 1 MiB at run time, a clipboard between two computers.
- The prompt asks for local transactions of clips, layers, groups, effects and mappings, a limit on the history, a new order by drag, a clipboard, focus contexts for keyboard, MIDI, OSC and DMX, shortcut presets, live triggers that cannot be undone by accident, and the consideration of conflicts in a shared session. The acceptance asks for undo and redo of a batch, compatibility across a restart, conflicts of focus, parallel changes and that no media file is deleted.

### Function matrix (before and after)

| Function | Before (0.94.0) | After (0.96.0) | Code |
| --- | --- | --- | --- |
| Parts that a step holds | master, four layers | master, four layers, groups (of the composition and of every deck), LFOs, deck settings, deck names, decks in use, beats per bar | `PartKind` in `src/core/edit_history.hpp` |
| Undo with later changes | wrote the whole old state back | puts back a part only if it still has the value that the step left; a part changed later is kept and counted; a step with only such parts is dropped | `EditHistory::step` in `src/core/edit_history.cpp` |
| One step for a batch | only inside one settle time | `EditHistory::Transaction` around the action, nested ones join the outer one | `src/app/ui_media_manager.cpp`, `ui_browser.cpp`, `ui_generators.cpp`, `ui_deck.cpp`, `ui_panels.cpp`, `app.cpp` |
| Live triggers | the playing column was part of the state | the playing column is not recorded and never written back; the crossfader, the macros, the sound mixer and the tempo are not recorded | `capture` in `src/core/edit_history.cpp` |
| Bound | 64 steps | 64 steps and 16 MiB | `trim` |
| Restart | nothing saved | nothing saved, the project file holds no history (tested) | `tests/test_edit_history.cpp` |
| Message | none | toasts for Undone, Redone, nothing to undo or redo, and how many parts were kept | `reportHistory` in `src/app/app.cpp` |
| Clipboard | none | text `nyrexvj-clipboard` for a cell, an effect and a layer, with a limit of 1 MiB, a version and a check of every value | `src/core/edit_clipboard.cpp` |
| Order of the effects | none | drag of the slot or Move up and Move down, one step | `drawEffectRack` in `src/app/ui_panels.cpp` |
| Move of a cell with its settings | none | Shift while dropping a cell, one step | `drawDeck` in `src/app/ui_deck.cpp`, `media::applyCellMove` |
| Focus | text fields only | `shortcuts::Focus` (text field, waiting for a key, Clip Creator, node editor, timeline): Undo, Redo, Copy and Paste only in the main window, Tap not in the timeline | `shortcuts::available` in `src/core/shortcuts.cpp` |
| Shortcuts | thirteen actions | fifteen (Copy `Ctrl+C`, Paste `Ctrl+V`), old files keep working | `src/core/shortcuts.cpp` |
| Presets | none | Default and Left hand built in, own presets as files in `shortcut-presets` | `src/core/shortcuts.cpp`, `drawShortcutPresets` in `src/app/ui_interface.cpp` |
| Control targets | no undo or redo | no undo, redo, copy or paste (a test names the ids) | `tests/test_edit_history.cpp` |
| Mapping, preset and library edits | not in the history | **not in the history** (open question 1) | none |
| History over a restart | none | **not built** (open question 3) | none |

## Decision
1. **The history records parts.** A state is the master, the layers, the groups, the LFOs, the deck settings, the names and the decks of the composition. A step is the list of the parts that differ between two states, each with its old and its new value. Undo looks at every part of the step: if the part still has the value that the step left, the old value goes back; if it already has the old value, it counts as done; any other value means that someone changed it later and it is kept. The result says how many parts were put back and how many were kept. A step in which no part could be put back is dropped, so the next Undo does something. This is what a person in a shared session expects: my undo takes back my change and not yours.
2. **A batch is a transaction.** `EditHistory::Transaction` ends all steps of the action in one. A paste, a move or copy of cells, the settings for many clips, replace a clip everywhere, use the marked clip everywhere, merge duplicates, apply an effect chain and a new order of the effects use it. A nested transaction joins the outer one, a change that comes from the outside (a shared session, a loaded project) is not part of it.
3. **Live use is never undone.** The playing column of every layer is recorded as unset and kept as it is when a step is put back, so Undo cannot start or stop a clip. The crossfader, the macros, the sound mixer and the tempo are not part of the state. Loading a project or a preset is one step as before.
4. **The clipboard is text.** `{"nyrexvj-clipboard":1,"kind":"cell"|"effect"|"layer", ...}` in the clipboard of the system, so it works between two projects, two programs and two computers and can be read by a person. It holds clip names, not files. A cell with a clip that is not in the library stays empty and is counted, a single cell with such a clip is refused, an unknown effect is refused, the library never grows, a newer version, a text above 1 MiB and a text without the mark are refused, and every value goes through the readers that clamp it. The check for the mark is a cheap search so that the menu can ask every half second without parsing.
5. **The order of the effects is a drag and a menu.** The slot moves, the effects between move by one place. The feedback of the effects is not reset by the move (the buffers belong to the slot; this is a known effect, open question 4).
6. **Focus rules are a function.** `shortcuts::available(action, focus)` says whether an action works for a focus; the program asks it before it acts. Undo, Redo, Copy and Paste (`actsOnProject`) are off while a text field is active, while the program waits for a new shortcut and while the Clip Creator, the node editor or the timeline has the focus, because they have their own undo. Tap tempo is off in the timeline, where `Space` plays.
7. **Presets are files.** Default is the factory set, Left hand moves the actions of the right half of the keyboard to the left. Own presets are `shortcut-presets/<name>.json` in the format of `shortcuts.json`, with a name of up to 40 bytes without path characters, control characters, reserved device names of Windows and the names of the built in sets, at most 64. Applying a preset replaces the used shortcuts as one action, a damaged or newer file changes nothing, and deleting a preset removes only its file.
8. **Control targets stay without these actions.** MIDI, OSC, DMX and the control interface cannot reach Undo, Redo, Copy or Paste. A test walks the ids of all targets for the words. A controller that sends a value while an undo runs is handled by rule 1.

## Alternatives considered
- **A history of the whole project file.** Simple and complete, but it keeps the library and every mapping in every step (the composition alone is 147 KB), puts back the changes of others and the playing column, and would be larger than the bound of 16 MiB for a long session. Rejected.
- **One undo for the editor and the shared session.** `collab::Bridge` has a path based undo with its own rules for rights. Two histories that disagree are worse than two that are named. The editor history now keeps changes of others, the difference is written in COLLAB.md. Not merged (open question 2).
- **Write the old state back and tell the person afterwards.** What the first version did. It loses a value of a controller that moved after the step.
- **A binary clipboard format of the program.** It would not be readable, would not travel through a text field and could not be checked for a mark without a parse. Text costs a little size.
- **Paste a cell with a missing clip as a name only.** A cell would point at nothing and the library would have to learn a clip that has no file. Rejected: the library never grows by a paste.
- **Shortcut presets in the settings file.** One file for everything is easy to damage and cannot be copied to a friend. One file per preset can.
- **Undo for mapping edits now.** The mapping editor has its own data and its own apply. Putting it into the history needs the decision whether a profile loaded from a file is a step. Not done.

## Measured
All values come from one shared Linux container with two processor cores, software OpenGL (Mesa llvmpipe 4.5), a virtual screen and no graphics card. They say nothing about a graphics card, a controller or Windows.

| What | Result |
| --- | --- |
| `nvj_edit_history_tests` | 1737 checks, 0 failed, also with `ulimit -s 1024` (the stack of Windows): parts, batches, nested and blocked transactions, kept later changes, dropped steps, remote changes, live triggers, controls that are not recorded, the bounds, no change of the library, the restart, decks, loading a project, and the ids of all control targets |
| `nvj_edit_clipboard_tests` | 65 checks, 0 failed |
| `nvj_interface_tests` | 727 checks, 0 failed: Copy and Paste, the focus rules, the two built in presets, the names of presets, saving, listing, loading, deleting, the limit of 64 and an old shortcut file |
| Cost of a step with 16 decks and 64 steps | 0.051 ms to record, 0.042 ms to undo, 466 304 bytes for 64 steps (the bound is 16 MiB) |
| Translations | `scripts/check_i18n.py`: all 4618 keys are covered in the seven languages |
| `ctest` | 99 of 99 passed with a stack of 1 MiB |

## Not tested
- Every use with a real controller or a real OSC app during a show, a shared session of two computers with an edit that arrives during an undo (the rule is tested with a simulated change from outside, not with the network), Windows at run time, a clipboard between two computers.
- The drag of a slot, the menus, the toasts and the preset page by a person with the mouse: the interface self test drives the shortcut page, the other new controls are covered by the unit tests of what they call, not by clicks.
- A frame time with the history under load on a real graphics card (the history runs on the thread of the interface and costs 0.05 ms a step on the software renderer, so a gain or a loss for the render thread is not expected, but it was not measured there).

## Consequences
- Positive: one Ctrl+Z takes back a whole action, an undo no longer overwrites what a controller or another person did after it, groups and LFOs are in the history, live triggers are safe by construction, a cell, a layer and an effect can be copied and moved, and shortcuts can be saved and shared as files.
- Negative: an undo can do less than the person expects (it keeps what changed later and says so), the history is still lost when the program closes, mapping and library edits are not in it, and moving an effect keeps the feedback buffer of the slot.
- Neutral: no library was added, the project file and the settings of older versions load as before (the history is not written), `shortcuts.json` keeps its format, and the interface of the control targets does not change.

## Open questions
1. **Mappings, presets and the library.** Should a change of a MIDI, OSC or DMX mapping, a preset or a library entry be a step, and is loading a profile from a file one step? They are different data with their own apply paths.
2. **Two histories.** Should the editor history and the history of the shared session become one, and who may undo what the other person did (a right of the host)?
3. **A history over a restart.** Should the last steps be written next to the project so that a crash does not lose them? That would put user data in a second file and needs a rule for a project that was changed outside.
4. **Moving an effect and its feedback buffer.** Should a new order reset the feedback of the moved slots, or keep the picture that each slot holds?
5. **Fields inside a layer.** Should a step say which field of a layer it changed, so that two people can change two fields of the same layer without one being kept back? Today the part is the whole layer.
6. **A clipboard between versions.** Should the format version be raised for every new field of a layer, or should unknown fields be kept?
7. **Left hand.** Is the set of keys right for people with a left handed keyboard layout (QWERTZ, AZERTY and the keys `,` and `E`), or should the program offer one set per layout?
