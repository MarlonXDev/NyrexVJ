# An evening with several DJs: line-up, prepared deck, still picture, emergency picture and planned starts

This page is for people who read or change the code. How to use it is in the manual, chapter Line-up. The decision is [ADR 0173](adr/0173-line-up-prepared-deck-and-one-cover-over-every-way-out.md).

## Line-up

`src/core/lineup.*` is the list of the evening: up to 48 entries with a number that never changes, a name, a time of day, a deck, a start column, a logo clip, a live source clip, two colours and a note. It is part of the composition (`Composition::lineup`), so a show, a preset, an autosave and undo carry it. `Composition::lineupNow` says who plays and since when. It is kept for 12 hours, so a restart in the middle of the evening goes on where it was and the next evening starts at the top.

- **Text list.** `parseLineUpText` reads one name in each line with times in the ways people write them (`22:00 Name`, `Name (22:00 - 23:00)`, `10 pm: Name`, `22.30 Uhr Name`, bullets, numbers, bold marks and the time stamps of Discord). Links are left out. In a list with times, a line without one is a DJ only directly after the last time; a heading before the list, a description between two DJs and text after an empty line are left out and counted. `takeLineUpText` adds to the list or replaces it; an entry with the same name keeps its deck, logo, colours and source.
- **Own file.** `<data>/lineups/<name>.nyxlineup` is JSON with `format` `nyrexvj-lineup` and `version` 1. It also holds the names of the decks, so a line-up finds its decks in another show. Whether the name is taken is looked up right before writing, on the background thread, and a taken name asks first.
- **Another show.** `App::loadComposition` ends in `adoptLineUp`: a show without a line-up keeps the one that is there, with who plays, but without decks and columns, because those belong to the other show. A show with a line-up replaces it. The same goes for a new composition and a recovered session.
- **A change of DJ** (`src/app/lineup_service.cpp`, `startLineUpEntry`) only asks the engine for the deck or the column, with the quantising and the transition of the show. When the engine has done it, `finishLineUpStart` sets who plays, the text values, the logo, the colours and, when switched on, the next recording file. It waits as long as the deck is queued for the beat, also for 32 bars; nothing is set when another deck change takes its place. A second press within one second is ignored.
- **Colours** go to colour A and colour B of all layers one frame after the deck change. A layer whose colour was moved by hand in the meantime is left alone. On the same deck they fade for two seconds.
- **Readiness.** `checkLineUpEntry` looks at one entry every tenth of a second, the next DJ every second time: empty deck, empty start column, missing files, a source that is not set up or sends no picture, clips that still load. It uses what the program knows already and does not touch the disk.
- **Clips that follow the line-up.** `ClipKind::LineUpSource` has three clips: Logo of the DJ, Logo of the next DJ and Live picture of the DJ. `src/render/engine_lineup.cpp` draws the clip behind them and crosses over for one second when the DJ changes. The picture of the next DJ is loaded ahead. Two ready text clips (`text::readyTexts`) show the name. The text values are `{dj}`, `{djtime}`, `{next}`, `{nexttime}` and `{title}`.

## Prepared deck

One deck can be edited while another one is on air. The engine always runs the deck on air from `comp.layers`, `comp.master` and `comp.groups`, and everything that comes from outside (MIDI, OSC, web interface, timeline, rules, network sync) only sees this deck. The interface opens a view: `PreparedDeckScope` swaps the prepared deck into the composition while one panel is drawn and swaps it back at the end of the block (`src/core/deck_view.*`). In the view

- a click on a clip or a column only chooses what will start (`activeColumn` of the prepared deck), it starts nothing,
- the functions of the engine that would change the live picture return at once,
- undo and redo only touch parts of the prepared deck (`EditHistory::undo(..., onlyDeck)`). A clip that was chosen for the start and cleared is chosen again when undo brings it back. They stop at a show load, and at a moved, added or removed layer or column that is older than another edit,
- the row of the composition is hidden, because it belongs to the picture on air,
- controls that belong to the whole show are locked: the sound fader of a layer, knobs, the column autopilot, freezing and resetting the feedback,
- a column or a layer that plays on air cannot be removed (`playsBehindTheView`), and the menu says why (`explainWhyItStays`); a video that plays on air cannot be dragged or stepped (`Engine::clipOnAir`).

The preview renders the prepared deck with an own feedback set into small targets of 480 pixels, at most 30 times a second, 8 times when the graphics card is over 85 percent of the frame, never during a transition and only while the preview asks for it. A clip that also plays on air is drawn with its running player and is not moved. Take on air is a normal deck change; the clips that were chosen start in it.

Layers with Keep on deck switch belong to the deck on air. They are shown and locked in the view.

## Still picture and emergency picture

`src/render/engine_cover.cpp` is one stage at the end of the frame, after the overlay and before the light strip. It works on every picture that leaves the program: the master, each sender (Spout, NDI, OMT and the other targets with a source of their own), both crossfader buses and the slices with an own source. The strip is drawn afterwards and stays alive.

