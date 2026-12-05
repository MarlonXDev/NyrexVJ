<!-- NyrexVJ manual, English. Source for the manual window in the program and for the website. Rules: docs/MANUAL.md -->

# Welcome to NyrexVJ {#welcome}

## What NyrexVJ is {#what-is}

NyrexVJ is a program for live visuals. You play generative clips, 3D models, videos and your own shaders on layers, stack effects on top, let everything follow your music and send the final picture to OBS, a projector or a screen. It was made for VRChat events and parties, and it is small enough to start in a second: one file, no installer, no game engine.

If you know Resolume Arena or similar programs, the layout will feel familiar: the clip grid across the top with the deck buttons and the transport bar right below it, and underneath a row with Output above Preview on the left, then the Master and Layer panels, then Clip and Trigger, and on the right the Browser with the Audio window, the master level, the audio input and the connections as tabs.

## What you can do with it {#what-you-can-do}

- Play clips from a grid of 8 columns and 4 layers, 16 decks, with smooth transitions between decks.
- Let layers, the master and every effect value follow Bass, Mid, High, Level or Kick of your music, or macros, LFOs and the beat.
- Use more than 50 built-in clips and more than 70 effects, your own shaders, images, videos, glTF models and 3D scenes that you build yourself.
- Build your own effects from nodes without writing code.
- Send the picture to OBS with Spout, to other computers with NDI, to up to four output windows with mapping and edge blending, and into a video file.
- Control the show with a MIDI controller, OSC, a web page on your phone or a script, and automate it with a timeline and timecode.
- Drive stage lights with DMX over Art-Net, a VRSL strip in the video and VRChat avatar parameters.

## How to use this manual {#how-to-use}

You are reading the manual window of the program. Open it any time with `F1` or with the menu Help, User manual. The chapter list is on the left, the text is on the right. Click a blue underlined word to jump to another chapter or section, and use Back above the text to return. The search field at the top of the list finds chapters that contain every word you type, and `Ctrl+F` puts the cursor there.

The same text is on the website, with pictures. The manual is written in English and German. The program shows the German version when its language is German and the English version for every other language.

