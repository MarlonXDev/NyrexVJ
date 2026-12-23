# Saved files, their versions, and what happens with a newer or a damaged one

This page lists every file that NyrexVJ writes to its data folder and keeps for the next start, the number that says which shape it has, and what the program does when it meets a file that a newer release wrote or that is damaged. It was written for 0.109.0 ([ADR 0126](adr/0126-format-table-atomic-writes-newer-file-copies-undo-table-and-rollback-over-real-files.md)) from the code, and each row is checked by a test named in the last column.

The rules are the same everywhere:

1. **A file is replaced as a whole.** The text is written to a temporary file next to the target and then renamed over it, so a program that stops in the middle leaves the old file complete and at most a temporary file behind. Where the rename cannot replace the file (Windows, when another program holds it open), the old file is moved aside as `<file>.old`, the new one is renamed in, and the old one comes back when that fails. Nothing is removed before the new text is on the disk. Power loss is not covered: the program does not call a flush to the disk (see the open decisions of the ADR).
2. **A file of a newer release is not used where it cannot be read safely, and it is not written over without a copy.** The copy has the ending `.newer` (`.from-<release>` for `settings.json`). The log says which file was kept.
3. **A damaged file is set aside, not overwritten.** The ending is `.damaged`, `.bad` or `.broken.json` as the table says, so the text is still there to repair by hand.
4. **Old files keep loading.** A key that an older release did not write gets its default; a key that this release does not know is ignored. The fixture files under `tests/data/compat` are frozen examples of the shapes ([README](../tests/data/compat/README.md)).

## The files

| Format | File | Version field (now) | A newer file | A damaged file | How it is written | Fixtures and tests |
| --- | --- | --- | --- | --- | --- | --- |
| Settings | `settings.json` | `savedBy`, the release that wrote it (text, no number) | loaded; copied once to `settings.json.from-<release>`, the start notes say so; what this release does not know is lost at the next save, the copy keeps it | copied to `settings.json.bad`, defaults are used, a start note says so | atomic; when the replace fails the file is written in place, and at 0.109.0 the previous file is first copied to `settings.json.bak` | `settings_v0.50.0` to `settings_v0.102.0` (eight files) and `settings_older`; `nvj_compat_tests`, `nvj_atomic_write_tests` |
| Preset (user presets, the session file `autosave.json` and the rotating autosaves in `recovery/`) | `presets/<name>.json`, `autosave.json`, `recovery/autosave-*.json` | `format` 2 | refused with "This preset was made with a newer version of NyrexVJ"; at 0.109.0 saving a preset over a newer file of the same name first keeps it as `<name>.json.newer`, and the session file as `autosave.json.newer` (once per data folder and run) | refused with an error text; the file is not touched | atomic since 0.109.0 (before, the preset files were written directly) | `composition_v0.50.0`, `composition_older_minimal`, `composition_audio_fx_v1`, `composition_audio_fx_newer`; `nvj_compat_tests`, `nvj_atomic_write_tests` |
| Composition (the content of a preset, a show package and an autosave) | the same JSON | `format` 2 | as the preset | as the preset | as the preset | `composition_v0.108.0.json`, written by the 0.108.0 code from a composition that sets every key (decks, groups, crossfader, audio, modulators); the test loads it, writes it again and checks that every key of the fixture is still there; `nvj_compat_formats_tests` |
| Cue list | `cues.json` | `version` 1 | not used, kept as `cues.json.damaged`; the log says "newer version" (before 0.109.0 it said "could not be read") | kept as `cues.json.damaged` | atomic since 0.109.0 (before, written directly) | `cues_v0.50.0`, `cues_older`; `nvj_compat_tests`, `nvj_atomic_write_tests` |
| Timeline | `timeline.json` | `version` 1 | not used, kept as `timeline.json.damaged`; the log says "newer version" | kept as `timeline.json.damaged` | temporary file and rename of its own | `timeline_v0.50.0`, `timeline_older`; `nvj_compat_tests` |
| Venue setup | `venues/<name>.json` | `version` 1 | refused; at 0.109.0 saving over a newer file of the same name first keeps it as `<name>.json.newer` | refused with an error text | atomic | `venue_v0.50.0`, `venue_newer`, `venue_no_version`; `nvj_compat_tests`, `nvj_atomic_write_tests` |
| Workspace (window layout) | `workspaces/<name>.ini` | `; format=1` in the first line | the entry counts as invalid; at 0.109.0 saving over it first keeps `<name>.ini.newer` | moved to `<name>.ini.bad` | atomic since 0.109.0 (the earlier "remove, then rename" is gone) | `workspace_v1.ini` (written by the program), `workspace_older.ini`; `nvj_compat_formats_tests`, `nvj_atomic_write_tests` |
| Shortcuts | `shortcuts.json` | `version` 1 | not used, the default shortcuts apply; the first change keeps the newer file as `shortcuts.json.bad` | kept as `shortcuts.json.bad`, defaults, a start note | atomic since 0.109.0 (the earlier "remove, then rename" is gone) | `shortcuts_v1.json` (written by the program), `shortcuts_older.json`; `nvj_compat_formats_tests`, `nvj_shortcut_key_tests` |
| Control mapping (MIDI, OSC, keys) | `controls.json` | `version` 1 | at 0.109.0 not used (before, the version was not read), kept as `controls.json.newer`, the log says so | at 0.109.0 a non-empty file that cannot be read is kept as `controls.json.damaged` | atomic since 0.109.0 (before, written directly) | `controls_v1.json` (written by the program), `controls_older.json`; `nvj_compat_formats_tests`, `nvj_atomic_write_tests` |
| Controller profile | `midi_profiles/<name>.json` | `version` 1 | refused; at 0.109.0 saving over a newer file of the same name first keeps `<name>.json.newer` | refused with an error text | temporary file and rename of its own | `midi-profile_v0.50.0`, `midi-profile_newer`; `nvj_compat_tests`, `nvj_atomic_write_tests` |
| Media index (tags, ratings) | `library_meta.json` | `version` 1 | not used, set aside as `library_meta.broken.json` like a damaged file (the tags start empty; the log says why) | set aside as `library_meta.broken.json` | temporary file and rename of its own | `library_v1.json` (written by the program); `nvj_compat_formats_tests` |
| Show package | `*.nyxshow` | `version` 1 in the header and in the manifest | refused with "The package was made by a newer version of NyrexVJ" | refused with an error text | temporary file `*.nyxshow-part`, finished and renamed only after the last entry | `show_v1.nyxshow` (written by the program); `nvj_compat_formats_tests`, `nvj_show_tests` |
| Saved cell | `saved_cells/<name>.nyxcell` | the clipboard header of a cell (the same JSON as Copy cell) | refused with an error text | refused with an error text | temporary file and rename | `nvj_transport_tests` |
| Saved column | `saved_columns/<name>.nyxcolumn` | `format` `nyrexvj-column`, `version` 1 | refused with "newer" | refused with an error text | temporary file and rename | `nvj_transport_tests` |
| Line-up | `lineups/<name>.nyxlineup` | `format` `nyrexvj-lineup`, `version` 1 | refused with an error text | refused with an error text | temporary file and rename | `nvj_lineup_tests` |