- **Still picture** copies each of these pictures once and shows the copy. The second press fades back. Blackout wins over it.
- **Emergency picture** is a clip or a colour with an own player that is loaded when the setting is made and stays in memory. The last press wins over blackout and over the freeze of a single output. It is there in the next frame, without a fade; the fade is for the way back.
- **A show that hangs.** While the emergency picture is on and a frame of the show takes more than 0.12 seconds, the show is only drawn now and then (it rests eight times as long as it took, at most 20 seconds), so the interface stays usable. Live sources that were in use stay open and are read while it rests. The show does not rest while the picture is held for a new show. A clip or an effect that blocks inside the graphics driver for longer cannot be interrupted by the program.
- **By itself.** `SignalGuard` counts the seconds without a picture for each live source that reaches the output (`layerReachesOutput`: bypass, solo, group, opacity, crossfader, hidden picture). After the time in the settings the emergency picture comes, and it goes when the picture was back for 1.5 seconds. A source counts as missing only when it had a picture since it was opened, or when it is still without one after 20 seconds (`kSignalOpeningSeconds`), so a stream that connects slowly does not bring the emergency picture. The source of the next DJ, which is opened ahead, is watched without a consequence, so its time is already running when its deck comes. When somebody takes it away by hand it stays away until the source was back once. During a blackout, behind the still picture and with the master at zero it does not come; it comes when the source is still missing after that.
- **Recording.** With The recording shows them too off, the recorder gets the picture behind the cover.
- **Main window minimised.** The interface is not drawn then, so nothing reads its keys. `takeKeysWhileMinimised` (`src/app/shortcut_keys.cpp`) takes them instead: Blackout and the emergency picture from every window, the plain Blackout key, the still picture and Next DJ only from an output window. Everything else is thrown away, so no key acts later when the window is back.

Loading another show uses the same stage: the last picture is held, the new composition is applied, and when its first clips are ready (three frames in a row, at most four seconds) the transition of the old show runs from the held picture to the new one. This needs no second composition in memory, only the held picture. Only layers that reach the output are waited for. A second show that loads in the meantime keeps the held picture, and a hold without a load behind it is let go at once.

## Planned starts

`PlanClock` (`src/core/plan_clock.*`) is used twice: for the times of the line-up and for the planned times of columns (Show schedule). Off does nothing, Ask shows a question, Auto starts at the time and shows a countdown before it. A start that is missed by more than the grace time is left out, switching it on never starts something that was due before, and a postponed start asks again later. Nothing starts while the program follows another computer or renders a video offline.

## Rules

New event kinds in `events.json`: `clock-time` (`clock` in the form HH:MM), `interval` (`span` in minutes), `silence` and `sound-back` (`span` in seconds), `stream-started`, `stream-stopped`, `stream-failed`, `record-started`, `record-stopped`, `record-failed`, `input-lost`, `input-back` (both with `input`, the name of the clip, empty for any) and `dj-change`. A rule without a chosen control does nothing and no longer stops the others. The simple rules at the top of the window are the same nodes: an event with exactly one action behind it.

Silence means that the level of the main sound input is below -48 dB, or that a sound input that worked before is gone.

## One recording file for each DJ

`Recorder::split` opens the next file while the first one still runs. Both take pictures for one second, then the first one is closed on its own thread. When the next file cannot be opened, the first one goes on and a message appears. When the first one ends by itself (an error, a full disk), the next one takes over at once and the event `record-failed` is sent. At most three files close at the same time. The file name comes from a pattern with `{date}`, `{time}`, `{dj}` and `{show}`.

## Limits

- One deck can be prepared at a time, and only a deck of the same show.
- The preview of the prepared deck is small and slower than the picture on air. Effects that depend on the frame rate can look different there.
- The colours of a DJ are set, not mixed with colours that an animation or a rule writes.
- The still picture is a picture. Sound goes on.
- The line-up is not part of a collaboration session. Each computer has its own.

## Tests

- `nvj_lineup_tests`: the text list, the order and who plays, the file, decks and columns that move, readiness, planned starts, file names, the view of the prepared deck with kept layers, undo of the prepared deck, rules by clock, silence and signals, live sources that drop out or never connect, the emergency picture by itself and the settings.
- `nvj_shortcut_key_tests`: the keys while the main window is minimised, also that none of them acts a second time.
- `NYREXVJ_UITEST_SECTION=event NyrexVJ --interface-uitest`: an evening from the pasted list over Next DJ, preparing and taking a deck, the still picture, the emergency picture, the planned question, a rule and a planned column to another show that loads with its transition. It also saves a line-up over an existing file and loads a show without a line-up. It looks at the pixels of the output.
- `NyrexVJ --record-selftest`: the next recording file with its overlap.