> Tip: Read [Your first show in five minutes](#first-show) first. Everything after it is reference that you can read in any order.

![The user manual window with the contents on the left and a chapter on the right](manual-window.webp)

## Names used in this manual {#conventions}

Menu paths are written as Menu, Item, for example Settings, Audio means the Audio page of the Settings window. Buttons, sliders and tabs are written the way they appear on screen. Keys are written in code style, for example `Ctrl+Shift+R`. A value in code style is something you type or a file name.

The notes in this manual come in three kinds. A tip makes work easier, a note adds a detail, and a warning tells you about something that can cost you a show.

# Installing and first start {#install}

## Windows {#windows}

Get `NyrexVJ.exe` from the Releases page of the project on GitHub. It is a single file and needs no installer: put it into any folder and start it. Windows SmartScreen may warn because the program is not code signed. Choose More info and then Run anyway.

The release also contains `NyrexVJ-windows-x64.zip` with the program, the changelogs and the readmes, and `SHA256SUMS.txt`. Compare the checksum of your download with the line in that file if you want to be sure that the file is complete and unchanged.

## Linux {#linux}

Get `NyrexVJ-linux-x64` and make it runnable with `chmod +x NyrexVJ-linux-x64`, or take `NyrexVJ-linux-x64.tar.gz`, which contains the program with the licenses, the changelogs and a list of its libraries. You need glibc 2.35 or newer (Ubuntu 22.04 or newer, Debian 12 or newer, Fedora or Arch), an X11 or XWayland session and a graphics driver with OpenGL 3.3.

Audio capture works through PulseAudio or PipeWire, MIDI through ALSA, and video clips need the FFmpeg libraries. Nothing has to be installed to start the program itself.

> Note: Spout, the way to send the picture to OBS without a window capture, exists on Windows only. On Linux use the output window or NDI.

## The first start {#first-start}

On the first start NyrexVJ shows the welcome window with a short quick start and the list of what is new. You can change the language there. After every update the welcome window appears again with the changes of the new version. Open it later with Help, What's new. Every line of the list starts with its kind in colour: **New** in green, **Change** in yellow, **Removed** in light red, **Fix** in blue and **Note** in grey; a legend above the list says what each one means. The update notes of a new release use the same colours.

NyrexVJ creates its data folder on the first start. It holds your settings, presets, your own shaders and models, recordings and the log. [Files and the data folder](#files) lists everything in it.

If the program was closed in an unclean way, the next start does not load the old session by itself. It asks which autosave to continue from, offers an unsaved Creator scene and shows a crash report with the end of the log that you can attach to a bug report.

## Updates {#updates-intro}

NyrexVJ checks GitHub when it starts. If a newer version exists, it is downloaded and prepared in the background, and a card appears at the top right with Restart now and Later. Later shrinks the card to a small badge that stays until you restart. The download is only installed when its SHA-256 sum matches the one published with it.

Settings, Updates lets you choose the channel. Latest build follows every commit on the main branch and Stable follows the published releases. You can also turn off the automatic download, then the card offers an Install button. Check for updates in the Help menu starts a check at once.

> Warning: Do not restart for an update in the middle of a show. The card waits for you, and Later is there for a reason.

# The window at a glance {#tour}

## The menu bar {#menu-bar}

This chapter names every part of the main window, so the rest of the manual can refer to them. The menu bar at the top has these menus:

| Menu | What it holds |
| --- | --- |
| File | New empty composition, Save as preset, Import Resolume composition (ResoPort)..., Open data folder, Quit |
| Edit | Undo and Redo |
| View | Workspaces, Reset window layout, interface size, High contrast, Keyboard navigation, Show status bar |
| Output | Open or close the output windows, Fullscreen, Outputs and mapping, Start or stop recording, Recording settings, Offline render..., Collaboration..., Send to OBS via Spout, Send via NDI, Video routing, Pixel mapping..., Stage simulator..., VRChat stage toolkit... |
| Audio | Choose the audio source: Off, Demo signal, System audio, Input, and Refresh devices |
| Timeline | Run the timeline, Show the timeline window, Place the timeline (dock at the bottom, dock on the right, float as a window), Dashboard..., Clip sound..., Media manager..., Event automation..., DJ show automation..., Play, Pause, Stop, Release hand moves |
| Settings | Opens the Settings window |
| Creator | Open the Clip Creator, New 3D scene, templates, the node effect editor, Text and particles, Effect chains, Shader editor |
| Help | User manual, What's new, links, Language, Check for updates |

![The main window of NyrexVJ with the clip grid, the deck buttons and the transport bar on top, and Output, Preview, Master and Layer, Clip and Trigger and the Browser below](main-window.webp)

## The transport bar {#transport-bar}

The two rows right under the clip grid hold what you need at every moment. The first row has the decks as tabs with their names, the selected deck in the light tint of the theme, a plus button that starts the next free deck, and Previous and Next. A deck that is empty has no tab. The second row has the BPM field with minus, plus, /2 and x2, Tap and Resync, then Play, Pause and Stop, and the beat display. Play lets the tempo clock and all clip motion run, Pause freezes them, and Stop pauses and restarts the beat count at 1. The beat display shows the beat in the bar, one tick for every beat of the bar and the position inside the beat as Phase. A thin line along the lower edge of the deck window shows how far a deck transition has come. When the tabs do not fit the width of the window they shrink to one button that shows the active deck and opens the list of all 16 decks, and in a very narrow window the buttons /2 and x2, Resync and the beat display make room for Play, Pause and Stop.

![The transport bar with the deck buttons, the tempo controls, Play, Pause and Stop and the beat display](transport-bar.webp)

## The deck window {#deck-window}

The big window across the top is the deck window. It holds the clip grid with 8 columns and 4 layers and, right below the grid, the deck buttons and the transport bar. In front of each layer row is the layer strip: a narrow block with the layer tag (it turns mint when the layer is selected), the blend mode, the buttons X (stops the clip), B (bypass) and S (solo), the crossfader bus, the buttons for the previous and the next clip and three vertical faders M, A and V. Above the four layer blocks sits the composition block with the global faders. The strip shows no picture of the layer, so the grid keeps the room. See [The layer strip next to the grid](#clip-grid/layer-row). The grey bands in the panels (Audio reactivity, Effects, Grade and the others) fold up and down with a click, and the tabs of every window are at least 72 points wide with the name in the middle. Everything you play live starts here. See [The clip grid](#clip-grid) and [Decks and transitions](#decks).

## Preview and output {#preview-output}

In the row below the grid, on the left, you find two windows with a picture, Output above and Preview below. The Output window shows the final picture exactly as it leaves NyrexVJ, with its size, the frame rate and the tempo. The Preview window shows a cell that you only looked at: Ctrl+click on a cell shows it there without playing it, and Play now plays it. That way you can prepare the next clip while the audience sees something else.

## Layer, Clip and Master {#layer-clip-master}

Next to the two pictures are the panels that belong together. Master and Layer share one tab bar, and Clip and Trigger share the next one. The Layer window holds opacity, blend mode, the audio reactions and the four effect slots of the selected layer. The Clip window shows the clip of the selected cell and its controls. The Master window works on the final picture: level, blackout, resolution, colour grade, macros, LFOs and four master effects. They are described in [Layers and blending](#layers), [The Clip window](#clip-window) and [The Master window](#master).

## The Trigger window {#trigger-window}

The Trigger window is the second tab next to Clip. Clip start holds Quantize, which decides when a launch happens. Transition holds the type, Beat sync, the length and Auto cycle. Beat grid holds Beats per bar, Nudge, Snap to beat and Bar start here. When an audio source is running, it also holds Sync BPM to audio. See [Starting on the beat](#clip-grid/quantize), [Transitions](#decks/transitions) and [The beat grid](#modulation/beat-grid).

## The Audio window {#audio-window}

The Audio window is a tab in the tab bar of the Browser. It shows the live spectrum, the meters for Bass, Mid, High and Level, the beat detection and the analysis settings. See [Audio and music](#audio).

## The Browser {#browser-window}

The Browser at the bottom right has two tabs of its own. Presets holds the factory looks and your own looks, and Library holds all clips, effects and files you can use. See [Presets and sessions](#presets) and [The Library](#library).

## The tabs next to the Browser {#bottom-strip}

The tab bar of the right column holds, besides the Browser and the Audio window, five small windows that show the state at a glance. Master level has the level slider, the level in dB and Blackout. Audio input has the source, Refresh devices and a level meter. Network has the switches for NDI and Spout and the state of the network sync, with a button to its settings; MIDI shows the device, its state and the last message; OSC has the switch for receiving and shows its state and the last message. They are windows like all others, so you can drag a tab out and place it where you want it, for example below the pictures. All options are still in Settings.

![The tab bar next to the Browser with the tabs Audio, Browser, Master level and Audio input](bottom-strip.webp)

## The status bar {#status-bar}

The bar at the bottom shows the frame rate, the processor and graphics time, the output size, the tempo, the current deck and the state of the audio. During a recording it also shows REC with the time and the dropped frames. You can hide it in Settings, Appearance.

## Moving windows around {#layout}

All windows can be dragged by their title, docked next to each other, stacked as tabs or pulled out to float. NyrexVJ remembers the layout. You can keep named layouts as workspaces and switch between them from the View menu. If you lose a window or the layout got messy, use View, Reset window layout. The timeline opens from Timeline, Show timeline window, as a window that floats above the rest. Timeline, Place the timeline docks it at the bottom or on the right of the main window, or lets it float again. You can also drag it by its title into any dock like every other window. The size of the whole interface, its contrast and its colours are in Settings, Appearance; all of it is explained in [Interface, workspaces and accessibility](#interface).

# Your first show in five minutes {#first-show}

## Step by step {#first-steps}

These nine steps take you from the first start to a picture that reacts to your music and goes out to OBS or a fullscreen window. The later chapters explain every step in more detail.

1. Start NyrexVJ. A look called Neon Club is loaded, so you see a picture right away.
2. Click a cell in the clip grid. The clip plays on its layer. Press the keys `1` to `8` to trigger whole columns.
3. Open the Audio input window at the bottom. Choose System audio and pick the output your music plays on. Start your DJ program or a music player and watch the Bass, Mid, High and Level meters move. No music at hand? Choose Demo signal.
4. Open the Library tab, switch to Effects and click an effect. It is added to the selected layer. Move its sliders and watch the picture change.
5. Open the Layer window. In the Audio reactivity section pick Bass as a source for Scale or Brightness and raise the amount. The picture now breathes with your kick.
6. Press `Space` a few times in the beat of your music. This is the tap tempo. The clips that follow the beat now follow yours.
7. Open the Presets tab and click another factory look. It loads into the current deck. Click one of the deck buttons above the grid to glide into a different deck.
8. Send the picture out: on Windows tick Send to OBS via Spout in the Output menu, otherwise press `F11` for a fullscreen output window.
9. In the Presets tab press Save with a name to keep what you built.

## Where to go next {#first-next}

If you came for the music reaction, read [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation). For your own pictures and videos read [Video and image clips](#video). To get the picture onto a projector read [Outputs, mapping and OBS](#outputs). A list of all keys is in [Keyboard shortcuts and mouse](#shortcuts).

> Tip: Everything you change is saved with the session. The next start continues where you stopped, unless you turned that off in Settings, General.

# The clip grid {#clip-grid}

## Cells, rows and columns {#cells}

Every deck has a grid of 4 layers by 8 columns. A cell holds one clip. A click on a cell plays its clip on its layer, and the layer keeps playing it until you play another cell of the same layer or stop the layer. Layer 1 is the bottom layer and Layer 4 the top one, so higher layers are drawn over lower ones.

A column is a set of cells, one per layer. A click on the column header, or the key `1` to `8`, plays every cell of that column at once. That is how you switch a whole look with one key: build looks as columns.

![The clip grid with four layers and eight columns](clip-grid.webp)

## Filling the grid {#filling}

- Drag a clip from the Library onto a cell, or onto a column header to put it into the selected layer of that column.
- Select a cell and click a clip in the Library. The clip goes into the selected cell and plays.
- Right click a cell and choose Assign clip to pick a clip from a list.
- Drag a cell onto another cell to copy it.
- Right click a cell and choose Clear cell to empty it.

An empty cell shows a hint. Cells show a small picture of their clip. A cell that is playing is highlighted.

## Playing and previewing {#playing}

A normal click plays the cell. Ctrl+click only shows it in the Preview window, and Preview without playing in the cell menu does the same. Use this to look at the next clip before the audience does, then press Play now.

## Selecting and changing many cells {#cell-selection}

Shift+click on a cell selects the rectangle from the cell you clicked before to this one. Ctrl+Shift+click adds or removes a single cell. A normal click or Ctrl+click goes back to one cell. Selected cells have a blue frame, and a bar below the grid offers what you can do with them.

**Move or copy.** Choose the layer and the column for the top left cell of the selection and press Move or Copy. The clips go with their loop, speed, transport settings and clip transform. If the cells do not fit into the grid, nothing changes and the bar says why. It also says how many clips in the target cells are replaced and whether a playing clip stops. The whole move is one undo step.

**Settings for all selected clips.** Tick a setting (Loop mode, Clip speed, Clip length in beats, Trigger mode, Start mode, Quantize, Ignore column trigger), set the value and press Apply. Only the ticked settings change and empty cells are skipped. If the cells have different values, the bar says Different values. One undo step takes the change back.

Follow actions store a column of their layer. A move does not change those numbers, so check them after you move cells that have a follow action.

## The layer strip next to the grid {#layer-row}

Left of the clip grid there is a narrow strip with the controls of every layer, about 144 pixels wide at first. Each layer has one block in the same row as the layer in the grid. There is no picture of the layer in it, because the grid already shows what plays.

A block has, from the top:

- The tag **L1** to **L4**. Click selects the layer, the Layer window then works on it, and the tag turns mint. Next to it the blend mode of the layer.
- The buttons **X** (stops the clip of the layer), **B** (bypass, hides the layer and keeps its clip) and **S** (solo, shows only the soloed layers).
- The button **A/B** for the crossfader bus: a click goes through Neutral, A and B. A Neutral layer ignores the crossfader. Then **<** and **>**, the previous and the next clip of the layer in its row of the grid. When no clip plays on the layer, **>** starts the first clip and **<** the last one. Empty cells are skipped, and at the end of the row the step wraps around to the other end. The two buttons light up while the Auto Pilot of the layer goes backwards or forwards.
- Three vertical faders. **M** moves audio and video together: it multiplies the opacity of the layer and the level of its sound, and 1.0 changes nothing. **A** is the level of the sound of the layer, from silent to +12 dB, the same fader as in the Audio window. **V** is the opacity of the layer. Double-click a fader to reset it.

A thin coloured edge at the left of the block shows the state: the layer plays, it is bypassed, or it is soloed. Hover the tag to see the blend mode, the bus, the Auto Pilot and the transition. **Right click** on the block, on the tag, on a button or on a fader opens the menu of the layer:

- **Stop clip**, **Previous clip** and **Next clip**.
- **Crossfader bus** (Neutral, A, B).
- **Auto Pilot** (Off, Next, Previous, Random). It is the Layer autopilot of the Clip window, see [Follow actions and transport](#clip-window/clip-transport).
- **Transition**: Off, or one of the transition types (the same list as the deck transitions), and a slider for the length from 0 to 10 seconds. Choosing a type with the length at 0 sets 1 second. At 0 the clip changes at once, as before. With a length above 0 the old picture of the layer fades into the new one with the chosen type. While it fades the layer keeps two extra pictures, and it releases them after it has been idle for 300 frames. A deck switch keeps its own transition, see [Decks and transitions](#decks).
- **MIDI learn** for the three faders, stop, bypass, solo, previous and next clip, the two buses, the three Auto Pilot kinds and the transition length. The next control change or note you move is assigned.
- **Reset fader and transition** puts M, A and V and the transition back.
- Below that the usual Layer menu of the grid.

### The composition block {#composition-strip}

The block above the layers is tagged **Comp** and holds the controls of the whole composition: a slider for the **crossfader** between bus A and bus B and the buttons A, - (center) and B under it, the button **X** (stops all clips), the button **B** (bypass all: blacks out the output and keeps every clip running), the button **T** (the transition settings between decks: type, beat sync, beats or seconds) and the faders **M**, **A** and **V**. M scales the opacity of every layer and the level of all sound, A is the master level of the sound and V the master level of the picture. Right click on the tag or a button opens a menu with Stop all clips, Bypass all, Crossfader, Transition, MIDI learn and Reset faders.

### Size, width and saving {#layer-strip-settings}

The head of the strip shows the name of the working deck, a small button that makes the strip narrow (only the tag, X, B, S and a thin opacity bar remain, 58 pixels) and a button with three dots. Its menu has Narrow strip, Show composition row, the width (100 to 240 pixels), the size (80 to 125 percent) and Reset layer strip. The strip settings belong to the workspace: they are saved with the layout and come back with it, and a workspace from before the strip existed loads with the default strip. The faders, the bus, the Auto Pilot and the transition are part of the composition: they are saved in presets, decks and shows, and a file from before loads with M at 1.0 and no layer transition.

Every control has an id, so MIDI, OSC, the web interface, the REST API, the timeline and the event graph reach it: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random`, `layer/N/transition-time`, `master/mix`, `master/level`, `sound/master/level`, `master/stop` and the crossfader targets of [Buses, groups and the crossfader](#layers/crossfader-mixer).

> Tip: Right click a slider to put it back to its default value. This works for most sliders in the program. The minus and plus fields left of the bar move the value by one percent of the range (whole numbers by one) and repeat while you hold them; `Ctrl` and click on the bar types a value.

## Starting on the beat {#quantize}

The Quantize menu in the Trigger window decides when a launch happens. Off starts everything at once, as before. Beat, Bar, 2 bars and 4 bars hold a launch back until the next beat, bar, two bars or four bars of the beat clock, so a clip or a whole column comes in exactly on the grid, even if you press a little early or late.

It applies to every way of starting something: a click on a cell or a column header, the keys `1` to `8`, a deck button, MIDI, OSC, the web interface, cues and the timeline. Play now in the Preview window, putting a clip into a cell from the Library, and starting from the command line stay immediate, because there you asked for the clip right now. A small counter next to the menu shows how many launches are waiting. If you start the same layer or column twice before the beat, only the last one counts.

If the beat clock is lost, or the show is paused, nothing waits for a beat that will not come: launches start at once, and the clock locks again by itself when the beat returns. At most 32 launches can wait, and a 33rd starts at once. The setting is saved with your other settings.

> Tip: Use Bar while you play with a controller and Off while you rehearse. Switch it with the mouse at any time, no restart is needed.

# Decks and transitions {#decks}

## Sixteen decks {#sixteen}

The row of 16 buttons above the clip grid switches decks. Each deck is a complete set: four layers, eight columns, effects, colours. The deck you are on is orange, empty decks are dim and start blank when you click them. A new deck takes over with a transition instead of a cut.

## Transitions {#transitions}

| Transition | Look |
| --- | --- |
| Fade | Smooth crossfade |
| Dissolve | Noisy burn-through with a glowing edge |
| Zoom | Pulls through the old picture into the new one |
| Wipe | Soft diagonal wipe |
| Radial | A circle that opens from the centre |
| Spin | Both pictures rotate into each other |
| Slide | The new deck pushes in from the side |
| Pixelate | The picture breaks into coarse blocks and back while it changes |
| Glitch | Torn bands with a colour split, some of them already show the new deck |
| Blinds | Vertical strips that open like blinds |
| Ripple | A wave runs out from the centre and carries the new picture in |
| Flash | A white flash covers the cut |
| Blur | The old picture blurs out and the new one comes into focus |
| Checker | A grid of tiles flips from old to new in a diagonal wave |
| Frost | The picture frosts over and thaws into the new one |

Choose the transition and its length in the Trigger window. Set the length in seconds, or tick Beat sync to count in beats so the change follows the tempo. If you switch again in the middle of a transition, NyrexVJ freezes the picture you see and fades from there, so there is never a jump.

## Your own transitions {#custom-transitions}

A shader file with the line `#pragma nyrexvj transition` is a transition of your own, and so is an ISF file with the inputs `startImage` and `endImage`. Put it into the shaders folder (see [Your own shaders](#shaders)) and it shows up in the transition list, in the transport bar and in the Trigger window, under Your transitions. Choose it like a built-in one. The 15 built-in transitions stay exactly as they were.

A transition can also be built from nodes without code, see [Transitions from nodes](#nodes/nodes-transitions).

In the file, `colFrom(vUv)` is the picture of the outgoing deck, `colTo(vUv)` the picture of the incoming deck and `uProgress` runs from 0 to 1 while the transition goes. The `param` lines of the file become sliders under Shader controls in the Trigger window, and their values are saved with the deck settings. The Trigger window shows the controls and the preview.

![The Trigger window with a transition of your own, its sliders and the preview](trigger-window.webp)

Under the controls is a preview with a progress slider (it shows two example pictures, not your show), the button Create example transition, which writes a small working file into the shaders folder, and Edit in shader editor.

If the file is deleted, has a mistake or does not compile, the deck switch uses the built-in transition that is chosen next to it, the Trigger window says why in red, and the show goes on. You repair the file and the next switch uses it. What the file can use and what it cannot is in the document docs/SHADERS.md of the project, in the section Your own transitions.

## Auto cycle {#auto-cycle}

Tick Auto cycle and choose a number of beats from 4 to 128. NyrexVJ then steps through the used decks by itself and changes at that interval. It is good for the quiet hour of a party when you want to hand the controls to somebody else.

## Working with decks {#deck-menu}

Right click a deck button. You can rename the deck, copy the current deck into it, fill it with a factory look, clear it or remove it. In the Presets tab a click on a factory look loads it into the current deck, and the button Fill the decks with factory looks puts 16 looks into the 16 decks in one go. Page Up and Page Down go to the previous and next used deck, and `Ctrl+1` to `Ctrl+8` and `Ctrl+Shift+1` to `Ctrl+Shift+8` jump to decks 1 to 16.

Decks are saved with a preset and with the session. [Presets and sessions](#presets) explains what exactly is stored.

# Layers and blending {#layers}

## The layer stack {#stack}

A deck has four layers. NyrexVJ draws Layer 1 first and every higher layer over it. Each layer has its own clip, opacity, blend mode, speed, scale, colours, colour grade, audio reactions and four effect slots. The effects of a layer only change that layer, the master effects change everything.

Click the layer name in the grid, or one of the numbers at the top of the Layer window, to select a layer. The Layer, Clip and Master windows then show its settings.

## Opacity and blend mode {#opacity-blend}

Opacity fades the layer from invisible to fully visible. A layer faded to zero is not drawn at all, so a hidden layer costs nothing. The blend mode decides how the layer mixes with what is below it. These are the 14 modes:

| Mode | What it does |
| --- | --- |
| Normal | The layer covers what is below, in proportion to its opacity |
| Add | Adds the light of both, a glow that never gets darker |
| Screen | Lightens like two projectors on the same screen |
| Multiply | Darkens, black stays black, white changes nothing |
| Subtract | Takes the brightness of the layer away from the picture below |
| Difference | Shows how much the two pictures differ, useful for outlines |
| Exclusion | A softer, lower contrast Difference |
| Overlay | Adds contrast to the picture below, using the layer as the pattern |
| Soft Light | A gentle version of Overlay |
| Hard Light | A strong version of Overlay |
| Lighten | Keeps the brighter of the two at every point |
| Darken | Keeps the darker of the two at every point |
| Color Dodge | Brightens the picture below strongly where the layer is bright |
| Linear Burn | Darkens the picture below strongly where the layer is dark |

> Tip: Black counts as nothing in Add and Screen. A bright clip on a black background layered with Add shows only its bright parts, which is what you want for most neon looks.

## Bypass, solo and stop {#bypass-solo}

Bypass skips a layer as if it were not there, with all its effects. Solo shows only the soloed layer. Stop removes the playing clip from the layer. All three are in the row of the grid and in the Layer window, and also reachable by OSC and MIDI.

## Buses, groups and the crossfader {#crossfader-mixer}

By default every layer lies in one stack and you see all of them. If you want to play two sides against each other, put layers on a bus. If you want to treat several layers as one, put them in a group. Nothing changes until you use one of these.

- **Bus.** In the Layer window, Bus puts the selected layer on Neutral (the default), Bus A or Bus B. The crossfader in the Master window, section Mixer, blends A and B. At the left only A is visible, at the right only B. Layers on Neutral are not touched by the crossfader and lie over the mix, for example a logo. With Neutral layers under A and B they lie under the mix instead.
- **Curve.** Linear keeps the sum constant. Constant power avoids the dip in the middle when A and B are different pictures. Both in the middle shows both sides fully when the fader is in the middle. Hard cut jumps from A to B at the middle.
- **Group.** In the Layer window, Group puts the layer in Group 1 or Group 2. In the Master window, section Groups, each group has a bus, an opacity, a blend mode, a bypass switch and four effect slots of its own. The effects act on the layers of the group together, not on the layers outside. A layer in a group takes the bus of the group. A group is drawn where its first layer is.
- **Monitor.** In the Mixer section, tick Monitor to see small pictures of A, B and the mix. They are drawn only while the tick is on and the mix is in use.
- **MIDI and OSC.** The targets Crossfader, Crossfader to A and Crossfader to B are in the list of Settings, Control like every other target.

A blend mode works inside the bus or the group of the layer. Put a layer with Multiply in the same bus as the layers it should act on. The crossfader does not change the deck transition: a deck still fades into the next deck as before, and the buses and groups of both decks are used while it runs. The position and the curve are the same in every deck, the groups belong to the deck.

## Moving, scaling and turning pictures {#transform}

Every clip, layer, group and the master can be moved, scaled and turned. Nothing changes until you use it.

- **Where.** In the Clip window, Clip transform moves the clip of the selected cell. In the Layer window, Transform moves the whole layer after its clip, and in the Master window, Transform and the Transform section of each group do the same for the master and for a group. The values are Position X and Y (a share of the picture, positive Y moves up), Scale, Rotation and the Anchor, the point the picture turns and scales around. A right-click on a slider resets it.
- **Order.** The clip transform comes first, then the layer transform, then the effects of the layer. A group and the master do it the same way before their own effects.
- **Transform as an effect.** Choose Transform in any effect slot to move the picture at that place in the chain, for example before a feedback effect or after a colour effect.
- **Fit mode.** In the Clip transform, Fit mode decides how a picture, a video or an input is fitted into the output: Fit keeps the whole picture, Fill covers everything and crops, Stretch ignores the proportions and Original size shows the pixels one to one. A shader clip is drawn at the size of the output, so the four modes look the same.
- **Gizmo.** In the Preview window, the box next to the label switches on a gizmo for the clip or the layer. Drag inside the frame to move, drag a corner to scale, drag the round handle to turn (Shift snaps to 15 degrees), drag the green circle to move the anchor, and double-click to reset.
- **Slice Transform.** Choose Slice Transform in an effect slot and pick a slice of an output. The picture of that place in the chain is put into the slice, with the fit mode of the effect, and cut by the mask of the slice. The effect finds the slice by a number that never changes, so it still works when you move, rename or reorder slices, and the picture follows when you move the slice. If the slice is deleted, the effect shows a warning and the picture passes through unchanged.
- **Smooth Transform.** Choose Smooth Transform in an effect slot to move, scale and turn the picture like Transform, but with a delay: the picture glides to new values instead of jumping. Glide is the time the picture needs to cover half of the way to the values below it (0 follows at once, 1 is four seconds; the slider is a curve, so short times are easy to set). It counts real seconds, so a glide looks the same at 30, 60 or 144 frames per second, it holds still while the show is paused, and it jumps to the values at once when the effect is switched on again, after Reset feedback, or when the slot was not used for a few frames. Position and rotation move in a straight line, scale grows or shrinks by equal ratios. Anchor and Fit mode are not smoothed. The values themselves are still set by hand: there are no MIDI or OSC targets for them.

Every transform that is not neutral costs one more picture pass, about as much as a simple effect. Strong reductions can look rough because no smaller copies of the picture are made. There are no MIDI or OSC targets and no sound reaction for these values.

## Reacting to music {#layer-mods}

The Layer window has two modulation slots under Audio reactivity. A slot takes a source (a band of the music, a macro, an LFO, the beat), a target (opacity, scale, speed, hue, brightness or saturation) and an amount. [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation) explain the sources.

# The Clip window {#clip-window}

## The selected clip {#selected-clip}

The Clip window shows the clip in the selected cell. If that cell is empty but the layer is playing something, it shows what the layer plays. At the top you see a picture of the clip, its name and its kind: video, image, shader file, 3D model, 3D scene, Spout input, NDI input, camera or plugin source. If no clip is selected the window asks you to select one in the deck or to click a clip in the Library.

![The Clip window with speed, scale, colours and the colour grade](clip-window.webp)

## Follow actions and transport {#clip-transport}

Under Transport the Clip window decides how the selected clip is started and what happens after it.

- **Trigger mode.** Normal starts the clip at every click. Toggle stops it with the next click on the same clip. Piano plays it only while you hold the pad, the key or the mouse button; a MIDI note off or an OSC value below 0.5 counts as letting go. The web interface and cues only start a clip.
- **Start mode.** Restart plays the clip from its In point at every trigger. Continue leaves a clip alone that already plays on the layer.
- **Quantize.** Deck setting uses the grid of the toolbar. Choose another grid and this clip waits for it alone, or choose Off to start it at once even when the deck waits for the bar.
- **Ignore column trigger.** The clip stays out of a column trigger. Clicking the clip itself still starts it.

Under Follow action you choose what the layer plays next and when. Then play offers Layer setting, Do nothing, Next clip, Previous clip, Random clip, First clip, Last clip and Clip number. After sets the time: the end of the clip, a number of beats or a number of clip frames, and Repeats repeats it up to 64 times. Empty cells are skipped. The end exists for video clips only, because other clips never finish.

The Layer autopilot offers the same list with Off in place of Layer setting and Do nothing, and it works for every clip of the layer that has Layer setting as its follow action. A start by hand, clearing the layer or switching the deck starts the time again. Random uses a seed that is saved in the preset, so the same seed gives the same order after the same start. Reset transport puts the clip back to the default values.

## Look and colour {#look}

The Look section has Speed and Scale. Speed runs from 0.1 to 4 times and changes how fast the clip moves, Scale zooms the clip from 0.25 to 4 times. Both belong to the layer, so they stay when you change the clip on that layer.

The Color section has two colours, A and B, a Swap button, a Rainbow switch and a Palette list. Generative clips use these two colours, so one click on a palette recolours a whole look. Under Grade you find Hue, Saturation, Brightness and Contrast for the layer, with Reset grade next to them.

## Controls of special clips {#special-controls}

Some clips add their own controls to the Clip window.

- Video clips show the playback controls described in [Video and image clips](#video).
- Shader files show their error messages and their own sliders, see [Your own shaders](#shaders).
- 3D models and scenes show their loading state and information about the model, see [3D models](#models).
- Spout, NDI and camera clips show the source selection and the connection state, see [Live sources: Spout, NDI and cameras](#live-sources).
- Plugin sources show the parameters of the plugin, see [Plugins](#plugins).

# Effects {#effects}

## Effect slots {#slots}

Every layer has four effect slots and so does the master. Effects run from slot 1 to slot 4, so the order matters: a blur before a colour change looks different from a colour change before a blur. The effects of a layer change only that layer, the effects of the master change the final picture.

Each slot is a coloured band like in Resolume with a small triangle, the list to choose the effect (type in the list to search it), the button B and the button X. The triangle folds the slot up and down, B bypasses the effect (the button lights up and the sliders turn grey) and X empties the slot. Under the band are up to four sliders and a row for the music reaction. With high contrast switched on the old tick box takes the place of B and X. A slider that you moved goes back to its default with a right click. Effects that draw in three dimensions carry a [3D] mark in the list.

Under the sliders of an effect sit **Opacity** and **Blend**. Opacity says how much of the effect shows over the picture before it: at 0 the effect changes nothing, at 1 it shows fully. Blend says how the effect is laid over that picture before opacity is applied. Normal shows the effect alone, Add brightens the picture with it, Multiply darkens, Difference shows where the two differ, and so on: it is the same list of 14 modes as the blend mode of a layer. A right click on Opacity sets it back to 1. Opacity can be played like a slider through MIDI, OSC and the API as `fx/N/opacity`, where N is the slot. The three transform effects have neither, and an effect in Gate mode shows as much as the music and the opacity allow together. Old projects open as before, because every effect starts with opacity 1 and Normal.

## Adding effects {#adding-effects}

- Open the Library, switch to Effects and click an effect: it goes into the first free slot of the selected layer. If all four slots are used, NyrexVJ says so.
- Drag an effect from the Library onto a slot to put it exactly there.
- Right click an effect in the Library to add it to a chosen layer or to the master.
- Choose an effect from the list in the slot itself.

![The Library tab in the Effects view](effects-library.webp)

## Reacting to the music {#effect-react}

Under the sliders of a slot you find a band list, a mode and a target. Pick Bass, Mid, High, Level or Kick (or a macro, an LFO, Beat or Bar) as the band. Then choose how it acts:

- **Parameter** moves one value of the effect, the one you pick as target, by the amount you set.
- **Gate** shows the effect only while the band is loud and fades it out in silence. The value you set decides how sensitive the gate is.

Gate is a fast way to make a strobe or a glitch that only hits on the beat.

> Tip: Put one slow LFO on a parameter and Kick on a second effect. The picture then has a calm movement and a pulse at the same time.

## Glass effects {#glass-effects}

Two effects make the picture look as if it is seen through glass. **Prism Glass** breaks the picture into prism facets: Facets sets how many, Refraction how far each facet bends the picture, Dispersion how strongly the colours split at the bend, and Shine how bright the edges are and how much they flash on the beat. **Frosted Glass** blurs the picture like frosted glass: Frost sets the blur, Grain adds fine grain, Milk lifts and veils the picture, and Beat Pulse makes the blur swell on every beat. Both have four sliders from 0 to 1 and are found in the Library under Effects.

## Feedback effects {#feedback-effects}

A feedback effect remembers the picture it made a moment ago and mixes it into the next one. That is how trails, echoes and tunnels are made. **Trails** and **Hue Feedback** have always worked like this. Four more effects are new, all in the Library under Effects, all with four sliders from 0 to 1:

- **Time Echo** leaves a fading copy of everything that moved. Half-life is how long the copy takes to fade to half (from 0.04 to 3 seconds), Distance and Angle push the copy away from where it was, and Softness blurs it a little.
- **Motion Smear** blends the picture slowly toward the new one, so fast motion smears. Smear is the half-life (0.01 to 1.2 seconds), Slide and Angle move the old picture sideways, and Detail lets more of the sharp picture through.
- **Feedback Transform** makes a tunnel. Half-life runs from 0.05 to 4 seconds, Zoom grows the trails above the middle and shrinks them below it, Rotate turns them, and Drift slides them along a direction that turns slowly. A kick adds a small zoom.
- **Accumulate** collects light over time. Exposure is the window (0.1 to 10 seconds), Mode chooses the way (the lower third averages, the middle third keeps the brightest, the upper third exposes: it builds up like a long photograph and can reach white), Gain makes the picture brighter before it is collected, and Kick Flush lets a kick wipe what was collected.

The half-lives are real seconds. They are measured from the time between two frames, so a trail lasts as long at 30, 60 or 144 frames per second, and it holds still while the show is paused. The old effects Trails and Hue Feedback are not changed unless Settings, Performance, Feedback has **Trails and Hue Feedback fade by time** switched on (it is off by default); then they fade by real seconds as well. Because feedback pictures hold 8 bit colour, a slow Trails can stop a few steps above black and leave a faint grey; the new effects round at random so that they fade all the way to black.

Two limits of the fade by time are worth knowing. A frame that takes longer than 0.1 seconds counts as 0.1 seconds in these effects, so after a hitch of a quarter or half a second a trail stays brighter than the clock says (a measured example: one second after a cut to black a trail that should be at 102 of 255 is at 135 after one frame of half a second). And at 60 frames per second and below, Trails and Hue Feedback with the fade by time stop at a faint grey, because the 8 bit picture cannot hold a step smaller than half a level. **Exact fade by time** in the same place (off by default, greyed out while the fade by time is off) removes both for Trails and Hue Feedback: a frame counts in full up to 0.5 seconds and the rounding is done at random at every frame rate. The picture then differs a little from the one without it, also at 60 frames per second, which is why it is off. The other four feedback effects have no such switch. All of this was measured on a software renderer and not on a graphics card.

**Freeze and Reset.** When a layer or the master has a feedback effect, the effect rack shows **Freeze feedback** and **Reset feedback**. Freeze holds every feedback picture where it is while the live picture is still drawn over it. Reset clears them at once. Freeze is not saved with the show, so it is off after a restart. Both can be mapped to MIDI and OSC (the controls Freeze feedback and Reset feedback under Master, ids `master/feedback-freeze` and `master/feedback-reset`) and appear in the web interface. Freeze does not hold the buffers of shader clips and shader filters; Reset clears those too.

**Memory.** Each feedback effect keeps one picture of the size of its layer. Under Settings, Performance, Feedback you see how many buffers are in use and how much memory they take. **Feedback budget** (256 MB at the start, 0 turns it off, at least 64 MB) is the most they may use together. When it is used up, a new buffer is made smaller (three quarters, half, down to a quarter of the picture) and the effect still works; if even that does not fit, the effect shows the live picture without trails until memory is free, and the page says how many buffers were refused. Changing the budget clears the feedback pictures once. **Reuse feedback buffers** keeps a released buffer for a few seconds so that switching an effect off and on does not ask the graphics card for new memory.

> Warning: With the default budget a four layer show at 4K output can have feedback buffers that run smaller than the picture. The trails then look a little softer. Raise the budget if you have the memory, or lower the layer resolution.

## Vibrance, Channel Mask and Slit Scan {#vibrance-mask-slit}

Three more effects are in the Library under Effects.

- **Vibrance** adds colour where there is little and leaves colours that are already strong alone, so a picture gets livelier without turning garish. Vibrance 0.5 changes nothing, higher adds colour and lower takes it away (from the strong colours first). Protect Skin keeps skin tones out of the change: 0 treats them like every other colour, 1 leaves them as they are. Mix blends the result with the picture before it. The Saturation of the master changes all colours by the same amount, Vibrance does not.
- **Channel Mask** cuts the picture by its own values. Channel picks the value: the slider is divided into five equal parts, Brightness, Red, Green, Blue and Alpha. Threshold says where the cut is, Softness makes the edge soft, and Invert swaps the kept and the cut part. What is cut becomes transparent: the layers below show through, and on the lowest layer or in the master chain it shows as black. It cuts with the picture it sits on. It does not load a second picture or a still image, so it is not the Mask effect of Resolume.
- **Slit Scan** reads one column of the picture and scrolls it across the screen, so movement is drawn as a streak. Slit says where the column is read (or the row, for up and down), Speed runs from 0.02 to 2 picture widths per second, and Direction is divided into four equal parts: left, right, up and down. The scroll moves whole pixels, so the picture stays sharp and the distance after one second is the same at 30, 60 or 144 frames per second. It holds still while the show is paused. It starts black and fills with the first seconds of the show. Like the feedback effects it keeps one picture per slot, follows the Feedback budget, stops with Freeze feedback and starts again with Reset feedback. If the budget has no room for the picture, the effect shows the live picture instead. If the budget makes the picture smaller, the scroll is no longer exact and the streaks blur quickly: raise the budget or lower the layer resolution. At the start budget of 256 MB the picture has the full size at 1080p and at 4K (at 4K one picture takes 31.6 MiB, so about eight feedback pictures fit); the test that checked this ran on a software renderer, not on a graphics card.

## Chroma Key and Edge Mask {#chroma-key-edge-mask}

Two more effects are at the end of the list of effects in the Library. Both cut the picture they sit on and make what is cut transparent, so the layers below show through, and on the lowest layer or in the master chain it shows as black. Neither loads a second picture, a file or a model.

- **Chroma Key** cuts a colour. Hue picks the colour (the slider runs once round the colour wheel; 0.33 is green, 0.66 blue and 0 red), Tolerance says how far from that colour the picture may be before it stays, Softness makes the edge between cut and kept soft, and Invert keeps only that colour and cuts the rest. The colour is judged without its brightness, so a dark and a bright green are cut alike. A picture that is half transparent is judged by its colour and keeps its transparency. There is no spill removal and no clean-up of the edge: a person in front of a green screen can keep a green fringe. Whether its options match the Chroma Key of Resolume was not compared.
- **Edge Mask** keeps the picture only where it has edges. Threshold says how strong an edge must be, Softness makes the limit soft, Width sets how far apart the points are that are compared (the width looks the same at 540p, 1080p and 4K), and Invert keeps everything except the edges. Flat areas are cut.

Both work with Opacity and Blend of the effect like every effect, and look the same at every frame rate. They were compared with a calculation of the same formulas on a software renderer (at most 1 level of 255 apart) and not on a graphics card.

## Your own effects {#own-effects}

Besides the built-in effects there are effects that you make or install yourself: node effects from the node editor (shown as Node: name) and ISF filters from your shader folder (shown as ISF: name). They work in the slots like every other effect. See [The node effect editor](#nodes) and [Your own shaders](#shaders). To keep a set of four effects together, save it as a chain, see [Effect chains](#generators/effect-chains).

# The Library {#library}

## Clips, effects and assets {#library-modes}

The Library tab of the Browser has three views. Clips lists everything you can put into a cell, Effects lists everything you can put into an effect slot, and Assets shows the files your own scenes can use. The search field at the top finds items by name.

![The Library tab in the Clips view](library.webp)

## Filtering clips {#filters}

In the Clips view a row of filters narrows the list: All, 2D, 3D, Models, Scenes, Spout, Media, Shaders, Generators and Live. Clips that were added in the current version carry a small mark that disappears with the next minor version.

| Filter | What it shows |
| --- | --- |
| 2D | Every clip that is not a 3D clip, so generative clips, images, videos and shaders |
| 3D | Clips with real 3D content, such as the built-in meshes, models and scenes |
| Models | Your own .glb and .gltf files |
| Scenes | Scenes you made with the Clip Creator |
| Spout | The four Spout input clips |
| Media | Your images and videos |
| Shaders | Your own shader files and ISF generators |
| Generators | Text clips and particle clips, including the built-in particle clips |
| Live | NDI input and camera clips |
| Favorites | The clips you marked with a star, from all of the above |

## Using a clip {#using-clips}

A click on a clip puts it into the selected cell and plays it. You can also drag it onto any cell, or onto a column header to put it into the selected layer of that column. A right click offers Put into the selected cell, Put into the next free cell of a layer, and for scenes Edit in the Clip Creator.

## Favorites and tags {#favorites-tags}

Right click a clip and choose Add to favorites. Favorites show a small diamond in the list and are all in the Favorites filter. Edit tags opens a small window where you type a word and press Enter to add it as a tag, for example `intro` or `red`. A clip can have 8 tags of up to 24 characters, and the window lists the tags that your library already uses so you can click one instead of typing it again.

The search field understands tags: a word finds clips by name and by tag, `tag:red` finds only clips with that tag, and `is:fav` finds only favorites. You can combine them, for example `is:fav tag:intro`.

Favorites and tags are saved in `library_meta.json` in the data folder, next to your own files, and not inside presets. They belong to the name of the clip. If you rename a file, the new name starts without a star and without tags. A file that cannot be read is kept as `library_meta.json.damaged` and you start with an empty list.

## Selecting several clips {#library-select}

Ctrl+click adds or removes a clip in the Library, Shift+click selects the range from the last clip. A bar under the list offers Mark as favorite, Remove favorite and Add tag to all. A normal click clears the selection and puts the clip into the selected cell as before. A clip that the project names but that has no file is not listed here, you find it in the [media manager](#video/media-manager).

## Replacing a clip everywhere {#replace-clip}

If you swap a video for a better version, you do not have to touch every cell. Right click the clip in the Library and choose Replace this clip everywhere, then pick the new clip. Every cell of every deck that plays the old clip then plays the new one. Layer, effect and mixing settings stay.

Tick Keep the playback settings of the cells if you want the speed, loop and start of each cell to stay as they are. The message afterwards says how many cells were changed. Undo (`Ctrl+Z`) takes the whole replacement back in one step.

## Files and folders {#library-files}

The bottom of the Library explains where your own files go and has buttons for each folder: models, media and shaders. Put the files there and press Scan again, or just drag them onto the NyrexVJ window. Create example shader writes a small shader that you can open in any text editor. The Assets view lists the models and textures that your scenes can use and the scenes you saved. [Files and the data folder](#files) shows where those folders are on your computer.

# Presets and sessions {#presets}

## Factory looks {#factory-looks}

The Presets tab starts with the factory looks. A click loads the look into the current deck, a right click lets you load it into another deck. There are 18: Neon Club, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube and Pop Art.

The button Fill the decks with factory looks puts 16 looks into the 16 decks, a quick way to have something for every mood.

![The Presets tab with the factory looks](presets.webp)

## Your own presets {#own-presets}

Under Save current look, type a name and press Save. A saved preset contains all 16 decks, with their layers, clips, effects, colours, the master, macros and LFOs and the tempo settings. The list My presets shows what you saved. A click loads a preset, and a right click gives Overwrite with current and Delete.

File, Save as preset does the same from the menu. Presets are small files in the presets folder, so you can copy them to another computer.

## The session {#session}

Besides presets, NyrexVJ keeps a session: the state of the program as you left it. On the next start it opens exactly like that, unless you turn off Restore last session on start in Settings, General. The session is saved every 30 seconds when something changed, and a rotating set of the last ten autosaves is kept in the recovery folder.

## Show packages {#show-packages}

A show package is one file that holds your current show and every file it uses, so you can take it to another computer on a USB stick. It ends in `.nyxshow`. Use it when you play at a venue, when you move to a new computer or when a friend should open the same show. Presets and sessions alone only remember clips by name; a package brings the clips themselves.

**Making a package.** File, Export show package opens the Show package window on the Export tab.

1. Give the show a name and, if you like, notes for whoever opens it.
2. Choose where to save. The button Suggest a place fills in a file in the shows folder of the data folder. The ending `.nyxshow` is added if it is missing.
3. Open Presets to pack too and Venue setups to pack too and tick what should travel with the show. Pack the cue list and Pack the timeline add those two files.
4. Press Check what goes in. NyrexVJ looks through the show, finds every clip and effect it uses and lists the files: the kind, the size, what needs the file and a field for a note.
5. Press Create the package. A progress bar shows the work and Cancel stops it, leaving no half written file.

Files that are missing, too large for a package or have a name that cannot be used are listed and left out, and you see why. Nothing is replaced behind your back, and built-in clips and effects are not packed because every NyrexVJ has them.

**Source and licence.** NyrexVJ cannot know whether you may pass a file on. Write where a file comes from or its licence in the last column. The note is stored in the package and shown to whoever imports it, and the window tells you how many media files have none.

**What is never in a package.** Plugins are never put into a package. The package only lists their names, and the other computer must have them installed. This way opening a package can never start code that came from the package. Live sources such as Spout, NDI and cameras are listed too, but they come from the other computer.

**Opening a package.** Use File, Import show package, or drop a `.nyxshow` file on the NyrexVJ window. The window opens on the Import tab and checks the package. It tells you, file by file, what would happen: will be added, already here and the same, you have a different file, not in the package, or the name cannot be used. Nothing is changed until you press Import.

If a file with the same name is already on your computer you choose what happens:

- Keep mine leaves your file alone. This is the default.
- Keep both copies the new file under a name such as `loop (2).mp4` and changes the show to use it.
- Replace mine, save it first copies your file to the `show_backups` folder and then replaces it.

Two more ticks, Also replace my cue list and Also replace my timeline, are off by default. A replaced cue list or timeline is used after the next start of NyrexVJ.

When the import is done you see how many files were added, renamed, replaced and kept. Open the show makes it the current show, and Open the folder with the saved files shows your old files if you chose Replace. If anything goes wrong halfway, everything is put back as it was and the window says so.

**Clips that are missing.** If a clip or effect of the show is not in the package and not on your computer, its cell stays empty and the window lists it. NyrexVJ never puts a different clip there. If the files are on a drive you have, use Find missing files: point to a folder, for example the original media drive, and NyrexVJ searches it. Only files that are exactly the same as the ones the package knew are ticked. A file that only has the same name is shown, not ticked, and marked that its content cannot be checked, so you decide. Press Copy the ticked files to bring them in.

**Safety.** A package is only data. Every file in it has a checksum that is checked before anything is moved into place. File names must be plain names without folders, and the folder is chosen by the kind of file, so a package cannot write outside the data folder. Only the usual file endings of each kind are accepted, every kind has a size limit, and files are stored without compression, so a small package cannot unpack into something huge. A package from a newer version of NyrexVJ, a package that is cut off or damaged and a package with anything that does not add up is refused, and nothing on your computer is changed.

![The Show package window](show-packages.webp)

## Community packages {#community-packages}

A community package is one file that ends in `.nyxpack`. Somebody made presets, shaders, node effects, masks, venue setups or a plugin and put them into it so you can install them in one step, update them later and remove them again. It is not the same as a show package: a show package moves your own show to another computer, a community package is something you install from somebody else.

**Installing a package.** File, Install community package opens the Community packages window on the Install tab. You can also drop a `.nyxpack` file on the NyrexVJ window.

1. Type or paste the path of the file and press Check package.
2. Read the top of the page: the name and version, the picture the author added, who made it, the licence, which NyrexVJ versions it was made for, and the fingerprint of the file. If the author published a fingerprint, compare it. A different value means the file is not the one the author made.
3. Open Licence text to read the licence the author wrote down.
4. Under What will happen you see every file and what would be done with it: will be added, will be updated, already installed and unchanged, you already have this file, or a different file with the same name. Nothing is changed yet.
5. Read the hints above the table. Red hints stop the installation and say what to do. Yellow hints need your consent or are good to know.
6. Press Install package. A progress bar shows the work and Cancel stops it.

**What can stop an installation.** A package that was made for other versions of NyrexVJ, a package that needs another package you have not installed, a package that needs a newer version of another package than you have, a package that would break a package you already have, a file that another package owns and a folder that sits where a file should go. Each of these is explained in plain words in the window and nothing is installed until it is solved.

**Files that differ.** If you already have a file with the same name but other content, the installation does not go on until you choose. Keep my files leaves yours alone and does not install the package's copy. Replace my files, mine are saved first moves yours to the `package_backups` folder and then puts the new one in place. A file that is exactly the same is left alone.

**Older versions and updates.** If a newer version of the package is already installed, the window says so and asks you to tick Install the older version anyway. If you install a newer version, it is an update: the old files of the package that the new version no longer has are moved to the backup, and files you changed yourself stay where they are. If something goes wrong halfway, everything is put back as it was and the window says so.

**Shaders.** A shader is a small program that runs on your graphics card. A faulty one can make the picture stutter or freeze. The window tells you how many shader files a package has. Only install shaders from authors you trust.

**Plugins.** A package can hold a plugin. A plugin is a program that runs inside NyrexVJ with the same rights as NyrexVJ, so the window asks you to tick I trust the author and want to install this plugin, and does not go on without it. Even then the plugin is only copied. It stays switched off until you switch it on yourself in Settings, Plugins, where the usual safety rules apply: the time budget, the crash marker and safe mode. A package can never switch a plugin on, and a plugin that was stopped for crashing stays stopped. A plugin has to be switched off before you update or remove it. `--no-plugins` still switches all plugins off for a run.

**Seeing and removing what is installed.** The Installed tab lists the packages with their version, author and licence and the files that belong to each. Remove... moves the files of a package to the `package_backups` folder instead of deleting them. A file you changed after installing it stays. A package that another package needs cannot be removed. Open backup folder shows what was moved.

**Making a package.** The Create tab packs a folder. The folder needs a `pack.json` with the id, name, version and licence, and can have the folders `presets`, `shaders`, `nodes`, `masks`, `venues` and `plugin`, a `preview.png` and a `LICENSE.txt`. The id uses lower case letters, digits and `-`, `_` or `.`, and the version has up to four numbers such as `1.2`. Dependencies list the ids and the oldest version of other packages the package needs. Type the folder and where the package should be saved, tick Replace the file if it exists when a package of that name is already there, and press Create package. Problems in the folder are listed and nothing is written until they are fixed. Videos, models and scene packs do not go into a community package, use a show package for them.

```json
{
  "id": "neon-starter",
  "version": "1.2",
  "name": "Neon Starter Pack",
  "author": "Your name",
  "description": "A few presets and a glow shader.",
  "license": "MIT",
  "nyrexvj": { "min": "0.40", "max": "" },
  "dependencies": []
}
```

**Safety.** A package is only data. Every file has a checksum that is checked before anything is moved into place. File names must be plain names without folders and the folder is chosen by the kind of file, so a package cannot write outside the data folder. Files are stored without compression and every kind has a size limit, so a small package cannot unpack into something huge. A package that is cut off, changed, too large, in a newer format or in the wrong format is refused and nothing on your computer is changed. Packages are not signed: the fingerprint shows that a file is the one somebody published, not that its content is safe. There is no online catalogue, you get a package from somebody and install it yourself.

![The Community packages window](community-packages.webp)

## Importing from Resolume (ResoPort) {#resoport}

ResoPort reads a composition that Resolume saved (a file that ends in `.avc`) and builds a NyrexVJ composition from it. Open it with File, Import Resolume composition (ResoPort)..., or drop an `.avc` file onto the NyrexVJ window.

1. Type or paste the path of the `.avc` file. If the media of the composition lie in another place, enter that folder in the second field. Press **Check file**.
2. Read the report. It says which Resolume version made the file, how many clips will be imported, and what will not be: media that were not found (the first names are listed), files that NyrexVJ cannot play, generator clips and clips from other sources, effects, layers beyond the fourth, decks beyond the sixteenth, clips outside the four layers and eight columns, blend modes that NyrexVJ does not know, and a picture size that NyrexVJ does not have. Nothing has changed yet. Under **Everything in the file that is not imported** you see every effect with its values and every kind of element that ResoPort did not read, all of them (the list is complete up to 4,096 kinds). The section **Automation, generators and settings in the file** lists the parameter envelopes with their points, the Wire and FFGL generators and the settings of the composition, which are read and not taken over, and says which of ten areas (outputs, slices, mapping, masks, warping, dashboard, MIDI, OSC, DMX, show timeline) were looked for and not found. **Save report** writes all of it, with one line for every cell, to a file without importing. The block **Conflicts, cells that are not placed and values taken over by name only** lists, before you import, every layer or layer group whose blend mode is taken over by its name only or has no counterpart, the cells that cannot be placed (up to 64 lines, the rest is counted), a tempo outside 40 to 240 BPM and deck names that are cut to 40 bytes, so that nothing is approximated without a line. With Replace it also names the open composition that is replaced.
3. Press **Import**. The media that were found are copied into the library. If **Save a backup of the open composition as a preset** is ticked (it is by default), the open composition as it was when you pressed Import is then saved as the preset `ResoPort backup <date time>`; if that fails, the copy is undone and nothing is changed. Then the composition is built. A report is saved after every import. Position X and Scale of the Resolume transforms are only listed, unless you tick **Also take over position and scale values that are only approximate**; that is off by default and works only where the same transform sets no Position Y, rotation or anchor, because nothing in the files shows what those mean.

**What is taken over:** media clips (videos and images) at the same layer and column, the opacity and blend mode of each layer, the layer groups the first four layers belong to (up to two, with their blend mode and opacity), the names of the decks, the name of the composition, the tempo (when the file has one between 40 and 240 BPM; the files of Resolume that were read store none, then the tempo of the open composition stays) and the picture size (when NyrexVJ has the same size). **What is not taken over:** effects (also those on a layer group), generators, clips from other sources, groups beyond the second, and every other Resolume setting; they are counted in the report so that you know what is missing. The transform (Position Y, rotation, anchors) and the clip transport (type, start and stop, tempo sync) are read and listed with their values, but not taken over; Position X and Scale are taken over as approximations only with the option above. Loop, speed, reverse, quantize, trigger, fit and the opacity and blend mode of a clip are not in the files that were read, and the report names them as not read. A blend mode whose name NyrexVJ does not know becomes Normal and is named in the report. Of the blend modes, only Alpha and Add appear in the Resolume files that were read and are marked exact; the other fourteen names that NyrexVJ knows (Normal, Over, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge and Linear Burn) are taken over by their name as before, are marked approximate in the report and are listed in the conflicts, because no file shows how Resolume spells them or what they look like.

ResoPort looks for each medium next to the `.avc` file, at the path that Resolume recorded, and in the extra folder. A medium that is not found leaves its cell empty; put the media next to the file and check again. A link (a symbolic link) with the name of a media file is not used; the report counts such links, so copy the file itself to a normal place. Files with the same size and the same content are copied once, and every cell that used one of them uses that file. DXV movies are copied like any other file and are then handled by the DXV to HAP setting described in the chapter on video clips.

> **Import replaces the composition that is open**, like loading a preset. One Undo brings back the clips, layers, groups and deck names, and for Replace also the name, the tempo and the picture size of the composition. After the import the window offers **Restore the composition from before the import**; that is a step that Undo takes back, and it is kept in memory only until the next import. The preset `ResoPort backup ...` is the copy on disk; a loaded preset gets the name of the preset. NyrexVJ keeps the newest five of these presets.

The reports are files named `<date time> <name>.json` and `.txt` in the folder `resoport-reports` of the data folder (File, Open data folder); the newest 20 are kept. They name the version of the Resolume file, how every kind of object was handled (exact, approximate or not supported, with the reason), the result for every cell, the effects with their values, and the kinds of elements that were not read. Nothing in them is run. What a Resolume file becomes is described in `docs/RESOPORT.md`.

**Check a file from the command line.** `NyrexVJ --resoport-check "show.avc"` reads the file, looks for its media next to it (add `--resoport-media "folder"` for every other folder), writes the same two report files as an import (to `--resoport-out "folder"` if you give one) and prints the counts and the list of conflicts. It imports nothing and changes no preset, no library file and no open composition. Exit code 0 means that the report was written, 1 that the file could not be read. It was run on Linux; the Windows program is a GUI program and may print nothing in a command prompt, but the report files are written either way. `docs/RESOPORT_MEASUREMENT.md` has the steps and a report sheet for running your own show through it.

**Pack files, avc2 files and archives.** ResoPort reads `.avc` files only. A file that ends in `.pack` or `.avc2` is not supported, because the format of those files is not documented and nobody has checked it against a real file, so NyrexVJ does not guess what is inside. When you type the path of such a file, drop it onto the window or give its name on the command line, the ResoPort window says so: it shows the file name, what kind of container the first bytes of the file show (zip, tar, xz and a few others, or "not recognised"), why nothing is imported and what to do. Nothing is imported or changed. The same notice appears for a `.zip`, `.tar`, `.tar.xz` or `.txz` archive, and for a file named `.avc` that is really an archive. To use the content now, open the composition in Resolume and save it as an `.avc` file, or unpack the archive with another program and import the `.avc` file inside. **List the contents (nothing is imported)** in the notice, or `NyrexVJ --resoport-inspect FILE` on the command line, prints the container, the files inside with their sizes and the `.avc` files, under the same safety rules and limits as any archive: an archive with a path that leaves its folder, a name Windows cannot hold, a link or an implausible size is refused as a whole. The list has names and sizes only; read it before you send it to anyone, because folder names can show a client or a venue. If you want support for `.pack`, send the maintainers that list and, if you are allowed to, a small file.

> Note: ResoPort was written from two real Resolume files (Arena 7.22.4 and a file made by a script that names 7.29.0), a few sample files of Arena 7.22 and test files. It was not tried on a large show composition or on other versions of Resolume. Check the result before you rely on it, and tell the maintainers what it got wrong.

## Undo and redo {#undo}

Edit, Undo and Redo, or `Ctrl+Z` and `Ctrl+Y` (`Ctrl+Shift+Z` also redoes), step through your changes to sliders, clips, effects, groups, LFOs, deck settings and decks. In the timeline and the node editor the same keys work on their own history while those windows have the focus.

- **What a step holds.** A step is the set of changes you made between two pauses of 0.35 seconds, or one action that changes many things at once: Move or Copy of selected cells, Settings for all selected clips, Use the marked clip everywhere, Replace a clip everywhere, Apply of an effect chain, a paste, and a change of the order of the effects. One Ctrl+Z takes such an action back as a whole.
- **Only what you changed.** Undo puts back the parts that the step changed (a layer, a group, the master, an LFO, the deck settings, a deck name) and only where the part still has the value that the step left. A part that was changed again later, by you in a later step or by someone else in a shared session, stays as it is, and the message names how many parts were kept. If nothing in a step can be put back, the step is dropped and the next Ctrl+Z goes one step further.
- **Not part of undo.** Playing a clip, triggering a column, clearing a layer, the crossfader, the macro knobs, the sound mixer and the tempo are performance actions. Undo and Redo never start or stop a clip, and they never undo the clip that is playing: the playing column of every layer stays as it is.
- **Files are never touched.** A step only moves references in the project. Undo does not delete, move or rename a media file, and it does not add or remove an entry of the library. If a step would put back a clip that is not in the library any more, that cell stays empty.
- **How far back.** Up to 64 steps and about 16 MB of memory. The history is not saved: closing the program or the project forgets it, and a saved project does not change because of it. Loading a preset or a project is one step that you can undo.
- **Only on the main window.** Undo, Redo, Copy and Paste work while the deck, layer, master and library windows have the focus. They are off while a text field is active, while the Clip Creator, the node editor or the timeline has the focus, and while the program waits for a new shortcut. MIDI, OSC, DMX and the control interface have no target for Undo, Redo, Copy or Paste, so a controller can never take your work back by accident.

## Copy, paste and change the order {#clipboard}

- **Cell.** Right click a cell, Copy cell, or select it and press `Ctrl+C`. The cell goes to the clipboard with its clip, loop, speed, trigger settings and clip transform. Right click another cell, Paste cell, or select it and press `Ctrl+V`.
- **Layer.** Right click the name of a layer in the deck, Copy layer or Paste layer. The whole layer is copied with its clips, settings and effects, and a paste replaces the layer that you chose. The playing column of the target layer stays if it still has a clip there and stops otherwise.
- **Effect.** Right click the effect list of a slot, Copy effect or Paste effect. Paste effect replaces that slot. `Ctrl+V` puts a copied effect into the first empty slot of the selected layer and says so if all four slots are in use.
- **Order of the effects.** Drag the tick box of a slot (in the flat look the small arrow at the left) onto another slot, or use Move up and Move down in the right click menu. The effects before and after move along, and Ctrl+Z puts them back.
- **Moving a cell.** Drag a cell onto another cell as before to copy only the clip. Hold `Shift` while you drop to move the cell with its settings; whatever was in the target cell is replaced. A cell that is playing stops when it is moved.
- **What is on the clipboard.** Plain text that starts with `nyrexvj-clipboard`, so you can also paste it into a text editor to look at it or keep it. It holds clip names, not files. A paste into another project leaves a cell empty if its clip is not in that library and says how many; a single cell whose clip is not in the library is refused. The paste never adds a clip to the library, never copies a file and checks every value against its range. Text that is not from NyrexVJ, from a newer version or larger than 1 MiB is refused with a message and changes nothing.

# The Master window {#master}

## Level and blackout {#level-blackout}

Level at the top is the brightness of the final picture from 0 to 1, a master fader. Blackout turns the whole picture black at once and back again, also with the key `B`. It is the emergency stop of your show and it is available by MIDI and OSC as well.

![The Master window with level, blackout, resolution and the colour grade](master-window.webp)

## Resolution {#resolution}

The Resolution list sets the size of the final picture: 960 x 540, 1280 x 720, 1920 x 1080 (the default), 2560 x 1440 or 3840 x 2160. A smaller size is easier on the graphics card; 3840 x 2160 has four times the pixels of 1920 x 1080 and needs about four times the graphics memory and fill rate, so try it on your graphics card before a show. A project saved with 3840 x 2160 opens as 1920 x 1080 in an older version. The output windows scale the picture to their own size, so the resolution here is the quality of what is rendered.

## Grade, reactions and effects {#master-sections}

The Grade section has Hue, Saturation, Brightness and Contrast for the whole picture, and Reset grade. Audio reactivity works like the slots of a layer. The Macros and LFOs section holds the eight macro knobs and four LFOs, see [Macros, LFOs and the beat grid](#modulation). Effects are the four master effect slots, see [Effects](#effects).

> Tip: Use the master effects for things that should always be on, like a slight bloom or a vignette, and the layer effects for the looks you change during the show.

# Audio and music {#audio}

## Choosing a source {#sources}

Choose the source in the Audio input window at the bottom, or in Settings, Audio, or the Audio menu.

| Source | What it listens to |
| --- | --- |
| System audio | Whatever your computer plays, for example Rekordbox, Serato, Spotify or a browser. On Linux this is System audio (default output) and every monitor source of PulseAudio or PipeWire |
| Input | A microphone or a line-in. On Linux Default input and every other PulseAudio or PipeWire source |
| Demo signal | A built-in beat, so you can build looks without music |
| Off | Nothing. Clips and effects follow the BPM clock instead |

The Audio window is a tab in the tab bar of the Browser. It shows the live spectrum, the meters for Bass, Mid, High and Level, the beat detection and a detected tempo. If the chosen device delivers no sound for a few seconds, the Audio input window and the status bar say so and suggest to play something or to pick another source.

![The Audio window with the spectrum and the Bass, Mid, High and Level meters](audio-tab.webp)

## Analysis settings {#analysis}

Gain raises or lowers the level that the analysis sees, Smoothing makes the bands calmer, and Beat sensitivity decides how easily a beat is found. They are in the Audio window and in Settings, Audio. If the meters hit the top all the time, lower the gain; if the beat is found in every sound, lower the sensitivity.

Detected tempo shows the estimate, and Use takes it over as the tempo. Sync BPM to audio keeps the tempo locked to the detected beat all the time. It works best with music that has a clear kick. For a steady show with a DJ it is often better to tap the tempo yourself or to follow a clock, see [Show sync and timecode](#sync).

The same page has a section **Beat tracking** with three more things. The box **Beat tracking** chooses the method: **Classic** is the detector that was always there, **Improved** adds a tracker that finds the tempo from every hit of the last ten seconds, so one missing kick does not break it. It shows whether it is locked, the tempo confidence and the beat confidence, and while it is locked the beats come on a steady grid that goes on through a short break and stops after a second and a half of silence. Classic stays the default, and with it nothing is different from the version before.

With Improved on, **Audio latency** (-250 to +250 ms) moves the beats earlier with a positive value and later with a negative one. Use it when your audio interface or a loopback is late, and look at the picture next to the sound until they agree. **Bass and mid split** and **Mid and high split** move the borders of the three bands, 150 Hz and 2000 Hz at the start, for both methods. **Channel** chooses Mix, Left or Right for devices that have two channels; the box is grey for the demo signal and for inputs that cannot do it, and a change restarts the capture of the device.

> Note: the tracker was tested with synthetic tracks and not yet with real DJ mixes or on Windows. A track without a steady beat gets a low confidence, and below a quarter of it the beats come from the classic detection again.

![The Audio page of the settings](settings-audio.webp)

## More inputs and a mix {#multi-input}

Up to four audio inputs can run at the same time, for example the mixer of the DJ, a microphone and the system audio. Input 1 is the one you already use and keeps its settings. Open **More inputs and mix** in the Audio window or in Settings, Audio, pick a device for Input 2, 3 or 4 and set its **Gain**. Switch an input off with Off. The choice is kept for the next start.

Two choices say what each input does:

- **Drives the show** is the input, or the mix of all inputs, that the rows Bass, Mid, High, Level and Kick follow. The show also takes its tempo and beats from it (Detected tempo and Sync BPM to audio).
- **Recorder source** is the input that goes into a recording. It cannot be changed while a recording runs.

Every input also has five sources of its own, **Audio 1 Bass** to **Audio 4 Kick** (Bass, Mid, High, Level and Kick for each of the four inputs). They are in every list of sources after Person count and always follow their own input, whatever Drives the show says. So a microphone can move one effect while the music moves another. An input that is off or lost gives 0. An offline render never uses them, because it does not listen to a live device.

**In mix** decides whether an input goes into the mix. The mix puts the inputs together at 48 kHz. Two devices never run on exactly the same clock, so the program speeds one of them up or slows it down by up to 2 percent to keep a small buffer of about 60 milliseconds filled, and converts with a simple method. That is good for the analysis. For the best sound in a recording choose one input as the Recorder source: it is written with the sample rate of the device, while a recording of the mix is written at 48 kHz.

With **Connect lost devices again** on (the default), the program looks for a device that is lost or not plugged in while the show goes on and connects it when it is there, after 1, 2, 4 and 8 seconds and then every 15 seconds. The picture never waits for it. Half a second after an input is lost its bands go to 0, and when it was the input that drives the show, the show follows the BPM clock until the device is back. A device that you chose in the last session and that is not plugged in now is kept and connects when it appears.

> Note: several inputs were tested with simulated devices and with the demo signal, not yet with several real devices, a real USB interface that is unplugged or on Windows.

## Making visuals react {#making-react}

Reactivity is set in three places:

- The Layer window has two slots that move opacity, scale, speed, hue, brightness or saturation with a band.
- The Master window has the same slots for the final picture.
- Every effect slot has a band and a mode, see [Effects](#effects/effect-react).

Bass, Mid, High and Level are the strength of those parts of the spectrum from 0 to 1, Kick is a short pulse on the bass beats. Choose Bass for slow breathing, Kick for hits, High for sparkle.

Some clips draw the real sound: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp and the Oscilloscope effect show the real spectrum or waveform. Without an audio source they run on a virtual beat that follows the BPM.

> Warning: System audio capture listens to everything your computer plays, including notifications. Close chat programs and mute system sounds before a show.

# Macros, LFOs and the beat grid {#modulation}

## Sources besides the music {#more-sources}

Every place that can follow Bass, Mid, High, Level or Kick, which are the two slots of a layer, the master and every effect slot, can follow three more kinds of source.

| Source | Value |
| --- | --- |
| Macro 1 to 8 | The position of a knob that you turn by hand |
| LFO 1 to 4 | A tempo synced oscillator |
| Beat | A ramp from 0 to 1 over one beat |
| Bar | A ramp from 0 to 1 over one bar |

## Macros {#macros}

The Master window has a section Macros and LFOs with eight macro knobs. One macro can drive many values at once: choose Macro 1 as the source in several places, then one knob moves them all. Each macro can be mapped to a MIDI controller in Settings, Control, or set over OSC at `/nyrex/macro/1` to `/nyrex/macro/8`. Reset macros sets all knobs back.

## Dashboard: knobs with curves {#dashboard}

The Dashboard turns the eight macros into named knobs. One knob moves up to 16 controls at once, and each control has its own range, direction and curve. Open it with Timeline, Dashboard.... The knobs are the same eight macros as in the Master window, so Macro 1 to 8 as a source and `/nyrex/macro/1` to `/nyrex/macro/8` over OSC work as before.

**A knob.** Each knob has a Name (up to 24 characters), a Value slider, a Scope, a Source and the controls it moves. The value of the knob is the macro. MIDI, OSC, the Show timeline and your hand move it through the control `macro/1` to `macro/8`.

**Source.** Hand, MIDI, OSC or timeline means the knob stays where you or a controller put it. You can also choose a band of the music or an LFO, then the knob follows it. Input from and Input to set the part of the knob that counts: below the first value the controls stay at their start, above the second at their end. The two values keep a distance of at least 0.01.

**Scope.** Project works on any control all the time. Deck works on any control but only while that deck is shown. Layer moves only the controls of that layer, and Master only the master and the mixer. A control outside the scope is refused and shown as Outside the scope.

**The controls of a knob.** Add a control... opens a list with a search field. Every control has Output from and Output to (the range it is moved through), Invert and a Curve. The curve starts as a straight line. Drag a point to bend it, double-click to add a point, right-click a point to remove it, and choose how it runs to the next point (Hold, Linear or Smooth). The first and the last point stay at the ends, a curve has at most 8 points, and a star next to Curve means it is not a straight line. The result is the value of the knob, put through the curve, turned around if Invert is on, and mapped into Output from and Output to. Switches go on above one half.

**Who wins.** What you move by hand wins over everything. A control that you move by hand is shown as Moved by hand and stays with you until you press Give back (or Give back all). The Show timeline comes second, a control that a lane holds is shown as The timeline moves it. The knobs come last. Changing the deck or editing a knob gives all controls back.

**What a knob refuses.** A knob cannot move itself, another macro, or a knob that would move it back, because that would be a loop (Would loop). Two knobs cannot move the same control (Another knob moves it), the same control cannot be added twice, and triggers and the tempo cannot be moved by a knob. A control of a deck that is not shown waits (Waits for its deck). A PC that follows another PC through network sync does not move controls with knobs.

**Saving.** The knobs are saved together with the macros, in presets and in the project, and they are the same for every deck. A preset from an earlier version has no knobs and loads as before. The knobs are not part of the undo history and they are not shared in a collaboration session, only the LFOs are.

## LFOs {#lfos}

An LFO is a repeating movement. NyrexVJ has four, with the shapes Sine, Triangle, Saw, Square, Random and Smooth random. The cycle runs from a quarter beat to 32 beats, and the phase sets where in its cycle the LFO starts. Because an LFO counts beats, Tap, Resync, Pause and the tempo move it along and a sweep never drifts off the beat.

## Tempo and the beat clock {#tempo}

In the transport bar you find the BPM field with the buttons minus, plus, /2 and x2, then Tap and Resync, then Play, Pause and Stop. Tap sets the tempo from your taps, also with the `Space` key. Resync restarts the beat count at 1, which is useful when the picture is off by a beat. Play lets the clock run again, Pause freezes the tempo clock and all clip motion, and Stop pauses and restarts the beat count at 1. The tempo can also come from the audio, from MIDI clock, from timecode, from Pro DJ Link or from Ableton Link, see [Show sync and timecode](#sync).

## The beat grid {#beat-grid}

The beat grid is in the Trigger window, under Beat grid.

- Beats per bar, from 2 to 8, sets how long a bar is.
- Nudge with the buttons for earlier and later moves the grid by a sixteenth of a beat. Use them when your beat is slightly off the music.
- Snap to beat aligns the grid to the nearest beat without changing the count.
- Bar start here makes the nearest beat the first beat of a bar.

> Tip: When the visuals hit in the wrong place of the bar, press Bar start here exactly on the downbeat of your music.

# Video and image clips {#video}

## Adding files {#add-media}

Put images and videos into the media folder, or drag them onto the NyrexVJ window. Dragged files are copied into the folder in the background, up to 256 MiB each, and appear in the Library under Media. Images are PNG, JPG, JPEG, BMP, TGA and GIF (first frame). Videos are MP4, MOV, M4V, MKV, AVI and WEBM. At most 128 media clips are listed.

Images with transparency keep it, so a logo with soft edges lies over the layers below without a halo. The picture is fitted into the layer with its own proportions and nothing is stretched. The Scale slider zooms it. The sound of videos plays only when you turn on [Clip sound](#video/clip-sound).

## FFmpeg {#ffmpeg}

Video clips need the FFmpeg libraries. If they are missing, the Clip window shows Set up FFmpeg. In Settings, Performance, the button Download and set up FFmpeg downloads a ready-made LGPL build into the NyrexVJ folder, checks its checksum and licence and never touches an FFmpeg that is already installed. Nothing is downloaded unless you press the button. You can also copy the library files into the folder by hand. HAP, H.264, HEVC and other codecs then play.

## Playback controls {#playback}

Every video cell has its own play head. In the Clip window you find these controls:

| Control | What it does |
| --- | --- |
| Play and Pause | Starts and stops the video |
| Step back and forward | Moves one frame |
| The position slider | Scrubs to any point |
| In point and Out point | Limits the part of the video that plays |
| Loop mode | Loop, Ping-pong, Once and hold the last frame, or Once and then disappear |
| Clip speed | From minus 4 to plus 4 times, negative values play backwards |
| Clip length in beats | Plays the range from In to Out in exactly this many beats, following the tempo |
| Reset playback | Back to the defaults for this cell |

Backwards playback decodes short pieces in advance. Videos with long keyframe intervals need more processor time and memory for it. A video that plays in several layers shares one decoder.

## Clip sound {#clip-sound}

Video clips and audio files can play their sound through NyrexVJ. It is off by default and changes neither the picture nor the analysis of your music. Open it with Timeline, Clip sound....

**Turning it on.** Tick Play sound from clips and choose the Sound output. Default output follows the choice of your system. A video then plays its sound whenever it plays on a layer. An audio file in the media folder (WAV, MP3, FLAC, OGG, Opus, M4A or AAC) shows up in the Library as `Audio: name`. Put it into a cell like any other clip: it plays its sound and shows no picture. Without a sound card, the entry Simulated output (no sound device) lets you try everything.

**The sound follows the clip.** Position, speed, loop, In and Out point and pause of the clip decide where the sound is. After a scrub, a loop or a jump the sound starts again at the right place, and small differences are caught up by playing a little faster or slower, which you cannot hear. A clip at double speed sounds an octave higher. A clip that plays backwards, is paused, has ended or sits on a hidden layer is silent. If you only want the sound of a clip, use an audio clip.

**The mixer.** The window has a strip for each of the four layers, for the two groups and for the master. Each strip has Level (from silent to +12 dB), Mute, Solo (not on the master), Low, Mid and High (plus or minus 12 dB) and a Filter, either Low-pass or High-pass with a Cutoff. Solo on a layer silences the other layers, Solo on a group silences the layers outside it. The master has a Limiter that holds the sum under its Ceiling, so a loud mix does not clip. The meter beside each strip shows its level. Under Details you see for every layer how far the sound is off the picture, how often it had to jump, how many gaps there were, the load of the mixer and how many samples the limiter turned down or, with the limiter off, had to cut.

**Output delay to make up.** NyrexVJ sends the sound earlier by the delay that the output reports. For a delay it cannot know, such as Bluetooth speakers, raise Output delay to make up until sound and picture meet: raise it if the sound comes too late, lower it if it comes too early.

**Effects.** Group 1, Group 2 and the master each have an Effects section with a compressor, a delay and a reverb, always in this order. Every effect is off by default. Bypass switches the whole chain to the unchanged sound without a click, and Dry/Wet of an effect at 0 plays the sound as it is. The four layers have no effects of their own, so put a sound into a group first.

**Controls.** Every level, mute and solo has a control id, `sound/layer/1/level` and so on, so MIDI, OSC, the Show timeline and the Dashboard can move them. The same is true for every effect setting: `sound/group/1/fx/delay/mix`, `sound/group/2/fx/reverb/size`, `sound/master/fx/compressor/threshold` and so on, 20 per chain. Right click a slider or a switch in an Effects section to learn a MIDI control and to see the OSC address. A change by hand is one step in the undo history; a value that the Show timeline writes is not. The effect settings are not shared in a collaboration session. Bring a project that you save with effects to a program older than 0.108 only with a copy: that program drops them. A project that has effects from a newer program opens in this one with the effects off and a notice.

**Sound and the analysis of your music.** The sound of clips is not given to the analysis. To let the visuals react to it, choose System audio as an input, see [More inputs and a mix](#audio/multi-input). The window warns you when an audio input listens to the output that the clip sound plays on, because a knob that moves a sound level from an audio band could then feed back.

**Good to know.** Without the FFmpeg libraries only WAV files play, mixed down to mono. The sound is not part of recordings and offline renders. The mixer is saved in the project. Only the effect settings are in the undo history, and only for changes by hand; the mixer is not shared in a collaboration session. The effects are not part of recordings and offline renders either, and nobody has listened to them on a real sound device yet. The details are in the page Clip sound of the documentation.

## Media manager {#media-manager}

The media manager (Timeline, Media manager...) keeps the images, videos and audio files of your project in order. It never deletes and never moves a file. Copies go to a temporary file and are renamed when they are complete, an existing file is never overwritten, and every job has a Cancel button. The files are handled in the background, so the picture does not wait for a slow drive.

**A clip without a file.** A project remembers a clip by its name. If the file is not in the media folder when you load the project, the clip is kept. Its cells keep their settings and show File missing, and playing such a cell does nothing. As soon as a file with that name is in the media folder, the clip works again, also while the program runs. NyrexVJ looks every 10 seconds, and Check now looks at once.

**Missing.** This tab lists every clip without a file with its type, how often it is used and where (deck, layer and column). To link one clip, pick it, type or paste the path of a file and press Link. To link many, type a folder and press Search. NyrexVJ looks in the folder and its subfolders (6 levels, 20,000 entries) for files with the names of the missing clips, ignoring capital letters, and ticks the matches. Link selected links them. The file is copied into the media folder under the name the clip expects. Nothing is overwritten and the original stays where it is. NyrexVJ has no file dialog yet, so you type or paste the path.

**Duplicates.** Find duplicates compares files by size, then by their first and last part, then by a SHA-256 hash of the whole file. Choose the clip to keep in a group and press Use the marked clip everywhere: every cell in every deck that used one of the others uses the marked clip. Undo takes it back, and no file is deleted.

**Collect.** Type a folder and press Check. The list shows what will be copied, what is already there, what is missing or blocked, the size and the free space. Copy files copies the media of the project into that folder, for example for a USB stick. Models, scene packs and shaders are not part of it, use a [show package](#presets/show-packages) for them.

**Folders.** Up to 8 extra folders, for example on another drive, are searched for images, videos and audio files. Their files appear as clips and are only read, never changed. If the same name is in the media folder, that file is used. If a drive is not connected when the program starts, press Search the folders again once it is.

Selecting many cells and clips is described in [Selecting and changing many cells](#clip-grid/cell-selection) and [Selecting several clips](#library/library-select). The details and limits are on the page Media manager of the documentation.

## Smooth clip changes {#prewarm}

The next clip of each layer is prepared in the background, so a clip change shows no empty frame. A video that is not on a layer for a few seconds is released and loaded again when needed.

## DXV videos {#dxv}

DXV videos from Resolume take a lot of processor time. NyrexVJ can make HAP copies of them in the background and plays the copy through the compressed HAP path, which needs almost no processor time and a fraction of the video memory. Settings, Performance, Convert DXV videos to HAP has the import mode Off, Ask (the default) or Automatic, the HAP format and a size limit for the cache. The original files stay untouched and the video keeps playing as it is until the copy is ready. HAP Q with transparency is not supported.

## Choosing the video decoder {#decoder}

Settings, Performance, Video playback lets you pick the decoder: Automatic, Prefer hardware or Force software, and the graphics card that decodes: Automatic (every card is tried, the one with the most memory first) or one card of your computer. A chosen card is the only one that is used, and the processor takes over if it cannot decode a video. This does not change the card that draws the picture. A button tests the hardware decoding on your computer, once for every interface and card; the test uses tiny built-in videos, so a real video can still fail where the test says it works. If a clip is decoded by the processor although the graphics card was wanted, the clip panel names the video format and lists every interface and card that was tried with the reason it failed. The video monitor lists every playing video with its codec, decode and upload times, dropped and late frames and its memory. Hold the mouse over the name of a video to see how many pictures were copied from the graphics card to memory and how long a copy takes (only with a hardware decoder), how many pictures the processor converted, and the upload time at the 95th and 99th percentile. If a video looks flat because it is HDR, the monitor says so: HDR is shown without tone mapping unless you switch on Tone map HDR videos to SDR, see the chapter on colour.

## Smoother motion with optical flow {#video-flow}

A video with 30 frames per second shown on a 60 Hz output shows every picture twice, and slow motion shows every picture for many frames. Optical flow measures how the picture moves between two video frames and can use that to draw the pictures in between. It is experimental and off by default. While it is off the videos play exactly as before and nothing extra is created.

Open Settings, Performance, Optical flow mode (experimental) and choose a mode:

- Interpolate frames makes a new picture for the time between two real frames. A 30 frames per second clip then moves smoothly on a 60 Hz output, and a clip at speed 0.5 shows new pictures instead of repeating each one.
- Motion blur smears the picture along its motion. Shutter (%) says how long the virtual shutter is open: 0 gives no blur, 100 smears over the whole time between two frames.
- Show motion vectors draws the measured motion as colour. It is only meant for checking what the analysis sees.

Quality chooses Fast, Balanced or Fine. The processor looks at a small copy of the picture on its own thread, and finer levels find small and quick movement better but need more time. If the analysis cannot keep up, it drops to the next lower level by itself and switches off for that video at the lowest level. Graphics memory limit (MB) is how much graphics memory all videos together may use for this; a video that needs more is shown without optical flow and says why.

The list under the settings shows every playing video with its state, its quality level, the analysis time, the pictures made and held and its memory. If a video is shown normally, the line Why says the reason, for example that it plays backwards or that the memory limit is too small.

What to expect:

- A picture that sits exactly on a real frame is that frame, unchanged. Only the pictures in between are new.
- A hard cut stays a cut: the current picture is held across it. A quick fade to black can be read as a cut and then also holds the picture. The check box Do not take a fast fade or a change of exposure for a scene cut (off by default) makes the analysis look a second time with the brightness of the two pictures matched, so a fade, a flash or a step of exposure keeps the motion; a real cut to another picture is still a cut. This was tried on generated pictures only.
- Where the motion cannot be measured well, for example at the border of a moving object over another background, the result falls back to the nearer real picture, and a soft halo can show.
- Backwards playback, compressed sources such as HAP uploaded directly, and gaps in the frame times of a variable frame rate video are shown as before.
- Optical flow was tested on generated clips with software rendering only. Try it on your own clips and your own graphics card before you rely on it in a show, and keep an eye on the video monitor next to it.

# Your own shaders {#shaders}

## Making a shader clip {#shader-clip}

Any fragment shader can become a clip. Put a `.glsl`, `.frag` or `.fs` file into the shaders folder, or drag the file onto the window. It shows up in the Library as Shader: file name, under the filter Shaders. It works like every other clip: Speed, Scale, colours, effects, audio, LFOs and macros all apply.

NyrexVJ looks at the folder once a second. A saved change reloads the shader while it plays, so you can edit the file in any text editor. If the shader does not compile, the Clip window shows the message with the line number of your file and the last working version keeps running. Library, Create example shader writes a small shader to start from.

## Two styles {#shader-styles}

A file with a `void main()` is a NyrexVJ style shader, a file with a `mainImage` function and no `void main()` is a Shadertoy style shader. NyrexVJ finds out by itself. In the NyrexVJ style these names are ready to use: `vUv`, `uRes`, `uTime`, `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio` with bass, mid, high and level, `uKick`, and the helpers `spec(x)` and `wave(x)` for the spectrum and the waveform. In the Shadertoy style `iResolution`, `iTime` and `iChannel0` for the audio are available.

The full list of names, helpers and limits is in the document docs/SHADERS.md of the project.

## Transparency and several passes {#shader-passes}

A line `#pragma nyrexvj alpha` makes the clip transparent. Sections called `buffer a` to `buffer d`, `image` and `channel` turn the file into a multipass shader with feedback, like Shadertoy. Images and videos from the Library can be used as inputs. A file without such a line behaves exactly as it always did.

## ISF files {#isf}

ISF files, the format of VDMX and others with a header between `/*{` and `}*/`, are read from the same folder. A file with an `inputImage` input becomes an effect named ISF: file name. Any other ISF file becomes a clip. The inputs of the file show as controls in the Clip window, or as the four controls of the effect. An ISF file with the inputs `startImage` and `endImage` is a deck transition and shows in the transition list (see [Your own transitions](#decks/custom-transitions)). What an ISF file cannot do, like vertex shaders and audio inputs, is listed in the Clip window.

## Controls for your shader {#shader-controls}

A shader can declare its own sliders and switches with `#pragma nyrexvj param`. They appear in the Clip window under Shader controls. A right click resets a control to the default of the file, and Reset controls resets all of them.

> Note: Shader files are programs for your graphics card. A broken shader can slow the picture down. NyrexVJ limits the time a shader may take and switches off one that is too slow.

## The shader editor {#shader-editor}

Creator, Shader editor opens a window with a text editor on the left, a live preview on the right and a list of problems below the text. In the Clip window of a shader file, Edit in shader editor opens that file. New starts from one of four templates, Open lists the files of the shaders folder, and the buttons Save, Save as, Reload from disk, Undo, Redo and Compile now do what they say. Live preview switches the preview and the compiling off.

- The text has line numbers and colours for keywords, types, built-in functions, the NyrexVJ names, `#pragma nyrexvj` lines, numbers and comments. Ctrl+Z and Ctrl+Y undo and redo, Tab and Shift+Tab indent, Ctrl+/ comments a line, Ctrl+S saves and F5 compiles at once.
- A mistake is marked on its line in red, with the message as a tooltip on the mark in the margin, and listed below the text. A click on an entry of the list moves the cursor to that line.
- The shader is compiled a moment after you stop typing, never while you type. The preview is separate from your clips: it never changes a clip that is playing, and a shader that does not compile leaves the last working picture on screen with the message beside it. Shown version says which text the picture comes from.
- A shader that is very slow is drawn only every few frames in the preview, and one that is far too slow is stopped until you press Resume. Image filters are not shown in the preview, and images and videos used as channels are empty there.
- Save writes the file into the shaders folder in one step, and a clip that uses the file reloads by itself, as described above. The name may use letters, digits, space and `- _ . ( )`, up to 64 characters, and must end in `.glsl`, `.frag` or `.fs`. An existing file is replaced only after you agree. If another program changed or deleted the file while you were editing, the editor asks whether to keep your version, load the disk version or save a copy.

The editor does not have a search, several open files, autocompletion or a debugger. Text over 256 KiB is refused.

> Warning: A shader that never ends can freeze the graphics driver, in the preview as in a clip, because a drawing that has started cannot be stopped. Try loops with small counts first.

> Tip: Keep the editor open next to the Output window while you work on a shader. Closing it releases everything the preview used.

# 3D models {#models}

## Built-in 3D clips {#builtin-3d}

Besides the shader clips there are clips that draw real 3D meshes: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh and Pulse Columns Mesh. They sit in the Library like every other clip, follow the layer colours, speed and scale, pulse with bass and kick and go through the same effects.

## Your own models {#own-models}

Put a `.glb` or `.gltf` file into the models folder. The Library shows the path and has a button that opens it. Press Scan again in the Library, no restart is needed. The model appears as Model: file name.

- Textures in PNG and JPEG, node animation, skinned characters with skeletal animation, morph targets and several meshes are supported.
- A model loads in the background the first time a deck contains it, so the picture never stalls. There is a time limit of 60 seconds and a Cancel loading button.
- A file that is damaged, too large or uses an unsupported feature is refused. The reason is in the log and in the tooltip of the clip.
- Layers that play the same model share it in memory.

## Lighting and materials {#lighting}

Models with metallic-roughness materials, normal maps, emissive maps and cut-out transparency are drawn with physically based lighting. Blended transparency is sorted back to front per mesh. Files compressed with Meshopt are read by default. Draco files only work in a build made with the option `-DNYREXVJ_DRACO=ON`, otherwise they are refused with a message that names the option.

Lights inside a file are counted but not used, and so are cameras unless you pick one in the Clip Creator (see Cameras and sky); the scene keeps its own. Limits protect the video memory: 128 joints per skin, 32 morph targets and 640 MiB per scene. Not supported yet are tangents and second UV sets, texture transforms and material extensions beyond emissive strength.

## The model information {#model-info}

Select a model clip and look at the Clip window. It shows the loading state, the number of vertices and triangles, skins, joints, morph targets, blended materials, the lights in the file that are not used, the cameras in the file (usable in the Clip Creator), the GPU memory and the load time. If the loading fails, Try again loads the file once more. An animation in the file plays by itself.

> Tip: Models with a lot of triangles cost graphics time on every layer that shows them. Check Settings, Performance if a model slows the show down.

# The Clip Creator {#creator}

## What it is {#creator-what}

The Clip Creator builds your own 3D scenes from shapes, models and lights. You let everything move with the music and save the result as a portable `.nyxclip` file. The scene then plays like any other clip. Open it from the Creator menu, Open Clip Creator.

## The three columns {#creator-layout}

- The left column lists the objects, the lights and the scene settings. Add object offers Sphere, Cube, Cylinder, Cone, Plane, Torus, Torus Knot and Model from the library. Add light gives a Directional light or a Point light, up to four.
- The middle shows a live preview. Drag to orbit, use the mouse wheel to zoom. Free camera, Simulate audio and Reset camera help you look around, and Use this view as the clip camera keeps the view you found.
- The right column is the inspector for the selected object. It has Transform (position, rotation, scale), Repeat (a ring or a line of copies), Material, Texture, Animation, Audio reactions and the settings for cameras and the sky.

![The Clip Creator with a sphere, the object list and the material settings](creator.webp)

## Objects, materials and animation {#creator-objects}

A material has a colour, Metallic, Roughness, a glow colour and strength, and optional texture, normal map and glow map. Opacity below 1 makes the object translucent: it is drawn after the solid objects and sorted by its distance, so the objects behind it show through. Double sided also draws the inside of the shape. Tick Follow the layer colors to let the object take the colours of the layer it plays on, so one scene can be recoloured with one click. Animation offers movements such as Spin, Bob, Orbit, Pulse and Sway, each with its own settings like speed, height or radius.

Under Audio reactions each object has four rows. A row has a tick box, a source and a target. The source is Bass, Mid, High, Level, Kick, Beat (a pulse that follows the beat clock, so it also works with tap tempo and without sound) or one of eight Bands that split the spectrum from deep to high. The target is Size, Glow, Twist or Lift, or one that changes the material: Colour shift turns the hue (1.00 is one whole turn, so 0.33 turns red into green), Roughness makes the surface duller or shinier, Texture shift X and Y slide the texture, Inflate pushes the surface out along its normal and Ripple sends a wave over it. Rows on the same target add up, and a child object takes what its parent got. The music can also move the light intensity and the camera: zoom, orbit, tilt, roll, field of view and the point it looks at.

Colour shift, Roughness and Texture shift change what the shader draws; Inflate and Ripple move the points of the shape and keep the old normals, so a deep ripple on a sharp shape is lit as if it were flat. A texture that is shifted by a whole number lands where it started. With Simulate audio ticked the preview plays a fixed pretend music, so the same moment always gives the same picture, and a saved scene keeps its rows. A scene that uses only the old sources, the old targets and two rows is saved as before and opens in older programs; one that uses more needs 0.68.0 or newer. A row with a source or target the program does not know is left out and named in the warnings under the preview. The switch **Music moves 3D materials** under Settings, Performance turns the six material targets off; Size, Glow, Twist, Lift, Light and Zoom keep following the music.

**Parent.** Each object has a Parent drop-down, and the list shows children indented under their parent. A child moves, turns and scales with its parent and takes the music reactions its parent got on top of its own, so a small object can ride on a big one. Objects nest up to 8 levels, and the drop-down offers only objects that would not make a loop. Deleting a parent moves its children up one level; Duplicate copies the object without its children. When two objects use the same model the model is stored and uploaded once. A scene that uses a parent is saved as version 4 and needs 0.70.0 or newer; one that does not is saved as before.

## Cameras and sky {#creator-cameras}

A scene can hold up to eight cameras. Pick the one that plays, or let the clip cut between all of them every few beats with Cut (beats). A camera has a distance, a height angle, a start angle, a field of view, an orbit speed and a height sway. Roll turns the picture around the line of sight. Move X, Y and Z move the point the camera looks at, in scene radii, and the camera goes with it. Shot length (beats) keeps this camera for its own number of beats; 0 uses Cut (beats). Sky and exposure set the colours of the sky, the horizon and the ground, the sky brightness and the exposure. The sky lights the scene and shows in shiny objects; it is not drawn as the background.

**Background and transparency.** In the Background box of the scene, Transparent background draws the scene without a background, so the layers below show through (the preview shows a chequerboard behind it). With it off, Background color fills the background, black as before. Scene opacity fades the whole scene, background included, like the opacity of a layer, but it is saved in the clip. A scene from an older version stays solid black and draws the same picture. Where a translucent object lies in front of another one, the order is by the centre of each object, so two translucent objects that cut through each other can show in the wrong order in part of the overlap. The live outputs (the output window, Spout, NDI, a live recording) stay opaque: a transparent scene is seen over black there. Only an offline render with Transparent background keeps the transparency, in a format that has it. Most layer effects do not know about transparency; the list is in the document docs/SCENE3D.md of the project.

**Translucent objects.** The Translucent objects choice in the Background box decides how translucent objects are drawn over each other. Sorted per object is the old way and the default: from far to near by the distance of the centre of each object, with the order of the object list deciding between two that are equally far. Sorted per object, stable order decides such a tie by the objects themselves (their size and material) and takes the distance from the camera to the centre, so the order of the list never changes the picture and turning the camera on the spot never changes the order. Weighted blended draws all translucent objects in one pass with weights by depth, so nothing is sorted and the list does not matter; the picture is an approximation of the true order (a near object counts more than a far one, and two crossing objects look the same in both orders), and it needs float render targets on the graphics card, otherwise the stable order is used. A scene from an older version uses Sorted per object and draws the same picture.

**Glide.** With Glide into the next camera above 0, the camera does not jump at a cut. Over the last part of each shot, 1.00 being the whole shot, it moves to the pose of the next camera, with the Smooth or the Linear curve (the same curves as the keys of the Show timeline). 0 is the old hard cut. A glide follows the beat clock like the cuts do, so it also works with tap tempo and MIDI clock.

**Music on the camera.** The target list of a camera row has Zoom, Orbit, Tilt, Roll, Field of view and Move X, Y and Z. A value of 1.00 turns the camera 90 degrees around the scene (Orbit), tilts it 45 degrees (Tilt), rolls it 45 degrees (Roll), widens the lens by 30 degrees (Field of view) or moves the point it looks at by half a scene radius (Move). The height angle stays between plus and minus 85 degrees and the field of view between 15 and 110.

**Cameras from a model.** If a model of the scene has cameras, they are listed under Cameras in the models. Use camera adds one as a camera of the scene, with the field of view of the file. It is the pose the file's camera has at rest, relative to the middle and size of the whole scene; an animation of the camera is not played, it does not follow the model if you move the model later, and a camera that is not a perspective one cannot be used.

**On the layer.** For a scene clip the Clip window has a Camera section with Camera orbit (plus and minus 180 degrees), Camera tilt (plus and minus 60) and Camera field of view (plus and minus 30). They add to the camera of the scene and are control targets (`layer/N/camera-orbit`, `camera-tilt`, `camera-fov`), so MIDI, OSC, the web interface and the lanes of the Show timeline can drive them; a camera move over time is a lane with keys. 0 leaves the camera alone.

The switch **Camera moves in 3D scenes** under Settings, Performance turns all of this off: no glide, roll, look-at offset or shot length, and the camera targets and the three layer controls are ignored. Cuts and Zoom keep working. A scene that uses none of it is saved as before and opens in older programs; one that uses it needs 0.69.0 or newer. This is a virtual camera that moves inside the scene; NyrexVJ does not follow a real, physical camera.

## Shared 3D worlds {#shared-worlds}

Normally every 3D layer draws its own scene, and the upper layer covers the lower one. In a shared world the layers are drawn into one space with one depth buffer, so their objects hide each other where they overlap, with the correct one in front, whichever layer is on top. Each layer keeps its own scene, its own animation and its own music reactions, and keeps its effects, blend mode and opacity, because it is still drawn into its own picture.

In the Clip window of a scene clip the section Shared 3D world has a World choice: Own scene (the old way) or World 1 to 4. Put the layers that should meet in the same world. The lowest visible layer of the world is the owner: its camera, lights and sky are used by all of them. The other layers are placed relative to it with World position X, Y and Z (in sizes of the owner, minus 4 to 4), World turn (minus 180 to 180 degrees) and World size (0.1 to 4; 1 fits the layer to the size of the owner). The owner can be moved the same way relative to the camera. The four position and turn sliders are control targets (`layer/N/world-x`, `world-y`, `world-z`, `world-yaw`), so MIDI, OSC, the web interface, macros and the Show timeline can move a layer through the world.

Some things to know. A translucent surface blends with what is behind it inside its own layer only, not with the objects of another layer. A layer that is hidden or bypassed, a scene that is still loading and a layer with another resolution than the owner draw on their own. A layer that is not the owner ignores its own camera and Zoom, because a world has one view. Scenes made in the Clip Creator and glTF models use the lights of the owner; the classic-looking built-in scenes keep their own lights.

The switch **Shared 3D worlds** under Settings, Performance turns it off: every layer draws its own scene again, whatever world it is set to. A preset only stores the world values of a layer when they are not the default. An example is in `docs/examples/shared-3d-world`: an arm and a cube, two clips that overlap in space, and a preset that puts them in World 1.

## Geometry graphs {#geometry-graphs}

A geometry graph builds a 3D shape in a few steps instead of taking one of the built-in shapes: start with a shape, roughen it, twist it, repeat it in a ring and let the music swell it. It lives in the Clip Creator and is a graph of its own, not the node editor for effects.

Add object, Geometry graph adds an object that shows a graph. Pick one in the Graph drop-down or press New graph; Duplicate graph and Delete graph do what they say, and the Graph name can be changed. Below that the graph is a list of nodes. Every row has a kind, one or two inputs (the nodes that come before it) and its values; Add node adds a row and Remove node takes one away. The input drop-down offers only nodes that would not make a loop. A line under the list shows the vertices, triangles and instances of the result and the time it took. Objects that use the same graph and have a Material node in it share one mesh.

The kinds of node:
- **Primitive** is the start, one of the built-in shapes.
- **Subdivide** splits every triangle, 1 to 4 levels. Every level makes about four times as many triangles.
- **Transform** moves, turns and scales the shape. A negative scale mirrors it and the shape stays solid.
- **Noise** pushes the surface in and out with 3D noise: Amount (relative to the size of the shape), Frequency, Octaves (1 to 4) and Seed. It works best after Subdivide, because a coarse shape has few points to move.
- **Twist** turns the shape around the vertical axis, more the higher it is (degrees per unit).
- **Merge** joins two shapes into one (the second input is used).
- **Instance** repeats the shape as a Ring, Line, Grid or Scatter, up to 1,024 times. Count, Radius, Spacing and Seed set the layout and Size variation makes each copy a little bigger or smaller. Everything before an Instance is one shape, so Merge has to come before it, and an Instance cannot be repeated again.
- **Material** sets the colour, Metallic, Roughness, glow and Follow the layer colors for the result. Without it the material of the object is used.
- **Audio** adds one music reaction (Source, Reaction and Amount); a graph can have up to four. The reactions you can pick are the ones that move the shape in the shader or as a whole: Size, Glow, Twist, Lift, Colour shift, Roughness, Texture shift X and Y, Inflate and Ripple. The copies of an Instance follow them together.
- **Output** is the end. There must be exactly one.

The graph is worked out once, when the scene loads, and the result is kept, so the music never builds it again. That is why the music reactions are limited to what the shader can do. Changing a value in the editor works the graph out again.

A graph has limits: 48 nodes, 200,000 vertices, 1,000,000 indices, 1,024 instances and 4,000,000 triangles drawn per frame (the triangles of the shape times the instances). Every instance is its own draw call, so a thousand instances of a detailed shape are heavy; use few triangles for the shape you repeat. If a graph breaks a limit, loops back on itself, has no Output or a missing input, the object is left out, the message under the preview names the node, and the rest of the scene plays.

The switch **Geometry graphs** under Settings, Performance turns the feature off for scenes that load from then on: objects with a graph are left out and the warnings say so. A scene that uses a graph is saved as version 5 and needs 0.71.0 or newer; one that does not is saved as before. An example is in `docs/examples/geometry-graph`: a ring of 14 rocks that grows with the kick, and a twisted knot that swells with the bass.

The graph editor has an Open the canvas button that shows the same nodes on a canvas with connections, comments, search, copy and paste. Moving nodes on the canvas does not rebuild the mesh.

## Templates, saving and using {#creator-save}

Start from a template (Creator menu, Start from a template, or Open in the window) or from an empty scene with New. Save writes a `.nyxclip` file into the clips folder. It contains the scene description and, as copies, the .glb models and the PNG or JPEG textures the scene uses, up to 200 MiB, so one file is all you need to share a scene. It then shows up in the Library under Scenes as Scene: name. Use as clip also puts it into the selected cell of the deck. Save copy saves the scene under a new name.

Only .glb models can be stored in a scene. A .gltf that needs separate files is listed in the Assets view but cannot be used. Undo and Redo work inside the Creator while it has the focus. An unsaved scene is kept in the recovery folder in case the program closes unexpectedly.

# Text, particles and effect chains {#generators}

Three tools that make your own content without a shader: text clips for names and messages, particle clips for sparkle, snow and confetti, and effect chains that save the effects of a layer so you can use them again. Text and particles are normal clips. You put them in a cell, play them on any layer, add effects, blend them over other layers and send them to every output like any other clip.

## The window {#generators-window}

Creator, Text and particles... opens one window with two tabs, Text and Particles. Creator, Effect chains... opens the window for chains, and the same window opens from the button Effect chains... under the effect slots of a layer or of the master.

- The top of the Text tab lets you open a saved text or start a new one, and the top of the Particles tab lets you start from one of the built-in clips or a file you saved. The settings are below, and a live preview is next to them that reacts to the music that is playing.
- Save as clip writes the file and puts the clip in the Library under the filter Generators within a moment. If the clip is already playing on a layer, it changes to the saved version while it plays.
- Delete removes a file after you confirm it, and Open folder shows the folder with your files.

![The Text tab of the Text and particles window with a preview](generators.webp)

## Text clips {#text-clips}

A text clip shows a text with a background that is see-through, so the layer below stays visible around the letters. It is saved as a small file in the `texts` folder and shows in the Library as Text: name.

| Setting | What it does |
| --- | --- |
| The text box | Up to 1000 characters and 40 lines. Line breaks stay where you put them |
| Font | The fonts NyrexVJ found, and your own fonts from the fonts folder |
| Size | How tall the text is, as a share of the picture height |
| Horizontal and vertical alignment | Left, Center, Right and Top, Middle, Bottom |
| Line spacing, Letter spacing, Pair kerning | Space between lines, between letters, and the fine fitting of letter pairs |
| Wrap width | Lines break at this width. At 0 the text is not wrapped |
| Position X and Y, Shadow | Where the text sits and how strong the shadow is |
| Colour | The colours of the layer, White or Rainbow |
| Animation, Animation speed, Animation strength | No animation, Typewriter, Fade in, Slide up, Wave, Pulse, Follow the audio level or Bounce, and how fast and how much |

The animations run on the clock of NyrexVJ, so they stay in step with the beat. Follow the audio level makes the text grow with the music.

> Tip: Make a text with just a name, put it on the top layer and use the opacity and a blend mode of that layer to fit it into the picture. Everything the layer offers works for text too.

## Fonts and characters {#text-fonts}

Put your own `.ttf`, `.otf` or `.ttc` files into the `fonts` folder (the button Open fonts folder shows it). NyrexVJ also uses the fonts of your system. Text is read as Unicode, so umlauts, accents, symbols such as a music note, Greek, Cyrillic and Japanese or Chinese characters are all possible, as long as the font you chose contains them.

> Note: A character that the font does not have is shown as a question mark, and the window says so. Switch to another font or add one that has the character. NyrexVJ does not do text shaping: ligatures, Arabic and Indian scripts, right to left text and colour emoji are not supported. Fonts are read by a small library that is not written for hostile files, so only use fonts you trust.

## Particle clips {#particle-clips}

A particle clip shows many small soft dots that are born at a place, move and fade away. Six clips come with the program (Sparks, Snow, Embers, Fountain, Confetti and Bubbles). Your own are saved in the `particles` folder and show in the Library as Particles: name.

| Group | Settings |
| --- | --- |
| Emission | Particles per second, Burst on every beat, Lifetime and its variation |
| Motion | Speed and its variation, Direction, Spread, Gravity, Drag, Turbulence, Swirl |
| Look | Size, Size at the end, Size variation, Fade in, Softness, Colour, Add light (glow) |
| Emitter | Shape (Point, Line, Ring, Box), Origin X and Y, Extent |
| Music | Level adds particles, Level grows particles, Level speeds particles up |
| Other | Random seed, Restart, Play |

The beat fires the burst, even when Particles per second is 0, and the loudness of the music drives the three Level sliders. With the same file and the same random seed you get the same movement every time, which is useful when you want a look to repeat.

## GPU particles {#gpu-particles}

Some particle clips can run on the graphics card instead of the processor. The card then keeps every particle itself and moves all of them in one step per frame, so it can hold far more than the 16,384 of a normal particle clip: from 1,024 up to 1,048,576. Three built-in clips use it, GPU Nebula, GPU Beat Burst and GPU Rain. It is experimental and off until you turn on Settings, Performance, Text and particles, Experimental GPU particles, because nobody has tried it on a real graphics card yet.

| Setting | What it does |
| --- | --- |
| Run on the graphics card | In the Particles tab under Graphics card. Turns a particle clip into a GPU clip, and the file remembers it |
| Particle pool | How many particles the card keeps, 1,024 to 1,048,576. When the pool is full, the oldest particles are reused for new ones |
| Swirl | Pushes the particles around the emitter. It works on the processor too |
| Particles per second, Burst on every beat | Up to 200,000 a second and 100,000 on every beat for a GPU clip |
| Graphics memory for GPU particles | In Settings, Performance. All GPU clips together stay inside this budget, 8 to 512 MB, 64 MB at the start |

Every particle costs 64 bytes of graphics memory, so 64 MB hold about a million particles. A clip that does not fit into the budget gets a smaller pool, and if not even the smallest pool fits, it runs on the processor.

![The Particles tab with the GPU Nebula clip running on the graphics card](gpu-particles.webp)

> Note: If the setting is off, if the graphics driver cannot do it, if the shaders do not compile or if the driver reports an error, the clip runs on the processor with fewer particles and the window says why. The show never stops. On the processor a GPU clip looks sparser, because far fewer particles fit. The same file and the same random seed give the same picture on the same computer. Another graphics card can differ in the last digits.

## Limits that protect the show {#generator-limits}

Text and particles can never take over the computer. A file cannot raise any of these limits, and a clip that is not on a layer costs nothing.

| What | Limit |
| --- | --- |
| Particles alive at once | Settings, Performance, Text and particles, Particle limit per layer: 64 to 16,384, default 2048. At 24 bytes each, 16,384 particles are 384 KiB of graphics memory |
| Newer particles when the limit is reached | Dropped, and the window shows how many, so the picture stays smooth |
| A text | Up to 1000 characters, 40 lines and a picture of the letters of at most 4 MiB, made in the background so a long text never stops the show |
| GPU particles | Settings, Performance, Text and particles, Graphics memory for GPU particles: 8 to 512 MB, 64 bytes per particle, up to 1,048,576 per clip and 200,000 new particles a second |
| Files | 32 KiB each, 64 of each kind, names up to 64 bytes |

> Warning: If a text or particle file is damaged, or the font cannot be read, only that clip stays empty and says why. The layers below keep playing. Settings, Performance, Text and particles can hide all of these clips from the Library.

## Effect chains {#effect-chains}

A chain is the four effects of a layer, or of the master, saved with their settings and their reaction to the music. It is a recipe for the four effect slots that are already there, not a new kind of effect.

1. Set up the effects of a layer, then press Effect chains... under the effect slots.
2. Under Save the current effects as a chain give it a name and a short description and press Save chain.
3. To use a chain later, pick the layer or the master under Applies to, select the chain and press Apply. It replaces the four slots of that layer and Ctrl+Z undoes it.
4. Search by name, description or effect finds chains, and the preview shows the selected chain on a test picture before you apply it. Delete asks first.

Export copies a chain to a path you type and Import reads a `.nyxchain` file from a path. If a chain uses an effect that does not exist on your computer, for example a node effect from somebody else, the window names it, keeps the other effects and leaves that slot empty. A chain file is data: it is checked when it is read and nothing in it is ever run.

![The Effect chains window with the list, the search and the preview](effect-chains.webp)

## Files and sharing {#generator-files}

Everything in this chapter is a small text file in the data folder. You can copy it to another computer or send it to a friend.

| File | Folder | What it holds |
| --- | --- | --- |
| `.nyxtext` | `texts` | A text clip |
| `.nyxpart` | `particles` | A particle clip |
| `.nyxchain` | `chains` | A chain of four effects |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Your own fonts |

Show packages do not pack these files yet. The plan of an export lists text and particle clips as clips the other computer has to have, so copy the files by hand.

# The node effect editor {#nodes}

## What it does {#nodes-what}

The node editor builds your own effects without code. You connect nodes for pictures, audio, beats, LFOs, maths, colour, distortion, noise and shapes, and NyrexVJ turns the graph into one shader. The result is a normal effect: it shows in the Library as Node: name, goes into any layer or master slot, has up to four sliders and can read the macros, the audio and the beat. A node effect costs what the same effect written by hand costs.

## Quick start {#nodes-quick}

1. Open the editor with Creator, Node effect editor, or with Edit nodes below a node effect in the effect rack.
2. Press New, or Create examples for four ready made effects: Wavy Rainbow, Mirror Swirl, Kick Pulse and Trails.
3. Right click in the graph and search for a node. Drag from an output pin on the right of a node to an input pin on the left of another to connect them. The Output node is the end of every effect.
4. The effect is saved and rebuilt a moment after every change. The status line shows whether it compiles, how often it reads the picture and the message on the node that is wrong. An invalid edit keeps the last good shader running.
5. Press Add to layer to use the effect on the selected layer.

![The node effect editor with a graph of connected nodes](node-editor.webp)

## Working in the graph {#nodes-graph}

| Action | How |
| --- | --- |
| Add a node | Right click on empty space, type to search, click the node |
| Connect | Drag from an output pin to an input pin |
| Remove a link | Drag a connected input away, or right click the node and choose Disconnect |
| Change a value | Drag the value box, or double click it and type a number |
| Delete a node | Select it and press Delete or Backspace |
| Duplicate | Ctrl+D or right click, Duplicate |
| Move the view | Middle mouse button, or drag on empty space |
| Zoom the view | Ctrl and the mouse wheel zooms towards the mouse; `=` and `-` zoom in and out, `0` goes back to 100 percent |
| Undo and redo | Ctrl+Z and Ctrl+Y |
| Tidy up | The Arrange button places the nodes in columns from the inputs to the output |
| Select several | Ctrl+click nodes, or Ctrl+click or Shift+drag on empty space for a box |
| Copy, cut, paste | Ctrl+C, Ctrl+X, Ctrl+V |
| Group | Group the selection or Ctrl+G; double click a group node to open it, Back leaves it |
| Comment | Right click on empty space, Add a comment |

A number can feed a vector or a colour, and a colour can feed a colour with alpha. A connection that would make a loop or that cannot be converted is refused when you drop it.

## Groups, comments, copy and paste {#nodes-groups}

A group turns a few nodes into one node. Pick the nodes, press Group the selection (Ctrl+G) and name the group. The group node has the inputs and outputs that the picked nodes had to the rest of the graph. Double click a group node to work inside it, and press Back to leave it. Inside a group, Group Input nodes are the inputs of the group node and Group Output nodes are its outputs; the default of a number input is the value that shows on the group node. Your groups lists the groups of the effect, and you can add one as often as you like. A group is saved inside the file of the effect, so copying the file copies its groups. An effect with groups is still one shader.

A comment is a coloured box with a short text, to say what some nodes do. Right click on empty space and choose Add a comment, double click it to change the text and drag its corner to make it bigger. The event graph and the geometry graph have the same comments.

Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste the picked nodes through the clipboard of the system, also into another effect or another NyrexVJ. Search in the add menu finds a node by parts of its name.

## Transitions from nodes {#nodes-transitions}

New, New transition makes a graph with the nodes From Picture, To Picture and Progress. From Picture and To Picture are the pictures the transition leaves and goes to, and Progress runs from 0 to 1 while the transition goes. A new graph mixes the two by the progress. The transition is saved as a `.nyxtr` file and a shader file with the same name is written to the shaders folder, so it shows up in the transition list under Your transitions and is drawn like a transition you wrote by hand, including the fall back to a plain mix if the shader fails. The status line says The transition compiles when the graph is complete.

## The 68 nodes {#nodes-catalogue}

The nodes come in groups: Input (picture, previous picture for feedback, position, time, beat, audio, spectrum, waveform, controls, macros, LFO and constants), Maths, Vector, Colour, Distort, Noise, Shape, Filter and Output. Nodes read the picture, the audio analysis, the beat, the eight macros and four controls. An LFO node runs in the shader on the beat clock and follows the sync source without any processor work. The full catalogue with every input and option is in docs/NODES.md of the project. Three more nodes (From Picture, To Picture, Progress) exist only in transition graphs, and eight Group Input and Group Output nodes only inside a group.

## Controls, sharing and limits {#nodes-share}

Every effect has four controls. Under Effect controls you give each one a label and a default, and a control without a label is not shown. Effects are saved as `.nyxfx` files in the `nodes` folder of the data folder. Send the file to a friend, or drop a file on the NyrexVJ window to import it.

A graph can read the picture at most 64 times. A file can hold 16 groups, nested up to 4 levels, 32 comments, and after the groups are put in at most 384 nodes. Values typed into an input without a link are baked into the shader.

> Note: The node editor was tested with scripts and on a software renderer. If something looks wrong on your graphics card, please report it on GitHub.

# Live sources: Spout, NDI and cameras {#live-sources}

## Spout input {#spout-input}

Four clips, Spout Input 1 to 4, show the picture another program sends through Spout, for example Unreal Engine, TouchDesigner or a game. Put one into a cell, select it and pick the sender in the Clip window. Automatic takes the first sender that is not the output of NyrexVJ itself.

The picture is fitted into the layer without stretching and goes through the layer effects like any clip. It reconnects when the sender comes back and shows a placeholder while there is none. If the image arrives upside down, tick Flip the image vertically. Spout works on Windows only.

## NDI input {#ndi-input}

Four clips, NDI Input 1 to 4, show the picture of another program or computer on the network. NDI senders are listed automatically. Automatic takes the first sender that is not the output of NyrexVJ. NDI needs the NDI runtime, which NyrexVJ does not ship. Install the free NDI Tools from ndi.video. The Clip window has a button for the download page.

## Cameras and capture cards {#cameras}

Four clips, Camera 1 to 4, show a webcam or a capture card. The Clip window lists the cameras with a Refresh button. Resolution and frame rate are requests to the device, and cameras answer with their closest mode. Cameras need the FFmpeg libraries including the device library.

## Network streams: RTSP, SRT and UDP {#network-streams}

Four clips, Stream Input 1 to 4, show a video stream from the network, for example an IP camera (RTSP), an encoder or another computer (SRT) or a program that sends MPEG-TS packets (UDP). They are off by default. Select a Stream Input clip and tick Allow network stream inputs in the Clip window. As long as the box is off, no connection is made and no port is opened.

Type the address into the Address field and press Enter. NyrexVJ only accepts three kinds of address: rtsp:// (read over TCP, with user name and password in the address if the camera needs them), srt:// and udp://. Examples: rtsp://192.168.1.20:8554/live, srt://host:9000, srt://192.168.1.5:9000?mode=listener and udp://@192.168.1.5:5000. Anything else, such as a file, a web page or a command, is refused with a message. A password in the address is hidden in the window and in the log. The password and an SRT passphrase are saved in the separate file stream_secrets.json in the data folder and not in settings.json. Do not share that file.

A UDP address and an SRT address with mode=listener open a port on this computer and wait for a sender. Name the address of one network card in the address (udp://@192.168.1.5:5000), or use 127.0.0.1 when the sender runs on this computer. An address without a host, such as udp://@:5000, would listen on every network card. It is refused with a message and a button, Only this computer, that changes it to 127.0.0.1; the check box Listen on all network addresses next to the address allows it. A settings file that already has such an address keeps working. The Clip window shows the port in orange. Anyone who can reach the computer on that port can send a picture, so use it only on a network you trust and allow the port in the firewall on purpose. If you can, let NyrexVJ connect to the sender instead.

The Profile sets how much delay you accept. Low latency keeps almost no buffer and can stutter on a bad network. Balanced is the default. Smooth buffers about a second and rides out bursts. The state, the size, the codec, the frame rate, the delay from decoding to upload, the jitter and the number of catch-ups are shown in the Clip window. When the stream falls too far behind, NyrexVJ jumps to the next key frame and counts a catch-up. When the sender stops, the last picture or the placeholder stays and the input reconnects by itself.

A stream has no audio here, only the picture. HDR and 10 bit streams are shown as normal 8 bit video without tone mapping. Streams are limited on purpose: video only, the codecs H.264, H.265, AV1, MJPEG, MPEG-2, VP8 and VP9, and at most 8192 pixels per side. A stream outside these limits is refused with a message. The input needs the FFmpeg libraries, and the FFmpeg build must contain the protocol, for example SRT.

NyrexVJ was tested with generated senders (FFmpeg and a small test server) on one computer, not with real cameras, a real network, Windows or next to VRChat. Test your stream before the show. The NDI settings now show which version the NDI runtime reports, or that it reports none. The details, the numbers and the limits are in docs/STREAMS.md of the project.

## Network output: SRT and RTSP {#network-output}

Since 0.93.0 NyrexVJ can send the picture of the main output as a video stream to another computer or to a streaming server. It is off by default and never starts by itself, not even when an address is saved: you press Start network output (Settings, Output, Network output, or the Output menu). While it is off, no encoder, no thread and no connection exists.

Type the address into the Address field and press Enter. Three kinds of address work:

- srt://receiver:9000. NyrexVJ connects to a receiver that is already waiting (SRT caller).
- srt://:9000?mode=listener. NyrexVJ opens the port and waits until a receiver connects (SRT listener). This opens a port on this computer, so use it only on a network you trust and allow the port in the firewall on purpose. The window shows the port in orange.
- rtsp://server:8554/live. NyrexVJ publishes to an RTSP server that is already running, for example MediaMTX, over TCP. The address needs a path and takes no options.

NyrexVJ does not run an RTSP server itself, so nobody can open a stream from NyrexVJ with rtsp://. If you want viewers to pull the picture over RTSP, publish to a server and let the viewers open the server. udp:// and every other address are refused with a message. A password in the address is hidden in the window and in the log, and it is saved in stream_secrets.json and not in settings.json.

The Profile sets the delay you accept. Low latency uses an SRT latency of 120 ms, a key frame every half second and a queue of 3 pictures, and it drops pictures sooner on a weak connection. Balanced uses 250 ms, one second and 6 pictures. Smooth uses 800 ms, two seconds and 10 pictures and rides out more loss. Codec offers H.264 and, when the graphics card and the FFmpeg build support them, H.264 and HEVC on the graphics card; a choice that does not work on this computer is not listed. Size, Frame rate and Quality set the stream. The page shows the bit rate you can expect.

The picture is the same as the recording takes: the main picture at the size you chose, without transparency. There is no sound. The encoder is the one of the recording, so everything the recording says about formats and the graphics card applies here as well.

If the connection breaks, or no receiver is there yet, NyrexVJ keeps going and tries again by itself, after 0.5 s, 1 s, 2 s and so on up to every 10 s. While there is no connection, pictures are not captured at all, so nothing piles up and the show is not slowed down. When the connection is back, the stream starts again with a key frame, so a receiver can show the picture at once. A receiver that does not take data for a few seconds (1.5, 3 or 6 s by profile) counts as lost. The page shows the state (Connecting, Waiting for a receiver, Sending, trying again in), the number of reconnects, how much was sent and how many pictures were not sent. With SRT the loss of a receiver that disappeared without closing the connection is noticed only after about 5 seconds.

Video connections, under the network output on the same page, shows three things separately: the network output, NDI (the version the NDI runtime reports, and that the NDI code was checked only with a stand-in library) and SDI. There is no SDI output in this version. It needs the Blackmagic SDK, whose licence does not allow NyrexVJ to ship it, an FFmpeg that was built with DeckLink support and a DeckLink card; NyrexVJ only shows whether the FFmpeg it found contains DeckLink support.

NyrexVJ was tested with FFmpeg as the receiver and with a small RTSP server written for the test, on one computer with software OpenGL, not with a real network, a real streaming server such as MediaMTX, a real NDI runtime, an SDI card, Windows or next to VRChat. The delay between a picture in NyrexVJ and the same picture at the receiver was measured at about 0.3 s (Low latency), 0.45 s (Balanced) and 1 s (Smooth) on that computer, and a real graphics card is expected to be quicker; test your connection before the show. The details, the numbers and the limits are in docs/STREAM_OUTPUT.md of the project.

## Finding people in the camera picture {#person-detection}

Person detection looks at the picture of a camera, an NDI source or a stream and finds where people are. It gives you a mask for an effect and six numbers that can drive anything that reacts to music. It is experimental and off by default. While it is off nothing extra runs, nothing is created and the six numbers read 0.

There are two methods. Background difference (no model) learns what the empty scene looks like during the first moments (about 12 analysed pictures) and calls everything that differs from it a person. It does not know what a person is, so a carried chair, an opened door or a shadow counts too. It needs a camera that does not move and an empty scene while it learns. Nothing is downloaded, nothing is sent anywhere and no picture is saved.

The AI model (needs a one time download) uses the small segmentation network U2-Net-P instead. It needs no empty scene and also works when the person moves in front of a changing background. But it marks the most prominent object in the picture and was not trained only on people: a chair or a plant in front of the camera may be marked too, and a small or distant person may be missed. The file (4.4 MB, Apache-2.0) is not part of NyrexVJ. When you choose the AI model the page shows its source and licence and downloads nothing until you tick the check box and press Download the model; the file is then fetched once from github.com and checked against a fixed checksum. Nothing from your computer is sent. The model runs on the processor, at most 5 times per second and at least at the Balanced step. If the file is missing or damaged, or the computer is too slow, NyrexVJ uses Background difference instead and says so on the page. The mask is up to about a fifth of a second old, so a fast mover trails behind. It was tested only with computer-made pictures on one Linux computer, not with real cameras, on Windows or next to VRChat; the details are in docs/PERSON.md of the project.

To use it, open Settings, Performance, Person detection (experimental) and choose Background difference (no model) or AI model (needs a one time download). Then set:

- Picture source: the camera, NDI source or stream input to look at, for example Camera 1. Set that input on the Live page first.
- Quality: Fast, Balanced or Fine (with the AI model Fast works like Balanced). The analysis works on a small copy of the picture (about 96, 160 or 256 pixels wide) on its own thread. If it cannot keep up it lowers the quality, then the rate, and switches itself off, with the reason on the page, instead of slowing the show down.
- Analysis rate (per second): how often a picture is analysed, 2 to 30. Between two analyses the last mask and values stay.
- Sensitivity, Softness and Stability: higher sensitivity finds weaker differences but also more noise and shadow, softness blurs the edge of the mask, and stability holds the mask longer between analyses so it flickers less.
- Remove ghosts and keep a person who stands still (only with Background difference, off by default): a place where a person stood while the background was learned is taken into the background after about a second and a half, and a person who stands still is no longer taken into it. A person whose clothes look like the wall behind can be mistaken for a ghost. It was tried on generated pictures only.
- Learn background now (only with Background difference): forgets the learned scene and learns again. Press it while nobody is in the picture, and again after the camera, the light or the stage changed.

The page shows the state (learning, watching, no picture from the source), how many people were found, the analysis time against its budget, the size, and a small preview of the mask: white is a person, black is the background.

To use the mask, add the effect Person Key to a layer or the master. Its Mode slider has four steps: the picture only where the person is, the picture only where the person is not, the person as a flat colour, and the outline of the person. Softness softens the edge, Backdrop chooses black or a dark tint for the area outside, and Color sets the tint. The area outside is not transparent, it is the backdrop. For real transparency use the effect Person Cutout: the layer is visible only where the person is and the layers below show through everywhere else; Softness softens the edge and Invert shows the layer everywhere except where the person is. The mask follows the camera picture, so use it on an unscaled camera layer.

To use the numbers, pick them as a source for a layer, an effect reaction or a master slot: Person present, Person X (from the left), Person Y (from the bottom), Person size (the height of the person), Person motion and Person count. They show up in the lists only while person detection is on. X, Y and size keep their last value when nobody is visible, so use Person present as well.

What to expect:

- A person who walks into an empty, steady scene is found within a second. Two people who cross keep their numbers.
- Whoever stands in the picture while the background is learned becomes part of the background. Press Learn background now when the stage is empty.
- A camera that sees changing projections or stage lights gets false people. Lock the exposure of the camera, aim it away from the projection and lower Sensitivity.
- The mask fits the camera picture as shown unscaled. If a layer scales or moves the camera clip, the mask does not follow.
- It was tested with computer-made pictures and software rendering only. Try it with your own camera, your own lights and your own graphics card before you rely on it in a show.

The details, the numbers and the limits are in docs/PERSON.md of the project.

## State and reconnecting {#live-state}

The Clip window shows the state of a live source: Searching, Connecting, Live, Signal lost or Reconnecting, together with the size, the frame rate, the dropped pictures and the latency from arrival to the end of the upload. A lost source is searched for again by itself, first after half a second and then with growing pauses up to 10 seconds. The last picture stays on the layer meanwhile.

A source is opened when a layer shows its clip and closed three seconds after the last use, so it costs nothing while unused. The details and what was not tested yet, such as real capture cards, are in docs/LIVE.md of the project.

> Note: NyrexVJ received the first live sources only with test sources and a software setup. If you use a real capture card or a large NDI network, test your setup before the show.

# Outputs, mapping and OBS {#outputs}

## Sending the picture to OBS {#obs}

Spout hands the finished picture to OBS on Windows without a screen capture. You set it up once with these steps.

1. In NyrexVJ tick Send to OBS via Spout in the Output menu or in Settings, Output, and choose a sender name.
2. In OBS install the obs-spout2-plugin once.
3. Add a source called Spout2 Capture and pick the sender from the list.

Spout works on Windows only. The output window with a window capture in OBS keeps working as an alternative, and so does NDI. Send via NDI in the Output menu sends the main picture over the network to OBS with the NDI plugin, Resolume, vMix or NDI Studio Monitor.

## Video routing {#video-routing}

Output, Video routing opens a window that shows what can be used as a source and who uses it. A route clip plays the picture of another layer, of several layers together or of the master in a layer of its own. Find the route clips in the Library under the filter Routing and put one into a cell like any other clip. A route clip is a normal layer: its effects, opacity, blend mode and colour grade apply to the routed picture.

- The sources are Layer 1 to 4 (the picture of the layer after its effects, before its opacity and blend mode), Layers 1-2, 1-3 and 1-4 (the mix of the first layers after their opacity and blend modes) and Master (after the master effects, before the master level and colour grade).
- Clips named Route show a source of the same frame: a layer can use a layer below it, and a layer can use the mix of the layers below it. Clips named Feedback show the previous frame, can use any source, even the layer's own picture, and are exactly one frame late.
- A choice that would make a loop is blocked: the layer draws nothing and the window says Blocked, this would be a loop. Use a Feedback clip when you want a loop on purpose.
- When the source is not playing (empty cell, bypass, solo of another layer) the route clip is transparent and the window says so. A source layer with opacity 0 is still drawn while something uses it.
- Under Pictures sent to other programs, Spout, NDI and Recording each have a choice: Master, or one of the layers, or the first two, three or four layers together. Another source than Master is sent as an opaque copy at the size of the composition, without the master effects, level and colour grade, and only while that sender runs. If its source is not playing, the sender sends black. The output windows always show the master.
- The window shows each source with a small live preview, its size, how many layers or senders use it and its memory. Copies are made on the graphics card, never through the processor, and are released about a second and a half after the last user. The memory of all copies is limited to 512 MiB.

> Note: In a transition the outgoing deck keeps its own routes while it fades out, and senders follow the incoming deck.

> Tip: To send only the background to OBS, choose Layer 1 for Spout and leave the output windows on the master.

> Warning: Video routing was only tested with a software renderer. Try a show that routes several layers on your own computer and graphics card, and watch the graphics memory, before you rely on it.

## Output windows {#output-windows}

Settings, Output has a tab for each of up to four outputs. Output 1 is always in use, outputs 2 to 4 are switched on with Use this output. Each output has its own display, Open and Close, Fullscreen or Windowed and a test pattern. `F11` switches fullscreen for all open outputs and `Esc` leaves it. Two outputs on the same display get a warning because they would lie on top of each other.

An output remembers its display by name and size as well as by number, so it finds its display again when the order of your displays changes. If a display goes away while an output is fullscreen on it (a projector loses power, a cable falls out), the output window leaves fullscreen and waits in a window, the status bar shows Output display missing in orange and a message appears. NyrexVJ never moves a fullscreen output to another display by itself. When the display is back, the window goes fullscreen on it again. The Output page shows Display missing in orange under the display list and keeps the setting, so a display that is only switched off for a moment is still selected afterwards. A window that is not meant to be fullscreen is left alone. Two displays with exactly the same name cannot be told apart by name; position and size then decide, and if only one of them is left, outputs that were on either of them can end up on it, which the warning Same display as shows. Venue setups carry the display number only. This was tested by switching the only display of a virtual X server off and on, not by unplugging a real projector.

![The Output page of the settings](settings-output.webp)

## When the window is minimized or moved {#minimized}

The picture does not stop when you minimize the main window. The engine and every output (the output windows, Spout, NDI, the recording, the network sync, MIDI and OSC) keep running; only the interface is not drawn, which saves work. On Windows the system also runs its own loop while you drag the window, change its size or keep a menu open, and the program's own loop stands still in that time. Since 0.78.1 NyrexVJ hooks into that loop through the window itself (a timer of the window and the messages about its position) and keeps the engine running, the outputs fed and the interface drawn, not more often than every 4 milliseconds. After every such loop the log (`nyrexvj.log`) holds a line like `Window move or menu loop: 214 frames in 3.40 s, longest gap 31 ms`. The Windows part has been compiled by the build servers but has not yet been run on a real Windows PC, so if an output stops while you move the window, tell the maintainers and attach that line.

## Slices and picture area {#slices}

An output holds up to eight slices. A slice shows a part of the picture in a part of the output. Add slice, Duplicate and Remove manage them. The Picture area sets which part of the composition a slice shows, as Left, Top, Width and Height in percent, or with the buttons Whole picture and the four halves. That is how one picture is split over several projectors. Fill the whole window stretches it, Mirror horizontally and vertically flip it for rear projection.

## Slice layouts {#slice-layouts}

A slice layout is a saved set of picture areas, for example left, middle and right, that you can use again on any output. Open Settings, Output, Slice layouts. Seven layouts are built in: Whole picture, Left and right, Top and bottom, Three columns, Three rows, Four quarters and Middle and two sides. Under the list the window shows how much of the picture the layout covers and how much of it is covered twice.

Use the picture areas sets the picture area, the name and the visibility of the slices of the selected output, in order, and adds slices when the layout needs more (up to eight). Slices after the last one of the layout stay as they are. Use and remove other slices removes them, with their warp, mask and colour. The corners, warp, masks, colour and blending of the slices that already exist are not changed, and a layout does not set the edge blending of overlapping slices.

Save the slices as a layout keeps the names and picture areas of the slices of this output under a name you type. Your own layouts are saved in `slicelayouts.json` in the data folder, they are not part of a venue setup, and a venue setup still saves the finished slices. A slice always shows a rectangle of the picture. For another shape use the mask of the slice.

## Corners, warp and masks {#warp-masks}

The canvas shows the output as the projector draws it. Drag the orange squares to move the four corners, so a projector that stands at an angle fits a wall. Drag the round points to bend the picture. Warp points sets the grid from 2 x 2 up to 17 x 17. Reset corners and Reset warp go back to the plain rectangle.

A mask cuts a slice to a shape, for example around a pillar or a stage set. It is a polygon with 3 to 32 points that can have curved edges, a shape you draw freehand with the mouse, or a picture such as a PNG. Soft edge blurs the border and Invert hides the inside instead of the outside.

## Edge blending and colour {#blending}

For projectors that overlap, set the blend width of the shared edges in percent of the output. Curve and Gamma shape the fade so the two fades add up to the original brightness in the overlap. Black level raises the black of the picture outside the blend zones, because two overlapping projectors add up their grey, so the overlap looks lighter than the rest. Brightness dims a projector that is brighter than its neighbour.

Every slice has its own colour correction and so has the whole output: gain for red, green and blue, saturation, contrast, gamma and black lift. Use it to match projectors of different age.

## Several projectors at once {#arrange}

Arrange outputs sets up a grid of overlapping projectors in one click. Enter the number of Columns and Rows and the Overlap in percent of the whole picture. NyrexVJ then sets up the picture areas and the edge blending for that grid. Fine tune afterwards.

## 3D mapping onto surfaces {#spatial}

Corners and warp fit a picture onto one flat screen. 3D mapping is for a room with real things in it, such as a wall, a pillar or a box: you tell NyrexVJ where the projector stands and where the surfaces are, and the picture is drawn onto them with the right perspective. It is off until you switch it on, it works per slice, and the other slices and outputs stay flat, so one venue can mix both.

Open Settings, Output, pick the output and find the block 3D mapping. Tick Use 3D mapping for this slice. NyrexVJ starts with a projector and one wall in front of it. While it is on, the corners and the warp of that slice are not used; the mask, the edge blending and the colour still are.

### Describing the room {#spatial-room}

Every position is in metres: X to the right, Y up and Z towards the audience. A projector or viewer with all angles at zero looks along minus Z. Positive yaw turns it to the left, positive pitch looks up and positive roll lifts its right side. The block prints this line above the controls.

The Projector has a Position, its Angles, a Field of view (the vertical opening angle of the lens) or the Throw ratio of its data sheet, which is the same setting, an Aspect that matches the output, a Lens shift for projectors that throw upwards and a Near and far distance. Aim at the surfaces turns it towards the middle of the surfaces.

Surfaces are the real things the projector lights. Add wall and Add box give you a start, and you can add, duplicate and remove up to 16 surfaces. Each is four corners in metres, in this order as seen from the front: top left, top right, bottom right, bottom left. The front is the side the projector has to be on; the back is not drawn unless Both sides is ticked. The Picture rectangle is the part of the picture that this surface shows, from 0 to 1, and Show all of the picture resets it. Subdivisions only make the surface finer; a flat one needs very few.

The two choices below the tick box decide what the surfaces show. Picture on the surfaces gives each surface its own rectangle of the picture. Picture seen by a viewer puts a virtual camera in the room, the Viewer, and each surface shows what that viewer would see there. Use that for forced perspective, where a picture only looks right from one spot.

### Calibrating by hand {#spatial-calibrate}

Calibration finds where the projector really stands from points you know. It needs a tape measure and some patience.

1. Pick points you can find again in the room, such as corners and marks on the surfaces, and measure them in the same coordinates as the surfaces. Four points are the least, and they must not lie on one line; spread them over the surfaces and use more for a better result.
2. Add them under Calibration with Add point, or Add the corners of the selected surface. Enter the position in Place in space.
3. Tick Show the points on the output and switch on the test pattern. Each point shows a green cross where the light has to land and an orange X where the current projector pose puts it.
4. For each point move the green cross, with the mouse or with the arrow buttons (one pixel at 1920 wide, ten with Shift), until the light lands on the real mark. Put the cross where the pose puts the point shows you what the pose says now.
5. Press Solve the projector pose. The result shows the average and the worst error in pixels at 1920 wide, and the list shows the error of every point. A point with a large error is usually a wrong measurement or a cross on the wrong mark.
6. If the numbers look good, press Apply to the projector. Undo puts the old pose back. A result that does not fit is reported and changes nothing.

Leave Solve the field of view too off when you know the lens; with it on you need six points and the pose is less steady.

> Tip: Look at the line under the title of the block. It counts the triangles that are drawn, that face away, that are behind the projector, that are cut at the near plane and that fall outside the picture, which tells you quickly why a surface stays dark.

### What to know {#spatial-limits}

Surfaces are drawn with a depth buffer, so a pillar in front of a wall hides it. If an output window has no depth buffer, the block says so and the surfaces are drawn in the order of the list. With several projectors give each output its own projector, calibrate each one, and set the edge blending of the overlap on both as usual; the blend does not know which surface the light hits. The markers are drawn on the output window and in a capture, not in NDI. The mesh counts in the output memory budget.

Not built: calibration with a camera, lens distortion, surfaces that are not flat rectangles and a projector that moves during the show.

> Warning: 3D mapping was built and tested against a computer model of the projector and the room, with a software renderer. It was not tried with a real projector, a real room or two real projectors. Calibrate with real points before the show and check the result with a tape measure.

## Venue setups {#venues}

A venue setup saves all outputs of a room as a small file, with the displays, slices, warp, masks, blending and colour. Save as, Load, Duplicate, Export and Import manage them, and you can drop a setup file onto the window. `--venue NAME` loads one at start. That way you build the mapping once in a club and load it in one click the next time.

## NDI per output {#ndi-output}

Each output can send its own NDI source that carries the output exactly as the window shows it, with masks, warp and colour. The NDI library is not shipped with NyrexVJ, install the free NDI Tools. A memory budget of 384 MiB is tracked for masks, delay and NDI readback, and the settings show how much the current setup needs.

## Frame lock and delay {#frame-lock}

Frame lock draws all output windows first and swaps them right after each other, so several screens show the same frame. Each output can be delayed by 0 to 8 frames to line up screens with different processing time. The settings show the measured swap skew, and the Sync bars test pattern helps you film several screens to compare them. Below the swap skew, the table **Refresh rate and swap timing** lists every open output with the refresh rate the system reports for its screen, how often its swap was measured per second, and its drift, phase and outliers against the first output; an orange note appears when the screens report different refresh rates, because the software frame lock cannot keep them in step. The numbers are the times at which NyrexVJ's swap call returned, not what the screens do, so a drift near zero is no proof that they are in step. It is not a hardware genlock. Below the swap skew, the line **Genlock** always reads "Not active" and tells you why: the driver was not asked, it cannot be detected here (Wayland and EGL do not list the extensions), reading the driver failed, this computer draws with a software renderer, the driver lists no swap group or genlock extension (normal for most graphics cards), or the driver lists them but NyrexVJ does not use them. The line also lists the extension names the driver reports and says whether the software frame lock is on. NyrexVJ cannot see a sync board or a lock, never says that one is active and does not switch any of it on; set up a sync board in the driver's own control panel and film the Sync bars to see what you get.

> Warning: The mapping features were built and tested with test pictures and a software renderer. There was no real projector or multi-monitor test yet. Try your setup in the venue before the show.

# Colour: LUTs, HDR videos and the display {#color}

## How NyrexVJ treats colour {#color-model}

Layers, mixing and the main picture are 8 bit and use the sRGB look: every picture is stored with the sRGB curve and the Rec. 709 colours, and layers are blended in those stored values, as they always were. Nothing in this chapter changes that, and nothing here is on until you switch it on, so a show you have already built looks exactly as before. Four tools are optional: a colour stage with a LUT, tone mapping for HDR videos, a display setting for each output, and a composition of the layers in linear light. The page docs/COLOR.md of the project lists, path by path, what keeps which bit depth and how it was measured.

## A look from a .cube file {#color-lut}

A LUT is a table that turns every colour into another one, and it is how grading programs hand a look to other programs. NyrexVJ reads 3D tables in the `.cube` format that DaVinci Resolve, Adobe programs and many others export.

1. Copy the `.cube` file into the `luts` folder of the data folder. The button Open LUT folder in Settings, Performance, Colour opens it for you.
2. Tick Colour stage with LUT (experimental). Choose the file in the list, and press Refresh list if it does not show up yet.
3. Set LUT strength. 0 is the original picture, 1 is the look completely, and values in between mix the two.

The look is applied once to the finished main picture, after the deck transition and before the outputs, NDI, Spout and the recording, so everything that leaves the program has it. The transparency of the picture is not touched. The settings show the size of the table and the extra graphics memory, one more picture plus the table. Switch the stage off and the picture is exactly the same as if it had never been on.

Only 3D tables with 2 to 65 points per side and up to 64 MB are read. A 1D table, a damaged file or a file with a strange name is refused with a message and, if possible, the line number; the picture is not changed. Tables with few points give a coarser result than tables with 33 points.

Dither the LUT output adds a fixed fine pattern when the result is reduced to 8 bit, so smooth gradients show less banding. A value that is already an exact 8 bit level is not changed, and the option is off by default.

## HDR videos {#color-hdr}

Some videos are made for HDR screens (the transfer curves PQ and HLG). On an ordinary screen they look flat and grey, and the video monitor says that the file is HDR. Switch on Tone map HDR videos to SDR in Settings, Performance, Colour and NyrexVJ turns them into a normal picture while the graphics card converts the colours of the video.

- Reference white (nits) says how bright normal white is inside the video. 203 is the usual value; lower values make the picture brighter.
- Video peak (nits) is the brightest value the video was mastered for. This is where the picture reaches white.
- Tone mapping chooses Soft shoulder, which leaves normal brightness alone and only rolls off the brightest parts, or Filmic, which has more contrast.

Colours that an ordinary screen cannot show are moved inwards, not simply cut off. Tone mapping works only while Convert video colours on the graphics card is on. Videos that the processor converts and HAP videos are not changed, and an ordinary SDR video looks the same with the option on. It is a sensible conversion, not a calibrated one: compare a file you know with a reference player and set the two values by eye.

The video monitor and the tooltip of a clip also say what NyrexVJ does with the colour tags of a file. An SDR video with the BT.2020 curve (transfer code 14 or 15) is shown as SDR, and an SDR video with Display P3 or Rec. 2020 colours is shown without a gamut conversion, so its colours look less saturated. A transfer curve, colour primaries or colour matrix that NyrexVJ does not handle, or a code that does not exist, is named with its number and the video is shown as SDR instead of being guessed. If a file carries Dolby Vision data or HDR10+ dynamic data, the monitor says so; neither is played back, and the video is shown as its HDR10 or base picture.

## The display of an output {#color-display}

Settings, Output, Display of this output tells NyrexVJ what the screen or projector on that output expects. Colour gamut can be Rec. 709 (the default, the same as sRGB), Display P3 or Rec. 2020, and Transfer can be sRGB (the default), Gamma 2.2, 2.4 or 2.6. With the defaults nothing is done at all. With other values the picture of that output alone is converted, after the colour correction of the slice and the output and before the edge blending, brightness and black level. The test pattern and the sync bars are not converted. The NDI source of that output shows the converted picture, because it carries the output as the window shows it.

Choose a setting only if the screen or projector really is set to it, for example a projector in a Display P3 mode. A wrong setting makes colours dull or too strong. Reset display returns to the default. The setting is saved in the venue setup and only when it is not the default.

## Layers in linear light {#color-linear}

Normally the layers are blended in the stored sRGB values. That is how NyrexVJ has always looked, and it is why a fade to half opacity looks darker than half the light, and why two bright layers added together turn white so quickly. Linear light composition (experimental) blends the layers the way light adds up instead. Switch it on in Settings, Performance, Colour.

- The layers are decoded to linear light, blended in two 16 bit float pictures, and turned back into the normal 8 bit picture in one last step. Normal, Add, Screen and Multiply, and the opacity of every layer, then follow the real light. A fade looks lighter than before, an Add looks softer and keeps colours that used to run into white.
- Values above white are kept until that last step. Values above white means what happens to them there: Clip cuts them off, which is what the normal picture does anyway, while Soft shoulder and Filmic bring them back into range and keep the colour balance. White point sets how many times normal white the tone mapping brings down to white (4 is the start value). It is only used with Soft shoulder and Filmic.
- Everything after the composition is as before: the master effects, the colour grade, the transition, the colour stage, the outputs, NDI, Spout and the recording. The picture that leaves NyrexVJ is still 8 bit.
- The settings show how many pictures were made in linear light and how many the normal way. NyrexVJ steps aside to the normal way while the crossfader, the groups or the A and B buses are mixing, and while a route needs a picture from the middle of the layer stack, so these cases look as they did before. The effects of a layer and the modes from Subtract upward still work on values between 0 and 1.
- It needs two more pictures of graphics memory (31.6 MiB at 1920x1080) and more graphics time. On the software renderer used for the tests four layers at 1920x1080 took 132 ms instead of 72 ms per picture; a real graphics card is expected to do much better, but this was not measured. Switch it off and nothing is held, and the picture is exactly as if it had never been on.

A show that was built with the normal blending changes its look when you switch this on, so decide before you build a look, not during the show.

On the Output page every output window shows the format that the graphics card reported when the window was opened (for example 8/8/8/8 bit) and the extensions that the driver lists for pixel formats and colour spaces. A listed extension is not proof that a 10 bit or HDR picture reaches the screen, and NyrexVJ does not ask for one.

## What colour management does not do {#color-limits}

The picture that leaves NyrexVJ stays 8 bit and SDR on every path, also with linear light composition, which keeps its float pictures inside the composition only. There is no 10 bit output, no HDR output, no HDR information for a screen, an NDI receiver or a capture card, and no SDI. A 10 bit video is reduced to 8 bit when it is shown, and a recording in a 10 bit format such as ProRes still holds an 8 bit picture. NyrexVJ does not read the colour profile of a screen. Settings, Performance, Colour shows the colour depth that the graphics card reports for the main picture.

> Warning: Colour management was built and tested against a computer model of the colours, with a software renderer and two short HDR test clips. It was not tried with a real HDR file, a wide gamut screen or projector, a capture card or a real graphics card. Look at the picture on the real screen before the show.

# Recording {#recording}

## Start and stop {#record-start}

NyrexVJ can record the final picture of the show into a video file while it plays. Use the menu Output, Start recording, or `Ctrl+Shift+R`, and the same keys stop it again. Settings, Recording has all options and live numbers. The status bar shows REC, the recorded time and, in orange, the dropped frames.

Stop saves the file. If you close the program while it records, it saves the file first. Cancel and delete stops at once and deletes the file. Files are named with the date and time of the start and are saved in the Recordings folder of the data folder unless you choose another folder.

## What is recorded {#record-what}

The picture that the engine renders for the composition, the same picture that goes to the preview, to Spout and to NDI. It has the resolution of the composition and is scaled to the size you choose for the file. What a single output window shows after mapping is not recorded, use NDI per output or a capture for that. The recording has no transparency and no sound from videos. Sound comes from the audio source in Settings, Audio when Record sound is ticked.

## Formats {#record-formats}

NyrexVJ tries every format with a small test picture and lists only the ones that work on your computer. FFmpeg does the encoding.

| Format | File | Good for |
| --- | --- | --- |
| H.264 | MP4 | Sharing and small files, the processor does the work |
| H.264 on the graphics card | MP4 | The same, the graphics card does the work |
| HEVC on the graphics card | MP4 | Smaller files than H.264 |
| ProRes 422 HQ and 4444 | MOV | Video editing programs |
| HAP, HAP Alpha and HAP Q | MOV | VJ programs, very light to play back |
| Motion JPEG | MOV | Simple and robust |
| FFV1 | MKV | Lossless archives |
| VP9 | MKV | The web, slow to encode |

## Size, frame rate and quality {#record-size}

The size is the same as the output, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 or a custom size, with up to 3840 x 2160 pixels in total. The frame rate is 24, 25, 30, 48, 50, 60, 90 or 120. Quality sets the bit rate of H.264, HEVC and VP9 and the quantiser of Motion JPEG, the other formats have a fixed quality. Settings, Recording shows the memory that the recording needs.

## The show comes first {#record-safe}

The recording never makes the show wait. On the render thread only a copy of the picture is made, and everything slow runs on another thread. If the encoder is slower than the show, frames are dropped and counted instead of stalling the picture. The file keeps real time, so video and sound stay in sync even when the show stalls. With the option Keep the file readable after a crash the file survives a crash, and a full disk ends the recording cleanly.

> Tip: For a long show record with H.264 or a hardware format and a moderate quality. ProRes and FFV1 fill a disk quickly.

## Offline render {#record-offline}

Recording captures the show as it plays. An offline render makes a video of the show at its own pace, frame by frame, so that the same show gives the same pictures twice, and a queue lets you leave several renders running. It uses the same encoder as the recording. It is off until you allow it.

Open Output, Offline render... and tick Allow offline rendering. On the New job tab choose the name, the format, the size, the frame rate, the quality, the start and the length in seconds, and the sound, then Add to the queue. The job keeps a copy of the show as it is now, so you can go on editing. Run the queue one job after the other starts the first job; a job can also be started from the queue on its own.

**Sound.** Demo signal is the program's own virtual signal that moves with the beat. Silence gives the audio reactive parts nothing. WAV file uses a file, which drives the audio reactive parts and becomes the sound of the video. The live audio input is never used.

**Options.** Play the timeline plays your keyframes and cues from the start time. Warm-up frames run before the start so that feedback and particles are filled, and they are not saved. Transparent background keeps the transparency of layers in the normal blend mode and needs ProRes 4444, HAP Alpha, FFV1 or VP9. Render even when files are missing renders missing images, videos and models as nothing, otherwise the job does not start.

**While a job runs.** A small window shows the progress, the speed, the time left and the memory, with Pause, Continue and Cancel the render. The output windows show the render, and the show is locked: MIDI, OSC and the web page wait until the job is done. Do not use it during a performance.

**The queue.** Up to 64 jobs, one at a time. You can move, remove, pause, cancel and try a job again, and clear the finished ones. Every job has a report with the counters and the findings. The queue is saved, and a job that was running when the program stopped comes back as Interrupted. Try again starts it from the first frame.

**What is the same, and what is not.** On the same computer, graphics card and driver the same show gives the same pictures. Every frame waits until its text, images, 3D scenes and video frames are ready. Clips from NDI, cameras, streams and Spout cannot be reproduced and render as nothing, plug-in sources, person tracking and optical flow are not part of the promise, GPU particles can round differently on another card, and a hardware encoder may write different bytes for the same pictures. The report lists what applies to your show. Transparency does not reach the blend modes from Subtract on, deck transitions and the master colour grade.

**Limits.** A job stops with an error when the program uses more memory than the limit (3,072 MB at the start) or when the disk is almost full. At most 3840 x 2160 pixels, 6 hours and 1,500,000 frames per job.

> Tip: Try a short job of a few seconds first. The window shows the estimated file size and warns when the folder may not have enough free space.

# Control: MIDI, OSC and the web page {#control}

## Where it lives {#control-where}

Everything is under Settings, Control. The mappings and addresses refer to the working deck, the one you see in the clip grid.

![The Control page of the settings](settings-control.webp)

## MIDI {#midi}

MIDI works on Windows and on Linux. On Linux the controller must show up as an ALSA sequencer port, and `aconnect -l` lists them. Pick your controller under Device, press Add mapping, choose what it should control and then move a knob or press a key on the controller. The two are linked from that moment on.

Knobs and faders (CC) set values. Keys (notes) fire triggers or switch things on while held. Tick Invert to flip a fader, press Learn to give a row a new knob and Remove to delete it. Mappings are saved in `controls.json` in the data folder. A controller that another program has opened exclusively cannot be used by two programs at once.

> Tip: Map the Blackout switch to a big pad first. It is the control you will want most when something goes wrong.

## Feedback to the controller {#midi-feedback}

Many controllers have lit pads or motor faders that can show what NyrexVJ is doing. Tick Send feedback to the controller under the MIDI device and choose the Feedback device, which is often the same name as the input but listed on its own. Refresh devices looks again after you plug one in.

NyrexVJ then answers each mapping with the same note or control change it listens to. A pad is lit (value 127) while its clip is playing on its layer, while its column has a clip playing, while its deck is the working deck, or while its switch (blackout, bypass, solo, effect on or off) is on, and dark (0) otherwise. A fader or knob mapped to a value follows that value inside its low and high range. Only changes are sent, never the same value twice, and at most 64 messages per frame.

While you are moving a knob yourself, NyrexVJ stops sending fader values until a third of a second after the last movement, so the controller does not fight your hand. Pads are not held back. If the device stops answering, the page shows the message, feedback stops and the program carries on. Feedback works on Windows. On Linux the feedback device is not yet available and the page says so.

> Warning: Not every controller lights the same way. Some wait for a different note value for a colour, or want a special start message. NyrexVJ sends plain note and control change messages with the values 0 and 127, and nothing has been tried with real pads yet.

## Controller profiles {#midi-profiles}

A profile saves all your mappings under a name. Type a name next to Profile name and press Save profile. The list shows your profiles, and Load replaces the current mappings with the chosen profile. Use one profile for each controller or each kind of show, and switch before you start.

Profiles are plain files in the folder `midi_profiles` in the data folder, so you can copy one to another computer or send it to a friend. A file that is too large, damaged, not a profile, or written by a newer version is refused with a message and your current mappings stay as they were. Names can use letters, numbers, spaces, dots, dashes and underscores.

## OSC input {#osc}

Tick Receive OSC messages. OSC is off by default and listens on port 9010, because VRChat uses 9000 and the two should not collide. Only this computer can send to it unless you tick Accept messages from other computers, which lets anyone on your network control NyrexVJ.

Send one number to an address. Floats, integers and true or false are accepted and are read as 0 to 1. A message without a value fires a trigger or flips a switch. The Settings page lists every address and a click on one copies it.

| Address | Meaning |
| --- | --- |
| `/nyrex/master/level` | Master level, 0 to 1 |
| `/nyrex/master/blackout` | Blackout, on at 0.5 and above |
| `/nyrex/master/bpm` | Tempo, 0 to 1 maps to 40 to 240 BPM |
| `/nyrex/master/tap` | Tap tempo |
| `/nyrex/master/resync` | Restart the beat |
| `/nyrex/deck/1` to `/nyrex/deck/16` | Switch to that deck |
| `/nyrex/deck/next` | Next used deck |
| `/nyrex/column/1` to `/nyrex/column/8` | Trigger a column |
| `/nyrex/layer/L/clip/C` | Trigger the clip of layer L in column C |
| `/nyrex/layer/L/opacity` | Opacity of a layer |
| `/nyrex/layer/L/bypass` | Bypass a layer |
| `/nyrex/layer/L/clear` | Stop the layer |
| `/nyrex/layer/L/fx/S/enable` | Effect slot S on or off |
| `/nyrex/layer/L/fx/S/opacity` | Opacity of the effect in slot S |
| `/nyrex/layer/L/fx/S/param/P` | Parameter P of the effect in slot S |
| `/nyrex/macro/1` to `/nyrex/macro/8` | The eight macro knobs |

Layers go from 1 to 4, effect slots from 1 to 4 and parameters from 1 to 4. The master has the same effect addresses under `/nyrex/master/fx/S/`. There are more addresses for colour, speed, scale and solo, the Settings page has the complete list.

## OSC output {#osc-out}

Tick Send OSC data under OSC output. NyrexVJ then sends to `127.0.0.1` on port 9011, 60 times a second. Address, port and rate can be changed, only IPv4 addresses and `localhost` are accepted. All messages start with `/nyrex/out/`. You get the audio levels, the spectrum in 32 bands, the clock with tempo and beat position, beat and onset events and up to 16 values of your own, each following one control, for example the opacity of a layer. Programs like Unreal Engine, TouchDesigner or Max can use this to react to the show. The full table is in docs/UNREAL.md of the project.

To check the connection, a program can send `/nyrex/ping` with one whole number to the OSC input (tick Receive OSC messages, port 9010). NyrexVJ answers on the OSC output with `/nyrex/out/pong` and the same number, in the next frame. The time between the two is the round trip. It includes the network and up to one frame of NyrexVJ, so it is not the delay from the music to the picture. The answer goes to the address in the OSC output settings, not to the sender of the ping.

> Warning: Data is sent to the address you enter. Only use addresses in a network you trust.

## DMX input {#dmx-in}

DMX input lets a lighting desk, a DMX fader box or a program such as QLC+ move NyrexVJ the way a MIDI controller does. It receives Art-Net and turns DMX channels into controls. It is separate from the Art-Net output under Settings, Stage: it has its own port and its own list, and it sends nothing back. It is off until you tick Receive DMX over Art-Net.

The port is 6454 at the start and only this computer can reach it. Accept packets from other computers lets the network in, and anyone on that network can then control NyrexVJ, so only do that in a network you trust. The status line shows the port, how many packets arrived, how many other packets were ignored and how many controls were changed.

**Mappings.** Add DMX mapping, pick what it should control, then move a fader on your desk. NyrexVJ takes the first channel that moves and fills in the universe and the channel. Add by number lets you type them instead. A mapping has a universe (the Art-Net number from 0 to 32767), a channel (1 to 512), the control, Invert (the fader works the other way round) and an optional 16 bit mode, which uses the channel and the next one together. The control then follows the fader over its whole range. You can have up to 256 mappings.

**What happens to the controls.** The first packet only tells NyrexVJ where the faders are, so starting the program or the desk does not make the picture jump. A control changes when its channel changes. A control can also be moved by MIDI, OSC and the mouse, and the last one to move wins.

**What is not allowed.** Two mappings cannot overlap, and a 16 bit mapping uses two channels, so it cannot overlap another mapping either. Adding one that overlaps, or the same channel for the same control again, is refused with the reason. The same channel for two different controls is allowed and shown as a warning in the list under the mappings, like one control driven by two channels or by a MIDI mapping as well. If an Art-Net output of NyrexVJ itself sends to this computer on the port of the input, NyrexVJ would control itself, so the input stays closed and the window names the output. Change the address or the port of the output or of the input.

**Saving.** The mappings are saved in `dmxinput.json` in the data folder. A file that cannot be read is kept as `dmxinput.json.damaged` and the list starts empty. Mappings that are not valid are skipped and the window says how many.

> Warning: DMX input was tested with Art-Net packets that a program on the same computer sent to it. It was not tried with a real lighting desk, a real Art-Net node or QLC+.

## The web interface {#web}

Settings, Control, Web interface, tick Turn on the web interface and click Open web interface. NyrexVJ starts a small web server on `127.0.0.1` port 9020 and opens a page in your browser. The page shows the status and controls the master level, blackout, tap tempo, the 16 decks, the column triggers, the clip grid of all four layers with opacity, bypass, solo and clear, the factory looks and your own looks, and the outputs.

It is off until you turn it on, and only this computer can reach it. If you tick Allow other devices on the network, any device that knows the token can control NyrexVJ, over a connection that is not encrypted, so do it only in a network you trust. That is how you use a phone as a remote.

Every request needs the token. It is shown on the Settings page and kept in a file of its own. Copy token copies it, and New token replaces it and signs out every open page. Do not show the token on a stream. The same server offers a documented REST API under `/api/v1/` for scripts, described in docs/API.md of the project.

**Which parts are open to other computers.** At the top of Settings, Control, the section Network access lists every part of NyrexVJ that accepts connections from other computers right now: the web interface and its stream, collaboration, network sync, OSC input and DMX input, each with its port and with what protects it. NyrexVJ has no TLS of its own, so none of them is encrypted; use a network you trust, a VPN, an SSH tunnel or a TLS proxy in front of it (docs/API.md and docs/COLLAB.md describe them, and say what was and was not tried).

**A web page of your own.** By default only the page that NyrexVJ serves itself can use the web interface from a browser. If you host a control page on another address, type its address (scheme, host and port if it has one, without a path) into Allowed web origins below the web interface; separate several with spaces. The token is still needed, and a site you list can do everything that the token can do, so list only sites you control.

**WebSocket stream.** Apps and tools that want to follow the show live can keep one connection open instead of asking again and again. Tick Turn on the WebSocket stream below the web interface. The address is `ws://127.0.0.1:9020/api/v1/ws` (with your port). A client signs in with the same token, either in the handshake or in its first message, and then follows topics: the status, the layers, the decks, the outputs and the control values, all of them or only the ones whose id starts with a prefix such as `layer/1/`. It gets the whole content once and after that only what changed, at most 10 times a second unless it asks for more (up to 30). The stream can only read until you tick Allow changes through the WebSocket; then a client can also set controls, with the same ids as MIDI and OSC. Both choices are off in a new installation. A client that does not read fast enough is closed, and nothing a client does can hold up the picture. Like the rest of the interface the stream is not encrypted. The messages, limits and error codes are in docs/API.md of the project.

# Show sync and timecode {#sync}

## One beat clock {#sync-clock}

One beat clock drives everything that follows the beat. Settings, Sync chooses its source. Automatic takes the best source that is present, in this order: Network, Pro DJ Link, Mixxx, timecode, Ableton Link, MIDI clock, audio, manual. Or you fix one source. The clock corrects a phase error gradually, so a picture on the beat does not stutter.

The page shows the active source, a lock state (Free running, Searching, Acquiring, Locked or Lost), the phase error in milliseconds and a latency offset from minus 500 to plus 500 ms that you can set if the picture is a little early or late against the sound.

![The Sync page of the settings](settings-sync.webp)

## Timecode {#timecode}

Timecode can come as LTC from an audio input of its own, with 24, 25, 29.97 drop frame or 30 frames a second, or as MTC over MIDI. Use a line input that only carries the timecode signal for LTC. If LTC and MTC both run, LTC is used. Timecode drives the clock position, two modulation sources (Timecode second and minute) and the cue list.

## MIDI clock {#midi-clock}

MIDI clock, start, stop and song position are followed. The MIDI device is chosen on the Control page and the Sync page shows whether clock is received, whether the transport runs and the position.

## Pro DJ Link {#prodjlink}

Tick Listen for Pro DJ Link beats to follow the beat packets of DJ players that use Pro DJ Link in your local network. NyrexVJ opens a UDP listener on port 50001. It never announces itself as a player and sends nothing, so there is no play state and no master flag, only the beats. Choose which player to follow.

## StageLinq {#stagelinq}

Tick Listen for StageLinq devices to see which Denon DJ devices are on your network. NyrexVJ opens a UDP listener on port 51337 and lists every device that announces itself: its name, its software and version, its address and service port and how long ago it was last heard. A device disappears from the list after ten seconds of silence or when it says it is going offline. The listener only receives. It never announces itself, never connects to a device and sends nothing, and it does not read beats, so it is **not a sync source**: the beat clock does not use it. Use MIDI clock or the audio analysis for the tempo of Denon equipment.

> Note: the listener was written from a public description of the announcement of one device and was tested with frames made by the tests. It has not been tried with a real Denon player or mixer. If your device does not show up, the page counts the frames that were refused as malformed or ignored; a device on another subnet or behind a router is not heard.

## Ableton Link {#ableton-link}

Ableton Link keeps tempo and beat in time between programs in the same network, for example a DJ program or a music program that has Link. It needs a build of NyrexVJ that contains the Link SDK. The official downloads do not, because the SDK is licensed under the GPL (see the end of this section). In a build without it the checkbox is switched off and the page says so.

Tick Follow Ableton Link to join the Link session of your network. NyrexVJ then follows the tempo and the position inside the bar, and every other Link program in the network can see this PC. Link counts as a source only while at least one other program is connected, and the page shows No peers until one is. In Automatic, Link is used before MIDI clock and audio, and after Network, Pro DJ Link and timecode. Beats per bar is the length of the bar in the session; set the same number as in the other program (4 is the usual one) so that the bar start matches.

NyrexVJ sends nothing to the other programs unless you switch one of two options on. **Send my tempo to Link** shares the tempo of the beat clock once and again every time you change it, and never moves the beat of the others. It does nothing while Link is the source the clock follows, so a PC that should lead the tempo uses a fixed source (Manual, MIDI clock, audio or Pro DJ Link) and not Automatic, which follows Link as soon as another program is connected. **Share play and pause** links Play and Pause of NyrexVJ with start and stop in the session, in both directions; only programs that also have start and stop sync on take part. When two sessions meet, Link decides which tempo is kept, so your tempo may be replaced by the one of the other session.

If another program is not found, check that both PCs are in the same network, that the firewall lets UDP multicast (address 224.76.78.75, port 20808) and UDP between the PCs through, and that the Wi-Fi does not block multicast.

To build NyrexVJ with Link, clone the SDK yourself (`git clone --recurse-submodules https://github.com/Ableton/link`) and configure with `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<the folder>`. The SDK is GPL version 2 or later, so a program built this way is GPL and whoever passes it on has to follow that licence.

## Mixxx {#mixxx}

Mixxx is a free DJ program. NyrexVJ can follow the tempo and the beat of a Mixxx deck, its play state, its cue and the crossfader. Mixxx has no MIDI clock output and no Ableton Link in its stable versions and gives no track name to scripts, so the data goes through a small script that runs inside Mixxx (Mixxx 2.4 or newer) and sends it over a MIDI port that only the two programs use. The two files of the script are in the folder `integrations/mixxx` of the source and in the folder Mixxx of the download packages.

To set it up, copy `NyrexVJ-Bridge.midi.xml` and `NyrexVJ-Bridge-scripts.js` to the controllers folder of the Mixxx settings directory (Windows `%LOCALAPPDATA%\Mixxx\controllers`, Linux `~/.mixxx/controllers`, macOS `~/Library/Application Support/Mixxx/controllers`). Make a virtual MIDI port: on Windows a loopback port such as the free loopMIDI, on Linux `Midi Through` or the virtual ports of `snd-virmidi`. Do not use the port of your DJ controller. In Mixxx open Preferences, Controllers, choose the virtual port, pick the mapping NyrexVJ Bridge and tick Enabled. In NyrexVJ tick Follow Mixxx in Settings, Sync, choose the same port in MIDI port (Refresh devices updates the list) and choose the deck.

Automatic follows the playing deck that is the most audible, judged by its channel fader and the crossfader, and keeps it until another deck is clearly louder. Deck 1 to 4 follows that deck whether or not it is audible. The page shows Waiting for Mixxx until the script's heartbeat arrives (once a second), Connected, no deck playing, and Following while the deck plays. When the heartbeat stops for 3 seconds the page shows Lost, trying again, Automatic uses the next source and the port is opened again. Mixxx has no bar information, so only the beat is followed and the bar start stays where it is; press Resync on the first beat of a bar to set it. Mixxx also gives no track name, no MIDI clock and no Link.

Three modulation sources, Mixxx crossfader, Mixxx playing and Mixxx cue, are in the list while Follow Mixxx is on. NyrexVJ sends nothing to Mixxx. The sound leaves Mixxx a little after the position that it reports; set Latency in Settings, Sync until the picture sits on the beat.

The script and its mapping were tested against a simulation of the script interface of Mixxx and not yet with a real Mixxx, and the loopback ports were not tried with one. Check that the page goes to Connected before you rely on it at a show.

## Network sync: several PCs {#sync-network}

Two or more PCs that run NyrexVJ can follow one master: the beat, the tempo, play and pause, the timecode, the levels, colours, effects, macros and blackout, the deck and the clip that plays on each layer. Use it for a second output, for a second computer that carries a heavy layer, or for a backup that should stay warm. It is **off by default**. Open Settings, Sync and look for the block Network sync.

1. **On the master PC** choose the role Master. Tick Allow other PCs in the network if the followers are other computers; leave it off for two programs on one PC. Press Copy key.
2. **On each follower PC** choose the role Follower, type the IPv4 address of the master (for example `192.168.1.20`, or `127.0.0.1` for two programs on one PC) and the same port as on the master (9030 at the start), paste the key and press Use this key.
3. **Compare the Key check code** on both pages. It is a short code made from the key, it is safe to read out loud and it must be the same on every PC.
4. **Allow the UDP port** in the firewall of the master PC.

The status of the follower goes from Connecting through Getting the show state to In sync. The page shows the offset, the round trip and the jitter of the clock, the tempo and how many controls, clips and deck switches were applied. Three ticks decide what a follower takes over: Follow the controls, Follow decks and clips, and Follow beat, tempo and timecode. While a follower follows the controls, its own timeline and cue list are paused, because they would fight the master.

> Note: Media files are never sent. Every PC needs its own copy of the images, videos, models and shaders. A show package (File, Export show package) is a good way to put the same files on every PC. The master sends the names of its decks and clips, and a follower lists what is different here: a clip that only the master has, a cell that holds another clip, a deck that is not in use. A clip whose name differs is not started, so a wrong picture never plays by mistake.

If the connection drops, the follower says Master lost, holding the last state: it keeps the last values, the tempo keeps running at the last value, its timeline and cues stay paused, and it reconnects on its own. After that only what changed on the master meanwhile is applied; something you edited on the follower that did not change on the master stays as you left it. If the two programs are different versions and their controls do not match, the follower shows Clock only (other version) and follows the beat alone.

> Warning: Network sync is signed and not encrypted. Only a PC with the key can join or send, and a stranger cannot change the show, but someone in your network can read it. Use it in a network you trust, keep the key private, do not show it on a stream and press New key if it got out. A new key disconnects every follower until it has the new key.

> Note: This follows beat, tempo and show state over the network. It is not a hardware frame lock: each PC draws at its own frame time, so two outputs can differ by about one frame, and graphics cards, displays and projectors add their own delay. A master serves up to 8 followers. Finding PCs automatically, encryption, IPv6 and a shared timeline are not built, and it was tested on one computer and with simulated networks, not yet on a real network with real PCs.

## Hot standby: a backup PC that takes over {#sync-failover}

Hot standby uses two PCs for one show. The **primary** runs the show and the **standby** runs the same program, follows it through the network sync and keeps its picture black. If the primary stops, the standby can become the **leader**: it releases its picture, opens the network sync as master and tells the old primary to step down when it comes back. It is **off by default** and needs the network sync from the section above. Open Output, Hot standby to see everything in one window.

1. Set up the network sync first: one PC as master (the primary), the other as follower (the standby), the same key and the same media files on both.
2. On **both** PCs tick Use hot standby. Open the output window on both PCs, because an output that is not open counts as not ready.
3. Watch the table Readiness of this PC on the standby. It checks the connection, the program version, the clock, the age of the show state, the clips of the show (by name and as files on this PC), that both PCs have the same show, the outputs, that every playing clip really works, whether the primary reports a fault and the age of the last session snapshot. Ready means every check passed, Check means a hint and Not ready means a check failed.
4. Take over by hand with Take over... and confirm in the window that follows. The confirmation needs a moment on purpose. If the primary still answers, the window says so, because both PCs may then send a picture until the old primary has stepped down.

The standby takes over **by itself** only if you tick Take over automatically when the primary is lost, and only when all of this is true: the standby was ready for ten seconds before the loss, the primary did not answer for the set time (3 to 60 seconds, 5 at the start), the primary did not close on purpose, nothing is wrong on the standby (no clip that fails, an output that is open) and it did not already take over once. A takeover by itself happens once and you arm it again with Arm again. After a clean close of the primary there is no automatic takeover, but you can still take over by hand.

> Warning: An automatic takeover releases the picture of the standby without asking. NyrexVJ does **not** switch projectors, video cables or network streams. A video switcher, a matrix or an NDI router in front of the projectors has to move to the standby, by hand or by the control of that device. Without one, the projector keeps showing the input it is connected to, and a standby on another input does nothing for the audience.

When a standby takes over, it counts the leader epoch one up. If the old primary comes back, it hears the higher epoch from the leader, steps down and follows the new leader as the new standby, with its picture held black. While the network between the two PCs is cut, both PCs may think that they are the primary, because neither can tell the other. That is why the video switcher must decide which picture the audience sees.

The block Last takeover (measured, not promised) shows the numbers of the last takeover on this PC: after how long the loss was detected, how old the last state was, how long the standby had been ready before, and how long it took to serve as leader. These are measurements from your own network and PCs and not a promise. Events lists what happened, newest first.

> Note: The settings are Use hot standby, Keep the outputs of the standby black, The primary counts as lost after, Port as leader (0 means the port of the primary, which is right for two PCs; use another port only for two programs on one PC) and Take over automatically. Media files are never sent: a standby without a clip that the primary plays shows a table entry and does not play it. Only two PCs are supported, other followers of the old primary are not moved. A takeover does not open output windows, does not change monitors and does not start or stop NDI, Spout or the recording; they only get the picture again when the black hold ends.

## Collaboration: working on a project together {#sync-collab}

Two or more people can edit the same project from their own computers. It is for planning and preparing a show together: one person builds the decks, another works on the effects, a third writes the cues. It is **off by default**. Open Output, Collaboration... and tick Allow collaboration. Nothing is opened on the network until you start hosting.

**Show and project.** The **show** is what plays now on your computer. The **project** is the document that everyone edits: the names and content of the decks, their layers, effects and modulation, the cues, the LFOs, the transition settings and the beats per bar. Which deck is active, which clip plays, the master level, the tempo, the macros, the output size and everything about outputs, audio and MIDI are not part of the project and never travel. A change in the project does not touch your picture by itself.

1. **The host** (the computer that keeps the project) opens the Users tab, types a name, chooses Editor or Viewer, and presses Invite. Press Show invitation and send the text (it starts with `nvjc1-`) to that person in a private message. It works like a password: whoever has the text can sign in as that person, so send it only to them.
2. On the Session tab, tick Allow other computers to join if the guests are on other computers (leave it off for two programs on one computer), keep the port (9040 at the start) and press Start hosting. Allow the port in the firewall of this computer.
3. **A guest** opens the Session tab, types the address of the host (for example `192.168.1.20`) and the invitation text, and presses Join. Take the shared project into my show (on at the start) replaces your decks that are not live with the shared ones; switch it off to keep your own project and decide yourself what to share.

**What happens to a change.** A change to a deck that is **not** live is put into your show right away; it does not change the picture now, it is there when you switch to that deck. A change to the **live** part (the active deck, the cues, the LFOs, the transition settings, the beats per bar, a new or removed deck) waits on the Changes tab under Waiting for you to take them, and your picture stays as it is until you press Take into the show. Switch off Keep the live deck as it is only on a computer that does not play. Your own changes stay with you until you press Share my changes, or at once if Share my changes automatically is on (off at the start).

**Clashes.** If you and someone else changed the same value, nothing is overwritten. Both values are listed under Clashes to settle. Take theirs puts the other value into your show, Keep mine shares yours. Two changes to different values both stay.

**Roles.** An Editor can change the project. A Viewer can watch and take changes into their own show, and cannot change the project. The host is the owner and can invite people, change a role, remove a person from the session and delete an invitation at any time; the person who was removed is out at once.

**Undo.** Undo my last change takes back your own shared changes, one step at a time (up to 64), and only where nobody changed the value after you. It never undoes the work of others.

**Network breaks.** If the connection drops, the guest says Connection lost, trying again and reconnects by itself within a few seconds. What you and the others changed meanwhile is merged by the same rules when it is back.

**The People tab** shows who is online, in which deck each person works and whether they are editing right now. The Session tab lists the latest events (who joined, who could not sign in, who was removed).

> Warning: Collaboration is authenticated and **not encrypted**. Only a person with an invitation can join or change the project, but someone in your network can read what is sent. Use it in a network you trust, send invitations only privately, and delete an invitation that got out. Five wrong sign-ins within a minute lock that address for a minute.

> Note: Media files are never sent. Every computer needs its own copy of the images, videos, models and shaders. The project names a clip by its place in the Library, so every computer needs the same media in the same order; a value that this computer cannot use is kept as it is and counted under Values this program changed. A session holds up to 8 invited people at the same time and 16 connections, and the project can be up to 1 MiB. The host keeps the project: when the host leaves, the session ends and every guest keeps what it has. Applying changes from others rebuilds the show for a moment (about 12 to 26 ms in the worst case on the test computer, one frame). It was tested on one computer and with simulated networks, not yet on a real network with real computers.

## The cue list {#cues}

The cue list fires any control target at a time of the timecode: a clip, a column, a deck or a value. Add cue creates a cue at the current timecode, or after the last one if there is no timecode. Each cue has a time, an action and, for values, a value. Test fires it at once. Run cues turns the list on, and each cue fires once when the timecode passes its time. Cues do not fire after large jumps, so skipping through the timecode does not fire everything in between.

> Note: Pro DJ Link, LTC and MTC were tested with generated signals and not with real players, mixers or timecode generators. Ableton Link was tested against a second Link instance inside the test program, not against other programs on other computers. The Mixxx bridge was tested against a simulation of the script interface of Mixxx, not against a real Mixxx. Test your chain at the venue.

# The show timeline {#timeline}

## What it is for {#timeline-what}

The show timeline is an optional window that automates sliders and switches along a time line. You fade a layer or the master level over a song without touching a slider, or you run a prepared show against a timecode. It shows the cue list of Settings, Sync on the same ruler. It is off by default.

## Turning it on {#timeline-on}

The menu Timeline has Run the timeline, which turns the timeline on, and Show timeline window, which opens it. Until it is on, nothing is written and no cue is fired by the timeline, but you can open the window and prepare lanes. The menu also has Play or Pause, Stop and Release hand moves.

## Lanes and keyframes {#timeline-lanes}

Add a lane for any slider or switch with Add lane. Double click a lane to add a keyframe, drag it to move it in time and value, and right click it to choose Hold, Linear or Smooth. A square handle is a hold, a circle is smooth and a diamond is linear. Shift while dragging keeps the value and Ctrl keeps the time. The tick on a lane mutes it and the X removes it.

Clips, columns and decks are triggers and belong on the cue lane, not on a lane with a curve. The controls of shader clips cannot be automated yet.

![The show timeline with three lanes, keyframes and cues](timeline.webp)

## Position, loop and hand moves {#timeline-position}

The position follows a timecode when there is one, and otherwise runs on the Play, Pause and Stop buttons of the window. Click or drag on the ruler to move the playhead, and Shift and drag on the ruler marks a loop. If you move a controlled slider by hand, the timeline lets go of it until the next keyframe segment or until you release it. Release hand moves gives all controls back to the timeline.

Ctrl and the mouse wheel zoom around the pointer, Shift and the wheel scroll. Fit zooms so that every keyframe and cue is visible. Undo and Redo work for the timeline while it has the focus.

## Saving {#timeline-save}

Lanes are saved in `timeline.json` in the data folder, separate from presets and from `cues.json`. Settings of the window, such as what happens when the timecode is lost, are in its Settings popup. Details, limits and what was not tested are in docs/TIMELINE.md of the project.

## Event automation {#timeline-events}

Event automation lets rules react to something that happens and then move a control. When the kick pushes a macro above one half, switch a layer off two beats later. On every fourth bar press the trigger for the next deck. When the timecode is lost, set the master level to a safe value. The rules move the same controls as MIDI, OSC, the web page and the Show timeline, so they can move everything those can move. They are off until you turn them on, and a show that does not use them is the same show as before.

Open them with Timeline, Event automation.... The window has the mode, the status with its counters, the rules and a log.

**Mode.** The drop-down Run the rules has three choices. Off does nothing. Dry run follows the rules and only lists what they would do, and nothing is moved. Live moves the controls. Try a new rule in Dry run first and look at the counters and the log. The mode is remembered, so a program that was closed in Live starts in Live again.

**The rules are a chain of nodes.** Add a node... adds one, Remove this node takes one away, and every node has one or two inputs that name the nodes before it. The input drop-down offers only nodes that would not make a loop. A node is one of these:
- **Event** starts a chain. A control changes (pick the control; the source can be Anyone, By hand or From the timeline), every beat, every bar, a beat from the audio, a jump in time, timecode found, timecode lost, or the rules start. Shortest gap (seconds) merges events that come faster, and the newest value is kept; a controller that sends hundreds of values a second therefore gives a few events.
- **Compare** passes an event on when its value is greater than, at least, less than, at most, equal to or different from a number.
- **Condition** combines two switches with and, or, exactly one, or turns one switch around (not). It fires when its result changes.
- **Delay** passes an event on later, after some seconds or beats. Beats follow the tempo and stand still while the clock is paused; seconds keep running. A jump in time throws waiting events away.
- **Gate** lets events through only while a switch is on, or only while it is off.
- **State** remembers: a Latch stays on until it is reset, a Toggle flips with every event and a Counter fires on every n-th event (2 to 64). Reset is optional.
- **Action** moves a control: Set a value, Pass the value on, or Switch over for a toggle, and for a trigger it fires it. Runs says whether it runs for events with a value of one half or more, for the others, or always. A rule may not move the tempo.

**Who wins.** What you move by hand wins, then the Show timeline, then the rules. A rule does not write to a control while a lane of the timeline holds it (Blocked by the timeline), and when you move a control that a rule has moved, the rule stays away from it (Blocked by a hand move) until you press Give controls back. A rule that would write the value a control already has does nothing (Already at the value). What a rule writes itself never starts an event, so a rule does not start itself directly.

**Limits and the stop.** A graph has up to 64 nodes and chains up to 16 nodes deep. At most 16 controls change per frame, at most 256 delayed events wait, and events pass a limit of 400 per second. Whatever is dropped because of a limit is counted under Dropped because of limits. If that goes on for two seconds, the rules stop: the state shows Stopped: too many events, a line in the log file says so, nothing more is written and the window offers Start again. Look at the log, remove the cause (often two rules that feed each other) and start them again. A rule with a loop, a missing input or a control that does not exist is not run, and the error list names the node.

**The debug view.** The status shows the state, the counters, how many delays wait and how many controls are left to your hand. Under each node the table shows the last value, how long ago it was and how often it fired. The log lists the latest events, actions and drops; Clear the log empties it.

**Network sync and the timeline.** A PC that follows another PC pauses its own rules and starts them again when the sync ends, the same as it does for the timeline. A jump of the timecode or of the beat clock empties the delays and fires the Seek events once.

**Saving.** The rules are saved in `events.json` in the data folder when you change them. A file that cannot be read is kept as `events.json.damaged` and the program starts without rules. The rules are not part of presets or show packages. Details, the limits, the measurements and what was not tested are in docs/adr/0066 of the project.

The event window has a List and a Canvas view of the same rules. The canvas draws the nodes with their connections, with search, comments, a box selection, copy, cut, paste, Arrange the nodes and Show everything, and marks a node red or yellow when the check of the graph finds a problem. Arranging the nodes does not restart a running graph.

## DJ show automation {#timeline-dj-show}

DJ show automation follows a DJ set with scenes and cues. You give each song a trigger that you choose yourself, and each song has a cue set: a list of controls to move on certain beats, played on the beat clock from the start of the song. It moves the same controls as MIDI, OSC, the web page, the Show timeline and the event rules, so it needs no engine of its own. It is off until you turn it on, and a show that does not use it is the same show as before.

Open it with Timeline, DJ show automation.... The window has three tabs: Live, Sets and Log.

**It does not recognise tracks.** NyrexVJ does not know which track is playing. Pro DJ Link only tells it the beats and the tempo, never a title or a track, and StageLinq (which NyrexVJ can only list, see the Sync chapter) and Rekordbox give it nothing in this version. A song starts when you press its button, when its trigger arrives or when the timecode is inside its window, never because a tempo looks similar. The tempo you can enter for a song is shown next to the live tempo as a hint (fits, fits at half or double speed, differs) and never chooses anything.

**Mode.** Run the show has three choices. Off does nothing. Dry run follows the show and only lists what would happen, and nothing is moved. Live moves the controls. Try a new set in Dry run first and watch the Live tab and the Log. The mode and the chosen set are remembered, so a program that was closed in Live starts in Live again.

**Sets and songs.** On the Sets tab, New set makes a set and a set holds up to 64 songs, 32 cue sets and 16 commands. A song has a name, a cue set, an optional tempo hint and up to four triggers. The checks under the editors name every problem: a song with no trigger (only the buttons can start it), two songs with the same trigger, a cue set that does not exist or has no cues, a cue on a control that does not exist or may not be used, and an empty timecode window. Delete asks first. A set can be exported to a file and imported again; an import is added under a free name and never switched on.

**Triggers.** A trigger is a MIDI note, a program change or a controller (a controller counts from value 64 up) on one channel or on any channel, an OSC address (a message with the value 0 does nothing) or a timecode window in seconds. Learn a MIDI or OSC message waits for the next message from your controller and fills the trigger in. A command is a trigger of your own as well, for example a pedal for the next song. Learning also works while the mode is Off.

**Cue sets.** A cue is a beat, a control and a value. Add cue at this beat adds one, and the control is picked from the same list as in the Control page. Cues play in order of their beat, counted from the start of the song. A cue on a toggle is switched on from one half up, and a trigger is fired. A cue may not move the tempo: Tempo, Tap tempo and Resync cannot be chosen, and a set that has one is refused.

**Starting a song.** With At the next bar line a song waits for the next bar line of the beat clock, and its beats count from there. If the beat clock is not usable (paused, lost, still searching or locking), or the wait is longer than a limit of at most 30 seconds, the song starts at once and the counter Songs started without a bar line goes up. With Right away it starts the moment it is chosen. Choosing the song that already plays does nothing, so a pedal that bounces does not restart it; use the Restart command for that. Another song chosen within half a second of the last choice is ignored.

**Launch clips and columns at the exact beat.** A clip or column that a hand launch starts waits for the next beat or bar of the launch quantize. A cue is meant to land on its own beat, so with this option on (the start setting) the cue starts the clip at once, on the beat. With it off, a cue follows the launch quantize like your hand does and may land up to a bar later.

**Commands.** Next song, Previous song, Restart song, Hold (the show stops writing and skips the cues that come due), Resume (the show writes again), Give hand moves back, Manual only (songs start only from the buttons and commands, not from triggers or the timecode) and Automatic again. Each can be bound to a MIDI note, a program change, a controller or an OSC message, and each has a button on the Live tab.

**What you move by hand wins.** When you move a control that the show has moved (MIDI, OSC, the web page or the interface), the show leaves that control alone and counts Hand move noticed. It moves it again when you press Give hand moves back, or when the next song starts, unless Keep hand moves across songs until given back is on. A trigger cue is never blocked by this.

**When the beat clock is gone.** If the beat source that was locked is lost, the cues carry on on the free running clock for a time you set, Hold after the clock is gone (20 seconds at the start, 0 to 300). After that the state shows Held: the clock is gone, nothing is written and the cues that come due are skipped, never played late. Carry on without the clock accepts the free running clock. When the clock comes back, the show aligns its position again and carries on without a burst of late cues. A clock that drifts from the DJ beat for two seconds shows a warning and changes nothing. A PC that follows another PC in the network sync holds the show, like the timeline and the event rules.

**Jumps.** If the beat clock jumps, or the DJ jumps far into a track so that more than half a second of music passes in one frame, the cues in between are skipped and counted under Cues skipped after a jump, and a jump back plays them again from there. Nothing is played in a burst: at most 16 cues fire in one frame.

**The Log.** The Log tab shows the counters and what the show did, newest first: songs chosen and started, cues written, in Dry run, skipped, refused or blocked by a hand, jumps, the clock lost and back, and the time the window takes to draw. Nothing is kept after you close the program.

**Saving.** The sets are saved in `djshow.json` in the data folder half a second after you change them, and when the program closes. A file that cannot be read is kept as `djshow.json.damaged` and the program starts with no sets. The sets are not part of presets or show packages. The command line check `NyrexVJ --djshow-selftest` runs the show with the real engine and a simulated clock. Details, the limits, the measurements and what was not tested are in docs/adr/0070 of the project.

# Stage: DMX, VRSL and VRChat {#stage}

## What it does {#stage-what}

Settings, Stage turns any control into lighting data. Three parts work independently of each other. Art-Net sends DMX channels over the network, for example to HNode, QLC+ or a lighting console. The DMX strip draws the same channels as a row of grey blocks into the output video, the way VRSL reads DMX inside a video stream. VRChat parameters send values to your avatar over OSC.

![The Stage page of the settings](settings-stage.webp)

## Channels {#channels}

Each channel row has a name, a universe from 1 to 4, a channel from 1 to 512 and a source. The source is Fixed, with a value you set, or any modulation source: Bass, Mid, High, Level, Kick, an LFO, a macro, Beat or Bar. Two numbers set the value at source 0 and at source 1, and Invert reverses it. 16 bit uses the chosen channel and the next one. You can set up to 128 channels. A macro moves a light exactly like it moves an effect.

## Art-Net {#artnet}

Send Art-Net turns the output on. Set the Address of the node, the Port, the Net and the First universe. Universe 1 of NyrexVJ is sent as the first Art-Net universe and the next ones follow. Packets per second sets the rate. NyrexVJ only sends and does not answer polls from other devices.

## The strip in the video {#strip}

Draw the strip into the video puts a strip of 120 by 13 blocks at the top or bottom edge of the output picture. Every block shows one channel as grey, from black for 0 to white for 255. Use Channel layout to choose how the channels are arranged. At 1920 x 1080 every block has exactly 16 x 16 pixels. The strip covers the picture below it, so keep that edge free in your visuals.

## VRChat parameters {#vrchat}

Send to VRChat sends values to VRChat over OSC. Add a parameter, type its name as it is in the avatar and choose the source. Updates per second sets the rate.

## Test patterns {#stage-test}

The test patterns override the channels with a signal on Art-Net and on the strip until you choose Off. Use them to check the cabling and the world before you build a show.

> Warning: The order of channels and blocks in the strip follows the public VRSL description but was not checked against a real VRSL world. Nothing was tried with real Art-Net nodes or in VRChat yet. Test everything before an event.

## VRChat stage toolkit {#vrchat-toolkit}

The toolkit is a window with five tabs that helps you check the stage output you set up above: what is being sent, whether the channel rows make sense, where a channel lands in the strip, whether a node and VRChat answer, and a place to keep your setups as profiles. It adds no second output: Art-Net, the strip and VRChat are still sent by the settings on this page, and the toolkit only reads them. It is closed at the start. While it is closed it opens no network connection and does no work.

Open it with Output, VRChat stage toolkit... or with the button on this page.

**Overview.** The state of Art-Net, the strip and VRChat with the address, the packets per second and any error, the test pattern if one runs, a table of the four universes with their Art-Net universe numbers, and a list of checks. The checks name two rows that write the same channel, a 16 bit row that runs into another row, a channel that has no block in the strip with the chosen layout, a broadcast address, a port that is not the usual one, a switched-on output with nothing to send, a strip that does not fit the width of the output, a test pattern that is still running, and a universe that the LED pixel mapping also writes. The last line is always the note that the order of channels and blocks was not checked against a real VRSL world. Under VRChat parameters you see every parameter with the value it would send right now, worked out by the same code that sends it.

**Strip.** Draws the strip as the program works it out from your channel rows, once for Universes back to back and once for 40 columns per universe, and marks the layout you use. Blocks with an outline belong to a channel row, a blue line shows where the next universe starts, and moving the mouse over a block shows its column and row, its universe and channel, its value and its row. The table under the pictures lists every row with its block in both layouts. Point at a row to highlight it.

**Test patterns.** The patterns of Settings, Stage and three more: Single channel lights one channel of one universe, Sector lights the 13 blocks of one column, and Strip corners lights the four corner blocks. For each setting the tab shows which block should light in both layouts. To compare with HNode, pick Single channel, send the same channel from HNode and look at which block lights. If the blocks differ, try the other layout. If both differ, open an issue with pictures of both strips. A pattern is not saved and ends when you pick Off. While one runs, all four universes are sent if Art-Net is on, and a pattern you started here ends when you close the window.

**Connection.** Everything here runs only when you press its button, stops by itself and sends nothing else. Send one ArtPoll sends a single small packet to the address of the Art-Net node you set (never to a broadcast address, at most once every two seconds) and waits three seconds for answers. A node that answers is shown with its name, its address and the Art-Net universes it outputs, and the tab says which of your universes it lists. Listen opens the port that VRChat sends its own values to (9001 at the start) for 5 to 60 seconds and shows the avatar and the parameter addresses it sees; only this computer is accepted unless you tick Also accept from other computers, and only one program can listen on that port at a time. VRChat only reports values that changed, so a name that you do not see was not necessarily refused. Send once sends one OSC value to the VRChat address for the parameter name you type or pick; a running VRChat output overwrites it at its next update.

**Profiles.** A profile keeps your channel rows, the strip layout, the Art-Net net, first universe and rate, and the VRChat parameters and rate under a name, up to 32. Save current settings as new profile makes one, Update with current settings replaces the selected one, Apply puts it into the settings, and Rename, Duplicate and Delete do what they say (Delete asks first). Keep addresses and ports in the profile is off at the start: then applying a profile leaves your addresses alone. Applying never switches Art-Net, the strip or VRChat on, and it switches Art-Net or VRChat off when the profile carries a different address or port, so nothing starts sending to a new place by itself. Export selected writes one profile to a file and Import adds a profile file to the list under a free name without applying it.

**Saving.** The profiles are saved in `stageprofiles.json` in the data folder when you change them, and the file is only read when you open the window. A file that cannot be read is kept as `stageprofiles.json.damaged`. The profiles are not part of presets or show packages. Details, the limits, the measurements and what was not tested are in docs/adr/0069 of the project.

> Warning: The toolkit was tested with a simulated Art-Net node and a simulated VRChat on the same computer, and with software graphics. It was not tried with a real VRChat, HNode, a real VRSL world or a real Art-Net node, and the order of channels and blocks in the strip is still not checked against a real VRSL world. Do not assume that a setup works in VRChat because the toolkit shows no problem.

## LED pixel mapping {#pixelmap}

Pixel mapping sends the finished output picture to LED matrices, LED strips and single lights over Art-Net. Every fixture reads its own part of the picture at the points where its pixels sit, and the colours go out as DMX channels to an LED controller or an Art-Net node. It is off until you switch it on. It does not change the DMX channels or the strip in the video that you set up under Settings, Stage, and it does not write a strip for VRSL.

Open it with Output, Pixel mapping.... The window has the mode, a preview, the status, the output settings, the test patterns, the groups, the fixtures and a list of checks.

**Mode.** Off does nothing and sends nothing. Offline test works everything out and shows it in the preview and the counters, but sends nothing and opens no network connection, so you can build a layout without a controller. Live sends Art-Net to the address you set. When you leave Live or close the program, two black frames go out first, so the lights do not stay on their last colour.

**Fixtures.** Add a matrix, Add a strip or Add a ring. A matrix and a strip have a size and a place in the picture (position, size and an angle). Set where the cable starts (a corner), which way it runs (along rows or along columns), Serpentine if every second line runs back, a turn in steps of 90 degrees, and Mirror left and right or top and bottom. A ring has its pixels on a circle. Duplicate and Remove sit next to the list. There can be 16 fixtures, 4,096 pixels in each and 8,192 pixels in all.

**Patch.** Every fixture has an Art-Net universe, a First channel and a Fixture type that says what each channel of one pixel does (RGB, RBG, GRB, GBR, BRG, BGR, RGBW and GRBW as before, and Dimmer RGB, RGB Dimmer, RGBW Dimmer and Dimmer for lights that have a dimmer channel). At the end of a universe, Whole pixels only starts a pixel in the next universe when it would not fit (170 RGB pixels per universe), and Run on across the border fills all 512 channels. Universes go from 0 to 32767, and at most 64 can be used. The number is the Art-Net universe the receiver is set to; it does not use the Net field of the Stage settings.

**Fixture types.** A fixture type lists the channels of one pixel and gives each one a job: red, green, blue, white, a dimmer that carries the brightness, a fixed value or not used. A type has 1 to 16 channels and at least one of them must carry the picture. Open Fixture types to see the types of this layout and the library. New fixture type makes one: add channels, pick the job of each, move them with Up and Down, then Save the type. Also keep it in the library puts it into `fixtures.json` in the data folder too, so another layout can take it with Use here or Take it from the library. A built-in type cannot be changed. If a fixture names a type that is not in the layout, the window says so and the fixture is left out until you pick another or take the type from the library. A dimmer channel gets the brightness of the pixel and the colour channels keep the colour at full strength, as most lights with a dimmer expect. Fixed and not used channels are part of the patch but not of the power limit.

**Placing points.** A fixture of the kind Points has an editor under Place the points. Click a point to pick it, drag to move it, drag on empty space to pick several, double click on empty space to add one, Delete removes the picked points, Ctrl+A picks all and the arrow keys nudge them. Ctrl adds to the picked points. Snap to the grid makes moved points land on a grid from 1/4 down to 1/64 of the picture, or off. The buttons mirror, turn by 90 degrees, make bigger or smaller, line up, spread evenly across or down, copy and delete the picked points, and Reverse the wire order turns the whole order around, because the first point is the first pixel on the cable.

**Several fixtures at once.** Ctrl and click in the fixture list picks more than one fixture. Under Edit the picked fixtures together you can send or not send them, set their group, brightness and fixture type, move them with Left, Right, Up and Down, snap them to the grid and patch them one after the other, each on channel 1 of its own universe starting at the First universe you set.

**Levels.** The master level, Highest level (no colour channel goes above it), Gamma (1.0 leaves the picture as it is, 2.2 is common for LEDs), Take white out of the colour for RGBW pixels, a Fixture brightness and eight Groups that lower a set of fixtures together. The Power limit lowers all pixels together when the sum of all channels would pass that share of full white. It is a limit in the program and does not know what your panel and power supply can carry.

**Speed.** Frames per second is lowered on its own when the universes would send more than 1,500 packets per second. Picture detail (width) is the width of the small picture that the fixtures read, from 64 to 512 pixels. The picture is about one frame old when it is sent, and the status shows the delay from the picture to the packet. A universe is sent when something in it has changed, and once every second as a refresh.

**Test patterns.** The wire patterns (all white, all red, all green, all blue, Chase along the wire, Ramp along the wire and First pixels) ignore the picture and check the cabling, the colour order and the number of pixels. Colour bars, Corner marks and Moving bar replace the picture to check where the fixtures sit. They are not saved and are off at every start.

**Checks.** The list shows what does not fit: too many pixels or universes, a patch that runs past universe 32767, channels that two fixtures share, and DMX channels from Settings, Stage that send to the same address on a universe that the mapper also uses. A fixture with an error is left out and the others are still sent.

**Saving.** The layout is saved in `pixelmap.json` in the data folder when you change it, and the mode is saved in the settings when it is not Off. A file that cannot be read is kept as `pixelmap.json.damaged` and the program starts without a layout. Details, the limits, the measurements and what was not tested are in docs/adr/0067 of the project.

> Warning: Pixel mapping was tested against a program on the same computer that listens for Art-Net, and with software graphics. It was not tried with a real LED controller, an Art-Net node, HNode or a real graphics card. Start with a few pixels and a power limit well below 1, and check the cabling with the wire test patterns before you send a picture.

## Stage simulator {#stagesim}

The stage simulator is a 3D room that shows what the outputs you have already set up would cover: the projection surfaces, the projectors with their cones, LED walls and platforms. It draws geometry from your real settings, which are the 3D mapping of the outputs, the venue setups and the pixel mapping. It does not show real brightness, colour or shadows, and it calibrates nothing. It stays closed until you open it, and while it is closed nothing is created and nothing runs.

Open it with Output, Stage simulator.... The window has the source, the camera view, the preview settings, the status, the room layout, the coverage check and the export.

**Source.** Current outputs draws your outputs as they are now. Venue preview draws a saved venue setup that you pick in the list, without touching your outputs. An output that has no 3D mapping has no place in a room. It is counted under Outputs without 3D mapping and not drawn.

**Camera.** Free camera: drag to turn, right drag or middle drag to move, and use the wheel to zoom. Audience, Top view and Side view are worked out from the size of the room. Through projector and Viewer camera show what an output sees with its real pose and lens. Reset camera goes back to the start view. Under Saved views, Save current camera keeps the camera you see under a name (up to 8), Use as current camera goes back to it, and Store current camera replaces a saved view with the camera you see now.

**Picture.** Picture on the surfaces is Program output (the live picture, the same one the output windows get), Grid, Colour bars or Corner markers. The test pictures are fixed and show where each corner and edge of an output lands. Preview size is 640 x 360, 960 x 540 or 1280 x 720, Preview rate is 2 to 30 pictures per second (15 at the start). The switches Projection cones, Names, Floor grid, Platforms and LED walls only change what is drawn.

**What is lit.** A surface shows the picture where a projector reaches it: inside the view of the projector, facing the projector (a double sided surface is lit from behind too) and not faded out by the edge blending. Two projectors that overlap add up. The picture follows the slice, the picture area and the flips of the output. A surface that stands in front of another casts no shadow in the picture. Masks and the colour of an output or slice are not drawn.

**Depth order.** Depth order in the preview settings decides how surfaces hide each other. Depth buffer is the drawing of earlier versions and the default, so a project that never touches it looks as before. Depth buffer, fitted planes keeps the depth precise when the camera is far from the stage and draws the translucent platform faces from far to near, which removes the stripes where a platform stands on the floor. Sorted drawing, no depth buffer needs no depth buffer from the graphics driver: it draws the floor, the LED walls, the projection surfaces and the platforms from far to near by the centre of each one. In the six test scenes it gave the same picture as the depth buffer, and it can be wrong where large elements overlap or lie inside each other. If the driver gives the preview no depth buffer, the simulator switches to sorted drawing by itself, shows a warning in the window and writes a line to the log; the status row Depth order always names the order that is really used. Outlines switches the lines of the room, platforms, walls and surfaces on or off. The output windows are not changed by this setting.

**Room, platforms and LED walls.** The room is a box (Floor, Ceiling, Left, Right, Front, Back in metres, with +X to the right, +Y up and projectors looking along -Z). Add platform adds a box (up to 16) with a centre and a size. Add LED wall adds a wall (up to 8) with a centre, a width, a height and a turn and tilt; link it to a pixel fixture and its pixels sit on the wall the way the fixture is wired, in the colours that the pixel mapping works out. When the pixel mapping is switched off the walls stay dark, and a button switches on Offline test. Rotation and flips of the fixture only change which part of the picture it reads.

**Status and coverage.** The status shows how many projectors and walls are in the room, how many outputs were not placed, the drawing time on the processor and on the graphics card, the video memory and a list of things that do not fit: a projector without a usable surface, a projector or a surface outside the room, an LED wall that points to a missing or switched off fixture, and more. Check coverage samples every projection surface and shows the area that no projector reaches, that one projector reaches, that several projectors reach, and the overlap without edge blending. A projector only counts for a surface if its own surfaces are not in the way. The check stops at a work limit and says so.

**Export and saving.** Export plan writes one file with the venue setup, the pixel layout, the room, every projector with its matrices and cone, the surfaces, the LED walls, the coverage and the list of issues. Import layout brings back the room, platforms, LED walls and saved views of such a file, and nothing else. Save picture writes the preview as a PNG file. The room layout is saved in `stagesim.json` in the data folder when you change it. A file that cannot be read is kept as `stagesim.json.damaged`. Details, the limits, the measurements and what was not tested are in docs/adr/0068 of the project.

> Warning: The stage simulator was tested with software graphics and with the data of this program. It was not compared with real projectors in a real room, with a real LED wall or on a real graphics card. Treat the picture as a plan of where things should land, not as proof of how bright or how sharp the result will be.

# Plugins {#plugins}

## What a plugin is {#plugin-what}

A plugin is a library with a small C interface that adds modulation sources and image sources from your own code. A modulation source is a number from 0 to 1 about 60 times a second. It appears as Plugin 1 to Plugin 8 next to the audio bands, so you can use it anywhere that accepts a band. An image source delivers a picture of 1280 x 720 about 30 times a second, and it shows up as the clips Plugin Source 1 to Plugin Source 4.

> Warning: A plugin is native code and runs with the same rights as NyrexVJ. There is no sandbox. Enable only plugins from sources you trust.

## Enabling plugins {#plugin-enable}

Plugins are off until you tick them. Settings, Plugins lists the plugin folders found in the plugins folder of the data folder. A folder needs a `plugin.json` file. Tick Enable for a plugin, then pick its source for Plugin 1 to Plugin 8 or for one of the four image slots. Each source has up to four parameters. The start option `--no-plugins` switches all plugins off for one run. A plugin can also arrive in a community package, which copies it here and leaves it off, see [Community packages](#presets/community-packages).

## Safety {#plugin-safety}

Plugin code never runs on the render thread. Every call has a time budget. A plugin that is too slow, hangs or fails is switched off for the session without stopping the picture, and the list shows why. A plugin that was running when the program crashed is put into safe mode and stays off until you enable it again. Plugin bands are not available in the stage output.

## Running a plugin in its own process {#plugin-process}

Settings, Plugins has a box Run in its own process for every plugin. It is off by default. When it is on, the plugin runs in a second NyrexVJ process that is started for it. If the plugin crashes, hangs or asks for too much memory, only that process is stopped and NyrexVJ goes on. A process that ended by itself is started again up to 3 times within a minute, and then the plugin is switched off for the session with the reason *Process stopped*. A plugin in its own process is not put into safe mode, because the program did not crash.

This protects the show from the mistakes of a plugin. It is **not a sandbox**: the plugin has the same rights as NyrexVJ and can still read files, use the network and start programs. Running in its own process costs a little time for every call. If the system can not start the process, the plugin is not loaded and the list says so.

## Writing a plugin {#plugin-write}

The C header, an example plugin and the full reference are in docs/PLUGINS.md of the project. The interface is stable for every 1.x version. A plugin does not need to be changed to run in its own process.

# Settings reference {#settings}

## Opening Settings {#settings-open}

Open Settings with the menu Settings or with `Ctrl+,`. The window has a list of pages on the left.

| Page | What you find |
| --- | --- |
| General | Language, restore the last session, open the output window on start, decks |
| Appearance | Theme colour, interface size and display scale, contrast, keyboard navigation, status bar, reset the window layout and your workspaces (also export and import) |
| Audio | Audio source, gain, smoothing, beat sensitivity, sync BPM to audio |
| Output | Quality and resolution, Spout, NDI, up to four output windows with slices, mapping, blending, venue setups and frame lock |
| Recording | Format, size, frame rate, quality, sound, folder and the record buttons |
| Control | MIDI, OSC input and output, the web interface and its token |
| Stage | Art-Net, the DMX strip, VRChat parameters, channels and test patterns |
| Sync | Clock source, timecode, MIDI clock, Pro DJ Link, Ableton Link, Mixxx, the cue list |
| Updates | Update channel, automatic checks and downloads, the update status |
| Shortcuts | Your keyboard shortcuts: change, clear or reset them |
| Performance | Frame rate limit, frame budget, render quality, text and particles, measured frame times, memory, video and FFmpeg, DXV conversion |
| Plugins | Installed plugins and their sources |
| About | Version, links, the data folder |

![The General page of the settings](settings-general.webp)

## Appearance {#settings-appearance}

The theme colour changes the accent of the whole interface, and nothing else. There are eleven themes: Arena (the default, a dark teal), Studio, Orange, Blue, Red, Green, Purple, Pink, Cyan, Gold, Mono. Every one of them has the look of Resolume Arena: neutral greys without a colour tint, flat corners, grey tab bars with a darker selected tab, flat bars for the sliders with the name on the right, the value, two small fields for minus and plus and a thin marker in the accent, dark bands with a small triangle above each group of controls, a light tint of the chosen colour with dark text for the selected layer, deck and playing column, and the sans-serif font of the system instead of the built-in pixel font. A setup that used Studio before 0.60.0 is moved to Arena once. High contrast keeps its own bright outlines. Interface size scales all windows and text, and Reset sets it back. The same page holds the display scale, high contrast, keyboard navigation, the reset of the window layout and the workspaces; see [Interface, workspaces and accessibility](#interface).

# Interface, workspaces and accessibility {#interface}

Windows that you open for a single job (Settings, Creator, the manual, the shader editor, the node editor, the timeline and similar) have a close button, a small X, at the right of the title bar. Click it, or press `Esc` while such a window is in front and no field is being edited, to close the window. The windows that have a menu entry with a check mark (video routing, hot standby, the timeline window and the node effect editor) can also be closed by choosing that entry again; the others open again from the menu that opened them.

## The View menu {#view-menu}

The View menu sits between Edit and Output. It holds everything in this chapter that you want to reach in a second:

| Entry | What it does |
| --- | --- |
| Workspaces | Lists your saved workspaces, lets you save the current layout under a name and opens the place where you manage them |
| Reset window layout | Puts the seven main panels back into the default arrangement |
| Larger interface, Smaller interface, Normal interface size | Change the size of the whole interface in steps of ten percentage points (`Ctrl+=`, `Ctrl+-`, `Ctrl+0`) |
| High contrast | Switches the high contrast look on or off |
| Keyboard navigation | Lets you move between controls with the keyboard |
| Show status bar | Shows or hides the bar at the bottom |

## Workspaces {#workspaces}

A workspace remembers where every panel sits and how big it is: which panels are docked next to each other or stacked as tabs, and the position and size of the windows that float. It does not hold clips, decks, presets or settings. Loading a workspace changes the arrangement and nothing else.

To save one, choose View, Workspaces, Save current layout as..., type a name and press Enter. You can also do it in Settings, Appearance, in the block Workspaces, which also lists every workspace with its screen size, a Load button, an Export button and a Delete button. Delete asks once more (Really delete?) before it removes the file.

- A name is cut to 40 bytes. Characters that a file name cannot hold (`/ \ : * ? " < > |`) turn into spaces and repeated spaces become one. A name that is empty after that, or that Windows reserves (`CON`, `PRN`, `AUX`, `NUL`, `COM1` to `COM9`, `LPT1` to `LPT9`), is refused with a message. You can keep up to 32 workspaces.
- Saving under a name that exists replaces that workspace. Upper and lower case count as the same name.
- The files are plain text, one per workspace, in the folder `workspaces` of the data folder, for example `workspaces/Projector night.ini`. You can copy one to another PC. The first lines say which program and which window size it was saved at.
- A file that is damaged, too large or made by a newer version of NyrexVJ is listed as Damaged with the reason and cannot be loaded. The program never deletes or changes it.
- Docked panels keep their proportions when you load a workspace into a window of another size. Floating windows keep the position they were saved at. If one ends up out of reach, Reset window layout brings the main panels back.

### Giving a workspace to a friend {#workspaces-share}

Export turns a saved workspace into one file that ends in `.nyxlayout`, for example `Projector night.nyxlayout`. It is written to the folder `layouts_out` of the data folder, and the folder opens so that you can send the file on. If you enter another folder in the field Export folder (optional) first, the file goes there, and Open export folder opens that folder. To share the layout you have right now, save it as a workspace first.

To use a file you received, drop it onto the NyrexVJ window, or enter its path in the field Path of a .nyxlayout file in Settings, Appearance, Workspaces and press Import layout. The layout is added to your list; you load it from there or from View, Workspaces. Nothing changes on screen until you load it, so your own arrangement is safe.

- An imported layout never replaces one of yours. If the name is taken, a number is added (`Projector night 2`). A file name that is empty or reserved becomes `Imported layout`.
- The file is checked like a saved workspace before it is added. A file that is not a layout, is damaged, is larger than 256 KB or comes from a newer version of NyrexVJ is refused with a message and nothing is added. You can keep up to 32 workspaces; at that limit an import asks you to delete one first.
- A layout holds only the arrangement and the window size it was saved at, no clips, no paths and no settings, so it is safe to send. If your friend's screen has another size, docked panels keep their proportions.

## Interface size and display scale {#interface-size}

Settings, Appearance, Scale has two controls.

- **Interface size** is a slider from 0.70 to 2.50 (70 to 250 percent). It scales the text, the space around it, the rounded corners, the scrollbars and the windows that open at a fixed size. A window never opens larger than the main window. Reset puts it back to 1.00. The View menu and `Ctrl+=`, `Ctrl+-` and `Ctrl+0` do the same in steps.
- **Match the display scale** is off by default. When it is on, NyrexVJ also follows the scale that your operating system sets for the screen the window is on (125 percent is 1.25), on top of the slider. The current display scale is shown next to the box.

Both settings are saved. Nothing changes until you use them.

The two settings work together, and together they have a limit: the Interface size times the display scale cannot go above 4.00. If you set the slider to 2.50 on a screen with a display scale of 200 percent, NyrexVJ uses 2.00 for the slider in that run, so that the windows stay usable. The value of the slider that you chose stays saved and is not changed. The display scale itself is taken from 0.75 to 4.00.

## Window size and position {#window-size}

NyrexVJ remembers the size of its main window and whether it was maximized, and opens the next time the same way. The default is 1600 by 900 and not maximized; as long as the window has that size nothing is saved.

Settings, Appearance, Window has one option, **Remember the window position**. It is off by default. When it is on, the window also opens where you left it; when it is off, the system chooses the place and only the size is kept.

Whatever was saved, the window is brought back onto a screen that is connected. If it is larger than the usable part of that screen (the screen without the task bar), it is made smaller. If it would be partly or completely outside, it is moved inside. A position on a screen that you have unplugged is dropped, and the window opens where the system puts it. A saved size that is nonsense (below 640 by 360 or far too large) is ignored. A window that is minimized does not change what is saved.

`NyrexVJ --reset-interface` forgets the saved size, the position and the maximized state as well.

## High contrast {#high-contrast}

High contrast is off by default. Settings, Appearance, Contrast (or View, High contrast) switches to a black background with white text, stronger borders and a yellow focus ring. Your theme colour is kept as the accent, lightened so that it stays readable.

The colours were checked by calculation with the contrast formula of the WCAG. In the high contrast look the normal text is at least 7 to 1 against the colour behind it on panels, fields, buttons and menus (4.5 to 1 on hovered and pressed items), and borders, the focus ring and check marks are at least 3 to 1. In the standard look the text is about 11.7 to 1 and the dimmer text about 5.7 to 1; the dim text is slightly lighter than in earlier versions, which was about 4.4 to 1 and below the 4.5 of the WCAG. The check runs for all ten themes. It is a calculation on colour values: it says nothing about how a screen, a projector or a room changes what you see, and nothing about colour blindness.

## Keyboard navigation {#keyboard-nav}

Keyboard navigation is off by default. Settings, Appearance, Keyboard (or View, Keyboard navigation) turns it on.

- `Tab` and `Shift+Tab` move to the next and previous control, the arrow keys move between neighbours.
- `Enter` or `Space` presses a button or toggles a box.
- The control that has the keyboard focus gets a visible ring. The ring appears when you use the keyboard and disappears when you click with the mouse.
- `Esc` leaves the control.
- While a control has the focus, `Space` presses it. Without a focused control `Space` taps the tempo as before.

The thickness of the ring cannot be changed; its colour can (it is the accent colour, and yellow in high contrast).

## Your own shortcuts {#own-shortcuts}

Settings, Shortcuts lists the actions with their keys in groups: the main window first, then one group for each editor (timeline, node effect editor, event and geometry graph, Clip Creator, shader editor and pixel mapping). Click the key of an action, press the new combination (for example `Ctrl+K`) and it is saved. `Esc` cancels. Clear removes the key from an action, Default puts the original key back, Reset all shortcuts restores everything.

| Action | Default |
| --- | --- |
| Tap tempo | `Space` |
| Blackout | `B` |
| Fullscreen output | `F11` |
| Undo, Redo | `Ctrl+Z`, `Ctrl+Y` |
| Copy, Paste | `Ctrl+C`, `Ctrl+V` |
| Open settings | `Ctrl+,` |
| Start or stop recording | `Ctrl+Shift+R` |
| Open the manual | `F1` |
| Next deck, Previous deck | `Page Down`, `Page Up` |
| Larger interface, Smaller interface, Normal interface size | `Ctrl+=`, `Ctrl+-`, `Ctrl+0` |

- A combination that another action already uses is refused and the message names that action. Nothing is taken away silently.
- These cannot be assigned: the number keys `1` to `8` (they trigger columns and, with `Ctrl`, switch decks), `Ctrl+Shift+Z` (always redo) and `Alt+F4`. Those keys keep working as written in [Keyboard shortcuts and mouse](#shortcuts).

The keys inside the editors work while that editor is in front. These are their defaults:

| Editor | Default keys |
| --- | --- |
| Timeline | `Ctrl+Z`, `Ctrl+Y` undo and redo, `Space` play or pause, `Home` stop and go to the start, `Delete` or `Backspace` delete the selected key or cue |
| Node effect editor | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` duplicate, `Ctrl+G` group, `Ctrl+A` select all, `Delete` or `Backspace`, `=`, `-` and `0` for zoom in, zoom out and reset |
| Event and geometry graph | like the node effect editor without group, and `F` fits the graph to the view |
| Clip Creator | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S` |
| Shader editor | `Ctrl+S` save, `F5` or `Ctrl+Enter` compile now |
| Pixel mapping | the arrow keys move the picked points, `Delete` removes them, `Ctrl+A` picks all |

- Two editors can use the same key. Inside one editor a key belongs to one action. A key of an editor cannot also be a key of the main window, except Undo, Redo, Copy and Paste, which are off in the node editor, the timeline and the Clip Creator while that editor is in front, and Tap tempo in the timeline.
- `Delete` and `Backspace` are two actions (the second key of each pair), so you can move one and keep the other.
- The keys of an editor must match the modifiers exactly: with `Ctrl` held, `Delete` does not delete.
- In the shader editor a key needs `Ctrl` or a function key, because every other key types text. The keys that edit text (`Ctrl+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `/`, the arrow keys, `Home`, `End`, `Tab`) cannot be changed.
- If you turned on keyboard navigation, a bare `Space`, `Enter`, `Tab` or arrow key goes to the navigation while its focus ring is visible and does not run a shortcut.
- A shortcuts file from an older version has no editor keys and uses the defaults. Where it already gave a key of the main window that is a default of an editor action (for example `F` for Fullscreen, which `Fit to view` in the graph uses), the main window keeps it and the editor action has no key until you set one.
- The help texts of the node editor and pixel mapping name the default keys and say so when you changed one.
- The modifier keys must match exactly. `B` does not fire while `Ctrl` is held, and `Ctrl+K` does not fire with `Shift` as well. Before version 0.51.0 some keys, for example `B` and `Space`, also fired with `Ctrl` held.
- The shortcuts are saved in `shortcuts.json` in the data folder. A shortcut does nothing while you type in a text field or while the program waits for a new key.
- The editors (Clip Creator, node editor, timeline, shader editor) keep their own keys, such as `Ctrl+Z`, `Delete` and `Space`. These are not part of the table and cannot be changed.
- Undo, Redo, Copy and Paste only work while the main window has the focus, see Undo and redo in [Presets and sessions](#presets). Tap tempo does nothing while the timeline has the focus, where `Space` plays and pauses.
- A shortcut file from an earlier version has no Copy and Paste. They get `Ctrl+C` and `Ctrl+V`, unless you gave one of those keys to another action. Then Copy or Paste stays without a key and you can assign one.

**Presets.** Under the table, Presets holds two ready made sets and your own. Default is the set of this page. Left hand puts every action within reach of the left hand while the right hand stays on the mouse or a controller: Redo `Ctrl+R`, Settings `Ctrl+E`, Fullscreen `F`, Next deck `E`, Previous deck `Q`, larger, smaller and normal interface `Ctrl+Shift+E`, `Ctrl+Shift+Q` and `Ctrl+Shift+W`. Choose a set and press Apply preset to replace all shortcuts at once. To keep your own set, type a name and press Save current shortcuts as preset. Each preset is a file in the folder `shortcut-presets` of the data folder (up to 64, a name of up to 40 characters without `/ \ : * ? " < > |`, no leading or trailing dot or space). Delete preset removes only that file after a second click and leaves the shortcuts in use as they are. A preset that is damaged or from a newer version is refused and your shortcuts stay.

## Zooming the node canvas {#canvas-zoom}

The canvas of the node effect editor can be zoomed. Hold `Ctrl` and turn the mouse wheel: the view zooms towards the mouse, so the spot under the mouse stays where it is. The wheel alone still moves the view. The keys `=` and `-` zoom in and out and `0` goes back to 100 percent while the canvas has the focus. The side panel has a Zoom block with the same three buttons and the current value. The zoom goes from 40 to 250 percent, it is not saved with the effect, and it is separate from the Interface size. It has nothing to do with the Zoom node, which is an effect that zooms the picture.

## If the layout or a setting file is damaged {#interface-recovery}

A power cut or a hand edit can leave a file unreadable. At the start NyrexVJ checks three files in the data folder and never lets one of them block the start.

| File | What happens when it is damaged |
| --- | --- |
| `layout_v8.ini` (the window layout) | It is renamed to `layout_v8.ini.bad` and the default layout is built. A layout whose window positions are far outside any screen counts as damaged. |
| `settings.json` | It is renamed to `settings.json.bad` and the defaults are used. A single wrong value, such as an interface size of 99, does not make the file damaged; that value is brought into its range. |
| `shortcuts.json` | It is renamed to `shortcuts.json.bad` and the default shortcuts are used. A file that was written by a newer version of NyrexVJ is left alone and the default shortcuts are used. If you then change a shortcut, a copy of the newer file is kept as `shortcuts.json.bad` first. |

A message tells you what happened and stays for about twelve seconds. A `settings.json` that a newer version of NyrexVJ wrote (its `savedBy` is newer than this version) is loaded, and a copy is kept once next to it as `settings.json.from-<version>`; the message at the start names the copy. Settings that this version does not know are lost when it saves, and the copy keeps them. Workspace files in the `workspaces` folder are never moved or deleted by the start.

If you can no longer use the window at all, start NyrexVJ with an option from a command prompt:

- `NyrexVJ --reset-layout` sets the layout file aside and builds the default layout. Your shortcuts and interface settings stay.
- `NyrexVJ --reset-interface` does the same and also sets the shortcuts file aside and resets interface size, display scale, contrast, keyboard navigation and the remembered window size and position. Your theme and all other settings stay.

## What this does not cover {#accessibility-limits}

- **Screen readers do not work with NyrexVJ.** The interface library draws everything itself and does not offer the information that a screen reader needs, so there is nothing to switch on. This is listed as a known issue. The web interface in a browser is made of ordinary page controls and some of them have labels, but nobody has checked it with a screen reader, so it is not offered as an accessible way to run the program.
- The size of the focus ring cannot be changed.
- Settings, Control, Community packages, the library and Show package follow the interface size completely. A few other windows and buttons still have a fixed size in pixels and do not grow with it. They stay usable, but they look small next to larger text.
- Touch input has not been looked at.
- All checks so far ran in a window on a virtual screen, among them 2560x1080 and 3440x1440. A real 125, 150 or 200 percent display, a 4K screen, an ultrawide monitor, a small laptop screen, two screens with different scales and working with the keyboard alone have not been tried on real equipment. The test plan lists them as manual tests.

# Keyboard shortcuts and mouse {#shortcuts}

## Keyboard {#keys}

These are the keys as delivered. Most of them can be changed in Settings, Shortcuts (see [Interface, workspaces and accessibility](#interface)). They work everywhere in the main window, except while you type into a text field.

| Key | Action |
| --- | --- |
| `1` to `8` | Trigger a column |
| `Space` | Tap tempo |
| `B` | Blackout |
| `Page Up` and `Page Down` | Previous and next used deck |
| `Ctrl+1` to `Ctrl+8` | Deck 1 to 8 |
| `Ctrl+Shift+1` to `Ctrl+Shift+8` | Deck 9 to 16 |
| `Ctrl+Z` | Undo |
| `Ctrl+Y` or `Ctrl+Shift+Z` | Redo |
| `Ctrl+C`, `Ctrl+V` | Copy and paste a cell, a layer or an effect |
| `Ctrl+,` | Open Settings |
| `Ctrl+Shift+R` | Start or stop recording |
| `Ctrl+=`, `Ctrl+-`, `Ctrl+0` | Larger interface, smaller interface, normal interface size |
| `F1` | Open or close this manual |
| `F11` | Fullscreen for the output windows |
| `Esc` | Leave fullscreen |

The keys do nothing while you type in a text field. In the timeline window `Space` plays and pauses, and `Home` jumps to the start.

The editors have their own keys, for example `Ctrl+Z` and `Delete` in the node editor, and they can be changed too. They are listed under Settings, Shortcuts, Your own shortcuts (see [Interface, workspaces and accessibility](#interface)).

## Mouse {#mouse}

| Action | Result |
| --- | --- |
| Click a cell | Play that clip on its layer |
| Ctrl+click a cell | Show it in the Preview without playing |
| Click a column header | Trigger the whole column |
| Right click a cell | Assign or clear a clip, copy or paste the cell, or preview |
| Shift and drag a cell onto another cell | Move the cell with its settings |
| Right click the name of a layer | Copy or paste the layer |
| Right click an effect slot | Copy, paste, move up or down, or remove the effect |
| Drag the tick box of an effect slot onto another slot | Change the order of the effects |
| Right click a deck button | Rename, copy, fill, clear or remove the deck |
| Right click a slider | Reset it to its default |
| Click a clip in the Library | Put it into the selected cell and play it |
| Drag from the Library to a cell | Assign the clip |
| Click or drag an effect in the Library | Add it to the selected layer |
| B, S and X on a layer | Bypass, solo and stop the layer |

# Performance {#performance}

## Why it matters {#perf-why}

A live show needs a steady frame rate. NyrexVJ is light, but many layers, heavy effects, large videos and 3D models add up. Settings, Performance shows what takes the time, and the status bar can show the timings if you tick Show timings in the status bar.

![The Performance page of the settings](settings-performance.webp)

## Frame rate and budget {#perf-frame}

Frame rate limit caps how often the program draws a frame, with or without VSync. A lower limit leaves more graphics and processor time for VRChat on the same computer. The frame budget is the time one frame may take, derived from your target frame rate. Frames above it count as too slow, and the page shows how many frames stayed within the budget, the average, the slowest five percent, the slowest one percent and the worst frame.

Detect graphics driver resets (off by default) asks the graphics driver to report a reset, for example the driver timeout after which Windows restarts the graphics driver. When a reset is reported, NyrexVJ saves the show, writes an autosave and starts itself again, and the show comes back from the saved session; without the option a reset can end the program without a message. The option changes how the driver creates its context, so it is off until you have tried it on your computer, and it applies the next time NyrexVJ starts; if the driver does not accept it, NyrexVJ starts without it and writes a line to the log. The page says whether detection is active in this run. A reset on a real graphics card was never provoked while this was written, so run the Win+Ctrl+Shift+B test of the release checklist on your computer before you rely on it.

## Render quality {#perf-quality}

Layer resolution draws the layers and their effects at a lower size and scales them up when they are mixed. Full quality changes nothing, Balanced draws at 75 percent, Performance at 50 percent. Automatic lowers the resolution in small steps only while a frame takes longer than the budget and raises it again when there is room. Master effects and every output stay at full resolution.

## Graphics memory and warnings {#perf-memory}

Under Graphics memory and traffic the Performance page shows two kinds of numbers and keeps them apart. Measured by the graphics driver is what the driver says about the whole card, for every program together: memory in use, memory free and how often the driver had to move video memory into system memory. Only drivers with the extension GL_NVX_gpu_memory_info or GL_ATI_meminfo can say that, and software renderers give meaningless values, so on many computers the page says that nothing usable is reported. Estimated by NyrexVJ is what NyrexVJ itself allocated: render targets, thumbnails, images, videos, 3D scenes, effect buffers, text and particles. It does not see VRChat or any other program.

Memory budget (0 = off) is the most graphics memory NyrexVJ should use. It is off at the start, and while it is 0 nothing changes. With a budget, clips that are not playing and were not used for five seconds are unloaded when the estimate is over it: prepared videos first, then images, then 3D scenes. A clip that plays is never unloaded, and a clip you launch after it was unloaded loads again, which can take a moment. If that is not enough, NyrexVJ steps up: first it stops preparing the next clips, then it unloads after one second, and with Also lower the layer resolution ticked it draws layers at 75 and then 50 percent. It steps back when there is room again.

The page also shows:

- Video and live source upload: the picture data NyrexVJ hands to the driver, per second, the highest second of the last ten and the total. Images and models load once and are not counted.
- The slowest one percent and, from a 60 second window, P95 and P99, late frames (more than 1.5 times the budget) and dropped frames, estimated from the time between frames.
- Warnings for slow frames, dropped frames, memory near or over the budget, little free memory on the card, driver moves and a very high upload. They appear after two seconds, go away after six and show as a coloured count in the status bar. Warning limits changes the three that depend on your show.

> Warning: The estimate counts what NyrexVJ allocated, not what the card has left, and a budget cannot see VRChat. If the budget is lower than what the playing clips need, nothing can be released and the page says so. Raise the budget or lower the layer resolution.

## Text and particles {#perf-generators}

Particle limit per layer is the most particles a particle clip may have alive at once, from 64 to 16,384, and 2048 at the start. When the limit is reached newer particles are dropped and the picture stays smooth. Each particle costs 24 bytes of graphics memory. Show text and particle clips in the library hides them all from the Library. Experimental GPU particles lets clips that ask for it run on the graphics card, and Graphics memory for GPU particles is the budget for all of them together, 8 to 512 MB. See [Text, particles and effect chains](#generators/gpu-particles).

## Passes that only copy {#perf-graph}

NyrexVJ builds the picture layer by layer and then copies the result into the output. When the master picture has no effect, no colour change and a full level, that last copy is a whole extra pass over the picture that changes nothing, so the last layer is drawn straight into the output instead. The same holds for each of the two decks while a transition runs. With a colour look (LUT) the extra picture it used to need and the copy back are gone too, which also gives that graphics memory back. The result is the same picture, bit for bit; the tests compare every pixel with the switch on and off.

The switch is **Skip passes that only copy** under Settings, Performance, Render graph. It is on at the start. The line below it counts the passes and copies that were skipped. Turn it off if you ever suspect a difference; nothing else changes.

A master effect, a master colour change, a level below full, Blackout and a standby that keeps its outputs black really change the picture, so for them the pass stays. Feedback effects keep their buffers and their copies as described in [Feedback effects](#effects/feedback-effects). Effects are not merged into one shader, because they would no longer be exactly the effects you chose.

## What costs time {#perf-cost}

- A layer faded to zero opacity is not drawn, so hidden layers cost nothing.
- Every effect is one more pass over the picture. Replace a stack of effects with one node effect if you can.
- Large videos cost decoding time. HAP videos cost almost nothing on the processor, see [Video and image clips](#video).
- Live sources are closed three seconds after the last use.
- 3D models and scenes cost graphics time by their triangle count.

The page also shows the memory: an estimate of the graphics memory, the video memory and the program memory, and which clip or effect takes the time. What the driver measures, the memory budget and the warnings are in [Graphics memory and warnings](#performance/perf-memory). Measured numbers and limits are in docs/PERFORMANCE.md of the project.

> Tip: When a show runs on the same computer as VRChat, set a frame rate limit and Layer resolution to Balanced or Automatic. The headroom is worth more than a little sharper picture.

# Files and the data folder {#files}

## Where it is {#data-where}

NyrexVJ stores everything in its data folder. On Windows that is `%APPDATA%\NyrexVJ`, on Linux `~/.config/NyrexVJ`, or `$XDG_CONFIG_HOME/NyrexVJ` if that is set. Set the environment variable `NYREXVJ_DATA_DIR` to use another folder. File, Open data folder and Settings, About open it.

## What is in it {#data-contents}

| Item | What it holds |
| --- | --- |
| `settings.json` | Your program settings, including outputs, stage and sync |
| `settings.json.from-<version>` | A copy of a `settings.json` that a newer version of NyrexVJ wrote, kept once when an older version starts |
| `stream_secrets.json` | The passwords and passphrases of stream addresses (keep it private) |
| `controls.json` | MIDI mappings |
| `cues.json` | The cue list |
| `netsync_key` | The key of the network sync (keep it private, it is not in any package) |
| `collab_users.json` | The invitations of the collaboration (keep it private, it is not in any package) |
| `timeline.json` | The lanes of the show timeline |
| `autosave.json` and `recovery` | The last session and a rotating set of autosaves |
| `presets` | Your own presets |
| `shows` | The place the export window suggests for show packages |
| `show_backups` | Your own files that a show package import replaced, one folder for each import |
| `packages` | One record for each installed community package, and a copy of its licence text |
| `package_backups` | Files that an update, a replace or a removal of a community package moved away, one folder each time |
| `shaders` | Your own shader files |
| `texts` | Your own text clips, see [Text, particles and effect chains](#generators) |
| `particles` | Your own particle clips |
| `chains` | Your own effect chains |
| `fonts` | Your own fonts for text clips |
| `models` | Your own 3D models |
| `media` | Images and videos |
| `clips` | Scenes saved with the Clip Creator |
| `nodes` | Node effects |
| `languages` | Your own language files |
| `plugins` | Plugins |
| `venues` | Venue setups |
| `masks` | Pictures used as masks |
| `Recordings` | Your recordings |
| `nyrexvj.log` | The log, useful for bug reports |

## Backing up and moving {#data-backup}

Copy the data folder to a safe place to back up everything. To move to another computer copy it into the same place there. Presets and sessions remember clips by name, so keep the file names of your shaders, models and media when you move them. To move one show with everything it uses, a show package is easier than copying the folder, see [Show packages](#presets/show-packages).

The token of the web interface is kept in a separate file in the folder. Do not share it.

# Troubleshooting and FAQ {#troubleshooting}

## The picture is black {#black-picture}

Check the simple things first. Is Blackout on, the key `B` toggles it? Is the Master level at zero? Is the layer opacity at zero or the layer on bypass? Is the cell really playing? If the output window is black but the Output panel is not, check the output settings, the test pattern and the display.

## The visuals do not react to the music {#no-reaction}

Choose an audio source in the Audio input window. The meters must move. If they do not, the window says that no sound arrives on this device. Play something on the chosen output, or pick another source. Then check that a layer, the master or an effect has a band set with an amount above zero. Without a source the clips follow the BPM clock.

## OBS shows nothing {#obs-nothing}

Spout works on Windows only. Tick Send to OBS via Spout, install the obs-spout2-plugin, add a Spout2 Capture source in OBS and pick the sender. If it is black, check the sender name. As an alternative open the output window and capture it, or use NDI.

## A video does not play {#video-no-play}

Video needs the FFmpeg libraries. Look at the Clip window. If it says that FFmpeg is missing, use Set up FFmpeg. If the video plays slowly, look at the video monitor in Settings, Performance, and try a HAP version of the file.

## A video looks flat and grey {#hdr-flat}

The file is probably HDR, and the video monitor in Settings, Performance says so. Switch on Tone map HDR videos to SDR in Settings, Performance, Colour and keep Convert video colours on the graphics card on. If it still looks wrong, change Reference white and Video peak, or convert the file to SDR before the show.

## A shader does not compile {#shader-error}

The Clip window shows the message with the line number of your file. Fix the file and save it, NyrexVJ reloads it. The last working version keeps playing until then.

## MIDI or OSC does nothing {#control-nothing}

For MIDI, pick the device under Device and check that the controller is not used by another program. On Linux check that it appears in `aconnect -l`. For OSC tick Receive OSC messages, use port 9010 and allow the program in your firewall if the sender is another computer. The Settings page shows the last message that arrived. For DMX check that Receive DMX over Art-Net is ticked, that the port is right and that the desk sends to this computer and not to another one. The window shows how many packets arrived.

## The program crashed {#crash}

NyrexVJ saves the session every 30 seconds. After a crash the next start asks which autosave to continue from and shows a crash report. Attach that report and the end of `nyrexvj.log` to a bug report on GitHub.

## Questions that come up {#faq}

Is it free? Yes. NyrexVJ is open source under the MIT license.

Does it need the internet? Only to check for updates and, when you press the button, to download FFmpeg. Everything else works offline.

Does it run on macOS? No. There are builds for Windows and Linux.

Can I use it with VRChat? Yes, send the picture to OBS or capture the output window, and use the VRChat parameters of the Stage page if you want. Spout is Windows only.

Why do the clip names stay in English? So they match what other VJ programs call them.

# The command line {#cli}

## Common options {#cli-common}

NyrexVJ can be started with options. Most are for tests and screenshots, a few are useful in daily work.

| Option | Effect |
| --- | --- |
| `--preset NAME` | Load a factory or user preset on start |
| `--fresh` | Ignore the saved session |
| `--lang CODE` | Start in this language: en, de, es, fr, it, pt, nl, ja or the code of a language file |
| `--output` | Open the output windows on start |
| `--venue NAME` | Load a saved venue setup on start |
| `--ndi NAME` | Start the NDI sender with this name |
| `--osc-port N` | Listen for OSC on port N even if it is switched off in the settings |
| `--audio-demo` | Use the demo audio signal |
| `--no-update-check` | Skip the update check |
| `--no-plugins` | Switch plugins off for this run |
| `--welcome` and `--no-welcome` | Force or skip the welcome screen |
| `--manual` | Open this manual on start, optionally at a chapter, for example `--manual outputs` |
| `--timeline` | Open the show timeline window on start |
| `--show-packages` | Open the Show package window on start, on the Export tab, or on the Import tab with `--show-packages 1` |
| `--community-packages` | Open the Community packages window on start, on the Installed tab, or on the Install tab with `--community-packages 1` or the Create tab with `2` |
| `--pack-build FOLDER FILE` | Build a community package from a folder and exit, with `--pack-overwrite` to replace an existing file |
| `--pack-info FILE` | Show what a community package holds and whether it could be installed, and exit |
| `--pack-install FILE` | Install a community package and exit, with `--pack-accept-plugin`, `--pack-allow-downgrade`, `--pack-keep-mine` or `--pack-replace` where they are needed |
| `--pack-remove ID` | Remove an installed community package and exit |
| `--generators` | Open the Text and particles window on start, on the Text tab, or on the Particles tab with `--generators 1` |
| `--chains` | Open the Effect chains window on start for layer 1, or for layer 2 to 4 with `--chains 1` to `--chains 3` and the master with `--chains 4`; `--chain-select NAME` selects a chain |
| `--generator-selftest` | Check text and particle clips in the real engine and exit, with a number of frames after it for a benchmark and `--bench-out FILE.json` for the result |
| `--settings IDX` | Open Settings on page IDX, counted from 0 in the order of the page list |
| `--check-shaders` | Compile every shader and exit |
| `--shader-editor [FILE]` | Open the shader editor on start, with a file of the shaders folder if you give one, otherwise with a template |
| `--shader-editor-selftest [FRAMES]` | Check the shader editor in the real engine and exit, with a number of frames after it for a benchmark and `--bench-out FILE.json` for the result |
| `--shader-editor-uitest` | Drive the shader editor with real key and mouse events, check what it holds and exit with code 0 or 1, with `--bench-out FILE.json` for the result |
| `--reset-layout` | Set the saved window layout aside as `layout_v8.ini.bad` and build the default layout, for a window that can no longer be used |
| `--reset-interface` | Like `--reset-layout`, and also set the shortcuts file aside and reset interface size, display scale, contrast, keyboard navigation and the remembered window size and position |
| `--interface-uitest` | Drive the interface with real key and mouse events (workspaces, shortcuts, sizes, high contrast, keyboard navigation, node canvas zoom, window sizes up to 3440x1440), check the result and exit with code 0 or 1, with `--bench-out FILE.json` for the result; use `NYREXVJ_DATA_DIR`. It fails when two items of one window share an ID |
| `--id-audit` | Count the interface items whose ID occurs twice in one window and frame while the program runs, write the result to the log when it ends and exit with code 1 if there is one. Off unless you give it; it needs a build with the interface library hooks on, which is the default |
| `--library-kind N` | Start with the clip list of the library on kind N, from 0 (All) to 11 (Routing). Another value, a text or no number is refused with a line in the log and exit code 2, and no window opens |
| `--routing-selftest [FRAMES]` | Check video routing in the real engine and exit, with a number of frames after it for a benchmark and `--bench-out FILE.json` for the result |
| `--routing-demo` | Build a small example with route clips and open the Video routing window, for screenshots |
| `--netsync-selftest` | Check the network sync in the real engine in both roles with a lossy relay and exit with code 0 or 1, with `--bench-out FILE.json` for the result; it replaces the key file for the run and puts it back, so use `NYREXVJ_DATA_DIR` |
| `--netsync-report FILE` | Write a JSON report of the network sync when the program ends: role, state, counters, clock, every synced control and a beat sample per frame |
| `--run-seconds N` | Close the program after N seconds of real time, for tests |
| `--failover-selftest` | Check hot standby in the real engine with a simulated primary (readiness, a held and black output, the automatic takeover, a step down, a clean close, a takeover by hand and a clip that cannot be decoded) and exit with 0 or 1, with `--bench-out FILE.json` for the result; it uses a temporary data folder |
| `--failover-report FILE` | Write a JSON report of hot standby about twice a second and when the program ends: state, readiness checks, measured times and events |
| `--failover-takeover-at N` | Ask for a takeover by hand N seconds after the start and confirm it 0.7 seconds later, for tests |
| `--pixelmap-selftest` | Check the pixel mapper in the real engine (the sampler and its resizing, the readback of the real output, and a live run against a UDP receiver: Art-Net header, universes, colours in the corners of a matrix, colour order, a blackout when leaving Live, nothing sent when off) and exit with code 0 or 1, with `--bench-out FILE.json` for the result and the timings; it uses a temporary data folder |
| `--stagesim-selftest` | Check the stage simulator in the real engine (creating and releasing the view, the test pictures on a projection surface, the cone and the back of a surface, two projectors adding up and edge blending, the real output picture through a slice and a viewer camera, an LED wall fed by the pixel mapper, the restored OpenGL state, and the time and video memory at three sizes) and exit with code 0 or 1, with `--bench-out FILE.json` for the result and the times; it uses a temporary data folder |
| `--stagetool-selftest` | Check the VRChat stage toolkit in the real program (the real sender delivering its used universes to a fake node over the loopback with a measured round time, an unused universe staying silent, the single channel pattern on the wire, the OSC packets of the real sender, the probe against a simulated Art-Net node and a simulated VRChat, one test value, switched off outputs sending nothing and opening no socket, a profile with another address switching the senders off, and the profile store) and exit with code 0 or 1, with `--bench-out FILE.json` for the result and the times; it uses a temporary data folder |
| `--djshow-selftest` | Check the DJ show in the real program (the real engine, control system and beat clock fed by a simulated MIDI clock: off doing nothing, a song started by a MIDI note on a bar line, a clip launched on its own beat with the launch quantize on Bar and a bar later with the exact launch off, continuous and toggle cues, a move by hand left alone, the tempo control refused, dry run moving nothing, a second song from an OSC message, and a lost beat source held and carried on without a burst) and exit with code 0 or 1, with `--bench-out FILE.json` for the result and the times; it keeps its show file in a temporary folder and leaves your own sets alone |
| `--offline-selftest` | Check the offline render in the real program (the same show twice gives identical frames, a slow encoder and a pause change no frame, a cancelled job deletes its file, a write error fails one job and the next runs, the warm-up, a start offset, the timeline and an audio file, a half transparent layer, a missing clip, live clips skipped and counted, 1080p and 4K, the memory over several jobs and a job that stops at the memory limit) and exit with code 0 or 1, with `--bench-out FILE.json` for the result; it writes to a temporary folder and leaves your own queue alone |
| `--collab-selftest` | Check the live collaboration in the real program (the real engine and a real TCP port: off and idle by default, a host with an editor, a viewer and a wrong invitation, live changes that wait until they are taken, concurrent changes to different values and to the same one, a network outage, an undo that reaches the host, timed round trips and a bulk change in a 16 deck show) and exit with code 0 or 1, with `--bench-out FILE.json` for the result and the measurements; it uses a temporary invitations file and leaves your own settings and invitations alone |
| `--modal-selftest` | Check that the engine and the interface keep running when the system takes the program's loop away, as Windows does while you drag the window or keep a menu open: after every normal frame the same frame step that Windows calls there is run as well, the frames must be counted, the show clock must not run ahead of real time (no time counted twice) and OpenGL must report no error; it runs for six seconds unless `--run-seconds` says otherwise and exits with code 0 or 1, with `--bench-out FILE.json` for the numbers |

## Tests and measurements {#cli-tests}

There are options that run self tests and benchmarks and then exit, for example for shaders, outputs, recording, live sources, the web interface and the 3D player. They are described in the README and in docs/TESTING.md of the project. Options that need a value take it as the next word.

# Languages {#languages}

## Built-in languages {#lang-built-in}

English is the default. German, Spanish, French, Italian, Portuguese, Dutch and Japanese are built in. Change the language under Settings, General, under Help, Language, or on the welcome screen. The choice is saved. Everything except German was translated with machine help and has not been reviewed by native speakers yet. Corrections are welcome on GitHub.

This manual exists in English and German. With any language other than German the program shows the English manual.

## Japanese {#japanese}

Japanese needs a Japanese font on the computer, Yu Gothic or Meiryo on Windows and Noto Sans CJK on Linux. NyrexVJ adds it to its own font only for the characters that are missing. Nothing is bundled. Without such a font the Japanese text cannot be shown and Settings says so.

## Your own language {#own-language}

A language is a `.json` file in the `languages` folder. Settings, General, Export translation template writes a file with every text. Copy it, set a code and a name and translate what you want. Texts that you leave out stay English. Then press Reload languages. The font shows Latin letters only for your own languages. Everything is explained in docs/LANGUAGES.md of the project.

# Glossary {#glossary}

## Terms {#terms}

These are the words this manual uses for parts of the program and for show terms, in alphabetical order.

| Term | Meaning |
| --- | --- |
| Blackout | Turns the final picture black at once, key B |
| Blend mode | How a layer mixes with the layers below it |
| Bypass | Skips a layer or an effect as if it were not there |
| Cell | One place in the clip grid that holds a clip |
| Clip | Something that draws a picture: a generative clip, a video, an image, a model, a shader or a live source |
| Column | The eight cells of the same number across all layers, triggered together |
| Composition | Everything of a show: decks, layers, effects, colours and settings |
| Cue | An action that fires at a time of the timecode |
| Deck | A complete set of four layers and eight columns, there are 16 |
| Effect | A change that is applied to the picture of a layer or the master |
| Gate | A mode in which an effect shows only while a band is loud |
| ISF | Interactive Shader Format, a shader file format with a description header |
| Kick | A short pulse that the analysis finds on the bass beats |
| Layer | One of four levels of the picture, higher layers lie over lower ones |
| LFO | A low frequency oscillator, a movement that repeats over a number of beats |
| LTC | Linear timecode, timecode that comes as an audio signal |
| Macro | A knob that can drive many values at once |
| Master | The final picture and the controls that work on all of it |
| MTC | MIDI timecode |
| NDI | A way to send a picture over the network |
| Preset | A saved look with all 16 decks |
| Session | The state of the program as you left it, restored on the next start |
| Slice | A part of an output with its own picture area, warp, mask and colour |
| Spout | A way to share a picture between programs on Windows |
| Tap tempo | Setting the tempo by tapping a key in time with the music |
| Venue setup | The saved output and mapping settings of a room |
| VRSL | VR Stage Lighting, which reads DMX data from a strip in the video |
