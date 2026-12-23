# Media manager

The media manager keeps the images, videos and audio files of a project in order: it shows which clips have lost their file, links them to a file again, finds files that are the same, collects the media of a project in one folder, reads extra media folders, and lets you move and change many clips at once. The decision, the alternatives and the numbers are in [ADR 0082](adr/0082-media-manager-relink-duplicates-and-batch-edit.md).

Nothing is ever deleted and nothing is ever moved. Every copy goes to a temporary file first and is renamed when it is complete, an existing file is never overwritten, and a job can be cancelled at any time. Everything that touches files runs on a worker thread, so the picture does not wait for a slow drive.

Open it with Timeline, Media manager.... A project that does not use it behaves as before.

## What there is

| Part | Where | What it does |
| --- | --- | --- |
| Missing clips | Media manager, Missing | lists the clips that have no file and every place that uses them |
| Link | Missing | link one clip to a file by its path, or search a folder and link the matches |
| Duplicates | Media manager, Duplicates | finds files with the same content and lets the cells use one clip |
| Collect | Media manager, Collect | copies the media of the project into one folder after a check |
| Extra folders | Media manager, Folders | up to 8 more folders (for example on another drive) that are read for clips |
| Cell selection | clip grid | Shift+click selects a rectangle, Ctrl+Shift+click adds or removes one cell |
| Copy, cut, paste, clear | below the clip grid, menu of a cell, keyboard | works on all selected cells, also into another deck |
| Move or copy | below the clip grid | moves or copies the selected cells with everything that belongs to them |
| Shared settings | below the clip grid | changes loop, speed, length in beats, trigger, start, quantize and column trigger of all selected cells |
| Library selection | Library | Ctrl+click and Shift+click select several clips to mark them as favorites or tag them |

## A clip without a file

A project stores the name of a clip (`Image: name`, `Video: name`, `Audio: name`), not the file. If the file is not in the media folder when the project is loaded, the clip is not dropped any more. It stays in the Library list as a placeholder, every cell that uses it keeps pointing at it with its loop, speed and transport settings, and the cell shows File missing. A project that is saved again still has the name and the cells.

The clip works again as soon as a file with that name is in the media folder or in an extra folder. This also happens while the program runs, because the program looks again every 10 seconds on a worker thread (the Check now button does it at once). Nothing has to be loaded again and no cell has to be set up again.

- A clip made of numbered pictures counts as there while its folder has pictures.
- A cell with a missing clip stays quiet when you trigger it. It does not stop the program and it does not show another clip.
- At most 256 clips without a file are kept. A name longer than 240 bytes is not kept as a placeholder.
- Show packages, the offline render check and the failover check count such a clip as missing.
- Presets that name a clip without a file load as before and list it as an unknown clip. The difference is that the name is kept.

## Linking a clip to a file

The Missing tab lists every clip without a file, the type, how often it is used and where (deck, layer and column).

**One clip.** Pick a clip in the list, choose the file with the button next to the field or paste its path, and press Link. The file is copied into the media folder under the name the clip expects (`<clip name><ending of the file>`). Quotes around a pasted path are removed. For a clip made of numbered pictures give the folder or one of its pictures; the whole folder is copied.

**A folder.** Type the path of a folder and press Search. NyrexVJ looks at the folder and all its subfolders (up to 6 levels, 20,000 entries and 8,192 files, no links followed) and offers a file for every missing clip whose name matches. The comparison ignores capital letters and works with accents and Japanese names. The matches are ticked, and Link selected links the ticked ones. If more than one file has the same name, the one closest to the top of the folder is offered and the list says that there are more.

- The copy never overwrites a file. If the media folder already has a file with that name (any letter case), the clip uses it.
- The ending of the file keeps its letters (`.PNG` stays `.PNG`).
- The original file stays where it was.
- A folder of numbered pictures is offered for a missing video clip with the name of the folder.
- Cancel stops the copy and leaves no half file in the media folder.

## Duplicates

Find duplicates compares the files of all clips that have a file. Files are compared by size first. Only files with the same size get a quick check of the first and last 64 KiB, and only the files that still match are read completely and compared by SHA-256. At most 1,024 files are compared in one run.

Every group lists its clips and how many cells use each one. Choose the clip to keep and press Use the marked clip everywhere: every cell in every deck that uses one of the other clips of the group switches to the marked clip, with its loop, speed and transport settings. It is one undo step. The files of the other clips stay on the disk, so nothing can be lost by a merge.

## Collect the media of a project

Collect copies the image, video and audio files that the project uses into one folder, for example to take them to another computer or to a USB drive.

1. Type the folder and press Check. Nothing is copied yet. The list shows for every clip whether it will be copied, is already there, is missing or is blocked, the size to copy and the free space of the drive (a reserve of 64 MiB is kept).
2. Press Copy files. A progress bar shows the copy and Cancel stops it. Files that were copied before the cancel stay in the folder.

A clip made of numbered pictures is one entry in the list and copied as a whole folder.

A file that is already in the folder with the same size and the same content is not copied again. A name that is taken by a different file is blocked, never overwritten. Models, scene packs and shaders are not part of it. Use a show package for those ([SHOWS.md](SHOWS.md)).

