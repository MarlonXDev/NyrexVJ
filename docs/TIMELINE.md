# Show timeline

The show timeline is an optional window that plays a prepared show along a time line. It is **off by default**. It has tracks with blocks (clips, sounds, effects and columns), keyframe lanes for sliders and switches, and the cue list on the same ruler. It does not add a second clock, a second cue engine or a second way to move a control. The decisions are in [ADR 0031](adr/0031-show-timeline.md).

## What it is for

- Play clips, sounds, effects and columns at fixed times, like in a video editor.
- Fade a layer or the master level over a song without touching a slider.
- Run a prepared show against a timecode (LTC or MTC) or against its own play button.
- See the cues of the cue list ([SYNC.md](SYNC.md)) next to the movements they belong to, and move them with the mouse.
- Write the same show into a video file ([OFFLINE.md](OFFLINE.md)).

## Turning it on

- Menu **Timeline, Run the timeline** (or the tick **Run the timeline** in the window). Until it is on, nothing is written and no cue is fired by the timeline. You can still open the window and prepare everything.
- Menu **Timeline, Show timeline window** opens the window. The start option `--timeline` opens it at start (a test and screenshot option, see INTERFACES.md).
- Menu **Timeline** also has Play or Pause, Stop and Release hand moves.

Settings that belong to the timeline are in the **Settings** window of the toolbar and in `settings.json` (`timelineEnabled`, `timelineSource`, `timelineLost`, `timelineOverride`).

## The window

1. **Toolbar, first row.** Run the timeline, to the start, Play or Pause, Stop, to the end of the last block, the position as minutes, seconds and milliseconds, the state (Stopped, Playing, Paused, Following the timecode, Waiting for timecode, Timecode lost with the chosen behaviour), the length of the show with quick values and **Fit to the blocks**.
2. **Toolbar, second row.** Zoom, Fit, Snap, the grid with its tempo, Follow (the view scrolls with the playhead), Split, Add track, Add lane, Add cue, Loop, Library, Inspector, Settings, Undo and Redo.
3. **Library** (left). Clips, Sound, Effects and Columns. Drag an entry onto a track, or double click it to add it at the playhead.
4. **Ruler.** Click or drag to move the playhead. **Shift and drag** marks the loop region. A right click sets the loop start or end, clears the loop, moves the playhead, ends the show there, chooses the grid and sets its first beat.
5. **Cue row.** One diamond per cue of the cue list. Drag a diamond to move the cue, double click an empty place or right click it for Add cue here (a picker asks what the cue does), right click a diamond for Fire this cue now and Delete cue.
6. **Tracks.** One row per track with its blocks, see below.
7. **Lanes.** One row per automated control. On the left: a tick that mutes the lane, the name of the control, a status (Following, Muted, Moved by hand, Waiting, Not available) and an x that removes the lane. On the right: the curve with one handle per keyframe. A square is a hold, a circle is smooth, a diamond is linear.
8. **Inspector** (right). The values of the selected block, keyframe or cue. With nothing selected it shows the chosen track and lists the keys.
9. **Scroll bar and counters.** The counters (Cues fired, Cues skipped, Jumps, Source changes, Hand moves, Writes) are hidden until Show counters is ticked in Settings.

### Mouse and keys

| Action | Result |
| --- | --- |
| Drag a block | Moves it, also onto another track of the same kind. All selected blocks move together |
| Drag the left or right edge of a block | Changes its length. At the left edge the content stays where it is, so the clip start moves along |
| Drag the white handle at the upper left or right of a block | Fades the block in or out |
| Double click on an empty place of a track | Adds a block there |
| Double click or right click on a block | Name, colour, split, duplicate, copy, delete |
| Shift or Ctrl and click, or a frame drawn on an empty place | Selects several blocks |
| Double click on a lane | Adds a keyframe at that time and value |
| Drag a keyframe | Moves time and value. **Shift** keeps the value, **Ctrl** keeps the time |
| Right click a keyframe | Linear, Smooth, Hold, Delete keyframe |
| Right click a lane | Add keyframe here, or Add keyframe at the playhead (takes the value the control has now) |
| Right click an empty place on the cue row | Add cue here |
| Wheel | Scrolls in time. With **Ctrl** it zooms around the pointer, with **Shift** it scrolls the rows |
| Middle or right button drag | Moves the view |
| Space, Home, Delete, Ctrl+Z, Ctrl+Y and more | Only while the window has focus. The inspector lists them, and they can be changed in Settings, Shortcuts |

## Tracks and blocks

