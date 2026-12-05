# ADR 0100: A calmer default layout: one Status window instead of five tabs, a clip grid without a tab strip, wider deck tabs and coloured letter chips and A/B buttons in the layer block

- **Status:** Accepted for the layout change, with software OpenGL and virtual screen checks. **Not claimed:** the look on a real screen, at other display scalings and on Windows. Issue [#229](https://github.com/MarlonXDev/NyrexVJ/issues/229).
- **Date:** 2026-12-02
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0053](0053-window-layout-transport-bar-and-docking-timeline.md), [ADR 0054](0054-resoport-glass-effects-transitions-and-minimized-output.md), [ADR 0057](0057-resolume-look-for-section-bands-tabs-effect-rows-and-grid.md), [ADR 0098](0098-compact-layer-and-composition-controls.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md)

## Context
State at main `2e4e876` (0.103.0), read in `src/app/app.cpp` (`App::buildLayout`), `src/app/ui_chrome.cpp`, `src/app/ui_deck.cpp` and a screenshot of the default layout at 1600x900:

- **VORHANDEN:** the Resolume-style look (ADR 0054, 0055, 0057: theme Arena, flat sliders, section bands, tabs with centred names, the clip grid with 3 points between the tiles), a layout with the clip grid across the top, the deck tabs and the transport bar under it, Output over Preview, Master and Layer, Clip and Trigger, and the Browser on the right, and docking for every window.
- **TEILWEISE:** the right column of the bottom row held seven tabs: Browser, Audio and the five small windows Master level, Audio input, Network, MIDI and OSC (ADR 0053, point 4). The tab bar needed scroll arrows and cut the names ("Master le..."). The clip grid window had its own dock tab with the title "Deck" above the column buttons. Deck tabs were only as wide as their name.
- **FEHLEND:** one window for the state at a glance, a grid without a title strip, deck tabs with a minimum width.
- **NICHT VERIFIZIERT:** any real screen, display scaling above 100 percent and the Windows build.

The request was to bring the deck and the general design closer to Resolume Arena, because the interface is cramped and has too many windows at the bottom. Five Resolume Arena screenshots (versions 6.0, 7.13 and 7.16 among them) and two screenshots of another VJ program were looked at. The look (colours, bands, sliders, grid) was already done, so the change is about how many windows share the space.

## Decision
1. **One window `Status`.** `App::drawStatusWindow` draws the five old windows as five sections with the flat section bands (`ui::collapsingHeader`), all open at first: Master level, Audio input, Network, MIDI and OSC. The controls, texts and identifiers inside the sections are the old ones; only the window around them is gone. The window id is `###status`. `--tab 4` brings it forward. The five ids `###stripMaster`, `###stripAudio`, `###stripNetwork`, `###stripMidi` and `###stripOsc` no longer exist.
2. **The right column has three tabs:** Browser, Audio and Status.
3. **The clip grid has no tab strip.** `App::buildLayout` sets `ImGuiDockNodeFlags_NoTabBar` on the node of `###deck`. The flag is saved with the layout. A window of another kind that is dragged into this node still gets no tab strip; the node is one window in the default layout.
4. **Deck tabs are at least 112 points wide** with the name in the middle (`ui::px(112.0f)`, scaled with the interface size). The width is also used when the program decides that the tabs no longer fit and shows one button with the list instead.
5. **The grid takes 49 percent of the dock area instead of 52** (`DockBuilderSplitNode` ratio), because the strip of about 22 points is gone. The lower panels get the room.
6. **The layout file is `layout_v9.ini`.** `layout_v8.ini` is left on the disk and not read, so everybody sees the new default once. Workspaces (`workspaces/*.ini`) keep their arrangement; the Status window is unknown to them and floats until it is placed. A damaged layout is set aside as `layout_v9.ini.bad` (the text of the message changed in all seven language tables).
7. **Texts.** No new text: Status, Master level, Audio input and Network were already in the seven language tables; the section titles MIDI and OSC are written as before without a table entry.
8. **The layer block (ADR 0098) gets coloured letter chips on its faders and two bus buttons.** The three vertical faders M, A and V stay at the right of the block, now 16 points wide at scale 1 (`layoutLayerStrip`, was 14), and span the first two rows. A chip with the letter sits on top of each fader (grey for M, pink for A, green for V), drawn in the fader's colour. Under the faders two buttons, A and B, set the crossfader bus; a click on the lit one sets Neutral, as the bus control targets already do. The old single button that cycled Neutral, A and B is gone. The left column holds the tag and the blend mode in the first row, X, B and S in the second and < and > in the third. The composition block follows the same order: faders with chips, A and B under them (crossfader fully to bus A or B), and on the left the crossfader slider, X, B and T and a button that centres the crossfader. The behaviour, the ids (`layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `master/mix`, `master/level`, `sound/master/level`) and the saved values are unchanged; the narrow strip (58 pixels) is unchanged. Two tooltips are new (bus A and bus B) and exist in all seven language tables.

## Not done
- Changes to the Output and Preview windows, the transport bar rows and the font. The composition row of the grid is as high as a layer row and has empty room on its right; moving something there needs its own decision.
- A name field in the layer block, a different row height of the grid, or horizontal sliders (an earlier attempt in this version, dropped for vertical faders with chips after the Resolume layer header was shown).
- Merging Trigger into Clip, or Master into Layer. Both pairs are tabs of one panel already.
- A copy of any Resolume asset, name or icon. The arrangement follows the common order of a clip grid, a transport bar, monitors, parameter panels and a file and effect browser.

## Alternatives considered
- **Hide the five windows by default and add menu entries.** They had no open flag, and a state window that is hidden is easy to forget during a show. Rejected.
- **Move the five states into the status bar.** The bar is one line; MIDI, OSC, NDI, Spout and the input source with their switches do not fit. Rejected for now.
- **Keep the five tabs and shorten the names.** Five tabs next to Browser and Audio stay hard to scan. Rejected.
- **Migrate the old layout file.** The dock structure changed, so there is nothing to carry over (same reason as in ADR 0053).

## Consequences
- Everybody sees the new default once; the old file stays on the disk.
- `--interface-uitest` lists `###status` instead of the five strip windows, checks the tab strip, the three tabs, the missing old windows and the five sections, and uses the Level slider of the Status window for its typing and stepper steps.
- The manual figures `main-window`, `clip-grid`, `transport-bar`, `master-window`, `clip-window`, `trigger-window`, the library, effects and presets figures, `audio-tab`, the two cards and the new `status-window` (the old `bottom-strip`) were made again.

## Open decisions for the maintainer
1. Should the Status sections start folded except for Master level and Audio input to leave more room?
2. Should the composition row be made lower, or hold something (for example the crossfader across the whole width)?
3. Should Output and Preview become one window with a switch, as in the first mock-up of ADR 0053?

## Validation and open questions
- Done: `--interface-uitest` (the new checks and the existing ones, including the default layout at several window sizes and scalings), `scripts/check_i18n.py`, screenshots at 1600x900 before and after on a virtual screen.
- Not done: a real screen, display scaling above 100 percent on real hardware, the Windows build, a show with the new arrangement (`M-UI-13`).