Collecting does not change the project. It still points at the same clips, so open the media folder of the other computer or copy the files into its media folder.

## Extra media folders

Folders lists extra folders (up to 8). Images, videos and audio files in them (up to 6 levels, 2,048 files in total) appear as clips in the Library and work like all others. They are only read. They are never changed and never copied unless you collect them. A clip from an extra folder is marked as external.

If a drive is unplugged while the program runs, the clips from it show File missing and play again when the drive is back. If the drive is not connected when the program starts, press Search the folders again once it is. The folders are saved in `settings.json` as `mediaFolders`, written only when the list is not empty, so the settings file stays the same for everyone who does not use it.

If two files have the same name, the file in the media folder wins over a file in an extra folder.

## Selecting cells

Shift+click on a cell selects the rectangle from the cell you clicked before to this one. Ctrl+Shift+click adds or removes a single cell. A normal click or Ctrl+click selects one cell again. Selected cells are drawn with a blue frame, and a bar below the clip grid shows what you can do.

**Move or copy.** Choose the layer and the column for the top left cell of the selection and press Move or Copy. Everything that belongs to a cell goes with it: the clip, its playback settings (loop, speed, In and Out point), its transport settings (trigger mode, start mode, quantize), its clip transform, effects, opacity, colour, name, note and attached sound. A clip that plays goes on playing when it moves inside its layer. The move is refused as a whole, and nothing changes, when the cells would not fit into the grid. The bar says how many cells are filled, how many clips in the target cells are replaced and whether a playing clip stops. The whole move is one undo step.

**Shared settings.** Tick the setting you want to change (loop mode, clip speed, clip length in beats, trigger mode, start mode, quantize, ignore column trigger), set the value and press Apply. Only the ticked settings are changed, empty cells are skipped, and values are limited to the usual ranges. If the selected cells have different values, the bar says Different values. The change is one undo step.

**Copy, cut, paste, clear.** Ctrl+C, Ctrl+X and Ctrl+V work on all selected cells while the clip grid has the focus, Delete clears them. Paste puts the block at the selected cell, which becomes its top left corner, also in another deck. Empty cells of the block change nothing. Locked cells are left out and counted. The clipboard holds text, so cells can also be pasted into a second NyrexVJ window; at most 8 MiB.

**Drag.** Dragging a cell onto an empty cell copies its clip. Dragging it onto a filled cell swaps both with everything that belongs to them. With Ctrl the clip is copied over the other one, with Shift the cell is moved with its settings. The hint next to the mouse says which one it is. A clip from the Library that is dropped with Alt replaces only the clip and keeps the settings of the cell.

Dropping a clip on the left edge of a filled cell, or Insert an empty cell here in its menu, pushes this cell and the filled cells behind it one column to the right (`media::pushCells`). Nothing changes when the last column is filled or a locked cell is in the way.

**Lock content.** The playing clip of a layer with Lock content cannot be cleared, replaced, swapped, pasted over or moved to another layer (`cellHeld`). It may move inside its layer and plays on.

**What follows a move.** When cells, columns or layers move, these go with them: the lock, the note, the name, the target of follow actions, the leading layer of the column autopilot, knobs and animations, lanes and tracks of the Show timeline, cues, the event graph and the cue lists of the DJ show. Undo brings them back. MIDI, OSC, DMX and keyboard assignments stay with the position on purpose, because the buttons on a controller do not move. A target that other decks also use at the old place is not changed by a move of a single cell.

## Selecting clips in the Library

Ctrl+click adds or removes a clip, Shift+click selects the range from the last clip. A bar under the Library offers Mark as favorite, Remove favorite and Add tag to all. A normal click selects one clip, a double click puts it into the selected cell. With One click is enough a single click does it. A clip that the project names but that never had a file in this run is not shown in the Library list, it is in the media manager.

## Limits

| What | Limit |
| --- | --- |
| Clips without a file kept in a project | 256 |
| Length of a clip name | 240 bytes |
| Length of a typed path | 1,024 bytes |
| Extra media folders | 8 |
| Folder search and extra folders | 6 levels, 20,000 entries, 8,192 files |
| Files from extra folders | 2,048 |
| Files compared for duplicates | 1,024 |
| Places listed for one clip | 16 |
| Free space kept when collecting | 64 MiB |
| Check whether files are there | every 10 seconds |

## What was and was not tested

See [ADR 0082](adr/0082-media-manager-relink-duplicates-and-batch-edit.md) for the numbers. In short: tested on Linux with software OpenGL by the unit tests (`nvj_media_manager_tests`) and by the interface test (`--interface-uitest`), which includes a missing clip with a Unicode name used by three cells in two decks, a search with another letter case, linking, a cancel, duplicates, collecting, an extra folder, moving and changing many cells with one undo each, and the frame time with the window open and closed. Not tested: a real network drive, a removable drive that is unplugged while a copy runs, a very large library of tens of thousands of files, Windows at run time, and a mouse in the new window. The manual tests are listed in [TESTING.md](TESTING.md) (`M-MM-1` to `M-MM-3`).