| Track | Block | What it does |
| --- | --- | --- |
| Clip track | A clip of the library | Plays the clip on the layer of the track. The clip does not need a cell |
| Sound track | A sound file | The same for sound (`Clip sound` has to be on in Settings, Audio) |
| Effect track | An effect | Puts the effect on the layer of the track or on the master |
| Column track | A column number | Starts the column of the active deck |

**Limits:** 16 tracks, 512 blocks per track, blocks of at least 0.05 s, the name of the source up to 240 bytes. Blocks of one track do not overlap.

### How a block follows the position

The rules are in `src/core/timeline_follow.*` and are the same live and in the offline render.

- **Content time.** A clip block shows the clip at `clip start + (position - start of the block)`. **Clip start** is a field of the inspector and is stored as `offset` in timeline seconds. The clip then runs with its own speed and the speed of the layer, so the clip clock is the content time times that rate. Trim and split keep the content in place.
- **Playing.** The clip clock grows with the position. It is never written again while the position only grows by up to 0.5 s between two frames, so there is no seek in normal play.
- **Jumps.** Scrubbing, a seek, the loop, or a timecode that jumps by more than 0.5 s or backwards moves the clip to the content time. There are at most 12 such moves a second for one layer. The last one is always carried out, so the picture at the end of a scrub is exact.
- **Timecode jitter.** A timecode that steps back by up to 0.15 s holds the clip for that moment instead of seeking.
- **Pause.** When the position stands still, the clip stands still and its sound is silent. Playing goes on from there.
- **Loops.** A clip that is shorter than its block repeats as in a cell.
- **Two tracks on one layer.** The block that started last is shown. At the same start the lower track wins.
- **Fades.** The fade of a clip block goes through the opacity of the clip on its layer, the fade of a sound block through its volume, the fade of an effect block through the opacity of the effect.
- **Preparing.** Three seconds before a clip block starts, its video is opened and moved to its first picture.

**Column blocks** press the column for you. While the block lasts, the clips that it started follow the position like the clip of a clip block, beginning at the clip start of the block: a jump moves them and a pause holds them. The autopilot of their layers keeps working, and a clip that it starts next runs on its own. After the end of the block the clips run on as ordinary clips of the deck.

**Cues** press their clip or column once. When the position is a part of a frame past the cue, the clip begins that much later in its content. After that it runs on its own.

**Your hand wins.** If you start another clip on a layer that a block plays on, your clip stays until the next block of that layer starts. A jump back gives a layer back to a block only when another block, a column or a cue of the timeline had taken it, not when you did. Nothing starts on a locked layer.

**Another deck or another show.** When the deck is switched or a show is loaded while blocks run, clip, sound and effect blocks go on on the layers of the new deck, and nothing of them stays in the old one. A column block is not started again, it only presses its column at its start.

**Effect blocks** use the first free places of the effect chain. Several effect tracks on the same layer always use them in the order of the tracks. Effects that you placed yourself stay where they are.

When a block starts, the lanes write their values once more, because a new clip or effect begins with its own values.

**One video, one decoder.** The same video in two blocks that run at the same time on two layers shares one decoder ([MEDIA.md](MEDIA.md)). At different positions the live picture of both stutters. Use a copy of the file for the second block, for example to fade a video over into another part of itself. The offline render waits for every frame and is right in both cases.

## Grid

**Snap** (key N) lets blocks, keyframes, cues, the loop region, fades and new entries snap to the grid, the playhead, the ends of other blocks and the cues. **Alt** does the opposite while you drag.

The grid next to it is either **Seconds**, or **Bars**, **Beats**, **1/2 beat** or **1/4 beat** of a tempo that you choose (20 to 400 BPM). With a musical grid the ruler counts bars, for example `5` for the start of bar 5 and `5.3` for its third beat, and the lines go through all rows. When the view is zoomed out so far that the lines would touch, the grid uses beats, bars or several bars, and blocks snap to the lines that you see.

**Beats per bar** (1 to 16), the time of the **First beat** and **Use the current tempo** are in the settings of the timeline. A right click on the ruler and **First beat here** sets the first beat too.

The tempo of the grid only helps with placing. It does not follow the beat clock, and changing it moves nothing. Times are rounded to milliseconds and always computed from the grid, so there is no drift over a long show. The grid belongs to the timeline (`grid` in `timeline.json`) and to its undo history.

## Lanes

A lane has one control as its target, any control id of the Control page that has a value: layer opacity, master level, position, rotation and scale of layers, clips, groups and the master, effect parameters, the controls of a shader clip, macros, the colour controls and so on, and toggles such as blackout. Rules:

- **One lane per control.** A second lane for the same control is refused with a message.
- **Triggers are cues, not lanes.** Clips, columns, decks and presets are triggers; a trigger has no value to follow. Put them on the cue lane.
- **`master/bpm` cannot be a lane**, because the tempo is set by the beat clock and its sources.
- **Toggles** switch at the keyframe whatever shape it has (on at 0.5 or more).
- **Limits:** 32 lanes, 2048 keyframes per lane, 16,384 keyframes in all, times from 0 to 86,400 s (24 hours), a target name up to 128 characters.
- **The playing clip.** A lane on a control of the playing clip (`layer/N/clip-transform/...`, `layer/N/source/...`) writes to whatever clip plays on that layer. When another clip starts there, the lane writes to it at once and does not treat its different value as a hand move.
- **Shapes:** *Hold* keeps the value until the next keyframe, *Linear* goes straight, *Smooth* eases in and out. The shape belongs to the keyframe it starts at and applies up to the next one.

The timeline writes through the same function as OSC, MIDI, the cue list and the web interface (`ControlSystem::fireTarget`), and reads the value back through the same router. It has no private way to a slider.

## Time and position

The position comes from one of two places and never from both:

- **A timecode** (LTC or MTC from Settings, Sync): the position is the timecode time. The play and stop buttons are ignored while a timecode is present.
- **Its own transport:** play, pause, stop and seek. The position runs on the beat clock's time and stops when the program is paused. There is no second clock.

**Position source** (Settings of the window): *Automatic* follows a timecode when there is one and uses the transport otherwise, *Timecode only* waits for a timecode, *Own transport only* ignores a timecode.

**When the timecode is lost:** *Hold the position* (default) keeps the position where it was and waits, *Keep running on its own transport* carries on from there. When a timecode comes back, the position jumps to it.

A change of more than 0.5 s between two frames, backwards or forwards, is a **jump** (a seek, a loop wrap, a timecode jump). Cues between the old and new position are **not** fired and are counted as skipped, so jumping around the timeline does not fire a burst of cues. Lanes do not skip; they take the value of the new position at once (they "chase").

**Loop.** The loop region (at least 0.05 s long) repeats on the timeline's own transport. A timecode is never looped. Cues inside the region fire on every pass.

**Start rule.** A cue exactly at the position where the play button starts fires once on play. After a stop or a seek the cues at the start position are armed again.

## Cues on the timeline

The cue lane shows and edits the normal cue list (`cues.json`, SYNC.md). There is no second list and no second engine:

- While a timecode runs, the cue runner of the sync system fires the cues, as before.
- While the timeline's own transport runs, the timeline fires them.
- Never both for the same moment. Cues need **Cues** to be on in Settings, Sync; the window says so when it is off.

## Hand moves

If you move a controlled slider yourself while the timeline plays, the timeline notices (the value read back differs from what it wrote by more than 0.004) and lets go of that lane, which shows **Moved by hand**. *When I move it by hand* chooses how long your move wins:

- **Until the next keyframe segment** (default): the lane takes over again when the playhead enters another segment, or after a seek.
- **Until I release it:** the lane stays yours until you press *Release* on the lane or *Release hand moves* in the toolbar or the menu.

## Undo and redo

Edits of tracks, blocks, lanes, keyframes, the grid and cues are one history of 64 steps (8 MiB at most), with its own Undo and Redo buttons. Two honest notes:

- A timeline undo restores the cue list as it was at that step. Cue edits made in the table in Settings, Sync are not steps of this history, but a timeline undo can step back over them.
- Values that the timeline writes into layers and effects are ordinary changes of the composition. From reading the code (not tested), the composition's own undo history can record them as steps once they settle.

## Files and safety

- Tracks, blocks, lanes, the grid and the loop are saved in **`timeline.json`** in the data folder, not in presets and not in `cues.json`. Saving waits 0.5 s after the last change, writes `timeline.json.tmp` in the background, flushes it to the disk and renames it, so a crash or a power cut leaves the old file whole. A save that fails (disk full, file held by another program) is tried again every 5 s. The program also saves when it closes.
- A file that cannot be read is copied to `timeline.json.damaged`, the log says so, and the timeline starts empty. Nothing else changes.
- Reading is strict and bounded: at most 4 MiB, nesting up to 16 levels, 32 lanes, 2048 and 16,384 keyframes, times from 0 to 86,400 s, values clamped to 0 to 1, a second lane for the same target and entries of the wrong type are skipped. A file without a `lanes` array is refused. A lane whose target is not a control of this program (for example from a newer version) is kept and shows *Not available*; nothing is written for it.
- Presets do not carry the timeline. Loading a look does not change lanes.

## Cost