Since 0.131.0 a show package can hold the kinds `controls` (`controls.json`) and `keys` (`keys.json`) when Pack my controls is ticked; older releases ignore these kinds and count them. The kinds `frame`, `wipe`, `graph`, `nodepicture`, `lut`, `text`, `particles`, `cliplist`, `font` and `subtitles` came with 0.137.0 in the same way ([SHOWS.md](SHOWS.md)). The folder `subtitles/` is only read (SubRip `.srt` files for the text token `{subtitle name.srt}`), and Make a QR code writes `QR <text>.png` into the media folder like any other picture. Community packages (`.nyxpack`) share the header and the refusal with the show package. `stream_secrets.json` (ADR 0116) is set aside as `stream_secrets.json.bad` when it cannot be used. Plug-in configuration files go through the same atomic write.

**Not a file of the program's own:** the Resolume composition that ResoPort reads (`.avc`) is read only and never written; its adapters are in [RESOPORT.md](RESOPORT.md).

### What "migration" means here

No format has a step that rewrites an old file into a new shape on load. A new key is added with a default, so an older file loads as it is and is written in the new shape the next time it is saved. A change that an older release cannot read would need a version bump and a test per version; none was made. The table's last column names the fixture of each shape that exists, and the tests check three things for each: the fixture loads, the writer of this release writes every key of the fixture back (the fixture is a subset of what the writer produces), and a file with a higher version is not used.

## What Undo covers

Edit, Undo and Redo work on the composition, in parts (a master, a layer, a group, an LFO, the deck settings, a deck name, a deck in use, the beats per bar, the looks). `tests/test_edit_history.cpp` has one entry for each of the actions below: the action is made, the test checks that it is one step (or none), that Undo brings the composition back field by field, and that Redo brings it forward again. A guard test fails when the composition file gets a new top-level section that the table does not know.