With the timeline off the cost per frame is one check of a flag. With the largest allowed timeline (32 lanes of 512 keyframes each, 64 cues, playing) the update of the model and the runner took 5.6 to 6.2 µs per frame on the build machine, with a fake host in `nvj_timeline_tests`. The cost of the real reads and writes through the control system was not measured separately.

## What is not built

These are **Proposed** and wait for the maintainer (see ADR 0031):

- Control ids for the timeline itself (play, pause, stop, seek by OSC, MIDI or the web interface), and REST endpoints for lanes.
- Named show files, export and import of a timeline.
- Recording hand moves into lanes.
- Keyframes and blocks that keep their beat when the tempo changes. The grid only places them.
- Starting the last column before the position after a jump into a gap between two column blocks.
- Event logic (conditions, "when this then that"); that is a separate task.

## What was not tested

- Any real graphics card: every run used the Mesa software renderer.
- Windows at run time. The CI builds it and runs the unit tests; the window, the keys and the files were not tried there.
- Real LTC or MTC sources, DAWs, timecode generators, VRChat, projectors, and long videos in common codecs while the playhead is dragged (M-TL-1 and M-TL-5 in [TESTING.md](TESTING.md)).
- A show of hours with the timeline running.
- The window is driven with scripted input on a software renderer in `--interface-uitest`, not by hand on a real screen.

## Files

- `src/core/show_timeline.*` the model, evaluation, edits, JSON, runner and history.
- `src/core/timeline_follow.*` the rules of how a block follows the position, `src/core/timeline_grid.*` the grid.
- `src/control/timeline_system.*` ties the runner to the sync system, the beat clock and the control system, and saves the file.
- `src/app/timeline_blocks.*` starts, moves and ends clips, effects and columns for the blocks, live and offline. `src/render/engine_timeline.cpp` is the part of the engine that lets a layer clock follow a block.
- `src/app/ui_timeline.cpp`, `timeline_view.hpp` the window.
- Tests: `tests/test_timeline.cpp` (`nvj_timeline_tests`), `tests/test_timeline_follow.cpp` (`nvj_timeline_follow_tests`), and the show part of `--offline-selftest`, which plays a show with all kinds of blocks live and offline and compares the pictures.

## Event automation (0.72.0)

Rules from the event graph ([ADR 0066](adr/0066-event-graph-visual-scripting-on-control-targets.md)) write the same controls as the lanes. The order is: a hand move wins, then the timeline, then the rules. A rule skips a control while an unmuted lane of the timeline holds it (the timeline is on and engaged, which stays true after Stop until the timeline is turned off) and skips a control that was moved by hand after the rule wrote it, until Give controls back. Writes of the timeline are marked as such, so an Event node can watch controls From the timeline, and the rules never see what they wrote themselves. A jump of the timecode (a step back of more than a millisecond or forward of more than half a second) empties the delays of the rules and fires their Seek events.

Since 0.137.0 a rule can also start at a time of day, every few minutes, when the sound is silent or back, when the stream or the recording starts, stops or fails, when a live source on air drops out or is back, and when another DJ of the line-up starts. The time of day does not jump: a clock that is set or a computer that slept for more than two minutes fires nothing. The simple rules at the top of the window are an Event with one Action behind it. A rule without a chosen control does nothing and does not stop the others ([EVENT_NIGHT.md](EVENT_NIGHT.md)).

### Canvas and comments (0.90.0)

The Event automation window has a List view and a Canvas view of the same graph ([ADR 0084](adr/0084-node-workflow-groups-comments-transition-graphs-and-shared-canvas.md)). The canvas draws the nodes with their connections and the checks of the graph (`eventGraphIssues`: errors in red, warnings in yellow, on the node that causes them), adds comments (up to 32, 200 bytes each), and offers search in the add menu, a box selection, copy, cut, paste, duplicate, **Arrange the nodes**, **Show everything**, and undo and redo with 64 steps. A change of only the places of the nodes or of the comments goes through `EventRunner::applyLayout` and never restarts a running graph or clears its state; a change of the logic (`eventGraphLogicEqual` is false) restarts it as before. Groups are not available in the event graph.

## DJ show automation (0.76.0)

The DJ show ([ADR 0070](adr/0070-dj-show-automation-on-existing-clock-cues-and-events.md)) writes controls through the same layer as the lanes and the event rules, with the origin Timeline. Nothing in the timeline changes: it does not listen to the show and the show does not read lanes. If a lane and a cue write the same control in one frame, the later write wins, and the order in a frame is the timeline, then the event rules, then the show. A control moved by hand is left alone by the show until it is given back. A PC that follows another PC in the network sync holds the show, the same as it holds the timeline and the rules.