| An action | Is it a step? |
| --- | --- |
| Master: level, mix, colour grade, transform, audio modulation, an effect (chosen, switched off, its parameters) | yes |
| Layer: opacity, blend mode, bypass, solo, mix, transition type and time, bus, group, colours, speed, scale, transform, colour grade, audio modulation, camera, world, autopilot | yes |
| Layer effects: choose, remove, parameter, opacity, blend mode, audio reaction, transform | yes |
| Cells: place a clip, remove a clip, the label, the playback range and speed, the trigger mode, the follow action, the clip transform | yes |
| Group: opacity, blend mode, bypass, bus, transform, effects | yes |
| LFO: shape, rate, phase | yes |
| Deck settings: transition type, seconds, in beats, automatic cycle, custom transition; deck name; a deck taken into use; the contents of a stored deck (layers, master, groups); beats per bar | yes |
| Looks: store, overwrite, rename, colour, order, time, what a look changes, delete; a look recalled by hand, MIDI, OSC or the keyboard (one step for the whole change, however long it runs); a move of the blend fader | yes |
| A look recalled by the timeline, a cue, the DJ show or the event automation | no |
| Paste of a layer, a cell or an effect; Replace a clip everywhere; the media manager actions that change cells | yes, one step for the whole action |
| Loading a project, a preset, a look, the factory bank or a show; ResoPort Replace and Merge | yes, one step; at 0.109.0 an edit that was still pending is closed as its own step first |
| Project name, tempo and picture size | not for a normal load; a step only through the ResoPort import (Replace), which brings all three back with the rest |
| The live trigger of a column | no |
| Crossfader position, curve, "neutral below" | no |
| Macro values and the set-up of a macro knob | no |
| Clip sound effects: every effect value, switch and Bypass of group 1, group 2 and the master, set by hand, MIDI, OSC, the Dashboard or the web interface (one step per value; at 0.111.0) | yes, but not when the Show timeline, a cue, the DJ show or the event graph writes it (see [CLIP_AUDIO.md](CLIP_AUDIO.md)) |
| Clip sound strips (level, mute, solo, EQ, filter), the limiter and the ceiling | no |
| Tempo (tap, nudge, typed), the project name, the picture size | no |
| Autopilot seed | no |
| Changes of settings, mappings, presets, the media library | no (KI-34) |

How steps are grouped:

- A change becomes a step after 0.35 s without another change, and never while a mouse button is held or a control is active. A drag is one step.
- Changes within 0.35 s of each other, in different parts, are one step.
- A batch (paste, replace everywhere, import) is one step however many parts it touches.
- A value that an animation, the Show timeline, a cue, the DJ show, the event graph, a knob or another computer writes is not a step and joins none (since 0.137.0). `EditHistory::beginAutomation` and `endAutomation` compare the values that can be automated before and after these writers run, once per frame. The new values go into the baseline and into the steps that touch the same value, so Undo and Redo still find the state they expect, and Redo stays. Undo of another change of the same layer keeps the animated value.
- Moving layers or columns also records their order, so the targets that followed the move go back with Undo.
- Undo first closes an edit that is still pending, so the pending edit is the first thing undone.
- A new edit empties Redo. At most 64 steps and 16 MiB are kept; the oldest goes first.
- A part that was changed after the step is kept and counted (the message says how many); Undo and Redo never touch a media file or a library entry.
- Switching a deck is not a step and the active deck is not undone; taking an unused deck into use is (and Undo marks the active deck as used again). Edits made on a deck belong to that deck's stored layers, so Undo does not move a change from one deck to another. A layer with Keep when switching decks belongs to the deck it came from, so its changes are recorded there.
- The history is not saved. Closing the program or loading a project does not empty it: Undo after a load goes back to the earlier project's decks and layers (not its name, tempo and size, unless the load was a ResoPort Replace). Keeping the history over a restart is an open decision in the ADR and was not built.

## Layers that stay when the deck changes

A layer with Keep when switching decks plays on after a deck switch. Since 0.137.0 the layer that the new deck has at this place is not overwritten: `keptHome` in the composition remembers the deck the live layer belongs to, and going back or switching the setting off and changing the deck brings both layers back to their place. In the file this is the optional list `kept` in `decks` with `layer` and `home`; older versions ignore it and see the layers of the live picture in the active deck.

## Presets that were deleted

Delete moves a preset to `presets/trash/` instead of removing it. A name that is taken there gets a number. The 200 newest files are kept. Trash below My presets lists them and brings one back; a preset with the same name is not overwritten.

## What a ResoPort import does when it fails

The import has three parts: the media are copied (with a rollback of every file this run created), then the backup preset is written, then the composition is built and applied. Nothing in the open composition changes before the last part, which runs only when the first two have succeeded. `nvj_resoport_rollback_tests` runs this over the two real Resolume files in `tests/data/resoport` (a copy of each file next to stand-in media files) with a stopped, cancelled and throwing importer at the first, the middle and the last file, with too little space, with a blocked backup, with a file that cannot be removed again, and with a merge that finds no free deck. After each failure the SHA-256 of the composition, the fields of the composition, the media folder, the preset folder and the history are the same as before, and a second run without the fault succeeds and gives the same composition every time. No real Resolume show composition was used (KI-37).

## Feedback and history pictures

A feedback picture belongs to the effect that made it. When the effect in a slot changes, moves to another slot or another layer, or the deck changes, the picture is released and the effect starts with an empty one; a slot whose effect did not change keeps its picture. The delay history of the outputs is allocated again whenever the longest delay, the picture size or the picture format changes, and an output never shows a picture from before that change. `--shader-selftest` and `--output-selftest` check these with pixels on the software renderer (see the ADR for the cases and the numbers).
