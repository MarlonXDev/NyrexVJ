<!-- NyrexVJ manual, English. Source for the manual window in the program and for the website. Rules: docs/MANUAL.md -->

# Welcome to NyrexVJ {#welcome}

This chapter says what NyrexVJ is, lists what you can do with it and shows where each part is explained. It also tells you how to read this manual and what has been tried and what has not.

## What NyrexVJ is {#what-is}

NyrexVJ is a program for live visuals. You play generative clips, 3D scenes, videos and your own shaders on layers, stack effects on top, let everything follow your music and send the final picture to OBS, a projector or a screen. It was made for VRChat events and parties, and it is small enough to start in a second: one file, no installer, no game engine.

If you know Resolume Arena or similar programs, the layout will feel familiar. The Deck window with the clip grid fills a bit more than the top half. Right below the grid are the deck buttons and the transport bar. The lower half has Output above Preview on the left, then the tabs Master and Layer, then the tabs Clip and Trigger. On the right is a block of three tabs: Browser, Audio and Status. The menu bar is at the very top and the status bar at the very bottom. Every window is named in [The window at a glance](#tour).

## What you can do with it {#what-you-can-do}

- Play clips from a grid of up to 32 columns and 16 layers (8 by 4 at first), keep up to 16 decks and glide between them with 20 transitions. See [The clip grid](#clip-grid), [Decks and transitions](#decks) and [Layers and blending](#layers).
- Choose from 92 built-in effects and 92 built-in clips: 43 generators, 7 3D scenes, 9 particle clips, 20 live inputs and 13 routing and feedback clips. See [Effects](#effects) and [The Library](#library).
- Play your own images and videos, your own shaders (GLSL, Shadertoy and ISF), glTF models and text clips. See [Video and image clips](#video), [Your own shaders](#shaders), [3D models](#models) and [Text, particles and effect chains](#generators).
- Build 3D scenes in the Clip Creator and let several layers share one 3D world, so that their objects hide each other. See [The Clip Creator](#creator) and [Shared 3D worlds](#creator/shared-worlds).
- Make your own effects from nodes, without writing code. See [The node effect editor](#nodes).
- Let layers, the master and every effect value follow Bass, Mid, High, Level or Kick of your music, or macros, LFOs and the beat. See [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation).
- Show the picture of other programs, cameras, capture cards and network streams: Spout, NDI, RTSP, SRT and UDP. See [Live sources](#live-sources).
- Send the picture to OBS with Spout, to other computers with NDI, SRT or RTSP, to up to four output windows with mapping and edge blending, and into a video file. See [Outputs, mapping and OBS](#outputs), [Network output](#live-sources/network-output) and [Recording](#recording).
- Render a show into a video file at its own pace, frame by frame, with a queue for several jobs. See [Offline render](#recording/record-offline).
- Control the show with a MIDI controller, OSC, a web page on your phone or a script. See [Control: MIDI, OSC and the web page](#control).
- Follow a DJ or a clock: MIDI clock, timecode, Pro DJ Link, StageLinq, Ableton Link and Mixxx. Run one show on several computers, with a backup PC that takes over, and work on a project together. See [Show sync and timecode](#sync).
- Automate the show with keyframes on a timeline, with event automation and with DJ show automation. See [The show timeline](#timeline).
- Drive stage lights with DMX over Art-Net, a VRSL strip in the video and VRChat avatar parameters, and use LED pixel mapping and a stage simulator. See [Stage: DMX, VRSL and VRChat](#stage).
- Add plugins for new modulation sources, image sources and effects, and run a plugin in its own process so that a crash does not take the show down. See [Plugins](#plugins) and [Running a plugin in its own process](#plugins/plugin-process).
- Save looks as presets, move a whole show to another computer as a show package, share community packages and import a Resolume composition with ResoPort. See [Presets and sessions](#presets).
- Use a colour look from a LUT file, play HDR videos and set up the colour of each display. See [Colour: LUTs, HDR videos and the display](#color).
- Use the interface in 45 languages, with workspaces, a high contrast mode and keyboard navigation. See [Languages](#languages) and [Interface, workspaces and accessibility](#interface).

## What has been tried {#what-tried}

NyrexVJ is built and tested mostly on Linux, and many picture checks ran on software OpenGL without a graphics card. Hardware is the weak spot. Graphics cards, projectors, DMX fixtures, DJ equipment, NDI and SDI cards, VRChat and phones were never tried. Nobody has seen NyrexVJ.exe start and draw in a test, so Windows is the least checked part. Each chapter says in plain words where this matters. The list of open limits is in docs/KNOWN_ISSUES.md.

> Note: If a chapter says "not tried", nobody has run that part with the real device, program or system. Treat it as new when you rely on it for a show.

## How to use this manual {#how-to-use}

You are reading the manual window of the program. Open it any time with `F1` or with the menu Help, User manual. The chapter list is on the left, the text is on the right. Click a blue underlined word to jump to another chapter or section, and use Back above the text to return. The search field at the top of the list finds chapters that contain every word you type, and `Ctrl+F` puts the cursor there.

The same text is on the website, with pictures. The manual is written in English and German. The program shows the German version when its language is German and the English version for every other language.

Not sure where to start? [Your first show in five minutes](#first-show) takes you from the first start to a look that you saved. [Step by step: common jobs](#recipes) has short instructions for the jobs people ask about most. The [Glossary](#glossary) explains words such as Genlock, LTC, NDI or LUT.

> Tip: Read [Your first show in five minutes](#first-show) first. Everything after it is reference that you can read in any order.

![The user manual window with the contents on the left and a chapter on the right](manual-window.webp)

## Names used in this manual {#conventions}

Menu paths are written as Menu, Item, for example Settings, Audio means the Audio page of the Settings window. Buttons, sliders and tabs are written the way they appear on screen. Keys are written in code style, for example `Ctrl+Shift+R`. A value in code style is something you type or a file name.

The notes in this manual come in three kinds. A tip makes work easier, a note adds a detail, and a warning tells you about something that can cost you a show.

Clip and effect names stay in English in every language, because they are names and not sentences. The names of the German manual follow the German interface word for word.
# Installing and first start {#install}

This chapter gets NyrexVJ onto your computer and through its first start. It covers what to download for Windows, macOS and Linux, how to check the download, what to do when the program does not start, where your files go, how to set up FFmpeg for videos and how updates and their coloured notes work.

## Windows {#windows}

Get `NyrexVJ.exe` from the [Releases page](https://github.com/MarlonXDev/NyrexVJ/releases) of the project on GitHub. It is a single file and needs no installer: put it into any folder and start it. It needs Windows 10 or newer (64 bit) and a graphics driver with OpenGL 3.3, nothing else. Windows SmartScreen may warn because the program is not code signed. Choose More info and then Run anyway.

The release also contains `NyrexVJ-windows-x64.zip` with the program, the changelogs and the readmes, and `SHA256SUMS.txt`, see [Check your download](#install/install-checksums).

The size of the interface follows the scale that Windows sets for the screen (in Windows under System, Display, Scale: 100, 125, 150, 200 percent and so on) by itself, and it follows a change when you drag the window to another screen. The first window is made as much larger as the scale and the recommended size say, so that texts and buttons keep their room. If that is still too small or too large for you, Settings, Appearance, Scale has the slider Interface size on top of it (also `Ctrl+=`, `Ctrl+-` and `Ctrl+0`), and the box Match the display scale can be switched off.

> Note: The Windows program is built and its automated tests pass on a build server, but nobody has watched `NyrexVJ.exe` start and draw on a real Windows PC in the project's tests yet. Everything that exists only on Windows, for example Spout, the Windows updater and the hot plugging of screens, is therefore marked as not tried. docs/KNOWN_ISSUES.md has the full list of open limits.

## Linux {#linux}

Get `NyrexVJ-linux-x64` and make it runnable with `chmod +x NyrexVJ-linux-x64`, or take `NyrexVJ-linux-x64.tar.gz`, which contains the program with the licenses, the changelogs and a list of its libraries. You need glibc 2.35 or newer (Ubuntu 22.04 or newer, Debian 12 or newer, Fedora or Arch), an X11 or XWayland session and a graphics driver with OpenGL 3.3. The Linux program is built without native Wayland support, so on Wayland it runs through XWayland.

Nothing has to be installed to start the program itself. Each library below is loaded only when you use the matching feature. If one is missing, only that feature is off and the program tells you which file it could not find.

| Feature | What it needs |
| --- | --- |
| Sound from your computer, a microphone or LTC timecode | PulseAudio, or PipeWire with its PulseAudio server (`libpulse-simple.so.0`, `libpulse.so.0`) |
| MIDI input, MIDI clock and MTC | ALSA (`libasound.so.2`) |
| Video clips, cameras and network streams | The FFmpeg libraries, see [Setting up FFmpeg for video](#install/install-ffmpeg) |
| Updates and the FFmpeg download | `libcurl.so.4` |
| Opening folders and web pages | `xdg-open` |
| NDI | The NDI runtime (`libndi.so.6`, `libndi.so.5` or `libndi.so`), which is not part of NyrexVJ |

> Note: Spout, the way to send the picture to OBS without a window capture, exists on Windows only. On Linux use the output window or NDI. The feedback to a MIDI controller (lit pads, moving faders) is Windows only in this version too. NDI was never tried with the real NDI runtime.

## macOS {#macos}

Get `NyrexVJ-macos.zip`, open it and drag NyrexVJ into the Applications folder. It is one app for Macs with Apple silicon and with Intel and needs macOS 11 (Big Sur) or newer. The FFmpeg libraries for video clips, cameras and recording are inside the app, so nothing has to be set up for video.

The app is not signed by Apple. On the first start macOS says that it cannot check the app. Open System Settings, Privacy & Security, scroll down to the message about NyrexVJ and choose Open Anyway, then confirm. On older macOS versions a right click on the app and Open does the same. You do this once.

| Feature | On macOS |
| --- | --- |
| Sound from a microphone or an interface | Every Core Audio input. macOS asks once whether NyrexVJ may use the microphone |
| Sound of other programs (system audio) | macOS gives programs no system audio by itself. Install a loopback device such as BlackHole, send the sound there and choose it as the input. Its name marks it as System audio |
| Clip sound and the cue output | Every Core Audio output |
| MIDI input, output, clock and MTC | Core MIDI, every port that macOS shows |
| Picture to and from other programs | Syphon instead of Spout. Send to OBS via Spout in Settings, Output sends over Syphon, and OBS has the source Syphon Client built in. Spout input becomes Syphon input |
| Hardware video decoding | VideoToolbox |
| Graphics | OpenGL 3.3 or newer of the graphics chip. Without one, for example in a virtual machine, NyrexVJ uses the software renderer of macOS, which is much slower. The log says which one is in use |
| NDI | The NDI runtime or the NDI SDK for Apple, which are not part of NyrexVJ |
| Encrypted collaboration | OpenSSL 3 from Homebrew (`brew install openssl@3`) |

Use `Cmd` where this manual says `Ctrl`. The data folder is `~/Library/Application Support/NyrexVJ`.

> Note: The macOS app is built, tested with its automated tests and started on GitHub's Mac build machines, which have no real graphics card, no sound device and no MIDI device. Nobody has run it on a real Mac yet. Syphon, Core Audio, Core MIDI and the self update on macOS were never tried with real programs and devices.

## Check your download {#install-checksums}

`SHA256SUMS.txt` on the release page has one line for each program, `NyrexVJ.exe`, `NyrexVJ-linux-x64` and `NyrexVJ-macos.zip`: the SHA-256 sum, two spaces and the file name. Work out the sum of your download and compare it with that line.

1. On Windows open PowerShell in the folder of the file and run `Get-FileHash .\NyrexVJ.exe -Algorithm SHA256`.
2. On Linux run `sha256sum NyrexVJ-linux-x64` in the folder of the file.
3. On macOS run `shasum -a 256 NyrexVJ-macos.zip` in Terminal in the folder of the file.
4. If the two sums are not the same, delete the file and download it again.

The updater makes the same check by itself before it installs anything. The sum shows that the file is complete and unchanged compared with the list on the same release page. It does not show who published it, so take the files only from the Releases page of the project.

## If the program does not start {#install-no-start}

Most start problems come from the graphics driver. NyrexVJ needs a window with an OpenGL 3.3 core context. If the driver cannot give one, no window opens, the line "Could not create a window with an OpenGL 3.3 core context" goes to the log and the program ends with exit code 1. The Windows program has no console, so on Windows read the log: `nyrexvj.log` in the data folder, and `nyrexvj.previous.log` is the one from the run before. On Linux the same lines also appear in the terminal when you start the program from one.

- **Update the graphics driver** from the maker of your card. A driver that is very old or missing, and a session without 3D acceleration, for example some remote desktops and virtual machines, can lack OpenGL 3.3.
- **No graphics card.** On Linux the software renderer of Mesa (llvmpipe) is enough to start NyrexVJ, and the project's automated tests run on it. It draws with the processor, so use a real graphics card for a show. No real graphics card was tried with NyrexVJ so far.
- **Antivirus.** The program is not code signed, and some antivirus programs distrust such files. If yours blocks or quarantines the file, check the sum as described above first. If it matches, you can allow the file in your antivirus program. No antivirus product was tested with NyrexVJ.
- **The program starts and then fails.** Start it with `--fresh`, which ignores the saved session, or with `--reset-interface`, which also resets the window layout. See [Start options](#cli/cli-common).
- **A crash.** The next start offers to recover your work, see [The first start](#install/first-start).

## The first start {#first-start}

On the first start NyrexVJ loads a look called Neon Club and shows the Welcome to NyrexVJ window with a short Quick start and the list of what is new. A box at the top right changes the language, and Help, Language does the same later. Close the window with Let's go. After every update the window appears again, now called What's new in NyrexVJ, with the changes of the new version marked NEW. Open it any time with Help, What's new.

Every line of the list starts with its kind in colour, and a legend above the list says what each one means.

| Kind | Colour | Meaning |
| --- | --- | --- |
| New | Green | Something added |
| Change | Yellow | Works differently now |
| Fix | Blue | An error that was corrected |
| Removed | Light red | Taken out |
| Note | Grey | Limits, tests, documents |

Inside a version the lines come in this order: New, Change, Fix, Removed, Note. With a German interface the welcome window shows the German notes with the German names of the kinds. The notes of an update in Settings, Updates always use the English names.

If the program was closed in an unclean way, the next start does not load the old session by itself. It opens the window Recover your work. It says whether a crash report was written and lists the autosaves with their time. Pick one and press Restore selected, or press Start fresh to begin with the default show. When there is an unsaved Creator scene it offers Open the unsaved Creator scene. Copy details under Details for bug reports gives you the end of the log to attach to a bug report.

> Tip: To start without the welcome window use `--no-welcome`. To ignore the saved session once use `--fresh`. See [Start options](#cli/cli-common).

## Where your files go {#install-data}

NyrexVJ creates its data folder on the first start. On Windows it is `%APPDATA%\NyrexVJ`, on macOS `~/Library/Application Support/NyrexVJ`, on Linux `~/.config/NyrexVJ` or `$XDG_CONFIG_HOME/NyrexVJ`. The variable `NYREXVJ_DATA_DIR` names another folder. It holds your settings, presets, your own shaders and models, copies of the images and videos you add, recordings and the log. File, Open data folder opens it. Updates never replace files in it. [Files and the data folder](#files) lists everything in it and shows how to back it up.

## Setting up FFmpeg for video {#install-ffmpeg}

On macOS the FFmpeg libraries are inside the app and this section does not apply. On Windows and Linux NyrexVJ does not contain FFmpeg. It loads the FFmpeg libraries while it runs, so it starts and works without them. Without them video clips, cameras, network streams, recording and the conversion of DXV videos are not available. Images, generators, shaders and 3D models do not need FFmpeg.

Nothing is downloaded until you ask for it. Open Settings, Performance, go to the section FFmpeg and press Download and set up FFmpeg. NyrexVJ then does these steps, each with a progress bar and a Cancel button.

1. It loads the checksum list of the release and checks that it names the file it is about to download.
2. It downloads an LGPL shared build of FFmpeg over HTTPS from the BtbN builds on GitHub. The size is limited to 400 MB.
3. It compares the SHA-256 sum of the download with the published one. A different sum stops the setup and nothing is installed.
4. It unpacks only the five libraries and the licence text into a temporary folder.
5. It refuses a build that is not LGPL, one marked GPL or non-free, and one that does not say what it is.
6. It moves the libraries into the `ffmpeg` folder of the data folder and loads them. You do not need to restart.

When FFmpeg is missing, a card named FFmpeg is missing may appear in the window. Set up FFmpeg opens the section and Not now hides the card for good. The section shows for FFmpeg libraries, DXV decoder, HAP encoder and QuickTime (MOV) writer whether each one Works or is Missing, and the version, the licence and where it was loaded from. Check again looks once more, Open FFmpeg folder opens the folder, and Set up by hand explains how to copy a build you chose yourself into it. An FFmpeg that is already on your computer is never changed. Delete the `ffmpeg` folder of the data folder and NyrexVJ behaves as if FFmpeg had never been set up.

> Note: The checksum proves that the file is the one published on that release page. It does not prove that the publisher is honest, and the builds are not signed. If that matters to you, use Set up by hand with a build you checked yourself. The download was tried on Linux only. The Windows download and the loading of the DLLs on Windows were never run. More in docs/FFMPEG.md and in [FFmpeg](#video/ffmpeg) in the video chapter.

## Updates {#updates-intro}

NyrexVJ checks GitHub when it starts, because Check for updates on start is on by default, and Download updates automatically is on too. If a newer version exists, it is downloaded and prepared in the background, and a card appears at the top right: Update available for a moment, Downloading update with a bar, then Update installed with Restart now and Later. Later shrinks the card to a small badge, Update ready, that stays until you restart. The status bar shows Update available or Update ready on the right. The download is only installed when its SHA-256 sum matches the one in `SHA256SUMS.txt` of the release and the file really is a program for your system. A release without that list is not installed.

Settings, Updates has the options. Channel offers Latest build (every commit), which is the default and follows every commit on the main branch, and Stable releases, which follows the published releases. With Download updates automatically off, the card offers Download and install. Check now and Help, Check for updates start a check at once. When an update is available, the Status part shows its notes in the coloured kinds from above, always with the English names. If the download fails, Open download page leads you to the release page of your channel, and the message says why.

On Linux the updater replaces the running `NyrexVJ-linux-x64` file in place and needs `libcurl.so.4`. Without it the page says that automatic updates are not available on this system. On macOS it downloads `NyrexVJ-macos.zip`, unpacks it next to the app and swaps the whole `NyrexVJ.app`; the app has to be in a folder you can write to, such as Applications. The updaters of Windows and macOS were not tried.

You can go back to an older version and forward again: Settings, Updates, Versions. Press Load version list. The list starts with the newest build, then every finished version from the newest to the oldest, and the version that runs now is marked current. Pick one and press the button below it: Go back to version with the number, Switch to version with the number, or Install the newest build. NyrexVJ first copies `settings.json` to `settings.before-<version>.json` in the data folder, so your settings can be put back by hand. If the copy fails, nothing is switched. The program file is then replaced as in an update, and Restart now starts the chosen version. When you go back, the automatic update checks are switched off, because the older version would otherwise update itself to the newest again at once. To get the newest version again, switch the checks on under Updates, press Check now, or pick the newest build in the list of a newer version. An update does not touch your data folder, but an older version reads files written by a newer one only as far as it knows them. Every version has a release on the Releases page of GitHub with the program, the checksums and the changelog; the list reads those releases and installs a version only when its SHA-256 sum matches.

> Tip: For a show choose Stable releases and update at home, a day before, not in the venue. Latest build changes with every commit.

> Warning: Do not restart for an update in the middle of a show. The card waits for you, and Later is there for a reason.
# The window at a glance {#tour}

This chapter names every window, tab and menu of the main window as it looks at the first start, so the rest of the manual can refer to them. It ends with a list of every menu item and what it does.

## The menu bar {#menu-bar}

The menu bar at the top has nine entries. The table gives the gist of each one. Every item is listed in [Every menu item](#tour/menu-reference).

| Menu | What it holds |
| --- | --- |
| File | Starting empty, saving a look as a preset, show packages, the ResoPort import, community packages, the data folder and Quit |
| Edit | Undo, Redo, Copy and Paste |
| View | Workspaces, switching windows on and off, resetting the window layout, interface size, High contrast, Keyboard navigation and the status bar |
| Output | Output windows and fullscreen, mapping, routing, hot standby, pixel mapping, the stage tools, recording, network output, offline render, collaboration, Spout and NDI |
| Audio | The audio source |
| Timeline | Running the show timeline, showing and placing it, and the windows that go with it |
| Settings | Not a menu: one item that opens the Settings window |
| Creator | The Clip Creator, 3D scenes, templates, the shader editor, text and particles, effect chains and the node effect editor |
| Help | The manual, What's new, links, Language and Check for updates |

![The main window of NyrexVJ with the clip grid, the deck buttons and the transport bar on top, and Output, Preview, Master and Layer, Clip and Trigger and the Browser below](main-window.webp)

## Every window and where it starts {#all-windows}

All of these are normal windows. You can drag them, dock them and stack them as tabs. This table shows the layout you get at the first start and after View, Reset window layout.

| Window | Where it starts | What it holds |
| --- | --- | --- |
| Deck | Top, across the full width | The clip grid, the deck tabs and the transport bar |
| Output | Lower left, above Preview | The final picture with its size, frame rate and BPM |
| Preview | Lower left, below Output | The selected cell, before you play it |
| Master | Lower middle, tab next to Layer | The whole picture: level, blackout, resolution and the sections below them |
| Layer | Lower middle, tab next to Master | The settings of the selected layer |
| Clip | Lower middle, tab next to Trigger | The clip of the selected cell |
| Trigger | Lower middle, tab next to Clip | Clip start, transition, beat grid and tempo |
| Browser | Right, with the tabs Presets and Library | Factory looks, your presets, clips, effects and files |
| Audio | Right, a tab of its own | Spectrum, meters, detected tempo and analysis |
| Status | Right, a tab of its own | Five sections: Master level (the level slider, the level in dB and Blackout), Audio input (the audio source and a level meter), Network (the switches for NDI and Spout and the state of the network sync), MIDI (the device, its state and the last message) and OSC (the switch for receiving, its state and the last message) |

## The transport bar {#transport-bar}

The two rows right under the clip grid hold what you need at every moment. The first row has the deck tabs. Every used deck has a tab with its name, at least 112 points wide with the name in the middle, the selected deck is lit, and a plus button starts the next free deck. A deck that is empty has no tab. The buttons < and > switch to the previous and the next used deck, and a right click on a tab opens Rename..., Copy the current deck here, Fill with factory look, Clear deck and Remove deck. When the tabs do not fit the width of the window they shrink to one button, for example Deck 3, that opens the list of all 16 decks. In High contrast mode the tabs become the numbered buttons 1 to 16 behind the word Decks. See [Working with decks](#decks/deck-menu).

The second row has the BPM field, which goes from 40 to 240. The buttons - and + change the tempo by 1, and /2 and x2 halve and double it. Tap sets the tempo when you press it in time with the music, and Space does the same. Resync restarts the beat count at 1. Play lets the tempo clock and all clip motion run, Pause freezes them, and Stop pauses and restarts the beat count at 1. The beat display shows Beat 3/4 for the beat in the bar, one segment for every beat of the bar and the position inside the beat as Phase. In a wide window the row also holds Transition, Beat sync and Auto cycle, the same switches as in the Trigger window. A thin line along the lower edge of the Deck window shows how far a deck transition has come. In a narrow window these parts drop out one by one: Transition, Beat sync and Auto cycle first, then the beat display, /2 and x2 and Resync. See [The transport bar](#decks/transport-bar).

![The transport bar with the deck buttons, the tempo controls, Play, Pause and Stop and the beat display](transport-bar.webp)

## The deck window {#deck-window}

The big window across the top is the Deck window. It has no tab strip of its own, so the grid starts right under the menu bar. It holds the clip grid with 8 columns and 4 layers at first (up to 32 columns and 16 layers, see [Bigger grids](#clip-grid/grid-size)), and right below the grid the deck tabs and the transport bar. The top row holds the buttons Column 1 to Column 8, and a click on one plays that whole column. Layer 4 is the top row of the grid and layer 1 the bottom row. In front of each layer row is the layer strip: a narrow block with the layer tag (it turns mint when the layer is selected) and the blend mode in one row, below them the buttons X (stops the clip), B (bypass) and S (solo), the buttons for the previous and the next clip and three vertical faders M, A and V with a coloured letter chip on top (grey, pink, green). Under the faders the two buttons A and B set the crossfader bus; a click on the lit one sets Neutral again. Above the top layer sits the Composition row with the buttons and faders for the whole picture. The strip shows no picture of the layer, so the grid keeps the room. See [The layer strip next to the grid](#clip-grid/layer-row).

The grey bands in the windows (Audio reactivity, Effects, Grade and the others) fold up and down with a click, and the tabs of every window are at least 72 points wide with the name in the middle. Everything you play live starts here. See [The clip grid](#clip-grid) and [Decks and transitions](#decks).

## Preview and output {#preview-output}

In the row below the grid, on the left, you find two windows with a picture, Output above and Preview below. The Output window shows the final picture exactly as it leaves NyrexVJ, with its size, the frame rate and the tempo. The Preview window shows the selected cell. A click on a cell plays it and selects it. Ctrl+click only selects it, so Preview shows it without playing it and the button Play now plays it. A cell that already plays is marked Live. The list next to it switches the gizmo (Gizmo off, Clip gizmo, Layer gizmo) that moves the picture by dragging.

## Layer, Clip and Master {#layer-clip-master}

Next to the two pictures are the windows that belong together. Master and Layer share one tab bar, and Clip and Trigger share the next one. The Layer window holds the settings of the selected layer, such as opacity, blend mode, audio reactivity and effects. The Clip window shows the clip of the selected cell and its controls. The Master window works on the final picture: Level, Blackout, Resolution and the sections Mixer, Groups, Grade, Audio reactivity, Macros and LFOs, Effects and Transform. They are described in [Layers and blending](#layers), [The Clip window](#clip-window) and [The Master window](#master).

## The Trigger window {#trigger-window}

The Trigger window is the second tab next to Clip. Clip start holds Quantize, which decides when a launch happens. Transition holds the type, Beat sync, the length and Auto cycle. Beat grid holds Beats per bar, Nudge, Snap to beat and Bar start here. When an audio source is running, it also holds Tempo with Sync BPM to audio. See [Starting on the beat](#clip-grid/quantize), [Transitions](#decks/transitions) and [The beat grid](#modulation/beat-grid).

## The Audio window {#audio-window}

The Audio window is a tab in the right block. It shows the live spectrum, the meters for Bass, Mid, High and Level, a dot that flashes with the kick, the detected tempo with a Use button, Sync BPM to audio and the Analysis settings Gain, Smoothing and Beat sensitivity. It does not hold the source list. You choose the source in the Audio input tab, in the Audio menu or in Settings, Audio. See [Audio and music](#audio).

## The Browser {#browser-window}

The Browser in the lower right has two tabs of its own. Presets holds the factory looks and your own looks, and Library holds all clips, effects and files you can use. See [Presets and sessions](#presets) and [The Library](#library).

## The Status window {#status-window}

The tab bar of the right column has three tabs: Browser, Audio and Status. The Status window shows the state at a glance in five sections that you can fold like the bands in other panels. Master level has the level slider, the level in dB and Blackout. Audio input has the source, Refresh devices and a level meter. Network has the switches for NDI and Spout and the state of the network sync, with a button to its settings; MIDI shows the device, its state and the last message; OSC has the switch for receiving and shows its state and the last message. The window is a window like all others, so you can drag its tab out and place it where you want it, for example below the pictures. All options are still in Settings. Before 0.104.0 these five sections were five separate tabs. The window layout is saved in a new file, so you see the new arrangement once after the update; a workspace that you saved earlier keeps its old arrangement, and the Status window floats in it until you place it.

![The Status window with the sections Master level, Audio input, Network, MIDI and OSC](status-window.webp)

## The status bar {#status-bar}

The bar at the bottom shows, from left to right:

- The frame rate, in green while it holds the budget and in orange when it falls short.
- A warning badge when the program has something to tell you, if Show warnings in the status bar is on in Settings, Performance.
- The processor and graphics time in milliseconds, if Show timings in the status bar is on in Settings, Performance.
- The size of the picture, the tempo, the current deck with its name, and the progress of a deck transition while one runs.
- The state of the audio: Off, No signal, or a small level bar with the name of the source.
- During a recording REC with the time and the dropped frames, and while a network output runs its state.
- Spout when Spout is sending, and how many output windows are open or whether the output is fullscreen. A warning appears when the display of an output is missing.
- On the right the version and build of NyrexVJ and, when there is one, Update available or Update ready.

You can hide the bar with View, Show status bar or in Settings, Appearance.

## Moving windows around {#layout}

All windows can be dragged by their title, docked next to each other, stacked as tabs or pulled out to float. NyrexVJ remembers the layout. You can keep named layouts as workspaces and switch between them from the View menu. If you lose a window or the layout got messy, use View, Reset window layout. The timeline opens from Timeline, Show timeline window, as a window that floats above the rest. Timeline, Place the timeline docks it at the bottom or on the right of the main window, or lets it float again. The size of the whole interface, its contrast and its colours are in Settings, Appearance; all of it is explained in [Interface, workspaces and accessibility](#interface).

## Every menu item {#menu-reference}

This is the full list, menu by menu, in the order you see it. A tick in front of an item means that its window is open or its switch is on. An item that is greyed out cannot be used right now, for example Fullscreen while no output window is open.

### File {#menu-file}

| Item | What it does |
| --- | --- |
| New empty composition | Replaces the open composition with an empty one. Edit, Undo brings the old one back. |
| Save as preset... | Opens the Presets tab of the Browser, where you type a name and save. See [Your own presets](#presets/own-presets). |
| Export show package... | Opens the Show package window on the Export tab. See [Show packages](#presets/show-packages). |
| Import show package... | Opens the Show package window on the Import tab. |
| Import Resolume composition (ResoPort)... | Opens the window Resolume import (ResoPort). See [Importing from Resolume (ResoPort)](#presets/resoport). |
| Install community package... | Opens the Community packages window on the tab Install. See [Community packages](#presets/community-packages). |
| Community packages... | Opens the Community packages window on the tab Installed. |
| Open data folder | Shows the data folder with your presets, media and settings in the file manager. See [Where it is](#files/data-where). |
| Quit | Closes NyrexVJ. |

### Edit {#menu-edit}

| Item | What it does |
| --- | --- |
| Undo | Takes back the last change to the composition. See [Undo and redo](#presets/undo). |
| Redo | Brings back what Undo took back. |
| Copy | Copies the selected cell, layer or effect. See [Copy, paste and change the order](#presets/clipboard). |
| Paste | Pastes what you copied. Greyed out when there is nothing to paste. |

### View {#menu-view}

| Item | What it does |
| --- | --- |
| Workspaces | A submenu with your saved layouts, Save current layout as... and Manage workspaces.... See [Workspaces](#interface/workspaces). |
| Windows | A submenu with a check mark for each of the 10 main windows, and Show all windows. Switch a window off to work with fewer windows. |
| Reset window layout | Puts every window back to the default place from the table above and switches every window on. |
| High contrast | Switches to the high contrast look. |
| Keyboard navigation | Lets you move through the controls with the keyboard. |
| Show status bar | Shows or hides the status bar at the bottom. |

### Output {#menu-output}

| Item | What it does |
| --- | --- |
| Open output windows / Close output windows | One item that changes its name. It opens the output windows, or closes them when any is open. See [Output windows](#outputs/output-windows). |
| Fullscreen | Turns the open output windows fullscreen and back. The key F11 does the same and opens the windows first when none is open. |
| Outputs and mapping... | Opens Settings, Output with the outputs, slices, warp and blending. See [Outputs, mapping and OBS](#outputs). |
| Video routing... | Opens the Video routing window. See [Video routing](#outputs/video-routing). |
| Hot standby... | Opens the Hot standby window. See [Hot standby: a backup PC that takes over](#sync/sync-failover). |
| Pixel mapping... | Opens the Pixel mapping window. See [LED pixel mapping](#stage/pixelmap). |
| Stage simulator... | Opens the Stage simulator. See [Stage simulator](#stage/stagesim). |
| VRChat stage toolkit... | Opens the VRChat stage toolkit. See [VRChat stage toolkit](#stage/vrchat-toolkit). |
| Start recording / Stop recording | Starts or stops a recording of the final picture. `Ctrl+Shift+R` does the same. See [Start and stop](#recording/record-start). |
| Recording settings... | Opens Settings, Recording. |
| Start network output / Stop network output | Starts or stops the stream to another computer or a server. Greyed out until an address is set. See [Network output: SRT and RTSP](#live-sources/network-output). |
| Network output settings... | Opens Settings, Output, where the address is set. |
| Snapshot into a clip | Saves the picture that goes out as an image clip and puts it into the selected layer. See [Snapshot into a clip](#recording/snapshot). |
| Offline render... | Opens the Offline render window. See [Offline render](#recording/record-offline). |
| Collaboration... | Opens the Collaboration window. See [Collaboration: working on a project together](#sync/sync-collab). |
| Send to OBS via Spout | Starts or stops Spout, with the sender name from Settings, Output. Greyed out where Spout is not available. See [Sending the picture to OBS](#outputs/obs). |
| Send via NDI | Starts or stops the NDI sender. It needs the NDI runtime and says so when it is missing. See [NDI per output](#outputs/ndi-output). |

### Audio {#menu-audio}

| Item | What it does |
| --- | --- |
| Off | Turns the audio analysis off. Clips and effects then follow the BPM clock. |
| Demo signal | Uses the program's own signal that moves with the beat. |
| System audio: and Input: with a device name | One item per device found. System audio listens to what your PC plays, Input is a microphone, a line-in or an audio interface. |
| Refresh devices | Looks for audio devices again. See [Choosing a source](#audio/sources). |

### Timeline {#menu-timeline}

| Item | What it does |
| --- | --- |
| Run the timeline | The master switch of the show timeline. It is off at first. See [Turning it on](#timeline/timeline-on). |
| Show timeline window | Shows or hides the timeline window. |
| Place the timeline | A submenu: Dock at the bottom, Dock on the right and Float as a window. |
| Show notes... | Opens a text window for notes that are saved with the composition. See [Show notes](#timeline/show-notes). |
| Clip clock... | Opens a large clock with the time of the clip on one layer. See [Clip clock](#timeline/clip-clock). |
| Dashboard... | Opens the Dashboard, a set of knobs with curves. See [Dashboard: knobs with curves](#modulation/dashboard). |
| Clip sound... | Opens the Clip sound window. See [Clip sound](#video/clip-sound). |
| Media manager... | Opens the Media manager. See [Media manager](#video/media-manager). |
| Event automation... | Opens the window with rules that react to events. See [Event automation](#timeline/timeline-events). |
| DJ show automation... | Opens the DJ show automation window. See [DJ show automation](#timeline/timeline-dj-show). |
| Timecode... | Opens a large timecode display. See [Windows for the show](#new-131/new-131-windows). |
| Level meter... | Opens a meter for the level, bass, mid and high of the music with a peak hold. |
| Undo steps... | Opens a slider that goes several undo steps back or forward at once. |
| Pre-show check... | Opens a list that checks media files, outputs, audio input, timecode, disk space and the frame rate before the show. |
| Make a QR code... | Turns a link or a text into a QR code picture in the media folder. See [Windows for the show](#new-131/new-131-windows). |
| Multiview... | Shows program, preview and every layer side by side. |
| Draw on the output... | Opens a canvas to draw on top of the output with the mouse. See [Windows for the show](#new-131/new-131-windows). |
| Scopes... | Opens a histogram, a vectorscope and a waveform of the output or of one layer. |
| Laser output... | Opens the laser window. See [Laser output](#new-132/new-132-laser). |
| Show schedule... | Opens the plan of the columns with their planned times. See [Grid, cells and columns](#new-131/new-131-grid). |
| Find a clip in all decks... | Searches the clips of every deck. |
| Find an action... | Opens a search for windows and controls (Ctrl+Shift+P). |
| Lock the interface... | Locks mouse and keyboard with a PIN until it is typed again. |
| Export a show overview | Writes the decks, clips and notes as an HTML and a CSV file. |
| Play the timeline / Pause the timeline | Plays the timeline, or pauses it while it plays. Greyed out unless Run the timeline is on. |
| Stop the timeline | Stops the timeline. Greyed out unless Run the timeline is on. |
| Release hand moves | Lets the timeline take over again the values that you moved by hand. Greyed out when there are none. See [Position, loop and hand moves](#timeline/timeline-position). |

### Settings {#menu-settings}

Settings is a single item and has no list under it. It opens the Settings window, as `Ctrl+,` does. The window has 13 pages: General, Appearance, Audio, Output, Recording, Control, Stage, Sync, Updates, Shortcuts, Performance, Plugins and About. See [Settings reference](#settings).

### Creator {#menu-creator}

| Item | What it does |
| --- | --- |
| Open Clip Creator | Opens the Clip Creator. See [The Clip Creator](#creator). |
| New 3D scene | Opens the Clip Creator with a new, empty scene. |
| Start from a template | A submenu with the templates. A click opens the Clip Creator with that template. |
| Shader editor... | Opens the shader editor. See [The shader editor](#shaders/shader-editor). |
| Text and particles... | Opens the window for text and particle clips. See [The window](#generators/generators-window). |
| Effect chains... | Opens the window for effect chains. See [Effect chains](#generators/effect-chains). |
| Open scenes folder | Shows the folder with your 3D scenes in the file manager. |
| Node effect editor | Opens the node effect editor. See [The node effect editor](#nodes). |
| Open node effects folder | Shows the folder with your node effects in the file manager. |

### Help {#menu-help}

| Item | What it does |
| --- | --- |
| User manual | Opens or closes this manual. The key is `F1`. |
| What's new | Opens the welcome window with everything that is new. |
| NyrexVJ on GitHub | Opens the project page in your browser. |
| Releases | Opens the page with all releases in your browser. |
| Language | A submenu with the interface languages. See [Languages](#languages). |
| Check for updates | Looks for a new version now. Greyed out while the program is already busy with an update. See [Updates](#install/updates-intro). |
# Your first show in five minutes {#first-show}

This chapter takes you from the first start to a picture that follows your music and goes out to OBS or a fullscreen window, in nine short steps. The later chapters explain every step in detail.

## Step by step {#first-steps}

Every window and menu in these steps is named in [The window at a glance](#tour).

1. Start NyrexVJ. On the first start a look called Neon Club is loaded, so you see a picture right away. A welcome window opens on top of it. Close it when you have read the news.
2. Click a cell in the clip grid. The clip plays on its layer. Press the keys `1` to `8` to start whole columns.
3. Open the Status tab in the block on the right and look at the section Audio input. Open the list Audio source and pick, under System audio, the device your music plays on. Start your DJ program or a music player, then open the Audio tab and watch the meters Bass, Mid, High and Level move. No music at hand? Pick Demo signal in the same list.
4. Open the Library tab of the Browser, switch to Effects and click an effect. It goes into the first free slot of the selected layer. Move its sliders and watch the picture change.
5. Open the Layer window. In the section Audio reactivity, open the first list of a row and pick Bass, open the second list and pick Scale or Brightness, then drag the slider to the right. The picture now breathes with your kick.
6. Press `Space` a few times in the beat of your music. This is the tap tempo. The BPM field changes and everything that follows the beat follows your tempo.
7. Open the Presets tab of the Browser and click another factory look. It loads into the current deck. Click another deck tab below the grid to glide into a different deck.
8. Send the picture out. On Windows tick Send to OBS via Spout in the Output menu. On every other system choose Output, Open output windows for a window that you can move to another screen, or press `F11` for a fullscreen one.
9. In the Presets tab, under Save current look, type a name and press Save to keep what you built.

> Note: Spout has never been run on a real Windows PC in a test. If OBS shows nothing, see [Sending the picture to OBS](#outputs/obs).

## Where to go next {#first-next}

If you came for the music reaction, read [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation). For your own pictures and videos read [Video and image clips](#video). To get the picture onto a projector read [Outputs, mapping and OBS](#outputs). [Step by step: common jobs](#recipes) has short instructions for the jobs people do most. A list of all keys is in [Keyboard shortcuts and mouse](#shortcuts).

> Tip: Everything you change is saved with the session. The next start continues where you stopped, unless you turn off Restore last session on start in Settings, General.
# Step by step: common jobs {#recipes}

Short instructions for the jobs people do most, with the exact menus and buttons. Every recipe has a goal, numbered steps and a line for when it does not work, with a link to the chapter that explains more.

## Play your own video {#recipe-own-video}

Goal: get a video or an image of yours into a cell and play it.

1. Drag the file from your file manager onto the NyrexVJ window. It is copied into the media folder of your data folder, and a message says Added and the name of the file.
2. Ctrl+click a cell in the clip grid. That selects the cell without playing anything.
3. Open the Library tab of the Browser and stay on Clips. Click the filter Media. Type part of the file name into Search if the list is long.
4. Click the clip. It goes into the selected cell and plays.

If it does not work: videos need the FFmpeg libraries, and without them the Clip window says Load failed. Images, videos and 3D models of more than 256 MiB are skipped, and a message says so. More in [Adding files](#video/add-media) and [Setting up FFmpeg for video](#install/install-ffmpeg).

## Make an effect pulse with the music {#recipe-effect-music}

Goal: let one effect follow the kick of your music.

1. Choose a sound source. For a quick test pick Audio, Demo signal in the menu bar. For your own music see [Choosing a source](#audio/sources).
2. Click a cell that holds a clip, so that its layer is the selected one.
3. In the Library tab of the Browser switch to Effects and click an effect, for example Glow. It goes into the first free slot of the layer.
4. Look under the sliders of the slot. The first list of the reaction row reads Audio reaction while it is off. Pick Kick.
5. In the mode list choose Parameter, pick the slider that should move in the list next to it and raise the slider Amount. Set the slider you picked a little below its top, so that it has room to move.
6. For a flash that only shows on the beat, choose Gate in the mode list instead. The Amount slider is then called Sensitivity.

If it does not work: look at the audio part of the status bar. Audio: Off means that no source is chosen, and No signal means that nothing arrives from the device. More in [Reacting to the music](#effects/effect-react).

## Put a text on the screen {#recipe-text}

Goal: make a text clip, for example a name or a title, and play it.

1. Open Creator, Text and particles.... The window opens on the tab Text.
2. Type your text into the big box. Pick a font in the list and move Size, Position X and Position Y until the preview on the right looks right.
3. Type a name into the field under Save and press Save as clip. A line says Saved. The clip appears in the library as: Text: followed by your name.
4. Ctrl+click an empty cell in the clip grid. Then find the clip in the Library tab (type its name into Search) and click it.

If it does not work: characters that cannot be shown are skipped, and a line in the window tells you so. Your own fonts go into the fonts folder, which the button Open fonts folder opens. More in [Text clips](#generators/text-clips) and [Fonts and characters](#generators/text-fonts).

## Save your look and bring it back {#recipe-preset}

Goal: keep what you built and load it again later.

1. Build the picture you like.
2. Open the Presets tab of the Browser. File, Save as preset... takes you there. Under Save current look type a name and press Save.
3. Your look is now listed under My presets. Click it any time to load it. It loads the whole composition with all its decks, while a factory look only loads into the current deck.
4. Right click a preset for Overwrite with current or Delete.

If it does not work: when a preset says that things in it could not be loaded, the log file says which. More in [Your own presets](#presets/own-presets).

## Black out the picture at once {#recipe-blackout}

Goal: take the whole picture to black in one move and bring it back.

1. Press `B`. The picture goes black, and the program keeps running behind it.
2. Press `B` again. The picture is back where you left it.
3. With the mouse, use the button Blackout in the Master level section of the Status window or in the Master window.
4. For a pad on a controller, map Blackout as shown in [Control NyrexVJ with a MIDI controller](#recipes/recipe-midi).

If it does not work: a master Level of 0 is black too, so look at Level in the Master level section of the Status window. More in [Level and blackout](#master/level-blackout).

## Show the picture on a projector or a second screen {#recipe-projector}

Goal: send the final picture fullscreen to another display.

1. Connect the projector or the screen to your computer.
2. Open Output, Outputs and mapping.... This opens Settings, Output. Under Output windows the tab Output 1 is selected.
3. Choose the display in the list below the buttons Open and Fullscreen, then press Open. A normal window with a title bar opens next to the main window.
4. Press Fullscreen: the window goes to the chosen display and fills it. You can also drag the window to that screen yourself and press `F11` in it. Esc leaves fullscreen again.
5. To line up a projector, tick Test pattern. It shows a grid instead of the picture.

If it does not work: No display found means that the system reports no screen. Display missing with a name means that the screen saved for this output is not connected. The output never moves to another display by itself, so connect it again or choose another one from the list. Projectors and real displays were never tried. More in [Output windows](#outputs/output-windows).

## Send the picture to OBS {#recipe-obs}

Goal: show the NyrexVJ picture in OBS Studio as a source.

1. In OBS, install the Spout plugin once. The button OBS Spout plugin in Settings, Output, section Spout (OBS) opens its page.
2. In NyrexVJ tick Send to OBS via Spout, in the Output menu or in Settings, Output. The page then says Sending as and the sender name, NyrexVJ at first. To change the name, edit Sender name and press Enter.
3. In OBS add a source of the kind Spout2 Capture and choose that sender.

If it does not work: Spout only exists on Windows, and it was never run on a real Windows PC in a test. On other systems the item is greyed out. If OBS shows nothing, see [OBS shows nothing](#troubleshooting/obs-nothing). More in [Sending the picture to OBS](#outputs/obs).

## Record the show to a video file {#recipe-record}

Goal: save the final picture, with sound, as a video file.

1. Open Output, Recording settings.... Check that the list Format shows a format. The first settings are H.264, 60 frames per second, quality 70 and sound on.
2. Start with Output, Start recording or with `Ctrl+Shift+R`. The status bar shows REC and the time.
3. Stop with Output, Stop recording or with the same key. The status bar says Saving the recording... for a moment.
4. The file is in the folder Recordings of the data folder. File, Open data folder shows it.

If it does not work: The message FFmpeg is needed for recording and was not found means that FFmpeg is missing. Press Open Performance settings in the Recording settings and set it up. The Demo signal is not recorded as sound. More in [Start and stop](#recording/record-start).

## Control NyrexVJ with a MIDI controller {#recipe-midi}

Goal: make a knob or a pad of your controller move something in NyrexVJ.

1. Connect the controller and open Settings, Control. In the section MIDI choose it in the list Device. A green line says Receiving from and the name.
2. Move a knob. The line Last message shows what arrived. When it appears, the connection works.
3. In the section Mappings press Add mapping. In the list Choose what to control, type part of a name into Search, for example Blackout, and click the entry.
4. The banner says Move a knob or press a key for and the name. Do that on your controller. The new row of the table shows its Source, which is the kind, number and channel of the knob.
5. Invert reverses the direction of a row, Learn assigns a different knob to it and Remove deletes it.

If it does not work: No MIDI devices found means that the system lists none, so check the cable and press Refresh devices. A red line under Device names an error. A real controller was never used in a test. More in [MIDI](#control/midi).

## Control NyrexVJ from a phone {#recipe-phone}

Goal: play the show from the browser of a phone or tablet on the same network.

1. Open Settings, Control. In the section Web interface tick Turn on the web interface. A green line says Listening on port 9020.
2. Tick Allow other devices on the network. Read the orange warning: anyone on your network who has the token can control NyrexVJ, and the connection is not encrypted. Do this only in a network you trust.
3. On the phone open the address of this computer with the port in the browser, for example `http://192.168.1.20:9020`. The IP address is the one of your computer.
4. The page asks for the Access token. In NyrexVJ press Show or Copy token, type or paste the token into the page and press Connect.
5. The page has Master level, Blackout, Tap tempo, the decks, columns, layers and presets. On the same computer the button Open web interface opens the page already signed in.

If it does not work: when the green line is missing, a red message under the options says why, and Try again starts the interface again. A real phone was never used in a test. More in [The web interface](#control/web).

## Move the show to another computer {#recipe-package}

Goal: pack a show with all its files and open it somewhere else.

1. On the first computer open File, Export show package.... The window Show package opens on the tab Export.
2. Type a Name. Type a path for the file or press Suggest a place. The ending .nyxshow is added if it is missing.
3. Press Check what goes in. The list shows every file, its size and what was not found. Then press Create the package. A line says Show package saved: with the path.
4. On the other computer open File, Import show package..., or drop the .nyxshow file onto the window. Press Check package.
5. Choose what should happen if a file with the same name is already there: Keep mine, Keep both or Replace mine, save it first.
6. Press Import, then Open the show.

If it does not work: plugins are never packed, so the other computer needs them installed itself, and live sources come from that computer. Files that were not found are listed as missing. More in [Show packages](#presets/show-packages).

## Bring in a Resolume composition {#recipe-resolume}

Goal: open a composition made in Resolume as a NyrexVJ show.

1. Open File, Import Resolume composition (ResoPort)... or drop the .avc file onto the window.
2. Type the path into Path of the .avc file, and in the field below it the folder with the media if they lie elsewhere. Press Check file.
3. Read the report. It lists what is taken over, such as media clips, clip names, layer blend modes, layer opacity, deck names and the tempo, and what is not read, such as effects and generators.
4. Choose a mode: Replace the open composition, Add the decks to the open composition or Save as a new preset, keep the open composition.
5. Press Import. The media files are copied into the library. If it fails or you cancel, the copies are removed again and nothing is changed.
6. If you do not like the result, press Restore the composition from before the import, or use Edit, Undo.

If it does not work: files of the kinds .pack and .avc2 are not supported. Open the composition in Resolume, save it as an .avc file and import that. ResoPort was only checked with two real Resolume files. More in [Importing from Resolume (ResoPort)](#presets/resoport).
# New in 0.127 {#new-127}

This chapter lists what came with 0.127 and where to find it. The other chapters describe the older parts in detail.

## Grid, clips and decks {#new-127-grid}

- A show can grow to 16 layers, 32 columns and 8 layer groups.
- Every clip has its own effect chain and opacity in the Clip window. The chain moves with the clip.
- Drop an effect from the Library on an empty cell to make an effect clip. It works on all layers below while it plays. Hold Alt to add it with opacity 0.
- Drag a layer or a deck tab by its name to move it. Drop a clip on the left edge of a filled cell to push the other clips of the row one cell to the right.
- Right click a column button to give the column a name and a colour. Close deck in the deck menu hides a deck, the Closed menu brings it back.
- The layer menu has Fader stop, Ignore column triggers and Resolution (100, 75, 50, 25 percent or an own size).
- Drop a sound file on a video cell to play the two together. The video is stretched to the length of the sound. The cell menu removes the sound again.
- A folder with numbered pictures (for example shot_0001.png, shot_0002.png) inside the media folder appears as one video clip. Animated GIFs play.

## Effects, text and dashboard {#new-127-effects}

- Effect chains hold up to 32 effects, and an effect can have up to 16 values. All 23 blend modes work for effects.
- The Library marks favourite effects with a star and shows the presets of an effect below it, ready to drag.
- The Text effect animates per character, word or line, from the start, the end, the middle or in random order, with a delay between the parts, and has Spin in, Zoom in, Drop in and Rotation.
- The Dashboard has 64 knobs in pages of eight. + Knob in the Layer, Group and Clip window adds a knob that belongs there. Dial range lets one knob move several controls one after another.
- Slice Transform works on one slice, on several slices of an output (with B and S per slice) or on the whole output, and has four mirror modes and the modes Mask and Inverted mask.

## Outputs {#new-127-outputs}

- Undo and Redo at the top of the output settings, or Ctrl+Z and Ctrl+Y while the window is in front.
- Picture from in the Slices section lets a slice show one layer or one group instead of the composition.
- Repeat (Ctrl+D) copies a slice next to itself. Center, Mirror left/right, Mirror up/down and Match input place it. The arrows change the drawing order. Slice grid fills an output with equal slices.
- Rotation turns the input area of a slice. Every number field takes calculations like 1920/3.
- Masks: Add mask adds another mask, Next swaps to it, and Triangle and Hexagon are new shapes.
- Guide image and LED grid shows a plan of the stage and the borders of LED panels in the editor only.
- Edge blending has Luminance and Gamma R/G/B.
- Each output can be sent as Spout (Windows) and as NDI with transparency. Display info shows what the system reports about the displays.

## Control {#new-127-control}

- Help, Help under the mouse opens a window that shows the help of the control under the mouse at once.
- Windows, MIDI, OSC and DMX monitor shows what comes in and goes out.
- New control targets: layer/N/blend-select, blend-next, blend-previous, blend-random, loop-select, loop-next, reverse, clip-select, column-select, and selected-clip/trigger, opacity and speed.
- Controller profiles for Akai APC mini, APC40 mk2 and Korg nanoKONTROL2 are in Settings, Control.
- OSC output can send clip starts, the play position and every change of a control. Announce in the network makes NyrexVJ show up in apps like TouchOSC.
- The column autopilot has Rules per column and can follow the clip on a lead layer.
- Settings, Control, Web interface saves a package for Claude Desktop, copies a command for Codex and a settings block for other MCP apps. The API and MCP can add and remove layers and columns and set effects on the master, a group or a clip.
- Stage, Find all nodes lists every Art-Net node in the network.

## Creator, shaders, nodes and timeline {#new-127-creator}

- The Clip Creator works like Blender: Ctrl and Shift select several objects, Ctrl+C, Ctrl+V and Ctrl+D copy, paste and duplicate, A selects all, H hides, Ctrl+P parents, and objects can be dragged onto each other in the outliner.
- The shader editor starts every new shader from a template with an info header. See [Writing a shader step by step](#shaders/shader-writing).
- Nodes: Shift+A adds, a node dropped on a wire is put into it, the Monitor shows the picture at a node, right click gives Colour and Make an input a slider, the dot in the title shows the cost, and the node Shader Code runs your own GLSL. The Macro node reads all 64 knobs.
- The Show timeline has track badges, label colours, a track height and a settings window.

## Media, audio and recording {#new-127-media}

- Settings, Video, Batch converter turns many videos into HAP with one size, Fit, Fill or Stretch, start and end and a target folder.
- The Audio settings offer Sound of the clips for Drives the show and for the recorder.
- Path fields have a ... button that opens the file window of the system. The picture keeps running while it is open.
- With Settings, Colour, 16 bit per channel composition the picture for the outputs is 16 bit as well.

## Clips, effects and looks of 0.128 {#new-128-content}

0.128 adds 73 clips and 35 effects. Most clips are 3D scenes drawn by ray marching, with neon light: fractal flights (Mandelbulb Pulse 3D, Menger Flight 3D, Apollonian Dream 3D), rooms and cities (Neon Garage 3D, Neon Rain City 3D, Control Room Reactor 3D, Monumental Arches 3D), stage light (Volumetric Stage Beams, Laser Cathedral, Lights Up Rig 3D) and space (Black Hole Lens, Orbital Mechanics 3D, Nebula Flight). Most effects put the picture of the layer on a 3D shape or into a room: Cube Screen 3D, Sphere Screen 3D, Torus Screen 3D, Voxel City 3D, Mirror Ball 3D, Hologram Stage 3D, Screen Tunnel 3D and Video Wall 3D. Others break it into pieces (Shard Burst 3D, Pixel Explode 3D) or bend it (Vortex Funnel 3D, Tiny Planet, Droste Spiral).

**Neon Bloom** gives the soft, wide glow of neon footage. Threshold sets which parts glow, Radius how far, Intensity how strong, Tint colours the glow (0 keeps the colours of the picture) and Streaks adds a horizontal flare. Put it last in the master chain or on a single layer.

Ten new looks use the new material: Fractal Overdrive, Reactor Control, Neon Underground, Orbit Station, Glitch Riot Club, Mirror Ball Party, Hologram Lab, Voxel Dreams, Infinite Mirrors and Storm Chaser. Everything new in this version carries the small **new** tag in the library and the look list.

## What is not in 0.127 {#new-127-limits}

- Capture cards through the Blackmagic, AJA and Datapath SDKs, DJ players with titles and clip coupling, virtual screens, a second node graph type for sources and mixers, Spout and NDI picture nodes and 16 bit NDI are not built. Without the hardware they cannot be tried.
- The node Shader Code does not read ISF headers. An own layer size is stretched over the composition, there is no Fit or Fill for it.
- Recording takes the composition, layers and groups, not an output with its mapping or the crossfader buses. Converted HAP files have no sound.
- NDI with transparency carries the alpha only when the graphics driver gives the output window an alpha channel.

# New in 0.129 {#new-129}

This chapter lists what came with 0.129 and where to find it.

## Clips, effects, transitions and blend modes {#new-129-content}

- 31 effects: Add Subtract, Bendoscope, Blow, Circles, Colorize, Colour Pass, Cube Tiles, Delay RGB, Drop Shadow, Fragment, Freeze, Goo, Heat, Iterate, Snow, Static, Stop Motion, Suckr, Pixel High Pass, Kuwahara, Dilate (Mode erodes), Grid Cloner, SearchLight, Warp Stars, UV Offset, Slice Delay, Depth Field (Ghost and Xray), Recolour (eight palettes it runs through), Point Grid, Luma Waves and Pixels In Space.
- 6 clips: Shape Circle, Shape Rectangle, Shape Polygon, Shape Star, Spectral Shape and Test Card.
- The blend mode Video Bumper shades the picture below with the brightness of the layer as if it were a relief. The transitions Cube, Twitch and MultiTask are in the transition lists.

## Grid and layers {#new-129-grid}

- Every column header has a stop button. Shift+click picks several columns; the right click menu of a column duplicates, moves or removes the picked columns, stops the column and sets its own Quantize.
- The menu of a cell has Insert an empty cell here.
- Playing videos show the time left as a ring on their cell, and persistent clips show a dot. Layer strip options switch the ring and the speed sliders on and off.
- Persistent on every deck keeps a clip in its cell on every deck where that cell is empty, and it plays on when the deck changes.
- A layer with its own size can Stretch, Fit or Fill.
- Clip, Alpha type: Straight or Premultiplied for clips with transparency.
- Transition, Auto Pilot starts the next clip early: the next clip starts one transition length before the end.
- Colour, Run through your colours: Colour A and B step through your saved colours with the beat. Palette, Save your colours keeps up to 16 sets.
- The Stop button stops and ejects all clips with a right click.
- The Cue button of a layer sends its sound to the cue output.

## Outputs {#new-129-outputs}

- Virtual screen (Outputs, an output from 2 on): an output without a window, with a size of its own. Other outputs take its finished picture with Picture from, Output N. Any open output can be the picture of a slice in another output; it arrives one frame later when it is drawn after the slice that uses it.
- Polygon slice: up to 32 points with presets Triangle, Pentagon, Hexagon, Star and Circle, cut into triangles. Each point has an input and an output position. Warp and edge blending do not apply to polygon slices.
- Move to output... moves a slice with its mapping to another output. Preview can be the picture of a slice.
- View, New preview monitor opens up to four monitors for the output, the preview, the selected layer or a route.
- The Video Router has Selected layer as a source.
- NDI can send 16 bit (P216) and NDI inputs can take 16 bit pictures. The detail is as deep as the output window: 8 bit, or 10 bit with 10 bit output.
- Art-Net can leave from a chosen network card.

## Recording, sound and control {#new-129-media}

- Record, Picture from: an output with its mapping (it must be open) or crossfader bus A or B. Recording can start when a clip starts and stop when the clips have played once.
- Converted HAP files keep the sound when the MOV file can hold its format; otherwise the log says why the file is silent.
- Settings, Clip sound: Cue output plays the layers with Cue on, at full level, on a second sound device. Sound buffer sets how much sound the output keeps ready.
- Settings, Audio, Spectrum scale: Logarithmic, Linear or Mel. Group 1 to 8 sound are audio sources.
- Animations can follow Music sets the speed, Mouse X and Mouse Y.
- Control targets Next column, Previous column and a stop for every column.
- The REST API has animations of controls, monitor pictures, audio effects, a file check, the media list, and moving and swapping layers, columns and cells (docs/API.md).
- The control monitor copies its messages, and pixel mapping has its own Undo and Redo.
- Extra plugin folders, favourite folders in the Library, CPU and memory in the status bar, and on Windows Use the strong graphics card on laptops.

## Node editor {#new-129-nodes}

- New, New source makes a graph that draws a picture of its own. It is saved as a shader and appears in the Library as Shader: name.
- New, New mixer makes a blend mode of your own from Layer Picture, Picture Below and Layer Opacity. It is in the Blend list of every layer under Your mixers. The mixer applies the opacity of the layer on top of what it returns.
- Pass renders what arrives into a buffer of its own (A to D, with a size), Read Pass reads it anywhere, and reading the pass you are in gives the last frame. Delay Value gives a value some frames ago. An effect with passes runs as a shader filter in its slot.
- Right click a group, Turn into a collection: the group runs up to 64 times. Copy Number tells each copy which one it is, and Copies can change every frame. Combine adds, keeps the lightest, lays the copies over each other or averages them.
- Spectrum Range, Read Spectrum Bin, Spectral Centroid, Spectral Flatness and Spectral Flux; Path and Stroke; Person and Depth; Image File (with Snapshot of the output) and LUT, which open their panel with a double click; NDI Picture and Spout Picture.
- Shader Code reads an ISF header with INPUTS at the top: up to four float or bool inputs become Value 1 to 4 of the node and can be used by name. TIME, RENDERSIZE, isf_FragNormCoord and IMG_NORM_PIXEL(inputImage, uv) work.

## What is not in 0.129 {#new-129-limits}

- ASIO is not built: the ASIO SDK cannot be shipped with an MIT program, and there was no device to test with. The sample rate stays 48 kHz.
- DJ player coupling, capture cards through the Blackmagic, AJA and Datapath SDKs and a macOS version are not built. Without the hardware or a Mac they cannot be tried.
- A Depth blend mode, Bezier handles on warp points and rewinding animations when the transport stops are not built.
- Mixers ignore Fit and Fill of an own layer size and the channel switches of a clip, and they are not used in the linear light mode. Sources and effects with passes cannot use Previous Picture, Macro, Person, Depth, Image File, LUT, NDI, Spout and Spectral Flux; use Read Pass for feedback.
- An effect can show one picture file, one LUT and one live picture.
- The cue output decodes the sound a second time and runs on its own clock, so it can drift a little against the main output over a long time.

# New in 0.130 {#new-130}

This chapter lists what came with 0.130 and where to find it.

## macOS {#new-130-macos}

- NyrexVJ runs on macOS 11 or newer as one app for Apple silicon and Intel Macs, `NyrexVJ-macos.zip` on the release page. [macOS](#install/macos) in the install chapter says how to start it the first time and what works how.
- The FFmpeg libraries are inside the app, with hardware decoding through VideoToolbox.
- Sound in and out through Core Audio, MIDI through Core MIDI, pictures to and from other programs through Syphon instead of Spout.
- Native file windows, pictures on the clipboard, and updates that swap the whole app.

## Problem report {#new-130-report}

- Settings, Problem report, below About: the system details, the errors of the log and a report file for a bug report on GitHub, see [Collecting a report](#troubleshooting/trouble-report).
- The bug report form on GitHub takes the file and gets the version and the system filled in.

## What is not in 0.130 {#new-130-limits}

- Nobody has run the macOS app on a real Mac yet. It is built and tested on GitHub's Mac machines, which have no real graphics card and no audio or MIDI devices.
- The app is not signed or notarized by Apple, so the first start needs Open Anyway.
- System audio on macOS needs a loopback device such as BlackHole. The official plugins have no macOS builds yet.

# New in 0.131 {#new-131}

This chapter lists what came with 0.131 and where to find it. Most of it comes from a comparison with Resolume and its forum.

## Clips and effects {#new-131-content}

- 45 effects, among them Soft Crop, Shape Mask, Bokeh, Keystone, Datamosh, Radial Cloner, Lens Flare, Reeded Glass, Split Flap, Frame, Guide Grid, Watercolour, Crosshatch, Bounce, Flag Wave and Flash Guard, which limits red flashes. Beat Stutter holds frames in a grid on the beat. Displace Map, Colour Match and Image Mosaic read a PNG or JPEG from the masks folder.
- Motion Mask learns the still background and keeps only what moves. Learn sets how fast it follows changes, Show mask shows the mask in black and white.
- Effect racks: right click an effect in a chain and pick Make a rack from here. The effects from there on become one rack with a header row that has its own opacity, blend mode, bypass and name. A saved chain can be added as one rack with Add as a rack. Undo the rack, keep the effects takes the group apart again.
- Clip lists: select clips in the Library, right click, Clip list. As one clip that plays them in turn makes a sequence; every clip plays for its beats (0 plays a video once to its end). As one clip with all of them on top of each other makes a stack, where every clip has its own opacity and blend mode. The list is a clip in the Library; right click it and pick Edit the clip list... to change it.
- Clip window, Loop crossfade: up to 10 seconds of the end of a looping video blend into its start, so the loop does not jump. It works for videos that play forward.
- 24 clips: 23 generators such as Clock, Countdown, BPM Counter, Game Of Life, Reaction Diffusion and Plexus, and Swarm.
- Text clips have the animations Ticker, Neon and Fly through, and live values in the text: `{time}`, `{seconds}`, `{date}`, `{bpm}`, `{beat}`, `{bar}`, `{timecode}` and `{countdown 22:00}`. `{subtitle name.srt}` shows the line of a subtitle file from the subtitles folder in the data folder, at the clip time or at the timecode. `{web URL}` shows the text of a web address URL and `{web URL key}` one value of its JSON answer; it is read again every 30 seconds.
- Transitions can last up to 60 seconds.

## Grid, cells and columns {#new-131-grid}

- Cell menu: Lock this cell (a locked cell cannot be cleared, replaced or moved, it still plays), a note that shows when the mouse rests on the cell, 17 label colours, Skip the effects of the layer, and Save this cell.
- Column menu: a note, Planned time (for example 21:30), Save this column, Load a saved column and Build a column from the selected cells. Saved cells and columns are files in the data folder (saved_cells and saved_columns) and can be loaded into any show.
- Timeline, Show schedule...: the clock, how early or late the last column started and a countdown to the next planned column with Start it now.
- Cue points, right click, Pause here: the clip stops there when it plays forward and waits for Continue in the Clip window or the control Layer / Continue after a pause mark.
- Layer strip, Keep when switching decks: the layer stays with its clips and effects when the deck changes, for a logo or a camera.
- Ctrl and the mouse wheel zoom the grid. Find a clip in all decks searches every deck.
- Library: Recent shows the clips played last, Play on hover shows a clip running in its tooltip, Put in a row fills empty cells, As a slideshow puts pictures in a row that go on after a number of beats and fade into each other. Watch the folders brings new files in by themselves. Presets can be sorted newest first.

## Modulation and control {#new-131-control}

- LFO shapes Ramp down, Short pulse, Bounce, Exponential rise, Ease in and out, and Steps with an editor for 4, 8 or 16 steps.
- A modulation slot has a Delay, a part of the LFO cycle; Spread over the layers gives every layer an even delay so a wave runs across them.
- Audio sources Pitch and Note follow the pitch of the music in the audio input.
- MIDI mappings and keyboard shortcuts can sit on one of 8 pages. The controls MIDI page and Key page switch pages; mappings on All pages always work.
- A MIDI mapping has a Curve from 0.2 to 5 that makes the knob finer at the bottom or at the top.
- Gamepads and joysticks become MIDI messages on channel 16 (MIDI, OSC and DMX controls, Gamepad).
- Twitch chat (MIDI, OSC and DMX controls, Twitch chat): messages that start with a command you set trigger an action, with a waiting time between two uses. NyrexVJ reads the chat without logging in and sends nothing.
- OSCQuery on port 9012 shows every control to apps such as TouchOSC, Chataigne or Vezér. OSC can send the live values of every layer (`/nyrex/out/layer/N/live`), and OSC text values such as 5s, 1200ms, 40% and on work for every control.
- Event automation has the action Call a web address (a GET request).
- Timeline, Shared playhead...: pick a lead layer. Every other layer follows the playhead of the clip on it, so moving, pausing or looping the lead moves the whole show. Moving the playhead works when the lead clip is a video.
- Settings, Audio: up to 8 audio inputs instead of 4. Each one has its own Bass, Mid, High, Kick and Level as audio sources.
- The person signals Body left, Body right and Body top give the X and Y position of the edges of the person mask.
- Layers and columns can have Any colour from a colour picker, besides the fixed label colours.
- Show packages can take your MIDI, OSC and DMX mappings and keyboard shortcuts along (Pack my controls) and use them on another computer (Also replace my controls).

## Outputs {#new-131-outputs}

- Up to 16 slices per output and 64 pixel mapping fixtures.
- Freeze holds the picture of one output while you change things; Brightness limit keeps every colour channel of an output below a value.
- Turn left and Turn right turn the picture of a slice by 90 degrees for a screen on its side.
- SVG files can be masks.
- sACN can leave from its own network card, also for multicast, so Art-Net and sACN can run on two separate networks.
- Route clips in cells, slices that show a layer, and Spout, NDI and recording senders follow their layer when layers are inserted, removed or moved.
- Slice groups: in the slice list of an output, make a group with the selected slice, switch the whole group on and off, give every slice in it the colour settings of one slice, and let a Slice Transform effect move a group.
- Warp, Bezier handles: click a warp point or a corner and drag its blue handles to bend the lines through it.
- Edge blending, Soft edge: fades the picture towards the outline of a slice of any shape, also polygons and circles.
- 3D mapping, Dome: a fulldome picture (a round domemaster with the zenith in the middle) is laid on a half sphere. Set the centre, radius, coverage, tilt and spin, and give every projector its place; each output shows its part of the dome.
- Settings, Output, Virtual webcam (Linux): the output shows up as a webcam in other programs through the v4l2loopback module. On Windows and macOS use the OBS Virtual Camera with Spout, Syphon or NDI.
- Camera clips list the screens and, on Windows, open windows, so a screen or a window can be a source.

## Windows for the show {#new-131-windows}

- In the Timeline menu: Timecode, Level meter, Undo steps, Pre-show check, Scopes (histogram, vectorscope and waveform of the output or one layer), Multiview, Show schedule, Find an action (Ctrl+Shift+P), Lock the interface with a PIN and Export a show overview (HTML and CSV in the exports folder).
- Make a QR code...: type a link or a text; the code is saved as a picture in the media folder and shows up as a clip.
- Draw on the output...: draw with the left mouse button on top of the output, with colour, line width, Fade out (0 keeps every line), Undo line and Clear. The drawing is part of the output, the recording, Spout and NDI while the window is open.
- Settings, Start again by itself after a crash: NyrexVJ starts again after the waiting time and loads the last autosave. After 5 crashes in a row it stops trying.
- The window that asks before quitting is bigger.
- Settings, Performance, Proxy copies: Make proxy copies of all videos writes small HAP copies at the width you choose. With Play the proxy copies on, the copies play instead of the originals, for preparing a show on a slow laptop. Switch it off on the show computer.
- Settings, Sync, as a follower: Missing media from the master lists the files the show needs that this computer lacks, and Get the missing media copies them from the master over its web API into the media folder and links them. On the master the web API must be on and open to the network.

## What is not in 0.131 {#new-131-limits}

- The Twitch chat was tried with a local test server only, and the gamepad input without a real gamepad. The restart after a crash was tried on Linux only.
- The virtual webcam is for Linux only and was tried by writing to a file, not with a real v4l2loopback device. Screen capture and the window list were not tried on Windows or macOS. Proxy copies were checked with the queue and the file names, not with a long real conversion.
- Body left, right and top come from the person mask; there is no hand or pose tracking.
- Bezier handles bend the warp grid; there are no extra warp points between the grid points, and polygon slices have no warp.
- Laser output, OMT, Stream Deck and several sound channels per layer are not built. Pause marks in the cue list and notes on cue points are not built either.
- Beat Stutter repeats single frames; it does not repeat a stretch of the video.
- The Library hover preview has no automatic test yet.

# New in 0.132 {#new-132}

This chapter lists what came with 0.132: a laser output, OMT, the Stream Deck without the Elgato software and more sound outputs.

## Laser output {#new-132-laser}

- Timeline, Laser output... opens the laser window. It turns the output picture or a shape into laser lines and sends them to an Ether Dream (found on the network, or typed as an address) or a Helios DAC on USB.
- Output picture traces the outlines of everything brighter than the Threshold, in the colours of the picture or in one colour. Shape draws a circle, square, triangle, star, line, Lissajous figure or spiral that moves with Speed.
- Area and safety sets the size, position, rotation, mirroring and a Brightness limit. Blackout turns the laser dark. Scanning sets the points per second, the frames per second, blank and dwell points and the largest step between two points.
- The laser runs only after Arm the laser and never after a start of NyrexVJ. Stop the laser darkens it again. The Preview shows the points the DAC gets.
- Save 10 seconds as ILDA writes the frames of the next 10 seconds as an ILDA file (format 5) into the exports folder, for other laser software.
- A Helios needs libusb, which NyrexVJ does not ship: on Windows put libusb-1.0.dll next to NyrexVJ and give the Helios the WinUSB driver, for example with Zadig; on Linux and macOS install libusb from the package manager. The Helios list in the laser window says when libusb is missing.

Lasers can hurt eyes. Keep the beams above the audience unless the projector and the show are approved for audience scanning, and use the points per second your scanners are made for.

## OMT {#new-132-omt}

- Settings, Output, OMT, Send via OMT sends the main picture over Open Media Transport, an open way to send video over the network like NDI.
- Every output tab has Send this output as OMT with a name and a quality. The picture is read back only while a receiver is connected.
- A network stream input can receive OMT: pick a source under OMT source, or type omt://host:port as the address.
- OMT needs libomt and libvmx from the OMT release page. Put them next to NyrexVJ or into the omt folder of the data folder and press Look again.

## Stream Deck {#new-132-streamdeck}

- Settings, Control, Stream Deck: NyrexVJ talks to the Stream Deck itself. Close the Elgato software first, because only one program can use it at a time.
- Clip grid shows the clips of the grid with their pictures. Each row is a layer, Bottom row is layer sets the lowest one, and a green frame marks what plays. On a Stream Deck with five or more columns the right column pages back and forward, and the keys between clear their layer.
- Own buttons gives every key a name and a control address, the same addresses as OSC without the leading slash, for example layer/1/clear.
- The four dials of the Stream Deck + turn a control and press another. In Clip grid the first dial pages when it has no control.
- Known models: Stream Deck MK.2, Original V2, XL, Mini, Neo and +. On Linux the Stream Deck needs a udev rule that gives your user access to vendor 0fd9.

## More sound outputs {#new-132-sound}

- Clip sound, More sound outputs: up to four more sound outputs, each with a device, a pair of channels, a level and Mute.
- Each layer chooses with Heard on whether it plays on the main output or on Output 2 to 5. A layer on an output without a device plays on the main output.
- Main output channels lets the main output play on any pair of channels of a device with many channels, for example Dante Virtual Soundcard.

## What is not in 0.132 {#new-132-limits}

- The laser output was tested with a simulated Ether Dream and with the bytes of the Helios protocol, not with a real DAC or laser.
- OMT was tested with a stand-in library, not with the real libomt or another OMT program.
- The Stream Deck was tested with a simulated device, not with a real Stream Deck. The macOS support for it was built but never run on a Mac.
- More sound outputs were tested with simulated outputs; Dante and sound cards with many channels were not tried. Audio plugins on a layer run only for layers on the main output.

# New in 0.133 {#new-133}

This chapter lists what came with 0.133: a new look and more tools for the timeline, a bigger node editor, a Clip Creator that works more like a small 3D program, more keyboard shortcuts and a row of smaller additions.

## The timeline {#new-133-timeline}

- The timeline window has three parts: the Library on the left, the tracks in the middle and the Inspector on the right. Library and Inspector in the toolbar show or hide them, and the lines between the parts can be dragged.
- The Library has the tabs Clips, Sound, Effects and Columns. Drag an item onto a track, or double-click it to put it at the playhead. When there is no fitting track yet, one is made. A clip or sound block takes the length of the file.
- Add track can also make a Sound track. A sound block plays the sound of a clip from the Library and shows its waveform.
- Every block shows what it holds: clip blocks show their picture, sound blocks the waveform, effect blocks their fade and column blocks the column number. Drag the small handles at the top corners of a block to set Fade in and Fade out.
- Click a block to select it, Shift or Ctrl and click to add more, or drag a frame over an empty place. Selected blocks move together, also to another track of the same kind.
- When the playhead starts inside a block, the clip starts at the matching place instead of at its beginning.
- Show length in the toolbar sets how long the show is, with quick buttons for 10 minutes, 30 minutes, 1 hour and 2 hours and Fit to the blocks. The area after the end is shaded.
- The mouse wheel scrolls the time, Shift and the wheel (or the wheel over the track names) scrolls the tracks, Ctrl and the wheel zooms. A right drag moves the view, a right click opens the menus.
- The Inspector shows the selected block, keyframe, cue or track with all its values, and the keys of the timeline when nothing is selected.

| Key | What happens |
| --- | --- |
| Ctrl+K | Splits the selected blocks at the playhead |
| Ctrl+A | Selects all blocks |
| Ctrl+C, Ctrl+X, Ctrl+V | Copy, cut and paste blocks at the playhead |
| Ctrl+D | Duplicates the selected blocks after themselves |
| Delete | Deletes the selection |
| Comma, Period | Nudges the selected blocks by a step |
| Left, Right | Moves the playhead 1 second back or forward |
| Shift+Left, Shift+Right | Moves the playhead 10 seconds back or forward |
| End | Goes to the end of the show |
| Up, Down | Jumps the playhead to the previous or next start or end of a block |
| Escape | Clears the selection |
| M | Puts a cue at the playhead |
| N | Snap on or off |
| Equal, Minus, F | Zoom in, zoom out, fit everything |

## The node editor {#new-133-nodes}

- Connections show which way the picture flows: a dot where they leave, an arrow where they arrive and a small chevron in the middle. While a graph runs, dots travel along the lines that reach the output. Flow in the toolbar turns the moving dots off.
- Double-click a line to put a new node into it. Drag a node with Alt to copy it with all its values.
- New nodes: Camera Picture, Video Picture (a video clip of the Library), Text Picture, MIDI Controller, OSC Value, Quantize, Distance, Normalize, Dot Product, Factorial, Replace Broken Values, the Logic nodes Gate, Beat Trigger, Beat Counter, Beat Toggle, And, Or and Not, the shapes Heart, Moon, Parallelogram and Vesica, and Colour Harmony.
- MIDI Controller reads a controller (CC 0 to 127) of the MIDI input, OSC Value reads /nyrexvj/node/1 to /nyrexvj/node/16.
- A node can be bypassed (Alt+B): its input goes straight through and a stripe marks it. Rename... gives a node its own name (Alt+R).
- Find (Ctrl+F) looks for a node by name, Costs opens a sortable list of what every node costs, Select unused (Ctrl+Shift+A) marks everything that does not reach the output.
- Ctrl+M puts a comment frame around the selection, Ctrl+P packs two numbers into a vector or three into a colour, Ctrl+L arranges the selected nodes, Ctrl+K removes the links of the selection, I puts a node into the line under the pointer, F frames the selection or, with nothing selected, the whole graph.
- Every effect control can be a slider, a switch or a trigger button, with a unit (percent, pixels, degrees, seconds), a range that the slider shows and a group. Open Look and range under a control with a label.
- About this effect holds the author, credits and a licence, and an option that asks others to check with you before they change and share the effect. It also lists the files the effect needs, and Copy the files next to the effect copies pictures and LUTs into a folder next to the effect file.

## The Clip Creator {#new-133-creator}

- The axis cross in the corner of the view sits below the three buttons now. Click an axis to look along it.
- Add, Mesh has seven more shapes: Icosphere, Capsule, Pyramid, Prism, Disc, Ring and Tube. The Primitive node of the geometry graph has them too.
- View has Wireframe, Snap steps (0.05 to 1 for moving and scaling, 5 to 90 degrees for turning), Front, Side, Top, Through the scene camera and Frame the selection.
- Object has Put on the floor, Move to the middle, Mirrored copy on X, Row of copies... (a number of copies with a step between them) and Show only the selection.
- The Material panel has Preset with Matte, Plastic, Rubber, Metal, Chrome, Gold, Glass and Neon.

| Key | What happens |
| --- | --- |
| Period | Frames the selection |
| Alt+1, Alt+3, Alt+7 | Front, side and top view |
| Alt+0 | Through the scene camera |
| Shift+Z | Wireframe |
| Shift+G | Grid |
| Ctrl+Shift+S | Snap |
| Ctrl+M | Mirrored copy on X |
| Shift+F | Put on the floor |
| Shift+C | Move to the middle |
| Alt+D | Row of copies |
| Slash | Show only the selection, again shows everything |
| Shift+Alt+1, Shift+Alt+2 | Add a cube, add a sphere |
| Shift+Alt+L | Add a light |

## More shortcuts {#new-133-keys}

| Key | What happens |
| --- | --- |
| F7 | Opens or closes the node editor |
| F8 | Opens or closes the output windows |
| F9 | Multiview |
| Ctrl+Shift+M | Mutes the clip sound or turns it on again |

All of them can be changed in Settings, Shortcuts.

## Official plugins {#new-133-plugins}

There are eight official plugins now. New are Heat Map (colours the picture like a thermal camera), Light Leaks (soft light from the edges that can flare up on the beat), Light Sweep (a band of light that sweeps over the picture in time), Euclid Rhythms (Euclid patterns, a chance gate and ratchet rolls as modulation sources) and Bar Counter (bar, beat, phrase and tempo in big digits). Install them under Settings, Plugins, Official plugins. The website has a Plugins page with all of them.

## Smaller additions {#new-133-more}

- The effects Levels (black point, white point, gamma, output range, also per channel) and Exposure.
- Clip sound, Sample rate: the sound card can run at 48 or 44.1 kHz.
- The delay of an output shows how many milliseconds it is.
- MIDI notes show their name, and Settings, Control has Note names to call middle C C3 or C4.
- Cameras and capture cards have Deinterlace, Color matrix and Color range.
- The first channel of a pixel map fixture is also shown as DIP switches.
- Crossfader is a modulation source, and Clip transition is an animation source that follows a running transition.
- Effects have Random values and Default values buttons.
- The blend menus show the common modes first and the rest under More blend modes.
- Recording has Snapshot folder.
- The Batch converter saves presets, can convert a video once more with another preset from its right-click menu, names the files with {name}, {preset} and {size}, saves next to the video, into a folder or into a subfolder named after the preset, and turns a folder of numbered pictures into a video.
- Undo and Redo say what they changed and select the layer and column.

## What is not in 0.133 {#new-133-limits}

- A slice cannot ignore the bypass, solo and opacity of its layer yet.
- The node editor has no nodes that remember a value from frame to frame (Smooth, Sample and hold, Accumulate), no MIDI or OSC output nodes, no text nodes and no slice nodes. Pin values are not shown while hovering.
- Pioneer Pro DJ Link still gives only beats and tempo, StageLinq still only lists devices, and capture and playback cards are not supported. These need the real devices to be built and tested.
- The timeline waveform, the 44.1 kHz output, deinterlacing and the colour settings of capture cards were tested without real sound cards, real audio files from users or interlaced capture cards.

# New in 0.135 {#new-135}

This chapter lists what came with 0.135: 3D objects can be made of glass that bends and splits the picture of the layers below them, and they can use a material shader that you write yourself.

## Glass over a video {#new-135-glass}

1. Put a video clip on layer 1.
2. Put the 3D scene Glass Prism Mesh from the Library on layer 2 and leave its blend mode on Normal.
3. Play both. The prism and the ball show the video bent and split into colours, and around them the video stays as it is.
4. Open the Clip window of the scene. Under Glass, Glass refraction and Glass dispersion make every glass of the scene bend and split more or less (0 to 2, 1 leaves the glass as it was made). MIDI, OSC, DMX and the timeline can move both.
5. To make your own, open the scene in the Clip Creator, select an object, set Material type to Glass refraction and choose a Glass preset: Clear Glass, Crystal Prism, Rainbow Dispersion or Frosted Glass.
6. Turn on Make the background transparent if the Clip Creator offers it. With a coloured background the glass shows only its own scene.

> Tip: In the Clip Creator there is nothing below the scene, so the glass shows a test pattern there. The video appears behind the glass once the scene plays on a layer above it.

## The glass values {#new-135-values}

| Value | What it does |
| --- | --- |
| Index of refraction | How strongly the glass bends the picture: 1.0 is air, 1.5 window glass, 2.4 diamond. |
| Refraction strength | How far the picture behind moves. 0 shows it straight through. |
| Dispersion | Splits red, green and blue like a prism. |
| Edge reflection | How much of the sky the glass reflects where you look at it flat. |
| Tint and Transmission | The colour of the glass and how much light gets through. |
| Frost | Blurs the picture behind like frosted glass. |

Under Audio, an object has the targets Glass refraction, Glass dispersion, Edge reflection and Tint strength, so the bass can split the colours or the beat can push the refraction.

## Your own material shader {#new-135-shader}

- Set Material type to Custom GLSL and choose a Shader file. Material shaders are .glsl files in the shaders folder whose first line is // nyrexvj-material 1.
- New shader from the glass copies the built-in glass into a new file and opens it in the Shader editor. The Shader editor also has the templates 3D material: glass and 3D material: rim glow.
- The sliders and colours of the shader appear under the material. Shader value A and B under Audio move the first two of them.
- When a shader has a mistake, the Clip Creator shows the line and the message, and the object keeps the last version that worked, or the standard material. The show does not stop. Reload reads the file again.
- How to write one is in SHADERS.md on GitHub, under 3D material shaders.

## Models, presets and music {#new-135-more}

- A 3D model keeps its own materials (Original glTF material) until you choose another type. Material slot puts the new material on all slots or on one slot only, and only on this copy of the model.
- Add, Glass prism model (example .glb) writes a small glass prism into the models folder and adds it to the scene.
- Save as preset keeps the material type, the glass values and the shader with its values under a name. Saved presets puts one on the selected object.
- Since 0.136 the Browser lists the same presets under Presets, 3D material presets, next to the four glass presets. A click puts one on the objects selected in the open Clip Creator, Undo takes it back.

## What the glass cannot do {#new-135-limits}

- The glass bends a picture of the screen, not the 3D world. It sees the layers below its layer, and in a group or on a bus only the layers there.
- Objects of other layers in the same shared 3D world, other glass objects and see-through objects behind the glass are not seen through it.
- On a moved, scaled or cropped layer the picture behind is a little out of place, and other blend modes than Normal mix the video in twice.
- Light that bends off the screen takes the colour at the edge, and the back of the glass is not traced.
- The glass was only tried on a computer without a graphics card, not on Windows, macOS or a real graphics card.

# The clip grid {#clip-grid}

The clip grid is where you play: four layers by eight columns of cells at first, up to sixteen layers by thirty-two columns, each cell holding a clip, with a strip of controls for every layer at the left and the transport bar below. This chapter covers the cells, how to fill and select them, the layer strip, and starting on the beat.

## Cells, rows and columns {#cells}

Every deck has a grid of 4 layers by 8 columns at first; a show can grow to 16 layers by 32 columns. A cell holds one clip. A click on a cell plays its clip on its layer, and the layer keeps playing it until you play another cell of the same layer or stop the layer. Layer 1 is the bottom layer and Layer 4 the top one, so higher layers are drawn over lower ones.

A column is a set of cells, one per layer. A click on the column header, or the key `1` to `8`, plays every cell of that column at once. That is how you switch a whole look with one key: build looks as columns. A cell with Ignore column trigger set in the Clip window stays out of this, see [Follow actions and transport](#clip-window/clip-transport). The top row of the grid, with the column headers, and the strip at the left stay in view when you scroll a grid that is larger than its window.

The cell you click is the selected cell. A small triangle in its top left corner shows it, and the Clip window works on it. The grid shows the layers from the top layer (4) down to the bottom layer (1), like a stack.

![The clip grid with four layers and eight columns](clip-grid.webp)

## Filling the grid {#filling}

- Drag a clip from the Library onto a cell, or onto a column header to put it into the selected layer of that column.
- Select a cell and click a clip in the Library. The clip goes into the selected cell and plays.
- Right click a cell and choose Assign clip to pick a clip from a list of all clips.
- Drag a cell onto another cell to copy the clip. Only the clip is copied: the target cell starts with default playback, transport and clip transform settings.
- Hold Shift while you drag a cell onto another cell to move it with its settings. The drag label says Move with its settings.
- Right click a cell and choose Copy cell and then Paste cell in another cell. The keys are `Ctrl+C` and `Ctrl+V` at first.
- Right click a cell and choose Clear cell to empty it.

An empty cell shows a hint when you hover it. Put a different clip into a cell and its settings go back to their defaults, because they belong to the cell. [Copy, paste and change the order](#presets/clipboard) explains what a copied cell carries, and [Undo and redo](#presets/undo) how to take a change back.

## What a cell shows {#cell-look}

A cell shows a small picture of its clip with the name at the bottom. If the preset gave the cell its own label, that label is shown instead. The picture is a small thumbnail of the clip (160 x 90 pixels). A few other marks:

- A cell that is playing has a frame in the accent colour and shows the live picture of its layer, as long as the layer renders a clip. The thumbnail is shown dimmed if it does not.
- The cell under the pointer has a light frame, and a cell in the selection has a blue frame and a blue tint.
- A red band **File missing** across the top says the clip has no file at the moment, see [Missing files and the media manager](#library/library-media).
- An empty cell is a dark box.

Hover a cell for a moment to see a tooltip with the mouse actions: click to play, Ctrl+click to preview, Shift+click for a range, Ctrl+Shift+click to add one cell, drag to copy, Shift+drag to move, right click for more.

## Playing and previewing {#playing}

A normal click plays the cell. Ctrl+click only shows it in the Preview window, and Preview without playing in the cell menu does the same. Use this to look at the next clip before the audience does, then press Play now. Both select the cell, so the Clip window shows it.

How the click behaves depends on the Trigger mode of the clip. With Normal the clip starts at every click, with Toggle the next click stops it, and with Piano it plays only while you hold the mouse button. The Start mode decides whether it restarts or goes on. These are set in the Clip window, see [Follow actions and transport](#clip-window/clip-transport). If the launch grid is on, a click waits for the beat, see [Starting on the beat](#clip-grid/quantize).

## Selecting and changing many cells {#cell-selection}

Shift+click on a cell selects the rectangle from the cell you clicked before to this one. Ctrl+Shift+click adds or removes a single cell. A normal click or Ctrl+click goes back to one cell. Selected cells have a blue frame, and a bar below the grid offers what you can do with them.

The bar shows how many cells are selected, for example 4 cells selected, and three buttons: **Move or copy...**, **Shared settings...** and **Clear selection**.

**Move or copy.** The button opens a small window. Choose the layer and the column for the top left cell of the selection with the two sliders Top left cell: layer and Top left cell: column, then choose Move cells or Copy and press Apply. The clips go with their loop, speed, transport settings and clip transform. If the cells do not fit into the grid, nothing changes and the window says why. It also says how many clips are placed, how many clips in the target cells are replaced and whether a playing clip stops. After it is done, a message says how many clips were moved or copied. The whole move is one undo step.

**Settings for all selected clips.** The button Shared settings... opens a window with these settings: Loop mode, Clip speed, Clip length in beats, Trigger mode, Start mode, Quantize and Ignore column trigger. Tick a setting, set the value and press Apply. Only the ticked settings change and empty cells are skipped. If the cells have different values, the window says Different values. One undo step takes the change back.

Follow actions store a column of their layer. A move does not change those numbers, so check them after you move cells that have a follow action.

## Colours for cells {#cell-colors}

You can give a cell a colour to sort your clips by mood, song part or DJ. Right click a cell, open Color and pick one of eight colours, or No color to take it away. The cell then shows a coloured stripe. The colour does not change the picture.

- With several cells selected, the colour goes to all of them, and the menu says so.
- Same color for the whole layer and Same color for the whole column colour a whole row or column in one go.
- The colours are Red, Orange, Yellow, Green, Cyan, Blue, Purple and Pink. They are saved with the composition and the deck and are copied and pasted with the cell.
- Putting another clip into a cell or clearing it takes the colour away.

## The layer strip next to the grid {#layer-row}

Left of the clip grid there is a narrow strip with the controls of every layer, about 144 points wide at first (larger with the interface size). Each layer has one block in the same row as the layer in the grid. There is no picture of the layer in it, because the grid already shows what plays.

A block is made of these parts:

- Three vertical faders at the right of the block. The coloured letter is the handle of the fader and moves with the value: **M** (grey) moves audio and video together: it multiplies the opacity of the layer and the level of its sound, and 1.0 changes nothing. **A** (pink) is the level of the sound of the layer, from silent to +12 dB, the same level as in the Audio window. **V** (green) is the opacity of the layer. Double-click a fader to reset it. Under the three faders there are two buttons, **A** and **B**: they put the layer on crossfader bus A or bus B. Click the lit one again to go back to Neutral. A Neutral layer ignores the crossfader.
- Left of the faders: the tag **L1** to **L4** with the blend mode of the layer next to it, then the buttons **X** (stops the clip of the layer), **B** (bypass, hides the layer and keeps its clip) and **S** (solo, shows only the soloed layers). Click the tag to select the layer, the Layer window then works on it, and the tag turns mint.
- **<** and **>** in the bottom row: the previous and the next clip of the layer in its row of the grid. When no clip plays on the layer, **>** starts the first clip and **<** the last one. Empty cells are skipped, and at the end of the row the step wraps around to the other end. The two buttons light up while the Auto Pilot of the layer goes backwards or forwards.

A thin coloured edge at the left of the block shows the state: the layer plays, it is bypassed, or it is soloed. Hover the tag to see the blend mode, the bus, the Auto Pilot and the transition. **Right click** on the block, on the tag, on a button or on a fader opens the menu of the layer:

- **Stop clip**, **Previous clip** and **Next clip**.
- **Crossfader bus** (Neutral, A, B).
- **Auto Pilot** (Off, Next, Previous, Random, Shuffle, every clip once). It is the Layer autopilot of the Clip window, see [Follow actions and transport](#clip-window/clip-transport).
- **Transition**: Off, or one of the transition types (the same list as the deck transitions), and a slider for the length from 0 to 10 seconds. Choosing a type with the length at 0 sets 1 second. At 0 the clip changes at once, as before. With a length above 0 the old picture of the layer fades into the new one with the chosen type. While it fades the layer keeps two extra pictures, and it releases them after it has been idle for 300 frames. A deck switch keeps its own transition, see [Decks and transitions](#decks).
- **MIDI learn** for the three faders, stop, bypass, solo, previous and next clip, the two buses, the three Auto Pilot kinds and the transition length. The next control change or note you move is assigned.
- **Reset fader and transition** puts M, A and V and the transition back.
- Below that the usual Layer menu of the grid.

### The composition block {#composition-strip}

The block above the layers is tagged **Comp** and holds the controls of the whole composition: the faders **M**, **A** and **V** with their letters as handles, a slider for the **crossfader** between bus A and bus B, the buttons **A** and **B** under the faders (the crossfader fully to bus A or to bus B), the button **-** (crossfader to the center), the button **X** (stops all clips), the button **B** (bypass all: blacks out the output and keeps every clip running) and the button **T** (the transition settings between decks: type, beat sync, beats or seconds). M scales the opacity of every layer and the level of all sound, A is the master level of the sound and V the master level of the picture. Right click on the tag or a button opens a menu with Stop all clips, Bypass all, Crossfader, Transition, MIDI learn and Reset faders.

### Size, width and saving {#layer-strip-settings}

The head of the strip shows the name of the working deck, a small button that makes the strip narrow (only the tag, X, B, S and a thin opacity bar remain, 58 pixels) and a button with three dots. Its menu has Narrow strip, Show composition row, the width (100 to 240 pixels), the size (80 to 125 percent) and Reset layer strip. The strip settings belong to the workspace: they are saved with the layout and come back with it, and a workspace from before the strip existed loads with the default strip. The faders, the bus, the Auto Pilot and the transition are part of the composition: they are saved in presets, decks and shows, and a file from before loads with M at 1.0 and no layer transition.

Every control has an id, so MIDI, OSC, the web interface, the REST API, the timeline and the event graph reach it: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random`, `layer/N/transition-time`, `master/mix`, `master/level`, `sound/master/level`, `master/stop` and the crossfader targets of [Buses, groups and the crossfader](#layers/crossfader-mixer).

> Tip: Right click a slider to put it back to its default value. This works for most sliders in the program. The minus and plus fields left of the bar move the value by one percent of the range (whole numbers by one) and repeat while you hold them; to type a value, double-click the number or the bar, or hold `Ctrl` and click the bar; `Enter` confirms and `Esc` cancels. Fields that you drag with the mouse take a typed number when you click them without moving.

## Lock, fader start and the first clip {#layer-lock}

Three switches in the right click menu of a layer change how the layer starts and stops clips. Each one shows a small mark at the layer in the strip, and its tooltip says what it does.

- **Lock content.** While it is on, the layer keeps the clip that plays: no other clip starts on it, not from a click, a column, a key, MIDI, OSC, the web interface or a follow action, and the clip cannot be stopped. Clear cell is greyed out for the cell that plays. Opacity, effects and everything else still work. Use it for a logo or a background that must stay during the whole show.
- **Fader start.** Each time the fader of the layer comes up from zero, the clip starts again from the beginning. Pull the fader down, pick the moment, push it up, and the clip runs from its first frame.
- **Start the first clip on load.** When a composition or a deck is loaded, the layer starts the clip in its first filled cell by itself. Without it, a loaded composition starts with every layer empty, as before.

All three are saved with the composition and are off at first. A composition with none of them on is saved as before.

## Bigger grids {#grid-size}

A show starts with 4 layers and 8 columns and can grow to 16 layers and 32 columns. The + after the last column button adds a column, + Layer above the top layer adds a layer. The right-click menu of a column button inserts a column before or after it, duplicates it, moves it left or right or removes it; the menu of a layer name does the same with layers (insert above or below, duplicate, move, remove). Every deck of the show changes with it, and so do the sound strips, the knobs and the animations that point at a layer, so Layer 2 is always the second layer from the bottom. Only the layers and columns that are used are written into the file, so a show with 4 by 8 stays as small as before and opens in older versions. A Resolume composition with up to 16 layers and 32 columns comes in whole.

The deck tabs have a menu too: Colour gives the tab a colour stripe, Insert an empty deck here makes room, Move left and Move right change the order, and Take a deck from a saved show copies one deck out of another show file into this one.

## Layer groups {#groups-four}

There are eight layer groups. Each group in the Layer window has Bypass, Solo (only soloed groups are shown), Eject (stops the clips of every layer in the group), Speed (multiplies the speed of every layer in the group, 0.1 to 4 times) and a row Play column that starts one column only on the layers of this group. A group can also run its own column autopilot, see [The column autopilot](#show-tools/column-pilot).

## Starting on the beat {#quantize}

The Quantize menu in the Trigger window (section Clip start) decides when a launch happens. Off starts everything at once, as before. Beat, Bar, 2 bars and 4 bars hold a launch back until the next beat, bar, two bars or four bars of the beat clock, so a clip or a whole column comes in exactly on the grid, even if you press a little early or late.

It applies to every way of starting something: a click on a cell or a column header, the keys `1` to `8`, a deck button, MIDI, OSC, the web interface, cues and the timeline. Play now in the Preview window, putting a clip into a cell from the Library, and starting from the command line stay immediate, because there you asked for the clip right now. A small counter next to the menu shows how many launches are waiting. If you start the same layer, the same column or a deck twice before the beat, only the last one counts. A follow action or the layer autopilot that starts the next clip waits for the grid as well, and starting a layer by hand or clearing it cancels a start that is waiting.

The grid of the Trigger window is the grid for columns and decks. A single clip can have a grid of its own: the setting Quantize in the Clip window offers Deck setting, Off, Beat, Bar, 2 bars and 4 bars. Deck setting uses the grid of the Trigger window. With another choice that clip waits for its own grid, so one clip can start on the beat while the rest starts at once, or the other way round.

If the beat clock is lost, or the show is paused, nothing waits for a beat that will not come: launches start at once, and the clock locks again by itself when the beat returns. At most 32 launches can wait, and a 33rd starts at once. A launch never waits longer than 30 seconds. The setting is saved with your other settings.

> Tip: Use Bar while you play with a controller and Off while you rehearse. Switch it with the mouse at any time, no restart is needed.

# Decks and transitions {#decks}

A deck is a complete set of clips, layers and effects, and you have 16 of them. This chapter shows how to switch between them, how the transition between two decks works, and the transport bar and the Trigger window where you set it up.

## Sixteen decks {#sixteen}

The deck bar switches decks. It is the first row of the transport bar, which sits right below the clip grid. Each deck is a complete set: all layers and columns of the show, effects, colours. A new deck takes over with a transition instead of a cut.

- **Tabs.** In the standard look every deck that is in use is a tab with its name. The deck you are on is lit in the accent colour, and a deck that is fading out stays in a dim accent colour until the transition ends. Empty decks have no tab. The button **+** at the end of the tabs starts the next free deck.
- **Picker.** When the tabs do not fit the width, they fold into one button, Deck and the number. It opens a picker with all 16 decks in two rows of eight. Empty decks are dim there and start blank when you click them.
- **High contrast.** With the high contrast look the bar shows 16 numbered buttons and the label Decks instead of the tabs, and folds into the picker when the window is narrow.
- **Previous and next.** The buttons **<** and **>** go to the previous and next used deck. A hover over a deck shows its name and tells you that a click switches with a smooth transition.

A deck holds the layers with their columns of clips and all the settings of the layers, the eight layer groups and the master (level, grade, audio reactions, effects and transform). The tempo and the beat grid, the transition settings, the crossfader, the macros and LFOs, the resolution and the sound mixer are not part of a deck, they are the same in every deck.

## Switching decks {#deck-switch}

A deck switch is a launch like any other. With a Quantize grid on in the Trigger window, a click on a deck waits for the next beat or bar, and a small counter shows that a launch is waiting. Decks and columns always use that one grid, there is no setting per deck. See [Starting on the beat](#clip-grid/quantize).

When the switch happens, the old deck goes on playing during the transition and the new deck fades in over it. The layers of the new deck start their clocks again at zero, the layer autopilot starts over, and feedback effects of the new deck start with a clean picture. A transition shorter than 0.05 seconds is a cut.

Keys: `Page Up` and `Page Down` go to the previous and next used deck, `Ctrl+1` to `Ctrl+8` jump to decks 1 to 8 and `Ctrl+Shift+1` to `Ctrl+Shift+8` to decks 9 to 16. MIDI, OSC and the other controls can switch decks as well.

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
| Shift RGB | The red, green and blue parts drift apart and come together again in the new picture |
| To White | The old picture fades to white, then the new one comes out of the white |

Choose the transition and its length in the Trigger window. Set the length in seconds (0 to 10), or tick Beat sync to count in beats (1 to 32) so the change follows the tempo. At first the transition is Fade and the length is 1.5 seconds, or 4 beats with Beat sync. At 128 BPM, 4 beats are 1.875 seconds. The transport bar has the same Transition list, and Beat sync, when it is wide enough. If you switch again in the middle of a transition, NyrexVJ freezes the picture you see and fades from there, so there is never a jump.

The transition settings are saved with the project and are the same for every deck. A single layer can also fade from one clip to the next on its own, see [The layer transition](#layers/layer-transition).

## Your own transitions {#custom-transitions}

A shader file with the line `#pragma nyrexvj transition` is a transition of your own, and so is an ISF file with the inputs `startImage` and `endImage`. Put it into the shaders folder (see [Your own shaders](#shaders)) and it shows up in the transition list, in the transport bar and in the Trigger window, under Your transitions. Choose it like a built-in one. The 15 built-in transitions stay exactly as they were.

A transition can also be built from nodes without code, see [Transitions from nodes](#nodes/nodes-transitions).

In the file, `colFrom(vUv)` is the picture of the outgoing deck, `colTo(vUv)` the picture of the incoming deck and `uProgress` runs from 0 to 1 while the transition goes. The `param` lines of the file become sliders under Shader controls in the Trigger window, and their values are saved with the deck settings. The Trigger window shows the controls and the preview.

![The Trigger window with a transition of your own, its sliders and the preview](trigger-window.webp)

Under the controls is a preview with a progress slider (it shows two example pictures, not your show), the button Create example transition, which writes a small working file into the shaders folder, and Edit in shader editor.

If the file is deleted, has a mistake or does not compile, the deck switch uses the built-in transition that is chosen next to it, the Trigger window says why in red, and the show goes on. You repair the file and the next switch uses it. What the file can use and what it cannot is in the document docs/SHADERS.md of the project, in the section Your own transitions.

## Auto cycle {#auto-cycle}

Tick Auto cycle and choose a number of beats from 4 to 128 with the slider every (16 at first). NyrexVJ then steps through the used decks by itself and changes at that interval. It is good for the quiet hour of a party when you want to hand the controls to somebody else.

Auto cycle counts on the beat clock, so it changes at multiples of that many beats, and a paused show does not change. It needs at least two decks in use and goes to the next used deck, then round again. If a transition is still running when the time comes, that change is skipped.

## Working with decks {#deck-menu}

Right click a deck button or tab. The menu shows the name of the deck and has these entries:

- **Rename...** opens a small field for a short name (up to 47 bytes). Press Enter to keep it. An empty name goes back to Deck and the number.
- **Copy the current deck here** copies everything of the deck you are on, with its name, into this deck. It is greyed out on the deck you are on.
- **Fill with factory look** lists the factory looks. A click puts that look into this deck. A look that came with the current version is marked new in the list.
- **Clear deck** empties the deck but keeps it. When it is the deck you are on, it is emptied at once, without a transition.
- **Remove deck** takes the deck out of use, so its tab goes away. It is greyed out for the last deck in use. When you remove the deck you are on, NyrexVJ first switches to the next used deck.

In the Presets tab a click on a factory look loads it into the current deck, and the button Fill the decks with factory looks puts 16 looks into the 16 decks in one go. Page Up and Page Down go to the previous and next used deck, and `Ctrl+1` to `Ctrl+8` and `Ctrl+Shift+1` to `Ctrl+Shift+8` jump to decks 1 to 16.

Decks are saved with a preset and with the session. [Presets and sessions](#presets) explains what exactly is stored. Copying and pasting a single cell, a layer or an effect, and undo, are described in [Copy, paste and change the order](#presets/clipboard) and [Undo and redo](#presets/undo).

## The transport bar {#transport-bar}

Below the clip grid, and below the bar for selected cells, sits the transport bar. Its first row is the deck bar, described above. The second row has, from the left:

- **BPM**: a field you drag or type into (40 to 240, 128 at first), **-** and **+** for one BPM, and, when there is room, **/2** and **x2**. The buttons keep the value between 40 and 240.
- **Tap** sets the tempo from your taps, also with the Space key. **Resync** restarts the beat count at 1.
- **Play** runs the tempo clock and all clip motion. **Pause** freezes both. **Stop** pauses and restarts the beat count at 1.
- **Beat 2/4**, the beat in the bar, with small ticks that fill as the beat goes, and **Phase**, the position inside the beat from 0 to 1.
- **Transition**, **Beat sync** and **Auto cycle**, as in the Trigger window.

The bar fits itself to the width of the window. When the window is narrow, controls at the right drop out, beginning with Beat sync and Auto cycle and then the Transition list, and in a very narrow window more of them. Everything is always in the Trigger window. While a transition runs, a thin line along the bottom edge of the window shows its progress. More about tempo and the beat clock is in [Tempo and the beat clock](#modulation/tempo).

## The Trigger window {#trigger-window}

The Trigger window holds the settings of how things start and change. From top to bottom:

- **Clip start**: Quantize with Off, Beat, Bar, 2 bars and 4 bars. A number next to the list says how many launches are waiting. The choice is saved with your settings.
- **Transition**: Type, the tick Beat sync, Length (seconds, or beats with Beat sync), the tick Auto cycle and its slider every. Under them come the controls and the preview of a transition of your own, described above.
- **Beat grid**: Beats per bar (2 to 8, 4 at first), Nudge with the buttons **<<** and **>>**, which move the grid by a sixteenth of a beat earlier or later, **Snap to beat**, which aligns the grid to the nearest beat without changing the count, and **Bar start here**, which makes the nearest beat the first beat of the bar. The two buttons **-** and **+** next to them slow the beat clock down or speed it up by 8 percent while you hold them, like pushing a record. See [The beat grid](#modulation/beat-grid).
- **Tempo**: the tick Sync BPM to audio, with the detected BPM next to it. This part only shows while an audio input is active.

# Layers and blending {#layers}

A deck has four to sixteen layers that are drawn one over the other. This chapter is about what a layer can do: opacity and blend mode, bypass and solo, the buses and groups with the crossfader, the layer transition, moving and turning the picture, and reacting to the music.

## The layer stack {#stack}

A deck has four layers at first and up to eight. NyrexVJ draws Layer 1 first and every higher layer over it. Each layer has its own clip, opacity, blend mode, speed, scale, colours, colour grade, audio reactions and four effect slots. The effects of a layer only change that layer, the master effects change everything.

Click the tag L1 to L4 in the layer strip, or one of the numbers at the top of the Layer window, to select a layer. The Layer and Clip windows then show its settings. The Master window does not change with the layer, it is always about the whole picture.

## The Layer window {#layer-window}

The Layer window works on the selected layer. From top to bottom it has:

- The buttons **1** to **4** to choose the layer, and next to them the name of the clip that plays on it, or no clip.
- The section **Video** with **Opacity** (0 to 1, 1 at first), the **Blend** list (Normal at first), the list **Group** (No group, Group 1 or Group 2), the list **Bus** (Neutral, Bus A or Bus B) and the two buttons **B** for bypass and **S** for solo. While the layer is in a group, Bus is greyed out and shows the bus of the group.
- **Audio reactivity**, see [Reacting to music](#layers/layer-mods).
- **Effects**, the four effect slots of the layer, see [The effect rack of a layer](#layers/layer-effects).
- **Transform**, see [Moving, scaling and turning pictures](#layers/transform).

Audio reactivity and Effects are open when you first see the window, Transform is folded. Speed, Scale, the colours and the colour grade of a layer are not here, they are in the [Clip window](#clip-window/look). The fader M, the transition and the other controls of the strip are in [The layer strip next to the grid](#clip-grid/layer-row).

## Opacity and blend mode {#opacity-blend}

Opacity fades the layer from invisible to fully visible. A layer faded to zero is not drawn at all, so a hidden layer costs nothing. You set it with the slider Opacity in the Layer window or with the fader V in the layer strip, it is the same value. The fader M of the strip multiplies it, so a layer with M at 0 is not drawn either. The blend mode decides how the layer mixes with what is below it. You choose it in the Layer window and in the layer strip. These are the 23 modes:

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
| Color Burn | Darkens the picture below strongly where the layer is dark, with more contrast than Linear Burn |
| Difference I | The inverted Difference: where the two pictures are alike it turns light |
| Cut | A hard switch: above half opacity the layer covers what is below, below half it is gone |
| Luma Key | Opacity is a threshold: the parts of the layer brighter than it show fully, darker parts are left out |
| Luma Key I | Like Luma Key the other way round: dark parts show, bright parts are left out |
| Luma is Alpha | The brightness of the layer becomes its transparency, black is see-through, white covers |
| Displace | Shifts the picture below to the side by the brightness of the layer instead of mixing it in |
| 50 Mask | The first half of the opacity uses the brightness of the layer as a mask for the picture below, the second half fades the layer itself in |
| RGB | Swaps in the red, then the green, then the blue channel of the layer while the opacity rises |

> Tip: Black counts as nothing in Add and Screen. A bright clip on a black background layered with Add shows only its bright parts, which is what you want for most neon looks.

The same modes and an opacity slider also exist for each of the two groups, and the first 16 of them (up to Difference I) for each effect in a slot (on a layer, on a group and on the master). A clip can bring its own blend mode, see [Clip mixing](#clip-window/clip-mixing). A blend mode acts inside the bus or the group of the layer, see [Buses, groups and the crossfader](#layers/crossfader-mixer).

## Masking the layers below {#layer-mask}

Mask the layers below in the right click menu of a layer turns the layer into a mask. The layer itself is not shown. Its brightness cuts out the picture of everything under it: where the mask is white, the layers below stay, where it is black, they turn black, and grey darkens them. A text clip, a shape from the Clip Creator or a black and white video makes a good mask.

- The layers above the mask are not touched, so you can put a frame or a logo over the cut out picture.
- The opacity of the mask layer sets how strongly it cuts: at zero nothing is cut.
- The effects of the mask layer change the mask, for example a blur gives it soft edges.
- While the switch is on, the blend mode of the layer is not used. Switch it off and the layer is drawn with its blend mode again.

Mask only the layer below, in the same menu, cuts out only the layer directly under the mask layer. That layer becomes see-through where the mask is dark and keeps its own opacity and blend mode, and the layers further down stay as they are and show through. So you can cut a video into the shape of a text and keep the background under it. On Layer 1, the bottom layer, the item is greyed out, because there is nothing below it to cut.

The switch is saved with the composition. A composition without a mask is saved as before. A program older than 0.123 does not know Mask only the layer below and draws such a layer as an ordinary layer.

## Bypass, solo and stop {#bypass-solo}

Bypass skips a layer as if it were not there, with all its effects, and keeps its clip. Solo shows only the soloed layers, and you can solo more than one. Stop removes the playing clip from the layer. Bypass and Solo are the buttons **B** and **S** in the Layer window and in the layer strip, and Stop is the button **X** in the strip. All three are also reachable by OSC and MIDI.

## Buses, groups and the crossfader {#crossfader-mixer}

By default every layer lies in one stack and you see all of them. If you want to play two sides against each other, put layers on a bus. If you want to treat several layers as one, put them in a group. Nothing changes until you use one of these.

- **Bus.** In the Layer window, Bus puts the selected layer on Neutral (the default), Bus A or Bus B. The crossfader in the Master window, section Mixer, blends A and B. At the left only A is visible, at the right only B. Layers on Neutral are not touched by the crossfader and lie over the mix, for example a logo. With Neutral layers under A and B they lie under the mix instead.
- **Curve.** Linear keeps the sum constant. Constant power avoids the dip in the middle when A and B are different pictures. Both in the middle shows both sides fully when the fader is in the middle. Hard cut jumps from A to B at the middle. The table below has the numbers.
- **Group.** In the Layer window, Group puts the layer in Group 1 or Group 2. In the Master window, section Groups, each group has a bus, an opacity, a blend mode, a bypass switch and four effect slots of its own. The effects act on the layers of the group together, not on the layers outside. A layer in a group takes the bus of the group. A group is drawn where its first layer is.
- **Monitor.** In the Mixer section, tick Monitor to see small pictures of A, B and the mix. They are drawn only while the tick is on and the mix is in use.
- **MIDI and OSC.** The targets Crossfader, Crossfader to A and Crossfader to B are in the list of Settings, Control like every other target.

A blend mode works inside the bus or the group of the layer. Put a layer with Multiply in the same bus as the layers it should act on. The crossfader does not change the deck transition: a deck still fades into the next deck as before, and the buses and groups of both decks are used while it runs. The position and the curve are the same in every deck, the groups belong to the deck.

With x as the position of the crossfader from 0 (A) to 1 (B), the four curves give the buses these gains:

| Curve | Gain of A | Gain of B | Good for |
| --- | --- | --- | --- |
| Linear | 1 - x | x | The sum stays 1 |
| Constant power | cos(x pi/2) | sin(x pi/2) | No dip in the middle when A and B are different pictures |
| Both in the middle | min(1, 2 (1 - x)) | min(1, 2 x) | Both full in the middle, one fades out as the fader moves away |
| Hard cut | 1 below 0.5, else 0 | 0 below 0.5, else 1 | A switch at the middle |

The picture of a bus is transparent where no layer was drawn, so a layer alone on its own bus looks the same as in the plain mix. The controls of the crossfader are in the Mixer section of the Master window, see [Mixer](#master/master-mixer). The Monitor adds three small pictures only while it is on.

## The A, - and B buttons {#crossfader-buttons}

The buttons A, - and B at the crossfader move it to A, to the middle or to B. How they do that is set in the right click menu of the composition, Crossfader, under The A, - and B buttons. The same menu has To A, Center and To B.

| Choice | What a press does |
| --- | --- |
| Jump | The crossfader jumps to the button at once. This is how it worked before. |
| Jump and return | The crossfader stays at the button while you hold it and goes back to where it was when you let go. Good for a short flash of the other side. |
| Fade | The crossfader slides to the button over the Fade time, from 0.05 to 30 seconds, 1 second at first. Moving the crossfader by hand stops the slide. |

The keys `Ctrl+Shift+Left`, `Ctrl+Shift+Down` and `Ctrl+Shift+Right` press A, - and B from the keyboard and follow the same choice. The choice and the fade time are saved with the composition.

## The layer transition {#layer-transition}

A layer can fade from its old clip to its new one when the clip changes. This is the layer transition, and it is not the deck transition. It is set per layer in the menu of the layer strip (right click on the block of the layer, then Transition). You choose Off or one of the 17 transition types of the decks or Random transition, which picks one of them by chance at every clip change, and a length from 0 to 10 seconds. At 0 the clip changes at once. Above 0, the last picture of the layer, taken after its effects, fades into the new clip with the chosen type, the same way a deck fades into the next deck.

While a layer has a length above 0, it keeps two extra pictures the size of the composition for the fade, and it releases them after 300 frames without a fade. A layer with length 0 keeps nothing and runs no extra pass. The transition is saved with the layer, so presets, decks and shows carry it. Its length can be played by MIDI, OSC and the other controls as `layer/N/transition-time`. See [The layer strip next to the grid](#clip-grid/layer-row) for the menu and [Decks and transitions](#decks/transitions) for the types.

## The effect rack of a layer {#layer-effects}

Every layer has four effect slots that run from slot 1 to slot 4 on the picture of the layer, after its clip transform and its layer transform. In every slot you choose an effect, and each effect has its own sliders, an Opacity and a Blend list, and a row for the reaction to the music. A right click on the effect list gives Copy effect, Paste effect, Move up, Move down and Remove this effect. B bypasses an effect and X empties the slot. You can also drag a slot onto another to change the order. When one of the effects keeps its last picture (a feedback effect), the rack shows the tick Freeze feedback and the button Reset feedback. They work for all feedback effects, not only for this layer.

All of this is the same rack that the master and the two groups have. The details of the sliders, the music reaction, the feedback effects and the single effects are in [Effects](#effects), and the clipboard in [Copy, paste and change the order](#presets/clipboard).

## Effects to other layers {#effects-to-layers}

The right click menu of a layer has Effects to other layers. It moves effect racks between layers without touching the clips.

- **Copy these effects to all layers.** Every layer gets the same effects with the same values as this layer. The effects the other layers had before are replaced.
- **Paste only the effects here.** After Copy on a layer, this takes only the effects of the copied layer. The clips of this layer stay.
- **Paste only the effects into all layers.** The same for every layer at once.

Each of them is one step for Undo. When the clipboard holds a cell or an effect instead of a layer, the two paste items are greyed out.

## Moving, scaling and turning pictures {#transform}

Every clip, layer, group and the master can be moved, scaled and turned. Nothing changes until you use it.

- **Where.** In the Clip window, Clip transform moves the clip of the selected cell. In the Layer window, Transform moves the whole layer after its clip, and in the Master window, Transform and the Transform section of each group do the same for the master and for a group. The values are Position X and Y (minus 200 to 200 percent of the picture, positive Y moves up), Scale (0.05 to 8, with Link scale to keep the proportions), Rotation (minus 360 to 360 degrees) and the Anchor (0 to 1, the point the picture turns and scales around, 0.5 is the middle). A right-click on a slider resets it, and Reset transform resets all of them.
- **Order.** The clip transform comes first, then the layer transform, then the effects of the layer. A group and the master do it the same way before their own effects.
- **Transform as an effect.** Choose Transform in any effect slot to move the picture at that place in the chain, for example before a feedback effect or after a colour effect.
- **Fit mode.** Only the Clip transform has it, the layer, group and master transforms do not. Fit mode decides how a picture, a video or an input is fitted into the output: Fit keeps the whole picture, Fill covers everything and crops, Stretch ignores the proportions and Original size shows the pixels one to one. A shader clip is drawn at the size of the output, so the four modes look the same.
- **Gizmo.** In the Preview window, the box next to the label switches on a gizmo for the clip or the layer. Drag inside the frame to move, drag a corner to scale, drag the round handle to turn (Shift snaps to 15 degrees), drag the green circle to move the anchor, and double-click to reset.
- **Slice Transform.** Choose Slice Transform in an effect slot and pick a slice of an output. The picture of that place in the chain is put into the slice, with the fit mode of the effect, and cut by the mask of the slice. The effect finds the slice by a number that never changes, so it still works when you move, rename or reorder slices, and the picture follows when you move the slice. If the slice is deleted, the effect shows a warning and the picture passes through unchanged.
- **Smooth Transform.** Choose Smooth Transform in an effect slot to move, scale and turn the picture like Transform, but with a delay: the picture glides to new values instead of jumping. Glide is the time the picture needs to cover half of the way to the values below it (0 follows at once, 1 is four seconds; the slider is a curve, so short times are easy to set). It counts real seconds, so a glide looks the same at 30, 60 or 144 frames per second, it holds still while the show is paused, and it jumps to the values at once when the effect is switched on again, after Reset feedback, or when the slot was not used for a few frames. Position and rotation move in a straight line, scale grows or shrinks by equal ratios. Anchor and Fit mode are not smoothed. The values themselves are still set by hand: there are no MIDI or OSC targets for them.

Every transform that is not neutral costs one more picture pass, about as much as a simple effect. Strong reductions can look rough because no smaller copies of the picture are made. There are no MIDI or OSC targets and no sound reaction for these values.

## Reacting to music {#layer-mods}

The Layer window has two modulation slots under Audio reactivity. A slot takes a source (a band of the music, a macro, an LFO, the beat), a target (opacity, scale, speed, hue, brightness or saturation) and an amount. [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation) explain the sources.

The source starts at Off, and then the slot does nothing. The amount goes from 0 to 1 and starts at 0.5. The two slots work on the layer they belong to, so every layer can react in its own way. The master has two slots of the same kind with the targets Level, Hue, Brightness and Saturation, see [Reactions, macros and LFOs](#master/master-react). Each effect in a slot has its own music reaction too, see [Reacting to the music](#effects/effect-react).

## Limits and cost {#layer-limits}

- There are eight groups, and a group cannot hold another group. A layer is in one group at most. Each group has Solo, Eject, Speed and Play column, see [Layer groups](#clip-grid/groups-four).
- The crossfader is global and the groups belong to the deck. Decks have no A and B of their own, the deck transition and the crossfader are separate.
- The network sync sends the position of the crossfader, but not the bus or group of a layer. A follower needs to load the same show to have the same buses, see [Show sync and timecode](#sync).
- A bus, a group and a layer transition each need extra pictures of the size of the composition. They are created when you first use them and released after 300 frames without use. The monitor adds three small pictures only while it is on.
- Measured on Linux with software OpenGL (a processor that draws every pixel, 960 x 540, four layers, 95th percentile of the frame time): 23.4 ms plain, 29.7 ms with two layers on A and two on B, 37.9 ms with two groups of two layers and 32.6 ms with the monitor open on the buses. These numbers show how many full-picture passes there are, not how long a graphics card takes. No graphics card was measured.
- A transparent offline render with buses and groups uses the same mix on a transparent background. It was not tried in a test.

# The Clip window {#clip-window}

The Clip window is where you set up one clip in one cell: how it is placed, how and when it starts, what follows it, and the colours and the look of its layer. Some clips add controls of their own.

## The selected clip {#selected-clip}

The Clip window shows the clip in the selected cell. If that cell is empty but the layer is playing something, it shows what the layer plays. At the top you see a picture of the clip, its name and its kind: video, image, shader file, 3D model, 3D scene, Spout input, NDI input, camera or plugin source. If no clip is selected the window asks you to select one in the deck or to click a clip in the Library.

Under the name stands the place of the cell, for example Layer 2, Column 5, and then the kind of clip in the accent colour. These are the kinds the window knows: Video file, Image file, Shader file (the Shadertoy style and the multipass style say so), 3D model file, 3D scene, Text clip, Particle clip, Spout input, NDI input, Network stream input, Camera or capture card and Plugin source. A multipass shader also shows the number of its Buffers, and a shader that writes alpha shows Alpha output.

![The Clip window with speed, scale, colours and the colour grade](clip-window.webp)

## What the window shows {#clip-order}

The window is one column of sections. Which of them you see depends on the kind of clip. From top to bottom:

| Part | Shown for |
| --- | --- |
| Video or Image, with the details of the file | video and image files |
| Playback | video files |
| Clip transform | every clip |
| Transport, Follow action and Layer autopilot | every clip |
| Edit... and Open folder | text and particle clips |
| A note that the file is missing | a clip whose file is gone |
| Shader messages and Shader controls | shader files |
| Spout input, NDI input, Camera or capture card, Network stream input, Plugin source | the matching live sources |
| Camera and Shared 3D world | 3D models and 3D scenes |
| Look, Color and Grade | every clip |

Some of these belong to the cell and some to the layer. This matters when you copy or replace things.

- **The cell** keeps Playback (with the values of the shader controls), Clip transform, Transport and Follow action. The same clip in two cells can have different values. When you put another clip into a cell, these are set back to their defaults. A drag from one cell to another copies only the clip, so the target cell starts with default settings. Shift+drag, or the Move button of the bar below the grid, takes the settings along, see [Selecting and changing many cells](#clip-grid/cell-selection).
- **The layer** keeps the Layer autopilot, Camera, Shared 3D world, Look, Color and Grade. They stay when you change the clip on that layer. Random seed belongs to the whole composition.

## Clip transform {#clip-transform}

Clip transform moves, scales and turns the picture of this clip before anything else happens to it. The order is the clip transform, then the layer transform, then the effects of the layer.

- **Position X** and **Position Y** go from minus 200 to 200 percent of the picture size. A positive Y moves up. A right click on the slider puts it back to 0.
- **Scale** goes from 0.05 to 8 and starts at 1. While **Link scale** is ticked, one slider scales both directions. Untick it to get Scale X and Scale Y. The tick is a setting of the program window and not of the clip.
- **Rotation** goes from minus 360 to 360 degrees. **Rotation X** and **Rotation Y** (also minus 360 to 360) tilt the picture backwards and turn it to the side in perspective, as if it stood on a card in the room. A right click on a slider puts it back to 0.
- **Anchor X** and **Anchor Y** go from 0 to 1 and start at 0.5, the middle. The picture turns and scales around this point.
- **Fit mode** decides how the clip is fitted into the output: Original size, Fit, Fill or Stretch. Fit is the default. A shader clip is drawn at the size of the output, so the four modes look the same for it.
- **Reset transform** puts everything back, including Fit mode.

The box in the Preview window next to the label switches a gizmo on: Gizmo off, Clip gizmo or Layer gizmo. With the Clip gizmo you drag the picture, its corners, the round handle and the anchor directly. More about transforms, the Slice Transform effect and Smooth Transform is in [Moving, scaling and turning pictures](#layers/transform).

## Follow actions and transport {#clip-transport}

Under Transport the Clip window decides how the selected clip is started and what happens after it.

- **Trigger mode.** Normal starts the clip at every click. Toggle stops it with the next click on the same clip. Piano plays it only while you hold the pad, the key or the mouse button; a MIDI note off or an OSC value below 0.5 counts as letting go. The web interface and cues only start a clip.
- **Start mode.** Restart plays the clip from its In point at every trigger. Continue leaves a clip alone that already plays on the layer. Pick up goes on where the clip was when another clip of the layer took over, and Relative pick up goes on where it would be if it had kept playing in the background. Both also leave a clip alone that already plays.
- **Quantize.** Deck setting uses the grid chosen in the Trigger window. Choose Off, Beat, Bar, 2 bars or 4 bars and this clip waits for that grid alone, or choose Off to start it at once even when the deck waits for the bar. See [Starting on the beat](#clip-grid/quantize).
- **Ignore column trigger.** The clip stays out of a column trigger. Clicking the clip itself still starts it.

Under Follow action you choose what the layer plays next and when. Then play offers Layer setting, Do nothing, Next clip, Previous clip, Random clip, First clip, Last clip and Clip number (a slider from 1 to 8, the column). After sets the time: End of clip, Beats (1 to 128) or Clip frames (1 to 512), and Repeats repeats it from 1 up to 64 times before the action fires. Empty cells are skipped. The end exists for video clips only, because other clips never finish. The end is one full run through the part between the In and the Out point, and in ping-pong each direction counts as one run. Clip frames count at the frame rate of a video and at 30 a second for other clips.

The Layer autopilot offers the same list with Off in place of Layer setting and Do nothing, and it works for every clip of the layer that has Layer setting as its follow action. A start by hand, clearing the layer or switching the deck starts the time again. Random uses a seed that is saved in the preset, so the same seed gives the same order after the same start. Random seed is a number field below the autopilot. Reset transport appears when something differs from the defaults and puts Trigger mode, Start mode, Quantize, Ignore column trigger and Follow action of this clip back.

## Clip mixing {#clip-mixing}

The section Clip mixing changes how the layer mixes while this clip plays. Clip blend mode replaces the blend mode of the layer, Layer setting keeps it. Clip transition chooses the transition into this clip, and Own transition time sets its length, so a single clip can cut hard while the others fade. Mute the sound of this clip keeps its picture but stops its sound in the clip sound, and Hide the picture of this clip does the opposite: the clip keeps playing, its sound goes on, but its picture is not mixed into the layer.

## Beat loop {#beat-loop}

Beat loop appears while the selected clip plays. The buttons 1/4, 1/2, 1, 2, 4 and 8 repeat that many beats of the clip from the moment you press, as long as the button is lit, in time with the beat clock. Press the lit button again or End the loop to let go. With Catch up the clip then goes on where it would be without the loop, so it stays in step with the music; without it the clip goes on from the loop. A new clip on the layer, a deck change or loading a show ends the loop.

## Shuffle, every clip once {#follow-bag}

The layer autopilot and the follow actions have the choice Shuffle, every clip once, next to Next, Previous and Random. Random can pick the same clip twice in a row and can leave a clip out for a long time. Shuffle plays every filled cell of the layer once in a mixed order, and only when all have played does it mix them again. The clip that just played is never the first of the new round, so nothing repeats at the joint.

The round is kept per layer while the program runs. Versions before 0.122.0 do not know this choice and ignore it.

## Speed and direction of all clips {#all-clips-speed}

Right click the composition row and open Speed of all clips. The setting works on top of the speed of each layer and clip, so the clips keep their speeds relative to each other.

- **<<** plays all clips backwards, **||** pauses them all and **>>** plays them forwards again.
- **Speed** goes from 0 to 4 times. Normal puts it back to 1.
- While the speed is not normal, the composition row says so in its tooltip and shows a small mark.

It reaches videos, image sequences and every clip that runs on the clock of the layer, such as shaders, text and 3D scenes. Live sources such as cameras and NDI are not slowed down. The setting is saved with the composition, and one with normal speed is saved as before.

## Look and colour {#look}

The Look section has Speed and Scale. Speed runs from 0.1 to 4 times and changes how fast the clip moves, Scale zooms the clip from 0.25 to 4 times. Both start at 1, both are slider curves that make small values easy to set, and both belong to the layer, so they stay when you change the clip on that layer.

The Color section has two colours, A and B (orange and cyan at first), a Swap button, a Rainbow switch and a Palette list. Generative clips use these two colours, so one click on a palette recolours a whole look. Choosing a palette sets both colours and switches Rainbow off. The ten palettes are Orange / Cyan, Neon Pink / Blue, Synthwave, Toxic, Ice, Sunset, Acid, Gold, Violet and Mono.

Next to every colour field in NyrexVJ sit two small buttons. Eyedropper takes a colour from the window: press it, then click anywhere, for example on the output preview, and that colour goes into the field. Esc or a right click cancels. Palette opens your own colours, up to 32 that you add with Add this colour and remove with a right click, and five ready-made rows, Neon, Fire, Ice, Pastel and Grey. A click on a colour puts it into the field. Your colours are saved with the settings.

Under Grade you find Hue (minus 0.5 to 0.5), Saturation (0 to 2), Brightness (minus 0.5 to 0.5) and Contrast (0.5 to 2) for the layer, with Reset grade next to them once something is changed. The grade is open when you first see the window. The same four controls exist for the whole picture in [The Master window](#master).

## Controls of special clips {#special-controls}

Some clips add their own controls to the Clip window.

- Video clips show the playback controls described in [Video and image clips](#video).
- Shader files show their error messages and their own sliders, see [Your own shaders](#shaders).
- 3D models and scenes show their loading state and information about the model, see [3D models](#models).
- Spout, NDI and camera clips show the source selection and the connection state, see [Live sources: Spout, NDI and cameras](#live-sources).
- Plugin sources show the parameters of the plugin, see [Plugins](#plugins).
- Text and particle clips show a short note about what they use (letters and graphics memory for text, the particle limit for particles) and the buttons Edit... and Open folder. Edit... opens the clip in the window Text and particles, see [Text, particles and effect chains](#generators).

## When the file is missing {#clip-missing}

A clip whose file is gone shows File missing in its cell. In the Clip window an orange note says that the clip stays in the project and plays again as soon as the file is back. Under it you see the path that was stored and the button Open media manager, which opens the media manager at its first tab with this clip selected. Relinking and the other repairs are in [Missing files and the media manager](#library/library-media).

## 3D scenes: camera and shared worlds {#clip-scene}

A 3D model or a 3D scene shows its loading state with the description and the credit that the file carries and a folded list Notes about this file. While it loads you can press Cancel loading, and when loading failed the button Try again appears.

Camera moves the camera of the scene on top of its own camera. All three sliders start at 0, which leaves the camera alone:

- **Camera orbit** from minus 180 to 180 degrees.
- **Camera tilt** from minus 60 to 60 degrees.
- **Camera field of view** from minus 30 to 30 degrees.

Switch off Camera moves in 3D scenes in the settings to ignore these three values.

Shared 3D world puts several layers into one space. The list 3D world starts at Own scene and also offers World 1 to World 4. Layers set to the same world are drawn together with one depth buffer, so their objects hide each other where they overlap. The lowest visible layer of the world decides camera, lights and sky, and the other layers are placed relative to it. All layers of one world must have the same resolution. Once a world is chosen, five sliders place this layer in it: World position X, Y and Z (minus 4 to 4, in units of the size of the lowest layer), World turn (minus 180 to 180 degrees) and World size (0.1 to 4, starting at 1). The lowest layer moves too, relative to the camera. Camera and world values belong to the layer and are saved with it.

## What is not in this window {#clip-elsewhere}

Some things that sound like clip settings are somewhere else:

- The sound of a video or an audio clip is mixed in the window Timeline, Clip sound..., see [Clip sound](#video/clip-sound).
- Optical flow, the smoother motion between video frames, is a switch under Settings, Performance, see [Smoother motion with optical flow](#video/video-flow).
- Opacity, blend mode, bus, group, bypass, solo and the effects of the layer are in the Layer window and in the layer strip, see [Layers and blending](#layers).
- Person Key and Person Cutout are effects that you put into an effect slot, see [Finding people in the camera picture](#live-sources/person-detection).
- The audio reaction of the layer is under Audio reactivity in the Layer window, see [Reacting to music](#layers/layer-mods).

# Effects {#effects}

Effects change the picture of a layer or of the master. Every layer and the master have four effect slots. NyrexVJ has 92 built-in effects, and you can add your own. This chapter shows how the slots work, how an effect reacts to the music and what happens to transparent areas, and then lists every effect with its sliders, group by group.

## Effect slots {#slots}

Every layer has four effect slots and so does the master. Effects run from slot 1 to slot 4, so the order matters: a blur before a colour change looks different from a colour change before a blur. The effects of a layer change only that layer, the effects of the master change the final picture.

Each slot is a coloured band like in Resolume with a small triangle, the list to choose the effect (type in the list to search it), the button B and the button X. The triangle folds the slot up and down, B bypasses the effect (the button lights up and the sliders turn grey) and X empties the slot. Under the band are up to four sliders and a row for the music reaction. With high contrast switched on the old tick box takes the place of B and X. Effects that draw in three dimensions carry a [3D] mark in the list.

Right click the effect list of a slot for **Copy effect**, **Paste effect**, **Move up**, **Move down** and **Remove this effect**. To change the order you can also drag the small triangle of a slot (with high contrast the tick box) onto another slot, and the slots in between move along. [Copy, paste and change the order](#presets/clipboard) has the details.

Under the sliders of an effect sit **Opacity** and **Blend**. Opacity says how much of the effect shows over the picture before it: at 0 the effect changes nothing, at 1 it shows fully. Blend says how the effect is laid over that picture before opacity is applied. Normal shows the effect alone, Add brightens the picture with it, Multiply darkens, Difference shows where the two differ, and so on: it is the list of the blend modes of a layer up to Difference I, 16 in all. Opacity can be played like a slider through MIDI, OSC and the API as `fx/N/opacity`, where N is the slot. The three transform effects (see [Transform effects](#effects/transform-effects)) have neither, and an effect in Gate mode shows as much as the music and the opacity allow together.

## Adding effects {#adding-effects}

- Open the Library, switch to Effects and click an effect: it goes into the first free slot of the selected layer.
- Drag an effect from the Library onto a slot to put it exactly there.
- Right click an effect in the Library to add it to a chosen layer or to the master.
- Choose an effect from the list in the slot itself.

![The Library tab in the Effects view](effects-library.webp)

## Presets of one effect {#effect-presets}

A setting of an effect that you like can be kept as a preset of that effect and used again on any layer, clip or the master. Right click the effect slot and open Presets of this effect.

- Type a name under Save the current values as a preset and press Save or `Enter`. The preset keeps everything that Copy effect would copy: the values, the music reactions and the bypass.
- The presets of the effect are listed above. A click loads one into the slot, as one step for Undo.
- Right click a preset in the list and choose Delete this preset to remove its file.

A name has up to 40 letters, numbers, spaces, - or _. Saving under a name that exists replaces that preset. Each effect has its own list of up to 200 presets, so a preset of Blur only shows up for Blur. The files are kept in the folder `effect_presets` of the data folder, one folder per effect, with the extension `.nyxfxp`, and can be copied to another computer.

## Reacting to the music {#effect-react}

Under the sliders of a slot you find a band list, a mode and a target. Pick Bass, Mid, High, Level or Kick (or a macro, an LFO, Beat or Bar) as the band. [Every source in the lists](#modulation/all-sources) names all the choices. While the band is Off, the row only shows the words Audio reaction. Then choose how it acts:

- **Parameter** moves one value of the effect, the one you pick as target. The slider Amount says how much: the level of the band times Amount is added to the slider, and the result stays between 0 and 1. A slider that already sits at 1 cannot move up, so set it a little lower to leave room.
- **Gate** shows the effect only while the band is loud and fades it out in silence. The slider Sensitivity decides how sensitive the gate is. It is a fade and not a hard switch: at Sensitivity 0 even a full level shows only 40 % of the effect, and from about 0.23 a full level shows all of it.

> Tip: Put one slow LFO on a parameter and Kick on a second effect. The picture then has a calm movement and a pulse at the same time.

## Animating a value {#effect-animation}

Every value of an effect can also move by itself. Open Animation under the sliders of a slot. It lists the values of the effect, each with a list that starts at Off. Choose what drives the value:

| Source | What moves the value |
| --- | --- |
| Time | A clock. Seconds per cycle sets how long one run takes, from 0.05 to 60 seconds |
| Beats | The beat grid. Beats per cycle sets how many beats one run takes, so the value stays in time with the music |
| Clip position | The play head of the video on the layer, from its In point to its Out point. A clip without a play head keeps the value where the curve starts |
| Music | A band such as Bass or Kick, from the same list as the music reaction. Gain lets a quiet band move the value further |
| Crossfader | The crossfader, from A to B |

- Range sets the two numbers the value moves between. The slider of an animated value is greyed out and shows ~, because the animation sets it.
- With Time and Beats you choose how a run repeats: Loop starts again at the beginning, Back and forth runs back the other way, Once stops at the end, and Random jumps to a new value at every cycle. Reverse runs the animation the other way.
- The curve below shapes the run from left to right. Without points it is a straight line. Click into the curve to add a point (up to 16), drag a point to move it, and right click a point to choose the curve that leads to it (Linear, Smooth, Sine, Elastic, Bounce or Hold) or to delete it. Straight line removes all points.
- Presets keeps an animation under a name and puts it on any other value, also of another effect. The files are kept in the folder `animation_presets` of the data folder, up to 200.
- Off stops the animation, and the slider takes over again with the value it had.
- With Time and Beats a second list says where the animation counts from. Runs all the time follows the clock of the layer or of the program as described below. Starts with the clip begins again each time a clip of this layer starts, also for Beats. Starts when the show is loaded begins again when a show, a preset or a deck is loaded.

In the effects of a layer, Time counts from the moment the clip started, so a run with Once begins again with every new clip. Everywhere else, on the master for example, it counts the running time of the program. An animation sets its value after the music reaction, so a value with an animation does not react to the music as well. The animations are saved with the effect, in the presets of the effect and in the composition. A program older than 0.123 ignores them and uses the value of the slider.

## Transparent areas {#effect-alpha}

A layer can have transparent areas, for example a 3D scene with Transparent background or a picture with an alpha channel. Most effects do not know about transparency, and that matters when you put one on such a layer.

> Note: on a layer whose source has alpha (a 3D scene with Transparent background, a video with alpha) the effects keep the transparent area transparent where they can: warps, mirrors, tunnels and blurs move the object together with its alpha, colour effects such as Invert or Duotone change only the object. 17 of the 92 effects still put something into the empty area: the light effects Glow, Light Rays, Anamorphic Streak, Star Burst, Oscilloscope, Line Art and Hyperspace on purpose, and Radial Blur, Shockwave, Infinite Zoom, Color Echo, Prism, Glass Orb, Shatter, Time Echo, Feedback Transform and Slit Scan, which repeat or smear the object there. Three effects cut with their own alpha. On an opaque layer nothing changed.

The end of every effect works like this: where the layer is fully opaque, the result is opaque. Where it is not, the result keeps the larger of the old alpha and the brightest colour channel of what the effect drew. So an effect that makes colour where the layer is empty also makes it visible there, and an effect that leaves black there leaves it transparent.

| What the effect does with a transparent area | Effects |
| --- | --- |
| Keeps it (41) | Mirror, Pixelate, RGB Split, Blur, Zoom Pulse, Rotate, Glitch, Scanlines, Vignette, Edge Detect, Posterize, Trails, Strobe, Fisheye, Hue Cycle, Chromatic Aberration, CRT, Halftone, Hex Mosaic, Ripple, Solarize, Neon Edge, Sharpen, Camera Shake, Threshold, Spectrum Warp, Dither, Block Glitch, Cylinder Wrap, Plane 3D, Mirror Corridor, Relief Light, Tilt Shift, Hue Feedback, Person Key, Accumulate, Transform, Slice Transform, Vibrance, Smooth Transform, Person Cutout |
| Fills it with colour (48) | All the other effects, except the three below |
| Cuts with its own alpha (3) | Channel Mask, Chroma Key, Edge Mask |

The lists come from a test that put every effect in turn on a 3D scene layer with a transparent background and counted the pixels. The rule is the same on every layer, but the lists were not measured on other layers. A few effects in the first row still fill a little at the edge: Blur and Trails fill about 1.5 % of the empty pixels. Invert, Duotone, Chrome Liquid, Frosted Glass, Image Terrain, Infinite Zoom and Kaleido Neon fill all of it. Channel Mask, Chroma Key and Edge Mask are keyers: making parts of the picture transparent is what they are for, and how much depends on the picture. The live outputs (the output window, Spout, NDI and a live recording) show a transparent area as black, whatever the effects do. The test ran on a software renderer and not on a graphics card.

The lists were measured with the 92 effects that NyrexVJ had then. The effects added since (LUT, Strokes, Mask Blend, Auto Mask and the seven depth effects) were not measured. Mask Blend, Depth Mask and Auto Mask are made to cut with their own alpha.

## Effect reference {#effect-ref}

The next sections list every built-in effect in groups. Effect names stay English in every language. Each effect has up to four sliders. Every slider runs from 0 to 1, and the tables say what the real range is, for example "from 2 to 16". Many effects have a Beat Pulse or Beat Flash slider that adds a short movement on every beat, and the beat comes from the beat clock, see [Tempo and the beat clock](#modulation/tempo). Opacity, Blend and the music reaction are the same for every effect and are not repeated in the tables.

Everything in the tables was read from the program code. No effect was compared with a similar effect of another program, and the look of the effects was not checked on a graphics card.

## Colour and tone {#ref-colour}

These effects change colours and tones and leave the shape of the picture alone. Vibrance, which also belongs here, is in [Vibrance, Channel Mask and Slit Scan](#effects/vibrance-mask-slit).

| Effect | What it does | Sliders |
| --- | --- | --- |
| Invert | Turns the colours into their opposites. | **Amount:** 0 leaves the picture, 1 inverts it fully. **Beat Flash:** Inverts the picture for a moment on every beat. The higher the value, the stronger the flash. |
| Posterize | Reduces the number of colour steps so the picture looks like a poster. | **Levels:** Number of steps per colour, from 2 to 12. |
| Levels | Sets the black point and the white point, the gamma and the output range, for all colours or one channel. | **Black, White:** Input values that become black and white. **Gamma:** Middle tones darker below 0.5, brighter above. **Out Black, Out White:** The darkest and brightest value that comes out. **Channel:** All, red, green or blue. |
| Exposure | Brightens or darkens the picture in stops, like the exposure of a camera, and keeps black black. | **Exposure:** -3 to +3 stops, 0.5 leaves the picture as it is. **Highlights:** Lifts the bright parts more. **Gamma:** Middle tones darker below 0.5, brighter above. |
| Hue Cycle | Turns all colours round the colour wheel. | **Speed:** Speed of the turning. 0.5 stands still, below turns backwards, at most half a turn per second. **Offset:** Fixed hue shift, one full turn over the slider. **Beat Step:** Jumps the hue on every beat, up to an eighth of a turn per beat. |
| Duotone | Paints the picture in two colours, one for the dark parts and one for the bright parts. | **Shadows:** Colour of the dark parts, chosen round the colour wheel. It is shown darkened to 30 %. **Highlights:** Colour of the bright parts, chosen round the colour wheel. **Contrast:** How hard the change from dark to bright is. **Mix:** 0 shows the original picture, 1 shows only the two colours. |
| Solarize | Inverts the colours that are brighter than a limit, like an overexposed photo. | **Threshold:** Colour values above this are inverted. **Mix:** 0 shows the original picture, 1 shows only the solarized one. **Hue Shift:** Turns the colours round the colour wheel, up to half a turn. |
| Threshold | Turns the picture into bright and dark areas with nothing in between. | **Level:** Brightness at which the picture switches from dark to bright. **Softness:** How soft the switch is. **Invert:** From 0.5 up bright and dark swap places. **Color:** 0 gives pure black and white, 1 lets the bright parts keep their colours. |
| Dither | Reduces the number of colour steps and hides the steps with a fixed dot pattern. | **Levels:** Number of steps per colour, from 2 to 8. **Size:** Size of the dot pattern, from 1 to 4 pixels. **Mono:** From 0.5 up the picture is turned into grey values first. **Mix:** 0 shows the original picture, 1 shows only the dithered one. |

## Blur, glow and light {#ref-blur}

These effects soften the picture or add light to its bright parts.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Blur | Softens the picture. | **Radius:** Blur radius, up to 3 % of the picture height. |
| Glow | Lets the bright parts of the picture glow into their surroundings. | **Intensity:** How much glow is added. **Radius:** How far the glow spreads, from 1 % to 12 % of the picture height. **Threshold:** Only parts brighter than this value glow. |
| Radial Blur | Blurs the picture along lines that run to a centre point, like a zoom blur. | **Amount:** Length of the blur, up to 35 % of the way to the centre. **Center X:** Horizontal position of the centre, from the left edge (0) to the right edge (1). **Center Y:** Vertical position of the centre, from the bottom (0) to the top (1). **Beat Pulse:** On every beat the blur grows up to three times and then falls back. |
| Light Rays | Throws rays of light from the bright parts of the picture away from the middle. | **Intensity:** How bright the rays are. **Length:** How far the rays reach, from 10 % to 90 % of the way to the middle. **Threshold:** Only parts brighter than this value make rays. **Decay:** How slowly the rays fade along their length. High values give long rays. |
| Anamorphic Streak | Stretches the bright parts into long horizontal light streaks, like an anamorphic lens. | **Intensity:** How bright the streaks are. **Length:** Length of the streaks, from 5 % to 50 % of the picture width. **Threshold:** Only parts brighter than this value make streaks. **Tint:** Colour of the streaks, chosen round the colour wheel. |
| Star Burst | Adds star-shaped light rays to the bright parts of the picture. | **Rays:** Number of rays, from 3 to 8. Each ray runs both ways. **Length:** Length of the rays, from 5 % to 40 % of the picture. A kick makes them longer. **Threshold:** Only parts brighter than this value make rays. **Tint:** 0 gives white rays, 1 gives rays in changing colours. |
| Sharpen | Makes edges and fine detail crisper. | **Amount:** How much detail is added back, up to four times. **Radius:** How wide the detail is that is sharpened, from 0.7 to 2.5 pixels. |
| Vignette | Darkens the edges of the picture. | **Amount:** How far the dark edge reaches towards the middle. 0 leaves the picture almost clear. **Softness:** Width of the soft transition. **Beat Pulse:** On every beat the dark edge moves outwards for a moment. |
| Pixel Smear | Smears the bright parts of the picture into streaks in one direction. | **Length:** Length of the streaks, up to 25 % of the picture. **Angle:** Direction of the streaks, one full turn over the slider. **Threshold:** Only parts brighter than this value are smeared. **Beat Pulse:** On every beat the streaks grow up to two and a half times and then fall back. |

## Mirrors, kaleidoscopes and patterns {#ref-patterns}

These effects repeat, mirror or break up the picture into tiles and dots.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Mirror | Folds the picture so that one side is a mirror image of the other. | **Axis:** Below about a third the picture is mirrored sideways (left and right), in the middle both ways, above about two thirds up and down. **Center:** Moves the mirror line between 30 % and 70 % of the picture. |
| Kaleidoscope | Repeats a wedge of the picture round the middle like a kaleidoscope. | **Segments:** Number of wedges, from 2 to 16. **Rotation:** Turns the picture inside the wedges, one full turn over the slider. **Zoom:** 0.5 is neutral. The scale changes by a factor between 1/2 and 2. **Spin:** Turns the picture all the time. 0.5 stands still, below turns one way, above the other. |
| Tile | Repeats the picture as a grid of smaller copies. | **Count:** Copies per row and column, from 1 to 6. **Mirror:** From 0.5 up every second copy is mirrored. Below, the copies are plain. **Scroll:** Moves the copies sideways. 0.5 stands still. |
| Mirror Fold | Folds the picture over itself again and again to make a symmetric pattern. | **Folds:** Number of folds, from 1 to 6. **Angle:** Angle of the folds, up to half a turn. **Zoom:** Scale of the pattern, from 0.7 to 3. Higher values fit more of the picture into the pattern. **Drift:** Turns the folds over time. 0.5 stands still. |
| Prism | Lays several copies of the picture over each other in a ring, each in another colour. | **Copies:** Number of copies, from 3 to 8. **Spread:** Size of the ring, from 1 % to 8 % of the picture. **Spin:** How fast the copies circle. 0.5 stands still. **Beat Pulse:** On every beat the ring opens up to twice as wide and then falls back. |
| Color Echo | Lays shifted copies of the picture behind it, each one in another colour. | **Echoes:** Number of copies, from 2 to 6. **Distance:** Distance between the copies, from 0.5 % to 5 % of the picture. **Angle:** Direction of the shift, one full turn over the slider. **Hue Step:** How far the colour turns from one copy to the next, up to a quarter turn. |
| Polar Coordinates | Bends the picture into polar coordinates, so rows become rings and columns become rays. | **Mix:** 0 shows the plain picture, 1 shows it fully in polar coordinates. **Zoom:** 0.5 is neutral. The scale changes by a factor between 1/2 and 2. **Rotation:** Turns the picture round the middle, one full turn over the slider. **Repeat:** How many times the picture repeats round the middle, from 1 to 6. |
| Kaleido Neon | A kaleidoscope that draws the picture as glowing neon contour lines on a dark background. | **Segments:** Number of segments, from 3 to 12. **Edge Glow:** How strongly edges light up as neon lines. **Hue:** Start colour of the neon lines, chosen round the colour wheel. **Zoom:** 0.5 is neutral. The scale changes by a factor between 1/2 and 2. |
| Mandala Fold | Folds and turns the picture many times to make a mandala of glowing colour lines. | **Folds:** Number of fold steps, from 3 to 9. **Offset:** Size of the shift in each fold, from 0.12 to 0.7. **Rotate:** How far each step turns. **Glow:** Strength of the glowing colours. |
| Pixelate | Breaks the picture into square blocks. | **Size:** Block size. The picture is 300 blocks high at 0 and 12 blocks high at 1. **Beat Pulse:** On every beat the blocks grow (up to 60 % fewer blocks) and then relax. |
| Hex Mosaic | Breaks the picture into hexagon tiles of one colour each. | **Size:** Tile size. The picture is about 60 tiles high at 0 and 8 tiles high at 1. **Gap:** Width of the dark gap between the tiles. **Beat Pulse:** On every beat the tiles grow by up to 30 % and then relax. |
| Halftone | Redraws the picture as printed dots on black, bright areas get big dots. | **Size:** Dot grid. The picture is 160 dots high at 0 and 30 dots high at 1. **Angle:** Angle of the grid, from 0 to 180 degrees. **Softness:** How soft the edge of each dot is. **Color:** 0 draws white dots, 1 draws the dots in the colours of the picture. |

## Warps, waves and movement {#ref-warps}

These effects bend, turn, push or shake the picture.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Rotate | Turns and scales the whole picture. | **Angle:** Fixed angle, one full turn over the slider. **Spin:** Turns the picture all the time. 0.5 stands still, below turns one way, above the other. The start value 0.6 turns slowly. **Zoom:** 0.5 is neutral. The scale changes by a factor between 1/2 and 2. |
| Zoom Pulse | Makes the picture jump closer on every beat and settle back. | **Amount:** How far the picture zooms in on the beat, up to double size. **Decay:** How fast it settles back. Low values are slow, high values are fast. |
| Wave Warp | Bends the picture in moving waves. | **Amount:** How far the picture is pushed, up to 8 % of the picture. **Frequency:** Number of waves, from 2 to 30. **Speed:** How fast the waves move. **Direction:** 0 pushes the picture sideways only, 0.5 in both directions, 1 up and down only. |
| Swirl | Twists the picture round the middle. | **Amount:** 0.5 is neutral. Below twists one way, above the other, up to a little more than a full turn in the middle. **Radius:** Size of the swirl, from 0.15 to 1 picture heights. **Speed:** Extra turning in time. 0.5 stands still. |
| Slice Shift | Cuts the picture into strips and slides them sideways on the beat. | **Slices:** Number of strips, from 3 to 40. **Amount:** How far the strips slide, up to 40 % of the picture. **Speed:** How often the pattern changes, from every second beat to four times per beat. **Direction:** Below 0.5 the strips are rows that slide sideways. From 0.5 up they are columns that slide up and down. |
| Shockwave | Sends a ring across the picture that pushes the picture outwards and brightens it. | **Strength:** How strongly the ring pushes and brightens. **Width:** Width of the ring, from 0.03 to 0.25 picture heights. **Speed:** Speed of the ring when Beat Sync is off, from one ring every 10 seconds to one every second. **Beat Sync:** From 0.5 up a new ring starts on every second beat. Below, the ring runs by time and uses Speed. |
| Ripple | Sends round waves out from the middle of the picture. A kick makes them stronger. | **Amount:** How far the waves push the picture, up to 3 % of the picture. **Frequency:** Number of rings, from 6 to 60. **Speed:** Speed of the waves, from 0 to 8. **Decay:** How fast the waves die out with the distance from the middle. 0 lets them reach the whole picture. |
| Infinite Zoom | Zooms into the picture without end by blending several copies of it that grow one after the other. | **Speed:** Zoom speed. 0 stands still, 1 is 0.6 cycles per second. **Layers:** Number of copies, from 2 to 5. **Rotate:** Turns the copies as they grow. 0.5 is neutral. **Overlap:** How the copies are blended. Low values blend them broadly. High values let one copy dominate at a time. |
| Flow Displace | Pushes the picture around with a slowly moving noise field, like smoke or water. It does not follow the motion in the video. | **Amount:** How far the picture is pushed, up to 30 % of the picture. **Scale:** Size of the noise pattern. High values give a finer pattern. **Speed:** How fast the noise moves. 0 freezes it. **Detail:** Number of noise layers, from 1 to 4. |
| Camera Shake | Shakes the picture like a hand-held camera and knocks it on every beat. | **Amount:** Size of the steady shake. **Speed:** Speed of the shake. **Beat Kick:** How hard each beat knocks the picture, up to 2 % of the picture. **Roll:** How much the picture tilts as it shakes. |
| Shatter | Breaks the picture into glass shards that fly apart on the beat. | **Shards:** Number of shards across the picture height, from 3 to 11. **Explode:** How far the shards fly apart. The beat and a kick push them out. **Edge:** Brightness of the neon lines along the cracks. **Spin:** How much the shards turn as they fly apart. |

## Glitch, retro and texture {#ref-retro}

These effects add the faults and the texture of old or broken video.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Glitch | Shifts rows of the picture sideways at random, like a broken signal. | **Amount:** How many rows are hit and how far they are shifted. **Block Size:** Number of rows the picture is cut into, from 6 to 60. A higher value gives more and thinner strips. **Rate:** How often the pattern changes, from 2 to 24 times per second. **Color Split:** Moves red and blue apart on the shifted rows, up to 3 % of the picture. |
| Block Glitch | Jumps square blocks of the picture to other places and swaps their colours, like a damaged digital picture. | **Amount:** Share of the blocks that are hit, up to 60 %. **Block Size:** Block size. The picture is 40 blocks high at 0 and 6 blocks high at 1. **Rate:** How often the pattern changes, from 2 to 20 times per second. |
| RGB Split | Pulls the red and the blue part of the picture apart. | **Amount:** How far red and blue move apart, up to 5 % of the picture. **Angle:** Direction of the shift, one full turn over the slider. **Beat Pulse:** On every beat the shift grows up to four times and then falls back. |
| Chromatic Aberration | Splits the colours towards the edge of the picture like a cheap lens. | **Amount:** How far red and blue are pulled apart. The split grows with the distance from the middle. **Falloff:** Low values split evenly with the distance. High values keep the middle clean and push the split to the edges. **Beat Pulse:** On every beat the split grows up to four times and then falls back. |
| Scanlines | Draws dark horizontal lines over the picture like a monitor. | **Density:** Number of lines, from 80 to 600. **Strength:** How dark the gaps between the lines are. **Scroll:** Moves the lines. 0.5 stands still. |
| VHS | Makes the picture look like a worn video tape. | **Distortion:** How much the lines wobble and how far the moving tracking band pushes them sideways. **Noise:** How much noise is mixed in. It is strongest in the tracking band. **Bleed:** How far red and blue bleed sideways, up to 1.2 % of the picture. **Tracking:** How fast the tracking band moves through the picture. |
| CRT | Makes the picture look like an old tube monitor. Outside the curved screen it is black. | **Curvature:** How much the screen bulges. It also darkens the corners. **Mask:** Strength of the red, green and blue stripe pattern. **Scanlines:** Strength of the dark lines. **Flicker:** Flicker of the brightness, up to 12 %. |
| Film Grain | Adds film grain. | **Amount:** How strong the grain is. **Size:** Grain size, from 1 to 4 pixels. **Color:** 0 gives grey grain, 1 gives coloured grain. **Flicker:** Flicker of the brightness 24 times per second, up to 15 % up or down. |
| Strobe | Flashes the picture in time with the beat. | **Rate:** Flashes per beat. The slider has five steps: every second beat, once, 2, 4 or 8 times per beat. **Duty:** How long each flash lasts, from 5 % to 50 % of its cycle. **Mode:** Below 0.5 the flash is white, from 0.5 up it is black. |

## Edges and outlines {#ref-edges}

These effects find the edges of the picture and draw them. To keep or cut the picture by its edges, see Edge Mask in [Chroma Key and Edge Mask](#effects/chroma-key-edge-mask).

| Effect | What it does | Sliders |
| --- | --- | --- |
| Edge Detect | Draws the edges of the picture and hides flat areas. | **Strength:** How strongly edges are boosted, from 1 to 16 times. **Keep Image:** Adds the original picture back. 0 shows only the edges. **Source Color:** 0 draws white edges, 1 draws the edges in the colours of the picture. |
| Neon Edge | Draws the edges of the picture as glowing neon lines on a dark copy of the picture. | **Strength:** How strongly edges are picked up, from 2 to 20 times. **Glow:** Width and brightness of the glow around the lines. **Hue:** Colour of the lines, chosen round the colour wheel. **Rainbow:** Mixes in colours that follow the brightness of the picture and move with time. |
| Line Art | Draws only the edges of the picture as white lines on black, like a pen drawing. | **Sensitivity:** How many edges become lines. Higher values find fainter edges. **Thickness:** Line width, from about 1 to 4 pixels. **Glow:** A soft glow round the lines. **Source Color:** 0 draws white lines, 1 draws the lines in the colours of the picture. |

## Effects drawn by the music {#ref-audio}

These two effects use the spectrum or the wave form of the music itself, not only its beat. They need music coming in, see [Audio and music](#audio).

| Effect | What it does | Sliders |
| --- | --- | --- |
| Oscilloscope | Draws the wave form of the music as a glowing line over the picture. | **Height:** How tall the wave is, from 10 % to 45 % of the picture height. **Thickness:** Thickness of the line. **Glow:** How far the glow around the line spreads. **Hue:** Colour of the line, chosen round the colour wheel. |
| Spectrum Warp | Pushes the picture up and down or sideways with the spectrum of the music. | **Amount:** How far the spectrum pushes the picture, up to 15 % of the picture. **Range:** How much of the spectrum is spread over the picture, from 40 % to 100 %. **Direction:** Below 0.5 the picture is pushed up and down along its width. From 0.5 up it is pushed sideways along its height. **Mirror:** From 0.5 up the spectrum is mirrored round the middle. |

## Effects with a 3D look {#ref-3d}

These effects build a three-dimensional look from the flat picture. They carry a [3D] mark in the effect list. They do not load a model or a 3D scene: every one of them is a shader that draws on the picture of its slot. Many of them show black outside the shape they draw, so put them where black is fine, for example on the lowest layer.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Perspective Plane | Lays the picture on a floor that runs away to a horizon and scrolls towards you. Above the horizon the picture is black. | **Horizon:** Height of the horizon line. **Zoom:** Scale of the floor pattern, from 1/2 to about 2.8 times. **Scroll:** How fast the floor moves towards you. 0.5 stands still, below moves it away. **Fog:** How far the picture fades into black near the horizon. |
| Tunnel Map | Wraps the picture round the walls of a tunnel that you fly through. | **Segments:** Number of picture copies round the tunnel: 2, 4, 6 or 8. **Depth:** Scale of the picture along the tunnel, between 1/2 and 2. **Speed:** Flying speed. 0.5 stands still, below flies backwards. **Twist:** Twist of the tunnel walls. 0.5 is neutral. |
| Fisheye | Bends the picture like a fisheye lens. Outside the lens it is black. | **Amount:** 0.5 is neutral. Above bulges the picture like a fisheye, below pinches it in. **Zoom:** 0.5 is neutral. The scale changes by a factor between 1/2 and 2. **Chromatic:** Colour fringes at the edge, up to 4 %. |
| Sphere Map | Wraps the picture round a ball that you look at. Outside the ball it is black. | **Radius:** Size of the ball, from 0.6 to 1.4. **Rotation:** Turns the ball by a fixed angle, one full turn over the slider. **Spin:** Turns the ball all the time. 0.5 stands still, below turns one way, above the other. **Light:** Strength of the shading and of the light rim. 0 shows the picture flat. |
| Cube Spin | Shows the picture on the six faces of a turning cube. Outside the cube it is black. | **Size:** Size of the cube, from 0.6 to 1.4. **Spin:** How fast the cube turns round its upright axis. 0 stands still. **Tilt:** Tilt of the cube. **Edges:** How strongly the edges of the faces are coloured. |
| Cylinder Wrap | Wraps the picture round a turning cylinder. Outside the cylinder it is black. | **Radius:** Radius of the cylinder, from 0.6 to 1.5. **Spin:** How fast the cylinder turns. 0.5 stands still, below turns one way, above the other. **Tilt:** Tilt of the cylinder. 0.5 is upright. **Height:** Height of the cylinder, from 0.9 to 1.6. |
| Floor Reflect | Squeezes the picture into the upper part of the screen and mirrors it in a rippling floor below. | **Horizon:** Height of the horizon, from 35 % to 75 % of the picture height. **Fade:** How far down the reflection reaches before it fades out. Higher values reach further. **Ripple:** Strength of the ripples in the reflection. **Blur:** How much the reflection blurs with distance. |
| Plane 3D | Tilts the picture like a flat card in space. Outside the card it is black. | **Tilt X:** Tilt forwards and back. 0.5 is upright, the range is about 70 degrees each way. **Tilt Y:** Turn left and right. 0.5 is facing you, the range is about 70 degrees each way. **Perspective:** Distance of the camera. Higher values move the camera away and flatten the perspective. **Swing:** How much the card swings by itself. 0 holds it still. |
| Crystal Tunnel | Flies you through a tunnel with flat crystal walls that show the picture. | **Facets:** Number of sides of the tunnel, from 3 to 12. **Depth:** Length of the picture along the tunnel, from 0.5 to 1.8. **Speed:** Flying speed. 0.5 stands still, below flies backwards. A kick pushes the tunnel forward a little. **Shine:** Brightness of the edges between the walls. |
| Mirror Corridor | Shows the picture on the floor, ceiling and walls of a long corridor that you move through. | **Width:** Width of the corridor, from 0.5 to 1.6. **Height:** Height of the corridor, from 0.4 to 1.4. **Speed:** Speed through the corridor. 0.5 stands still, below moves backwards. A kick pushes forward a little. **Fog:** How far the picture fades to black in the distance. Higher values show further. |
| Frame Tunnel | Shows a row of nested picture frames that shrink into the distance. | **Frames:** Number of frames, from 4 to 10. **Speed:** How fast the frames move towards you. 0 stands still. **Twist:** Turns each frame a little more than the one before. 0.5 is neutral. **Glow:** Brightness of the white outline of each frame. |
| Crystal Facets | Breaks the picture into moving crystal cells that each bend the picture a little differently. | **Cells:** Number of cells across the picture height, from 3 to 12. **Refraction:** How far each cell moves the picture, up to 12 % of the picture. **Edge:** Brightness of the lines between the cells. **Spin:** How fast the cell grid turns. 0.5 stands still. |
| Relief Light | Treats the brightness of the picture as height and lights the relief from a moving lamp. | **Height:** How high the relief is. **Light Angle:** Direction of the light, one full turn over the slider. **Shine:** Brightness of the shiny highlights. **Spin:** How fast the light circles. 0.5 stands still. |
| Glass Orb | Floats a glass ball over the picture. Inside the ball the picture is bent. | **Size:** Size of the ball, from 0.12 to 0.46 picture heights for the radius. **Refraction:** How the picture is bent. At 0 it is magnified, at 1 it is turned upside down like in a real glass ball, and near 0.5 the ball shows one colour only. **Move:** How far the ball wanders over the picture. 0 keeps it in the middle. **Shine:** Brightness of the highlights and of the rim. |
| Wormhole | Pulls the picture into a spiral tunnel with a glowing throat in the middle. | **Twist:** How much the tunnel twists. 0.5 is neutral. **Depth:** Length of the picture along the tunnel. **Speed:** Flying speed. 0.5 stands still, below flies backwards. A kick pushes forward a little. **Glow:** Brightness of the glow in the middle. |
| Carousel | Places copies of the picture as cards on a ring that turns round you. | **Cards:** Number of cards, from 3 to 10. **Spin:** How fast the ring turns. 0.5 stands still, below turns one way, above the other. **Radius:** Radius of the ring, from 0.8 to 1.7. **Tilt:** Tilt of the view. 0.5 looks straight at the ring. |
| Tilt Shift | Keeps one band of the picture sharp and blurs the rest, like a miniature photo. | **Focus:** Height of the sharp band, from 20 % to 80 % of the picture height. **Blur:** How strongly the picture blurs outside the band. **Band:** Width of the sharp band, from 2 % to 35 % of the picture height. **Saturate:** Adds colour and a little contrast. |
| Parallax Stack | Stacks copies of the picture in depth, each a little smaller, and sways them against each other. | **Layers:** Number of copies, from 3 to 8. **Spread:** How much smaller the deepest copy is, from 5 % to 55 %. **Sway:** How far the stack sways, up to 8 % of the picture. A kick adds to it. **Fade:** How much darker the deeper copies are. |
| Chrome Liquid | Turns the picture into a liquid chrome surface that reflects a studio sky. | **Height:** How strongly the brightness of the picture shapes the surface. **Env:** How strongly the reflections are coloured. **Shine:** Brightness and sharpness of the reflections. **Flow:** How strongly and how fast the surface ripples. |
| Image Terrain | Turns the picture into a landscape of hills, where bright parts are high, and flies over it. | **Height:** How high the hills are. **Tilt:** Tilt of the view, from about 3 to 26 degrees. **Fly:** Flying speed. 0.5 stands still, below flies backwards. A kick pushes forward a little. **Fog:** How far you can see. Higher values push the fog further away, so you see further. |
| Hyperspace | Stretches the picture into a zoom blur with star streaks that fly past, like a jump to light speed. | **Speed:** Speed of the zoom blur and of the streaks. A kick makes the blur stronger. **Streaks:** Length and brightness of the star streaks. **Chroma:** Colour fringe in the zoom blur, up to 3 %. **Flash:** Flash in the middle on a kick. |

## Glass effects {#glass-effects}

The two glass effects fill transparent areas, see [Transparent areas](#effects/effect-alpha).

| Effect | What it does | Sliders |
| --- | --- | --- |
| Frosted Glass | Blurs the picture like frosted glass with fine grain and a milky veil. | **Frost:** Blur, from 0.2 % to 3 % of the picture height. **Grain:** Fine grain and a small random shift of the picture. **Milk:** A bright veil that lifts the picture. **Beat Pulse:** On every beat the blur swells up to two and a half times and then falls back. |
| Prism Glass | Breaks the picture into prism facets that bend it and split its colours. | **Facets:** Number of facets across the picture height, from 3 to 14. **Refraction:** How far each facet bends the picture, from 0.4 % to 6 %. **Dispersion:** How strongly red and blue split at the bend. **Shine:** Brightness of the facet edges and highlights. The edges flash on the beat. |

## Feedback effects {#feedback-effects}

A feedback effect remembers the picture it made a moment ago and mixes it into the next one. That is how trails, echoes and tunnels are made. Trails and Hue Feedback are the older ones, and Time Echo, Motion Smear, Feedback Transform and Accumulate came later.

The half-lives of the newer effects are real seconds, measured from the time between two frames. A trail lasts as long at 30, 60 or 144 frames per second and holds still while the show is paused. Trails and Hue Feedback fade the old way unless Settings, Performance, Feedback has **Trails and Hue Feedback fade by time** switched on (off by default). Feedback pictures hold 8 bit colour, so a slow Trails can stop a few steps above black and leave a faint grey. The newer effects round at random and fade all the way to black.

The fade by time has two limits. A frame that takes longer than 0.1 seconds counts as 0.1 seconds, so after a hitch a trail stays brighter than the clock says. And at 60 frames per second and below, Trails and Hue Feedback still stop at a faint grey. **Exact fade by time** in the same place (off by default, greyed out while the fade by time is off) removes both for these two effects, but the picture then differs a little from the one without it, which is why it is off. This was measured on a software renderer and not on a graphics card.

**Freeze and Reset.** When a layer or the master has a feedback effect, the effect rack shows **Freeze feedback** and **Reset feedback**. Freeze holds every feedback picture where it is while the live picture is still drawn over it. Reset clears them at once. Freeze is not saved with the show. Both can be mapped to MIDI and OSC (`master/feedback-freeze` and `master/feedback-reset`) and appear in the web interface. Freeze does not hold the buffers of shader clips and shader filters, Reset clears those too.

**Memory.** Each feedback effect keeps one picture of the size of its layer. Settings, Performance, Feedback shows how many buffers are in use and how much memory they take. **Feedback budget** (256 MB at the start, at least 64 MB, 0 turns it off) is the most they may use together. When it is used up, a new buffer is made smaller (three quarters, half, down to a quarter of the picture) and the effect still works. If even that does not fit, the effect shows the live picture without trails until memory is free, and the page counts the refused buffers. **Reuse feedback buffers** keeps a released buffer for a few seconds, so that switching an effect off and on does not ask the graphics card for new memory.

> Warning: With the default budget a four layer show at 4K output can have feedback buffers that run smaller than the picture. Raise the budget if you have the memory, or lower the layer resolution.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Trails | Keeps the brightest parts of the earlier pictures, so moving things leave a trail. | **Feedback:** How much of the old picture stays. 0 means no trail. **Zoom:** 0.5 is neutral. Above, the trail grows outwards at every frame, below it shrinks to the middle. At most 6 % per frame. **Rotate:** 0.5 is neutral. Turns the trail at every frame, up to about 3 degrees. |
| Hue Feedback | A feedback effect: it keeps the earlier pictures and turns their colours a little at every frame, so trails change colour. | **Feedback:** How much of the old picture stays. 0 means no trail. **Zoom:** 0.5 is neutral. Above, the trail grows outwards, below it shrinks to the middle. **Twist:** 0.5 is neutral. Turns the trail and bends it with a slow wobble. **Hue Drift:** 0.5 is neutral. Turns the colour of the trail at every frame, up to about 10 degrees of hue. |
| Time Echo | A feedback effect: it leaves a fading copy of everything that moved. | **Half-life:** Time the copy needs to fade to half, from 0.04 to 3 seconds. **Distance:** How far the copy is pushed away, up to 10 % of the picture. **Angle:** Direction of the push, one full turn over the slider. **Softness:** Blurs the copy a little. |
| Motion Smear | A feedback effect: it blends the picture slowly towards the new one, so fast motion smears. | **Smear:** Half-life of the smear, from 0.01 to 1.2 seconds. **Slide:** How far the old picture slides, up to 3 % of the picture per frame at 60 frames per second. **Angle:** Direction of the slide, one full turn over the slider. **Detail:** Lets more of the sharp live picture through. |
| Feedback Transform | A feedback effect that makes a tunnel: the old picture is zoomed, turned and slid at every frame. | **Half-life:** Time the trails need to fade to half, from 0.05 to 4 seconds. **Zoom:** 0.5 is neutral. Above, the trails grow outwards, below they shrink to the middle. A kick adds a small zoom. **Rotate:** 0.5 is neutral. Turns the trails. **Drift:** 0.5 is neutral. Slides the trails along a direction that turns slowly. |
| Accumulate | A feedback effect that collects light over time, like a long photograph. | **Exposure:** Length of the window, from 0.1 to 10 seconds. **Mode:** Three equal parts: average, keep the brightest, and expose (builds up and can reach white). **Gain:** Makes the picture up to three times brighter before it is collected. **Kick Flush:** How strongly a kick wipes what was collected. 0 means never. |

## Vibrance, Channel Mask and Slit Scan {#vibrance-mask-slit}

Three effects at the end of the Effects list in the Library work a little differently from the rest.

Vibrance adds colour where there is little and leaves strong colours alone, so a picture gets livelier without turning garish. The Saturation of the master changes all colours by the same amount, Vibrance does not. Channel Mask cuts the picture by its own values. What is cut becomes transparent: the layers below show through, and on the lowest layer or in the master chain it shows as black. It cuts with the picture it sits on and does not load a second picture, so it is not the Mask effect of Resolume.

Slit Scan scrolls whole pixels, so the picture stays sharp and the distance after one second is the same at 30, 60 or 144 frames per second. It holds still while the show is paused, starts black and fills with the first seconds of the show. Like the feedback effects it keeps one picture per slot, follows the Feedback budget, stops with Freeze feedback and starts again with Reset feedback. If the budget has no room for the picture, the effect shows the live picture instead. If the budget makes the picture smaller, the scroll is no longer exact and the streaks blur quickly: raise the budget or lower the layer resolution. At the start budget the picture has the full size at 1080p and at 4K (one picture takes 31.6 MiB at 4K). This was checked on a software renderer, not on a graphics card.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Vibrance | Adds colour where there is little and leaves strong colours alone. | **Vibrance:** 0.5 changes nothing, higher adds colour, lower takes it away. **Protect Skin:** 0 treats skin tones like every other colour, 1 leaves them as they are. **Mix:** Blends the result with the picture before it. |
| Channel Mask | Cuts the picture by one of its own values. What is cut becomes transparent. | **Channel:** Five equal parts: Brightness, Red, Green, Blue and Alpha. **Threshold:** Where the cut is. **Softness:** How soft the edge of the cut is. **Invert:** From 0.5 up the kept and the cut part swap. |
| Slit Scan | Reads one column of the picture and scrolls it across the screen, so movement is drawn as a streak. | **Slit:** Where the column (or the row) is read. **Speed:** Scroll speed, from 0.02 to 2 picture widths per second. **Direction:** Four equal parts: left, right, up and down. |

## Chroma Key and Edge Mask {#chroma-key-edge-mask}

Two more effects are at the end of the Effects list in the Library. Both cut the picture they sit on and make what is cut transparent, so the layers below show through, and on the lowest layer or in the master chain it shows as black. Chroma Key judges a colour without its brightness, so a dark and a bright green are cut alike, and a half transparent picture keeps its transparency. It has no spill removal and no clean-up of the edge, so a person in front of a green screen can keep a green fringe. Both effects work with Opacity and Blend like every effect and look the same at every frame rate. They were compared with a calculation of the same formulas on a software renderer (at most 1 level of 255 apart), not on a graphics card.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Chroma Key | Cuts one colour out of the picture. What is cut becomes transparent. | **Hue:** The colour to cut, round the colour wheel. 0.33 is green, 0.66 is blue, 0 is red. **Tolerance:** How far from that colour a part may be before it stays. **Softness:** How soft the edge between cut and kept is. **Invert:** Keeps only that colour and cuts the rest. |
| Edge Mask | Keeps the picture only where it has edges. Flat areas become transparent. | **Threshold:** How strong an edge must be to stay. **Softness:** How soft the limit is. **Width:** How far apart the compared points are, from 1 to 6 pixels at 1080p. The width looks the same at other sizes. **Invert:** Keeps everything except the edges. |

## Person Key and Person Cutout {#person-effects}

Two effects use the person mask of the person detection, see [Finding people in the camera picture](#live-sources/person-detection). **Person Key** puts the person on a backdrop or the backdrop on the person. The area outside is not transparent, it is the backdrop. **Person Cutout** makes real transparency: the layer is visible only where the person is, and the layers below show through everywhere else. Person detection is experimental and off by default. While it is off, both effects let the picture pass unchanged. The mask follows the camera picture, so use them on an unscaled camera layer, and expect the mask to be up to about a fifth of a second old.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Person Key | Uses the person mask of the person detection to keep, replace or outline the person. It needs person detection to be on; otherwise the picture passes unchanged. | **Mode:** Four equal parts: the picture only where the person is, the picture only where the person is not, the person as a flat colour, and the outline of the person. **Softness:** Softness of the mask edge. In the outline mode it also sets the width of the line. **Backdrop:** From black (0) to a dark tint of the colour (1) for the area that is not shown. The area is not transparent. **Color:** The tint, chosen round the colour wheel. It colours the backdrop, the flat person and the outline. |
| Person Cutout | Keeps the layer only where the person is. Everywhere else it becomes transparent, so the layers below show through. It needs person detection to be on. | **Softness:** Softness of the edge of the cut. **Invert:** Shows the layer everywhere except where the person is. |

> Note: Both effects were tried with computer-made pictures and software rendering only, not with a real camera, real stage lights or a graphics card.

## Transform effects {#transform-effects}

Transform, Slice Transform and Smooth Transform move the picture instead of recolouring it. They are the same transform that a clip, a layer, a group and the master have, put into an effect slot, so you can place it anywhere in the chain, for example before a feedback effect. [Moving, scaling and turning pictures](#layers/transform) describes the values, the fit modes and the gizmo, and the file docs/TRANSFORM.md of the project has the details.

They show fields with real values in place of sliders from 0 to 1, and they have no Opacity, no Blend and no row for the music reaction. The values have no MIDI or OSC targets. A transform that sits at its neutral values draws nothing and costs nothing. Every value that is not neutral costs one more picture pass.

| Effect | What it does | Values |
| --- | --- | --- |
| Transform | Moves, scales and turns the picture at this place in the chain. | **Position X** and **Position Y** run from -200 % to 200 % of the picture, and positive Y moves up. **Scale** runs from 0.05 to 8 (with Link scale off there are Scale X and Scale Y). **Rotation** runs from -360 to 360 degrees. **Anchor X** and **Anchor Y** (0 to 1) set the point it turns and scales round. These are fields with real values, not sliders from 0 to 1. |
| Slice Transform | Puts the picture at this place in the chain into the rectangle of one slice of an output. | **Slice** chooses the slice, listed as Output 1 / Slice name. **Fit mode** is Fit, Fill, Stretch or Original size. Below them are the same fields as in Transform. |
| Smooth Transform | The Transform effect with a delay: the picture glides to the values instead of jumping. | **Glide:** **Glide** is the half-life of the glide, from 0 to 4 seconds (4 seconds times the square of the slider): 0 follows at once, 0.25 is 0.25 seconds, 0.5 is 1 second and 1 is 4 seconds. Below it are the same fields as in Transform. |

## Strokes {#strokes-effect}

Strokes repaints the picture with short brush strokes, like a quick painting. The strokes follow the edges of the picture, so outlines stay readable.

| Control | What it does |
| --- | --- |
| Brush Size | How wide a stroke is |
| Stroke Length | How long a stroke is drawn along the edges |
| Direction | The angle of the strokes in flat areas, where the picture has no edge to follow |
| Detail | How much of the fine structure of the picture shows through the strokes |

Under the sliders a list chooses the brush. Built-in brush draws soft bristles. A black and white PNG or JPEG from the masks folder paints with its white parts instead, stretched along each stroke, so a round dot gives dabs and a ragged line gives dry strokes. Masks folder opens that folder.

## Auto Mask {#auto-mask}

Auto Mask makes the dark parts of a picture transparent by themselves, so a clip on black lies over the layers below without a key. Threshold sets how bright a part must be to stay, Softness how soft the edge is, Invert keeps the dark parts instead, and Keep Colour at 0 turns what stays into white, for a mask on the next layer.

Like every effect it can react to the music, see [Reacting to the music](#effects/effect-react). It is drawn in one pass.

## Mask Blend {#mask-blend-effect}

Mask Blend cuts the picture with a black and white image. White keeps the picture, black makes it see-through and grey lets it shine through in part. Put the images into the folder `masks` of the data folder (PNG or JPEG, up to 16 MB each). The button Masks folder under the sliders opens it, and the list next to it chooses the image.

| Control | What it does |
| --- | --- |
| Amount | How strongly the image cuts. At zero nothing is cut |
| Invert | Swaps black and white |
| Softness | Blurs the edge of the mask |
| Scale | Makes the mask smaller or larger around the middle of the picture. At 0.50 it fills the picture, and outside a smaller mask the picture is cut away |

The image is saved by its file name. On another computer the file has to be in the masks folder there too. Until it is, the effect shows This image is not in the masks folder and lets the picture through. To use another layer as the mask instead of an image, see [Masking the layers below](#layers/layer-mask).

## Depth effects {#depth-effects}

Depth Blur, Depth Fog, Depth Displace, Depth Mask and Depth View use how far away each part of the picture is. NyrexVJ works that out from the flat picture with a small AI model, MiDaS v2.1 small. It is experimental and off by default. While it is off, the five effects let the picture through unchanged.

To switch it on, open Settings, Performance, Depth for effects and tick Work out depth for the depth effects (experimental). The model file is not part of NyrexVJ. It is 64 MB and has the MIT licence. The page shows its source, licence and size, and nothing is downloaded until you tick I agree that NyrexVJ connects to github.com once to download this file and press Download the model. NyrexVJ then checks the size and a fixed checksum and does not use a file that does not match. Nothing from your computer is sent.

| Effect | What it does |
| --- | --- |
| Depth Blur | Keeps one distance sharp and blurs what lies in front of it or behind it. Focus is the sharp distance, Range how deep the sharp zone is, Amount how strong the blur gets, Quality how smooth it is |
| Depth Fog | Lays a fog over the parts that are far away. Distance sets where the fog starts, Density how thick it gets, Hue and Brightness its colour |
| Depth Displace | Shifts near and far parts in different directions, which gives a flat picture a little room. Amount is the strength, Direction the angle, Center the distance that stays in place, Smooth how soft the shift is |
| Depth Mask | Keeps only the parts between two distances and makes the rest see-through. Near and Far set the two distances, Softness the edge, Invert swaps inside and outside |
| Depth View | Shows the depth itself, near in light and far in dark. Contrast spreads it, Colors turns the grey into a colour scale, Mix blends it with the picture |
| Depth Pixelation | Pixelates near and far parts with different cell sizes. Cells Near and Cells Far set the two sizes, Center where near turns into far, Smooth how soft the depth is taken |
| Depth Shift | Shifts the picture by its depth, with an optional colour split. Amount is the strength, Direction the angle, Split the distance that stays still, Colour Split pulls red and blue apart |

- The depth is relative. The nearest part of each picture is 1 and the farthest is 0, so the same distance can get another value when something comes closer to the camera.
- The model runs on the processor in its own thread, on a copy of 256 x 256 pixels. On the 2-core test computer one depth picture took about 0.46 seconds. Depth pictures per second (1 to 30, 5 at first) sets how often it tries; between two depth pictures the last one stays, so a fast mover trails behind. The page shows how long the last depth picture took.
- There is one depth picture at a time. With depth effects on several layers, the picture of the first one that is drawn is used for all of them, so put them on one layer or on the master.

> Note: The depth effects were tried only with computer-made pictures and a software renderer on one Linux computer. They were not tried on a graphics card, on Windows, with a camera or in an offline render, and how good the depth looks in a show is not known.

## Optical flow and flow effects {#effect-flow}

No effect in the list measures the motion of a video. **Flow Displace** pushes the picture round with a noise field that moves by itself and does not follow the motion in the picture. Optical flow, which measures how a video moves between two frames, is a setting for videos and not an effect. It can draw the pictures in between, add motion blur or show the measured motion, it is experimental and off by default, and it is described in [Smoother motion with optical flow](#video/video-flow).

## Your own effects {#own-effects}

Besides the built-in effects there are effects that you make or install yourself: node effects from the node editor (shown as Node: name) and ISF filters from your shader folder (shown as ISF: name). See [The node effect editor](#nodes) and [Your own shaders](#shaders). A plugin can add video effects too, see [Video effects](#plugins/plugin-effects). To keep a set of four effects together, save it as a chain, see [Effect chains](#generators/effect-chains).

# The Library {#library}

The Library is the tab of the Browser where you find everything you can play: clips for the cells, effects for the effect slots and the files your own scenes use. You search it, filter it, mark favorites, tag clips and replace a clip in all cells at once.

## Clips, effects and assets {#library-modes}

The Library tab of the Browser has three views. Clips lists everything you can put into a cell, Effects lists everything you can put into an effect slot, and Assets shows the files your own scenes can use. The three buttons at the top switch the view. The search field next to them finds items by name; in the Clips view it also finds tags. Hover the field to see a hint for the search words. In the Clips and Effects views a line at the bottom of the list says how many items are shown, for example 12 / 140 clips.

![The Library tab in the Clips view](library.webp)

## Filtering clips {#filters}

In the Clips view a row of 12 filter buttons narrows the list: All, 2D, 3D, Models, Scenes, Spout, Media, Shaders, Live, Generators, Favorites and Routing. The row wraps when the tab is narrow. The search field works on top of the filter, so a filter and a search word together show only clips that fit both.

| Filter | What it shows |
| --- | --- |
| All | Every clip that is in the list, including audio files |
| 2D | Every clip that is not a 3D clip, so generative clips, images, videos and shaders |
| 3D | Clips with real 3D content, such as the built-in meshes, models and scenes |
| Models | Your own .glb and .gltf files |
| Scenes | Scenes you made with the Clip Creator |
| Spout | The four Spout input clips |
| Media | Your images and videos |
| Shaders | Your own shader files and ISF generators |
| Live | NDI input, camera, stream and plugin source clips |
| Generators | Text clips and particle clips, including the built-in particle clips |
| Favorites | The clips you marked with a star, from all of the above |
| Routing | The clips that take a picture from inside the program, see [Video routing](#outputs/video-routing) |

Audio files from the media folder show up in All and 2D, and in Favorites when you marked them. Media shows images and videos only.

## What a tile shows {#library-tiles}

Every clip is a tile with its picture and its name. The tiles are as many per row as fit into the tab. On the tile you may see:

- A small mark **new** next to the name, or in a corner when the name is long, for clips that came with the current version. It goes away with the next minor version.
- A **badge** in the top right corner that tells the kind: Spout, NDI, Camera, Plugin, Stream, Audio, Video, Image, Text, Particles, Route or Feedback, or 3D for 3D clips.
- A small **diamond** at the top left for a favorite.
- A red band **File missing** when the clip has a path but the file is gone.
- A blue frame when the tile is part of a selection, see [Selecting several clips](#library/library-select).

Hold the pointer over a tile for a moment to see a tooltip with the name, the tags, the details of the file or scene (size, frame rate, duration, codec) and four reminders: a click puts the clip into the selected cell and plays it, Ctrl+click or Shift+click selects several clips, you can drag it onto any cell or column, and a right click offers more.

## Using a clip {#using-clips}

A click on a clip puts it into the selected cell and plays it. This start is always immediate: the launch grid of the Trigger window does not hold it back, because you asked for the clip right now. You can also drag it onto any cell, or onto a column header to put it into the selected layer of that column. A cell that gets a different clip this way starts with the default playback, transport and transform settings.

A right click on a tile opens a menu:

- **Put into the selected cell** names the cell, for example Layer 2, Column 5.
- **Put into the next free cell of** lists Layer 4 down to Layer 1 and uses the first empty cell of that layer from the left. When the layer has no free cell you get a message.
- **Add to favorites** or **Remove from favorites**, **Edit tags** and **Replace this clip everywhere**, described below.
- **Edit in the Clip Creator** for scenes you made yourself.

## Favorites and tags {#favorites-tags}

Right click a clip and choose Add to favorites. Favorites show a small diamond in the list and are all in the Favorites filter. Edit tags opens a small window where you type a word in the field New tag and press Enter or Add, for example `intro` or `red`. A clip can have 8 tags of up to 24 characters. If a tag does not fit you get a message. The window shows the tags of the clip as buttons, and a click on one removes it. Below, under Tags in your library, it lists up to 16 tags that other clips already use, so you can click one instead of typing it again.

A tag is stored in small letters, spaces become dashes, a leading `#` is dropped, and quotation marks and backslashes are removed. So `Red Glow` becomes `red-glow`.

The search field understands tags. Every word you type has to match, and a word matches when it is part of the name of the clip or part of one of its tags. Capital letters do not matter. `tag:red` finds only clips that have a tag that starts with `red`, and `is:fav` (also `is:favorite`) finds only favorites. You can combine them, for example `is:fav tag:intro glow`.

Favorites and tags are saved in `library_meta.json` in the data folder, next to your own files, and not inside presets. They belong to the name of the clip. If you rename a file, the new name starts without a star and without tags. A file that cannot be read is kept as `library_meta.json.damaged` and you start with an empty list. At most 4,096 clips can carry a star or tags. If saving fails, a message tells you and the log has the reason.

## Selecting several clips {#library-select}

Ctrl+click adds or removes a clip in the Library, Shift+click selects the range from the last clip you clicked, in the order of the list as it is filtered now. Selected tiles get a blue frame. A bar under the list says how many clips are selected, for example 3 clips selected, and offers these buttons:

- **Mark as favorite** and **Remove favorite** for all selected clips.
- **Clear selection**.
- A field **Tag** with the button **Add tag to all**. A message says how many clips were tagged.

A normal click clears the selection and puts the clip into the selected cell as before. A clip that the project names but that has no path and no file is not listed here, you find it in the [media manager](#video/media-manager).

## Replacing a clip everywhere {#replace-clip}

If you swap a video for a better version, you do not have to touch every cell. Right click the clip in the Library and choose Replace this clip everywhere, then pick the new clip. Every cell of every deck that plays the old clip then plays the new one. Layer, effect and mixing settings stay.

The menu item opens a small window with a short explanation, the tick Keep the playback settings of the cells, a search field and a list of the other clips. The search field understands the same words, `tag:` and `is:fav` as the Library, and the list shows all clips, whatever filter button is on. A click on a clip makes the replacement and closes the window.

Tick Keep the playback settings of the cells if you want the speed, loop and start of each cell to stay as they are. Without the tick the cells that change start with default playback, transport and transform settings. The message afterwards says how many cells now play the new clip. Undo (`Ctrl+Z`) takes the whole replacement back in one step.

Replacing is for a clip you still have. If a file is gone, the media manager can link a new file to the clip, see [Missing files and the media manager](#library/library-media).

## The Effects view {#library-effects}

The Effects view lists every effect that can go into an effect slot, in one column. A click adds the effect to the first free slot of the selected layer. If all four slots are used you get a message. You can also drag an effect onto a slot of any layer, group or the master. Other things you see:

- An effect that does not compile is shown in red, and its tooltip says why.
- Effects that came with the current version carry the small mark **new**, and 3D effects a **3D** badge at the right.
- The search field filters by name here.
- A right click offers **Add to layer 4** down to **Add to layer 1** and **Add to master**. For an effect made from nodes it also offers **Edit in the node editor**.
- The line at the bottom says how many effects are shown, for example 40 / 120 effects.

What the effects do is in [Effects](#effects).

## The Assets view {#library-assets}

Assets shows the files your own scenes and clips can use, in four lists with the size of each file at the right:

- **Models**: the model files. Files that are not .glb are greyed out, because only .glb files can be used in your own scenes.
- **Textures**: the files of the textures folder.
- **Images and videos**: your media files. A click puts the clip of that file into the selected cell. If the program has not seen the file yet, a message asks you to scan again first.
- **Your scenes**: scenes you saved in the Clip Creator. A click opens the scene in the Clip Creator.

At the top are the buttons **Models folder**, **Textures folder**, **Scenes folder** and **Media folder**, which open these folders, then **Scan again** and **Open Clip Creator**. An empty list says Nothing found.

## Files and folders {#library-files}

The bottom of the Clips view explains where your own files go and shows the path of each folder: 3D models (`.glb` or `.gltf`), images and videos (drag them onto the window or put them into the folder) and your own shaders (`.glsl`, `.frag` or `.fs`, changes are picked up when you save). The buttons are:

- **Open models folder**, **Open media folder** and **Open shaders folder**.
- **Create example shader**, which writes a small shader that you can open in any text editor.
- **Scan again**, which looks for new model files without a restart. Removed files stay in the list until the next start.
- **Open Clip Creator**, which builds your own 3D scenes from shapes, models, lights and audio reactions.

[Files and the data folder](#files) shows where those folders are on your computer.

## Missing files and the media manager {#library-media}

A clip keeps its place in the project when its file is gone. In the Library its tile shows File missing, and in the Clip window an orange note says so. The cell keeps its settings and plays again as soon as a file with that name is back in the media folder. A clip that the project names but that never had a path is not listed in the Library at all.

The media manager is under Timeline, Media manager.... It has four tabs:

| Tab | What it does |
| --- | --- |
| Missing | Lists clips without a file, with where they are used, and links a file or a whole folder of files to them |
| Duplicates | Finds files that are the same and lets you use one clip everywhere |
| Collect | Checks and copies the media of the project into one folder, for example for a USB stick |
| Folders | Adds up to 8 extra folders that are searched for images, videos and audio files |

The tabs, the limits and the safety rules (nothing is ever deleted, moved or overwritten) are in [Media manager](#video/media-manager). The two bars for many clips and many cells are described in [Selecting several clips](#library/library-select) and in [Selecting and changing many cells](#clip-grid/cell-selection).

## Packs and shows {#library-packs}

A community package carries presets, shaders, node effects, masks, venue setups or a plugin that somebody made for others, and a show package carries your whole show with its media. How to install, export and import them is in [Community packages](#presets/community-packages) and [Show packages](#presets/show-packages).

# Presets and sessions {#presets}

A preset saves how your decks look, and the session is what NyrexVJ keeps for you between two runs. This chapter also covers the packages that bring a show or other people's work to your computer: show packages, community packages and the import of a Resolume composition (ResoPort). It ends with Undo, Copy and Paste.

## Factory looks {#factory-looks}

The Presets tab starts with the factory looks. There are 26, and each is one deck: Neon Club, Hyperdrive, Neon Cathedral, Chrome Meltdown, Shatter Storm, Mandala Machine, Terrain Flight, Tesseract Club, Feedback Galaxy, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube and Pop Art. A click loads the look into the current deck and sets the tempo to the tempo of the look. A right click gives Load into current deck and Load into deck, which changes only that deck and leaves the tempo alone. Undo takes a look back, but not the tempo.

The button Fill the decks with factory looks puts 16 of them into the 16 decks, from Hyperdrive in deck 1 to Cyber Rain in deck 16, a quick way to have something for every mood.

> Warning: Fill the decks with factory looks replaces all 16 decks of the open composition and does not ask first. Save your own work as a preset before you use it.

![The Presets tab with the factory looks](presets.webp)

## Your own presets {#own-presets}

Under Save current look, type a name and press Save. The list My presets shows what you saved. A click loads a preset, and a right click gives Overwrite with current and Delete. File, Save as preset... only takes you to this tab. A preset is a small file in the `presets` folder, so you can copy it to another computer. A name can have up to 64 bytes. The characters `\ / : * ? " < >` become an underscore, and saving under a name that exists replaces that preset without asking.

A preset holds every deck in use with its name, layers, cells, clips, effects, colours, groups and master, the macros and LFOs, the crossfader and the clip sound mixer, the tempo, the beats per bar and the picture size. It does not hold files, the library, the timeline, the cue list or the output setup. It knows a clip only by its name. A media file that is not in your library leaves a missing clip in its cell, which plays again once you link the file, and any other unknown clip leaves the cell empty. The message after loading says how many things could not be loaded, and the log names them. A preset from a newer version of NyrexVJ is refused. Loading replaces the open composition, and Undo brings back the decks and layers, but not the name, the tempo or the picture size.

## The session {#session}

Besides presets, NyrexVJ keeps a session: the state of the program as you left it, in `autosave.json`. On the next start it opens exactly like that, unless you turn off Restore last session on start in Settings, General, or start with `--fresh`. After a crash the old session is not loaded by itself. The window Recover your work opens instead, see [Autosave and recovery](#files/data-autosave).

The session is written when you close the program and every 30 seconds while something changed, but not during an offline render and not in a second NyrexVJ that started while another one ran. A rotating set of the last ten autosaves is kept in the folder `recovery`, with a new one at most every two minutes. A Clip Creator scene that you did not save is kept there too.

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

**Opening a package.** Use File, Import show package, type the path and press Check package, or drop a `.nyxshow` file on the NyrexVJ window, which checks it at once. The check is a dry run. It tells you, file by file, what would happen: will be added, already here and the same, you have a different file, not in the package, or the name cannot be used. It also compares the space needed with the space that is free, and Import stays off when it is too little. Nothing is changed until you press Import.

If a file with the same name is already on your computer you choose what happens:

- Keep mine leaves your file alone. This is the default.
- Keep both copies the new file under a name such as `loop (2).mp4` and changes the show to use it. A shader that points to a renamed clip only gets a warning.
- Replace mine, save it first copies your file to the `show_backups` folder and then replaces it.

Two more ticks, Also replace my cue list and Also replace my timeline, are off by default. A replaced cue list or timeline is used after the next start of NyrexVJ.

When the import is done you see how many files were added, renamed, replaced and kept. Open the show makes it the current show, and Open the folder with the saved files shows your old files if you chose Replace. If anything goes wrong halfway, everything is put back as it was and the window says so.

**Clips that are missing.** If a clip or effect of the show is not in the package and not on your computer, its cell stays empty and the window lists it. NyrexVJ never puts a different clip there. If the files are on a drive you have, use Find missing files: point to a folder, for example the original media drive, and NyrexVJ searches it. NyrexVJ looks at most 6 folder levels deep and at 20,000 entries. Only files that are exactly the same as the ones the package knew are ticked. A file that only has the same name is shown, not ticked, and marked that its content cannot be checked, so you decide. Press Copy the ticked files to bring them in.

**Safety.** A package is only data. Every file in it has a checksum that is checked before anything is moved into place. File names must be plain names without folders, and the folder is chosen by the kind of file, so a package cannot write outside the data folder. Only the usual file endings of each kind are accepted, every kind has a size limit (a package holds at most 4,096 files and 16 GiB), and files are stored without compression, so a small package cannot unpack into something huge. A package from a newer version of NyrexVJ, a package that is cut off or damaged (The package is cut off) and a package with anything that does not add up is refused, and nothing on your computer is changed.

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

**What can stop an installation.** A package that was made for other versions of NyrexVJ, a package that needs another package you have not installed, a package that needs a newer version of another package than you have, a package that would break a package you already have, a file that another package owns, a folder that sits where a file should go, and a plugin that has the same name as one you have, that is still switched on, or that does not fit because the plugins folder is full (16 at most). Each of these is explained in plain words in the window and nothing is installed until it is solved.

**Files that differ.** If you already have a file with the same name but other content, the installation does not go on until you choose. Keep my files leaves yours alone and does not install the package's copy. Replace my files, mine are saved first moves yours to the `package_backups` folder and then puts the new one in place. A file that is exactly the same is left alone.

**Older versions and updates.** If a newer version of the package is already installed, the window says so and asks you to tick Install the older version anyway. If you install a newer version, it is an update: the old files of the package that the new version no longer has are moved to the backup, and files you changed yourself stay where they are. If something goes wrong halfway, everything is put back as it was and the window says so.

**Shaders.** A shader is a small program that runs on your graphics card. A faulty one can make the picture stutter or freeze. The window tells you how many shader files a package has. Only install shaders from authors you trust.

**Plugins.** A package can hold a plugin. A plugin is a program that runs inside NyrexVJ with the same rights as NyrexVJ, so the window asks you to tick I trust the author and want to install this plugin, and does not go on without it. Even then the plugin is only copied. It stays switched off until you switch it on yourself in Settings, Plugins, where the usual safety rules apply: the time budget, the crash marker and safe mode. A package can never switch a plugin on, and a plugin that was stopped for crashing stays stopped. A plugin has to be switched off before you update or remove it. `--no-plugins` still switches all plugins off for a run.

**Seeing and removing what is installed.** The Installed tab (File, Community packages...) lists the packages with their version, author and licence and the files that belong to each. Remove... moves the files of a package to the `package_backups` folder instead of deleting them. A file you changed after installing it stays. A package that another package needs cannot be removed. Open backup folder shows what was moved.

**Making a package.** The Create tab packs a folder. The folder needs a `pack.json` with the id, name, version and licence, and can have the folders `presets`, `shaders`, `nodes`, `masks`, `venues` and `plugin`, a `preview.png` and a `LICENSE.txt`. The id uses lower case letters, digits and `-`, `_` or `.`, and the version has up to four numbers such as `1.2`. Dependencies list the ids and the oldest version of other packages the package needs. Type the folder and where the package should be saved, tick Replace the file if it exists when a package of that name is already there, and press Create package. Problems in the folder are listed and nothing is written until they are fixed. A package holds at most 256 files and 256 MiB. Videos, models and scene packs do not go into a community package, use a show package for them.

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

ResoPort reads a composition that Resolume saved (a file that ends in `.avc`) and builds a NyrexVJ composition from it. Open it with File, Import Resolume composition (ResoPort)..., or drop an `.avc` file onto the NyrexVJ window. The file and the media are only read, never written.

1. Type or paste the path of the `.avc` file. If the media of the composition lie in another place, enter that folder in the second field. Press Check file. Nothing changes yet.
2. Read the report. It says which Resolume version made the file, how many clips will be imported and what will not be: media that were not found, files that NyrexVJ cannot play, generators, clips from other sources, effects, layers beyond the fourth, decks beyond the sixteenth, clips outside the four layers and eight columns, and a picture size that NyrexVJ does not have. The list Conflicts, cells that are not placed and values taken over by name only names every blend mode that is taken over by its name only, every cell that cannot be placed (up to 64 lines, the rest is counted), a tempo outside 40 to 240 BPM and deck names that are cut to 40 bytes, so that nothing is approximated without a line. Decks to import lets you untick decks, Everything in the file that is not imported lists every effect with its values and every kind of element that was not read, and Save report writes all of it without importing.
3. Choose the mode. Replace the open composition is the default. Add the decks to the open composition puts the chosen decks into free deck slots and keeps the tempo and the picture size of the open composition. When there are not enough free decks, nothing is added. Save as a new preset, keep the open composition leaves the open composition alone.
4. Press Import. The media that were found are copied into the library, files with the same content once. If Save a backup of the open composition as a preset is ticked (it is by default, for Replace and Add), the composition as it was is then saved as the preset `ResoPort backup <date time>`, and if that fails, the copy is undone and nothing else changes. Then the composition is built and a report is saved. Cancel stops the copy and removes only the files that this import made. The newest five backups are kept.

**What is taken over:** media clips (videos and images) at the same layer and column, with their names as the labels of the cells, the opacity and blend mode of each layer, up to two layer groups of the first four layers with their opacity and blend mode, the names of the decks, the name of the composition, the tempo (only when the file has one between 40 and 240 BPM, which the files that were read do not, so the tempo of the open composition stays) and the picture size (when NyrexVJ has the same size). A clip whose file was not found keeps a missing clip with its file name, which plays when you link the file in the media manager. **What is approximate:** only Alpha and Add are known from real files. The other fourteen blend modes that NyrexVJ knows (Normal, Over, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge and Linear Burn) are taken over by their name and marked approximate, and a name that NyrexVJ does not know becomes Normal and is named. Position X and Scale of the transforms are only listed, unless you tick Also take over values that are only approximate (position, scale, text clips) (off at first). Even then they are taken over only where the same transform sets no Position Y, rotation or anchor, because nothing in the files shows what those mean. The same option turns a Resolume text generator (Text Block, Text Animator) into a NyrexVJ text clip with the same text. Only the text is taken over: font, size, position, rotation, colours and outline are the defaults of a text clip and are listed in the report. The text clip is a new file in the texts folder of your library and stays there after Undo. **What is not taken over:** effects (also on a layer group, and an FFGL plugin effect is only named, and you can add it again yourself through the [FFGL plugins](#shaders/ffgl-plugins)), generators other than text, clips from other sources, parameter envelopes, groups beyond the second, Position Y, rotation, anchors, the clip transport, loop, speed, reverse, quantize, trigger, fit and every other Resolume setting, such as outputs, slices, MIDI, OSC and DMX. They are counted in the report so that you know what is missing, and nothing is guessed.

ResoPort looks for each medium next to the `.avc` file, at the path that Resolume recorded and in the extra folder. A medium that is not found leaves a missing clip in its cell; put the media next to the file and check again. If several files have the same name, the window shows up to 16 candidates and you choose, and nothing is picked by guessing. A medium outside those folders is not copied unless you tick Also copy media from outside the composition folder. A link with the name of a media file is not used, so copy the file itself. DXV movies are copied like any other file and then handled by the DXV to HAP setting, see [DXV videos](#video/dxv). That was not tried with a real DXV file from Resolume. After the import the library converts media that need another codec in the background. ResoPort does not wait for that, so Imported means that a clip is in the library, not that it is ready to play.

> **Import replaces the composition that is open**, like loading a preset. One Undo brings back the clips, layers, groups and deck names, and for Replace also the name, the tempo and the picture size. After the import the window offers Restore the composition from before the import, which is a step that Undo takes back and which is kept in memory only until the next import. The preset `ResoPort backup ...` is the copy on disk, and a loaded preset gets the name of the preset. Media that were copied into the library stay after an Undo.

A report is saved after every import and by Save report. The reports are files named `<date time> <name>.json` and `.txt` in the folder `resoport-reports` of the data folder (File, Open data folder), and the newest 20 are kept. They name the version of the Resolume file, how every kind of object was handled (exact, approximate or not supported, with the reason), the result for every cell, the effects with their values, and the kinds of elements that were not read. They also hold the paths of your media as Resolume recorded them, which may contain your user name, so read a report before you send it. Nothing in it is run. What a Resolume file becomes is described in docs/RESOPORT.md, and docs/RESOPORT_MAPPING.md and docs/RESOPORT_EFFECTS.md list every field.

**Check a file from the command line.** `NyrexVJ --resoport-check "show.avc"` reads the file, looks for its media next to it (add `--resoport-media "folder"` for every other folder), writes the same two report files as an import (to `--resoport-out "folder"` if you give one) and prints the counts and the list of conflicts. It imports nothing. Exit code 0 means that the report was written, 1 that the file could not be read. It was run on Linux, and on Windows a command prompt may show nothing, but the report files are written either way. docs/RESOPORT_MEASUREMENT.md has the steps and a report sheet for running your own show through it.

**Pack files, avc2 files and archives.** ResoPort reads `.avc` files up to 192 MiB, and since 0.121.0 also an archive named `.zip`, `.tar`, `.tar.xz` or `.txz` whose content fits the name and that holds exactly one `.avc`. Such an archive is unpacked into a temporary folder in the data folder (`resoport-import-staging`) with the same rules as the listing: a path that leaves the folder, a link, a device name, more than 20,000 entries, more than 1 GiB unpacked, a file that compresses more than 200 to 1 or too little free disk space stops the whole archive and nothing is unpacked. The `.avc` inside is then checked like a file of its own, and the media are searched in the whole archive first. When you import, the media are copied into the library as always, so nothing points into the temporary folder; the folder is removed when you check another file or close NyrexVJ, and one left by a crash is removed after an hour. An archive with no `.avc` or with several is refused with that reason. A file that ends in `.pack` or `.avc2` is never unpacked, even when it is a zip, because the format is not documented and nobody has checked it against a real file; neither is an archive of another kind (7z, rar, gzip alone) or an archive with another name. The ResoPort window then says so, shows what kind of container the first bytes of the file show and what to do, and changes nothing. To use such a file, save the composition from Resolume as an `.avc` file, or unpack it with another program. List the contents (nothing is imported), or `NyrexVJ --resoport-inspect FILE`, prints the files inside with their sizes. Read the list before you send it to anyone, because folder names can show a client or a venue.

> Note: ResoPort was written from two real Resolume files (Arena 7.22.4 and a file made by a script that names 7.29.0), a few sample files of Arena 7.22 and test files. It was not tried on a large show composition, on other versions of Resolume or on Windows. Check the result before you rely on it, and tell the maintainers what it got wrong.

## Undo and redo {#undo}

Edit, Undo and Redo, or `Ctrl+Z` and `Ctrl+Y` (`Ctrl+Shift+Z` also redoes), step through your changes to sliders, clips, effects, groups, LFOs, deck settings and decks. In the timeline and the node editor the same keys work on their own history while those windows have the focus.

- **What a step holds.** A step is the set of changes you made between two pauses of 0.35 seconds, or one action that changes many things at once: Move or Copy of selected cells, Settings for all selected clips, Use the marked clip everywhere, Replace a clip everywhere, Apply of an effect chain, a paste, and a change of the order of the effects. One Ctrl+Z takes such an action back as a whole.
- **Only what you changed.** Undo puts back the parts that the step changed (a layer, a group, the master, an LFO, the deck settings, a deck name) and only where the part still has the value that the step left. A part that was changed again later, by you in a later step or by someone else in a shared session, stays as it is, and the message names how many parts were kept. If nothing in a step can be put back, the step is dropped and the next Ctrl+Z goes one step further.
- **Not part of undo.** Playing a clip, triggering a column, clearing a layer, the crossfader, the macro knobs, the strips of the clip sound mixer and the tempo are performance actions. Changes of settings, mappings and saved presets are not steps either. Undo and Redo never start or stop a clip, and they never undo the clip that is playing: the playing column of every layer stays as it is.
- **Files are never touched.** A step only moves references in the project. Undo does not delete, move or rename a media file, and it does not add or remove an entry of the library. If a step would put back a clip that is not in the library any more, that cell stays empty.
- **How far back.** Up to 64 steps and about 16 MB of memory. The history is not saved: closing the program forgets it, and a saved project does not change because of it. Loading a preset, a project, a look, the factory bank or a show is one step that you can undo, but not its name, tempo or picture size.
- **Only on the main window.** Undo, Redo, Copy and Paste work while the deck, layer, master and library windows have the focus. They are off while a text field is active, while the Clip Creator, the node editor or the timeline has the focus, and while the program waits for a new shortcut. MIDI, OSC, DMX and the control interface have no target for Undo, Redo, Copy or Paste, so a controller can never take your work back by accident.

## Copy, paste and change the order {#clipboard}

- **Cell.** Right click a cell, Copy cell, or select it and press `Ctrl+C`. The cell goes to the clipboard with its clip, loop, speed, trigger settings and clip transform. Right click another cell, Paste cell, or select it and press `Ctrl+V`.
- **Layer.** Right click the name of a layer in the deck, Copy layer or Paste layer. The whole layer is copied with its clips, settings and effects, and a paste replaces the layer that you chose. The playing column of the target layer stays if it still has a clip there and stops otherwise.
- **Effect.** Right click the effect list of a slot, Copy effect or Paste effect. Paste effect replaces that slot. `Ctrl+V` puts a copied effect into the first empty slot of the selected layer and says so if all four slots are in use.
- **Order of the effects.** Drag the tick box of a slot (in the flat look the small arrow at the left) onto another slot, or use Move up and Move down in the right click menu. The effects before and after move along, and Ctrl+Z puts them back.
- **Moving a cell.** Drag a cell onto another cell as before to copy only the clip. Hold `Shift` while you drop to move the cell with its settings; whatever was in the target cell is replaced. A cell that is playing stops when it is moved.
- **What is on the clipboard.** Plain text that starts with `nyrexvj-clipboard`, so you can also paste it into a text editor to look at it or keep it. It holds clip names, not files. A paste into another project leaves a cell empty if its clip is not in that library and says how many; a single cell whose clip is not in the library is refused. The paste never adds a clip to the library, never copies a file and checks every value against its range. Text that is not from NyrexVJ, from a newer version or larger than 1 MiB is refused with a message and changes nothing.
# The Master window {#master}

The Master window holds the controls that act on the whole picture of a deck: the level and Blackout, the size of the picture, the crossfader and the layer groups, a colour grade, audio reactions, macros and LFOs, the master effects and a transform.

## Level and blackout {#level-blackout}

Level at the top is the brightness of the final picture from 0 to 1, a master fader. Blackout turns the whole picture black at once and back again, also with the key `B`. It is the emergency stop of your show and it is available by MIDI and OSC as well.

Level, the colour grade and Blackout are applied last, after the master effects. The program keeps drawing while Blackout is on, so clips and feedback trails go on running and the picture is where you left it when you switch Blackout off again.

The same two controls are at other places, and they are the same values:

- The fader **V** and the button **B** in the **Comp** block of the layer strip, see [The composition block](#clip-grid/composition-strip). The menu of that block calls the button Bypass all.
- The section **Master level** of the Status window: a Level slider, the value in dB (the word -inf when the level is 0) and a Blackout button.
- The control ids `master/level` and `master/blackout`, for MIDI, OSC, the web interface, the timeline and the event graph.

The fader **M** in the Comp block is stored with the master as well. It multiplies the opacity of every layer and the level of all sound, and 1.0 changes nothing.

![The Master window with level, blackout, resolution and the colour grade](master-window.webp)

## Resolution {#resolution}

The Resolution list sets the size of the final picture: 960 x 540, 1280 x 720, 1920 x 1080 (the default), 2560 x 1440 or 3840 x 2160. A smaller size is easier on the graphics card; 3840 x 2160 has four times the pixels of 1920 x 1080 and needs about four times the graphics memory and fill rate, so try it on your graphics card before a show. A project saved with 3840 x 2160 opens as 1920 x 1080 in an older version. The output windows scale the picture to their own size, so the resolution here is the quality of what is rendered.

## Grade, reactions and effects {#master-sections}

Below Level, Blackout and Resolution the window has seven sections. Click a header to open or close it. Audio reactivity and Effects are open when you first see the window.

| Section | Open at first | What it holds |
| --- | --- | --- |
| Mixer | no | The crossfader between bus A and bus B, its curve and the monitor |
| Groups | no | Group 1 and Group 2 with a bus, opacity, blend mode, bypass and four effect slots each |
| Grade | no | Hue, Saturation, Brightness and Contrast for the whole picture, and Reset grade |
| Audio reactivity | yes | Two slots that move the master level or the grade with the music |
| Macros and LFOs | no | The eight macro sliders and the four LFOs |
| Effects | yes | The four master effect slots |
| Transform | no | Move, scale and turn the whole picture |

Level, Grade, Audio reactivity, Effects, Transform and the groups are saved with the deck, so every deck has its own. The resolution, the crossfader and the macros and LFOs are the same in every deck.

The sections that need more room are described one by one below.

## Mixer {#master-mixer}

The Mixer section blends two sets of layers against each other. Put layers on bus A or bus B in the Layer window, see [Buses, groups and the crossfader](#layers/crossfader-mixer).

- **Crossfader** is a slider from 0 to 1 and starts at 0.5. At the left only bus A shows, at the right only bus B. Layers on the neutral bus are not touched. The buttons **To A** and **To B** put it to 0 or to 1 at once.
- **Curve** has four choices: Linear, Constant power, Both in the middle and Hard cut. Linear is the first and the default.
- **Neutral layers under A and B** moves the neutral layers from over the mix to under it.
- **Monitor** shows three small pictures, A, B and Mix. They are only drawn while the tick is on. While the mix is not in use, because no layer is on bus A or B, the section tells you to assign layers instead.

The position and the curve belong to the whole composition and do not change when you switch decks. A deck transition and the crossfader are separate things.

## Groups {#master-groups}

Group 1 and Group 2 are folded headers. Each group holds:

- **Bus**: Neutral (the default), Bus A or Bus B. A layer in the group takes this bus.
- **Opacity** from 0 to 1 (default 1) and **Blend**, the same 23 modes as for a layer, Normal at first.
- **B**, the bypass button. A bypassed group is skipped.
- Four effect slots, the same rack as in the Effects section. They act on the layers of the group together.
- A **Transform** section, the same as below.

A layer joins a group in the Layer window. The groups belong to the deck, unlike the crossfader.

## Reactions, macros and LFOs {#master-react}

**Audio reactivity** has two slots. Each slot takes a source, a target and an amount. The source list starts with Off, then the bands of the music, the LFOs, the macros, Beat, Bar and the other sources that are switched on. The amount goes from 0 to 1 and starts at 0.5. On the master the targets are **Level**, Hue, Brightness and Saturation. Scale and Speed are not offered here. Sources and what they mean are explained in [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation).

**Macros and LFOs** has two parts. The eight macros, Macro 1 to Macro 8, are sliders from 0 to 1, and Reset macros puts them to 0. A macro does nothing until you choose it as the source of a reaction slot, on the master or on a layer or in an effect. The four LFOs each have a shape (Sine, Triangle, Saw, Square, Random or Smooth random), a rate (from 1/4 beat to 32 beats, 4 beats at first), a Phase from 0 to 1 and a small bar that shows the value right now. The line under them reminds you that the sources Beat and Bar rise from 0 to 1 over one beat and over one bar. Macros and LFOs are the same in every deck.

## Master effects and transform {#master-fx-transform}

The four master effect slots work on the finished mix of the deck, after the layers and before Level and Grade. They are the same rack as the layer effects, with the same opacity, blend and sound reaction for each effect, see [Effect slots](#effects/slots).

The Transform section moves, scales and turns the whole picture before the master effects. It has Position X and Y (minus 200 to 200 percent of the picture), Scale (0.05 to 8, with Link scale to keep the proportions), Rotation (minus 360 to 360 degrees), Anchor X and Y (0 to 1, the point the picture turns around) and Reset transform. There is no Fit mode here, that belongs to the Clip transform. More in [Moving, scaling and turning pictures](#layers/transform).

> Tip: Use the master effects for things that should always be on, like a slight bloom or a vignette, and the layer effects for the looks you change during the show.

# Audio and music {#audio}

## Choosing a source {#sources}

Choose the source in the Audio input section of the Status window, or in Settings, Audio, or the Audio menu.

| Source | What it listens to |
| --- | --- |
| System audio | Whatever your computer plays, for example Rekordbox, Serato, Spotify or a browser. On Linux this is System audio (default output) and every monitor source of PulseAudio or PipeWire |
| Input | A microphone or a line-in. On Linux Default input and every other PulseAudio or PipeWire source |
| Demo signal | A built-in beat, so you can build looks without music |
| Off | Nothing. Clips and effects follow the BPM clock instead |

The Audio window is a tab in the tab bar of the Browser. It shows the live spectrum, the meters for Bass, Mid, High and Level, the beat detection and a detected tempo. If the chosen device delivers no sound for a few seconds, the Status window and the status bar say so and suggest to play something or to pick another source.

![The Audio window with the spectrum and the Bass, Mid, High and Level meters](audio-tab.webp)

## Devices on each system {#devices}

The same list shows in the Audio input section of the Status window, in Settings, Audio and in the Audio menu. An entry reads System audio: name for what a device plays and Input: name for what it records. Refresh devices in the Audio menu scans again, for example after you plugged in an interface. A device that you chose comes back at the next start; if it is not there, NyrexVJ writes that to its log and does not connect it. The demo signal is a built-in beat that follows the tempo of the BPM field. It makes no sound and is not remembered. Start with `--audio-demo` to get it every time, see [The command line](#cli/cli-common).

- **Windows.** Every playback device is listed as System audio and is captured with WASAPI loopback, so you can listen to what that device plays without a cable. Every recording device is listed as an Input.
- **Linux.** NyrexVJ captures through PulseAudio or PipeWire. It loads the libraries `libpulse-simple.so.0` and `libpulse.so.0` while it runs, so the program starts even when they are missing. The list begins with Default input and System audio (default output), then come the other sources of the system. A source whose name ends in `.monitor` counts as System audio, every other source as an Input. These names stay in English in a German interface. If a library is missing or no sound server runs, the message reads "PulseAudio is not available (libpulse-simple.so.0 not found). Install PulseAudio or PipeWire with its PulseAudio server." The environment variable `NYREXVJ_PULSE_LIB` can name the library file to use instead.
- **Other systems.** Capturing from a device is not built. Choosing one says that audio capture is only available on Windows. Off and the demo signal still work.

> Note: on Linux the Audio window still ends with a line that says that capturing from devices is only available on Windows. That line is out of date there, capturing works through PulseAudio or PipeWire. The choice of Left or Right on a real PulseAudio or Windows device has not been measured yet.

## Analysis settings {#analysis}

Gain raises or lowers the level that the analysis sees, Smoothing makes the bands calmer, and Beat sensitivity decides how easily a beat is found. They are in the Audio window and in Settings, Audio. If the meters hit the top all the time, lower the gain; if the beat is found in every sound, lower the sensitivity.

Detected tempo shows the estimate, and Use takes it over as the tempo. Sync BPM to audio keeps the tempo locked to the detected beat all the time. It works best with music that has a clear kick. For a steady show with a DJ it is often better to tap the tempo yourself or to follow a clock, see [Show sync and timecode](#sync).

The same page has a section **Beat tracking** with three more things. The box **Beat tracking** chooses the method: **Classic** is the detector that was always there, **Improved** adds a tracker that finds the tempo from every hit of the last ten seconds, so one missing kick does not break it. It shows whether it is locked, the tempo confidence and the beat confidence, and while it is locked the beats come on a steady grid that goes on through a short break and stops after a second and a half of silence. Classic stays the default, and with it nothing is different from the version before.

With Improved on, **Audio latency** (-250 to +250 ms) moves the beats earlier with a positive value and later with a negative one. Use it when your audio interface or a loopback is late, and look at the picture next to the sound until they agree. **Bass and mid split** and **Mid and high split** move the borders of the three bands, 150 Hz and 2000 Hz at the start, for both methods. **Channel** chooses Mix, Left or Right for devices that have two channels; the box is grey for the demo signal and for inputs that cannot do it, and a change restarts the capture of the device.

> Note: the tracker was tested with synthetic tracks and not yet with real DJ mixes or on Windows. A track without a steady beat gets a low confidence, and below a quarter of it the beats come from the classic detection again.

![The Audio page of the settings](settings-audio.webp)

## What the analysis measures {#how-it-hears}

NyrexVJ cuts the sound into blocks of 2048 samples and looks at the spectrum of each block. These are the values that come out. All of them lie between 0 and 1, and they are what every audio row and every audio source in the program uses.

| Value | What it is |
| --- | --- |
| Spectrum | 128 bars from about 30 Hz to 16 kHz, drawn in the Audio window |
| Bass, Mid, High | The loudest bar of the spectrum inside each of the three bands, looked at up to 10 kHz. The bands meet at 150 Hz and 2000 Hz at the start |
| Level | The loudness of the last moments (RMS) after Gain. 0 is about minus 60 dB, 1 is about minus 5 dB |
| Kick | A pulse that jumps to 1 when a hit is found in the low bass (below 200 Hz) and falls back by itself, to about a third after 0.2 seconds |
| Tempo | The detected tempo in BPM with its confidence in percent, and a beat flag for the beat clock |

The spectrum and the three bands adapt to the loudness of the music. A louder sound is followed within a fraction of a second, a quieter one over several seconds, and a very quiet sound is boosted by at most about 2.2 times. So the bands fill the same range for a quiet and for a loud track, and Gain matters less for them than for Level, which follows Gain directly. A band rises within about 12 ms and falls back more slowly: the time constant is 0.04 seconds plus 0.3 seconds times Smoothing, which is 0.19 seconds at the start value of 0.5.

With Classic, two kicks closer than about a quarter of a second count as one. With Improved, as long as the tracker is locked, Kick fires on its steady grid and not on single hits, so it keeps its time through a short break.

Both methods look for a tempo between about 80 and 180 BPM. Music that is slower or faster shows up at half or double that tempo. If the show wants the other one, press /2 or x2 next to the BPM field. Classic needs at least seven kicks and shows a tempo only when it is at least 50 percent sure. Improved locks at 40 percent confidence and lets go below 25 percent. With Improved, the beat clock takes the tempo of the audio only while the tempo confidence is above 55 percent.

## All audio settings at a glance {#audio-reference}

These settings belong to the program, not to a project, so they stay the same when you open another project.

| Setting | Choices | At the start |
| --- | --- | --- |
| Audio source | Off, Demo signal or one device | Off, or the device of the last session |
| Gain | 0.1 to 8, logarithmic slider | 1.00 |
| Smoothing | 0 to 1 | 0.50 |
| Beat sensitivity | 0 to 1 | 0.50 |
| Sync BPM to audio | on or off | off |
| Beat tracking | Classic, Improved | Classic |
| Audio latency | minus 250 to plus 250 ms, only with Improved | 0 ms |
| Channel | Mix, Left, Right | Mix |
| Bass and mid split | 60 to 400 Hz | 150 Hz |
| Mid and high split | 800 to 6000 Hz, kept at least 200 Hz above the other split | 2000 Hz |
| Gain of an extra input | 0.1 to 8, logarithmic slider | 1.00 |
| In mix | on or off, for every input | on |
| Drives the show | Input 1 to 4 or Mix of all inputs | Input 1 |
| Recorder source | Input 1 to 4 or Mix of all inputs | Input 1 |
| Connect lost devices again | on or off | on |

## More inputs and a mix {#multi-input}

Up to four audio inputs can run at the same time, for example the mixer of the DJ, a microphone and the system audio. Input 1 is the one you already use and keeps its settings. Open **More inputs and mix** in the Audio window or in Settings, Audio, pick a device for Input 2, 3 or 4 and set its **Gain**. Switch an input off with Off. The choice is kept for the next start.

Two choices say what each input does:

- **Drives the show** is the input, or the mix of all inputs, that the rows Bass, Mid, High, Level and Kick follow. The show also takes its tempo and beats from it (Detected tempo and Sync BPM to audio).
- **Recorder source** is the input that goes into a recording. It cannot be changed while a recording runs.

Every input also has five sources of its own, **Audio 1 Bass** to **Audio 4 Kick** (Bass, Mid, High, Level and Kick for each of the four inputs). They are in every list of sources after Person count and always follow their own input, whatever Drives the show says. So a microphone can move one effect while the music moves another. An input that is off or lost gives 0. An offline render never uses them, because it does not listen to a live device.

**In mix** decides whether an input goes into the mix. The mix puts the inputs together at 48 kHz. Two devices never run on exactly the same clock, so the program speeds one of them up or slows it down by up to 2 percent to keep a small buffer of about 60 milliseconds filled, and converts with a simple method. That is good for the analysis. For the best sound in a recording choose one input as the Recorder source: it is written with the sample rate of the device, while a recording of the mix is written at 48 kHz.

With **Connect lost devices again** on (the default), the program looks for a device that is lost or not plugged in while the show goes on and connects it when it is there, after 1, 2, 4 and 8 seconds and then every 15 seconds. The picture never waits for it. Half a second after an input is lost its bands go to 0, and when it was the input that drives the show, the show follows the BPM clock until the device is back. A device that you chose in the last session and that is not plugged in now is kept and connects when it appears.

> Note: several inputs were tested with simulated devices and with the demo signal, not yet with several real devices, a real USB interface that is unplugged or on Windows.

## Where the tempo comes from {#beat-sources}

The audio analysis is one of several ways to get a tempo. Everything that follows the beat reads one beat clock, and Settings, Sync decides which source feeds it, see [One beat clock](#sync/sync-clock). With a DJ program or a controller in the chain, one of the other sources is often steadier than the analysis.

| Source | What it gives | Explained in |
| --- | --- | --- |
| Tap tempo | The tempo and the beat from your hand | [Tap, Resync and the tempo limits](#modulation/tempo-details) |
| Audio analysis | The detected tempo and, with Improved, a steady beat grid | This chapter |
| MIDI clock | Tempo, start, stop and song position from a DJ program, a drum machine or a DAW | [MIDI clock](#sync/midi-clock) |
| Timecode | A position from LTC or MTC | [Timecode](#sync/timecode) |
| Pro DJ Link | The beats of DJ players in your network, listen only | [Pro DJ Link](#sync/prodjlink) |
| Mixxx | Tempo and beat of a Mixxx deck, over a small script and a virtual MIDI port | [Mixxx](#sync/mixxx) |
| Ableton Link | Tempo and the position in the bar of every Link program in the network. The official download has no Link inside | [Ableton Link](#sync/ableton-link) and [The Link bridge](#sync/link-bridge) |
| Sync plugin | What a plugin of the category sync.provider reports | [Plugin sync](#sync/plugin-sync) |
| StageLinq | Nothing. NyrexVJ only lists Denon DJ devices and does not read their beat | [StageLinq](#sync/stagelinq) |
| Another NyrexVJ | Beat, tempo and show state of a master PC | [Network sync](#sync/sync-network) |

The Use button next to Detected tempo takes the tempo over once, and Sync BPM to audio keeps taking it. Both put it into the same range, 40 to 240 BPM.

## Sound from clips {#clip-audio}

Video clips and audio files can play their own sound through your sound card. That is a different thing from the audio input. It is an output, it is off by default and the analysis never hears it. It has a mixer for the four layers, two groups and the master, with level, mute, solo, a three band equalizer, a filter and, on the groups and the master, a compressor, a delay and a reverb. Open it with Timeline, Clip sound.... Everything about it is in [Clip sound](#video/clip-sound), and the technical details are in docs/CLIP_AUDIO.md.

To let the visuals react to the sound of a clip, choose System audio of the same output as an input. The Clip sound window warns when an audio input listens to the output that the clip sound plays on, because a knob that moves a sound level from an audio band could then feed back.

## Making visuals react {#making-react}

Reactivity is set in three places:

- The Layer window has two slots that move opacity, scale, speed, hue, brightness or saturation with a band.
- The Master window has the same slots for the final picture.
- Every effect slot has a band and a mode, see [Effects](#effects/effect-react).

Bass, Mid, High and Level are the strength of those parts of the spectrum from 0 to 1, Kick is a short pulse on the bass beats. Choose Bass for slow breathing, Kick for hits, High for sparkle.

Some clips draw the real sound: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp and the Oscilloscope effect show the real spectrum or waveform. Without an audio source they run on a virtual beat that follows the BPM.

> Warning: System audio capture listens to everything your computer plays, including notifications. Close chat programs and mute system sounds before a show.

## When something does not work {#audio-problems}

- **The meters do not move.** After about three seconds of silence on a device the Audio input section of the Status window says "No sound is arriving on this device. Play something on this output or pick another source." and the status bar shows Audio: No signal in orange. For System audio, play something on that very output, not on another one. For an Input, check the level of the input in the system and whether it is muted. Then choose Demo signal: if the meters move there, the program is fine and the device is the cause.
- **The device is gone.** The Audio input section of the Status window says "The audio device is no longer available." for input 1 and "Waiting for the device. It connects again by itself." for the others. With Connect lost devices again on, NyrexVJ tries again, see [More inputs and a mix](#audio/multi-input).
- **The tempo reads Listening for the beat....** Classic needs at least seven kicks before it names a tempo, and only when it is at least half sure. Music without a clear kick in the low bass, or with only a soft pad, may never get one. Try Improved, raise Beat sensitivity or tap the tempo.
- **The tempo is half or double.** The analysis looks between about 80 and 180 BPM. Press /2 or x2 next to the BPM field.
- **A beat is found in every sound.** Lower Beat sensitivity.
- **The beat comes too early or too late.** With Improved, change Audio latency. To move the whole beat clock, whatever its source, use Latency in Settings, Sync.
- **The Left or Right choice changes nothing.** The box is grey for the demo signal and for inputs that cannot split channels. After a change the device capture restarts.
- **Everything reacts to a notification sound.** System audio hears all of it. Choose an Input instead, or mute the system sounds.

> Tip: if a look does not react, first check a source in the slot, then the amount, then the audio, see [What a slot does](#modulation/slots). A slot with an amount of 0 or the source Off does nothing.

# Macros, LFOs and the beat grid {#modulation}

## Sources besides the music {#more-sources}

Every place that can follow Bass, Mid, High, Level or Kick, which are the two slots of a layer, the master and every effect slot, can follow three more kinds of source.

| Source | Value |
| --- | --- |
| Macro 1 to 8 | The position of a knob that you turn by hand |
| LFO 1 to 4 | A tempo synced oscillator |
| Beat | A ramp from 0 to 1 over one beat |
| Bar | A ramp from 0 to 1 over one bar |

## Every source in the lists {#all-sources}

A source is a value from 0 to 1 that a slot, a Dashboard knob or an effect can follow. The drop-down boxes list the sources in groups with a line between them. Some groups only show up when they can give a value. A slot that already uses a hidden source keeps it.

| Group | Sources | What they give | Shown |
| --- | --- | --- | --- |
| Music | Bass, Mid, High, Level, Kick | The analysis of the input that Drives the show, see [What the analysis measures](#audio/how-it-hears). With no audio on, a virtual beat that follows the BPM stands in | Always |
| Audio inputs | Audio 1 Bass to Audio 4 Kick | The same five values for each of the four inputs, see [More inputs and a mix](#audio/multi-input) | For an input that is switched on |
| Movement | LFO 1 to 4, Macro 1 to 8 | The LFOs and the macros further down | Always |
| Beat | Beat, Bar | A ramp from 0 to 1 over one beat and over one bar. The bar is as long as Beats per bar in the Trigger window | Always |
| Timecode | TC second, TC minute | A ramp from 0 to 1 over every second and over every minute of the timecode. 0 while no timecode runs | Always |
| Plugins | Plugin 1 to 8 | A number from 0 to 1 that a plugin gives, see [Plugins](#plugins) | For a slot that has a source chosen in Settings, Plugins |
| People | Person present, Person X, Person Y, Person size, Person motion, Person count | The six numbers of the person detection, see [Finding people in the camera picture](#live-sources/person-detection) | While person detection is on |
| Mixxx | Mixxx crossfader, Mixxx playing, Mixxx cue | Values from a Mixxx deck, see [Mixxx](#sync/mixxx) | While Follow Mixxx is on |

## What a slot does {#slots}

Every layer has two audio reactivity slots in its window, and the Master window has two for the final picture. A slot has a source, a target and an amount slider from 0 to 1. The source is multiplied by the amount and the result is added to the value of the slider that you set by hand. The slider is the base. A slot only pushes the value up, never down. With the source on Off or the amount at 0 the slot does nothing.

| Target | What is added | The result stays between |
| --- | --- | --- |
| Opacity (called Level on the master) | the value | 0 and 1 |
| Scale | 1.5 times the value | 0.25 and 4 |
| Speed | 3 times the value | 0.1 and 6 |
| Hue | 0.5 times the value | minus 0.5 and plus 0.5 |
| Brightness | 0.4 times the value | minus 0.5 and plus 0.5 |
| Saturation | the value | 0 and 2 |

The master has no Scale and no Speed. An example: the opacity slider of a layer is at 0.6, the slot says Kick, Opacity and an amount of 0.4. On every kick the opacity jumps to 1.0 (0.6 plus 0.4) and falls back to 0.6. Effects have their own band and mode, see [Effects](#effects/effect-react).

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

## Control targets {#control-targets}

A control target is one thing that can be moved from outside: a slider, a switch or a trigger. Each has a name made of parts with slashes, such as `master/level` or `layer/2/opacity`. MIDI, OSC, the web page, the Show timeline, the cue list, event automation, DJ show automation and the Dashboard all move the same targets, so a control that has a target works in all of them. The OSC address of a target is its name with `/nyrex/` in front, for example `/nyrex/layer/2/opacity`, and Settings, Control lists them all, see [Control](#control).

There are three kinds. A **slider** takes a value from 0 to 1. A **switch** is on from one half up. A **trigger** fires once and has no value.

| Family | Names | Kind |
| --- | --- | --- |
| Master | `master/level`, `master/mix`, `master/bpm`, `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Slider |
| Master switches | `master/blackout`, `master/feedback-freeze` | Switch |
| Master triggers | `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Trigger |
| Macros | `macro/1` to `macro/8` | Slider |
| Decks and columns | `deck/1` to `deck/16`, `deck/next`, `deck/previous`, `column/1` to `column/8` | Trigger |
| Layer sliders | `layer/1/opacity` to `layer/4/opacity`, and the same for `speed`, `scale`, `mix`, `transition-time`, `hue`, `saturation`, `brightness`, `contrast`, `camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z` and `world-yaw` | Slider |
| Layer switches | `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | Switch |
| Layer triggers | `layer/L/clear`, `layer/L/previous`, `layer/L/next`, `layer/L/clip/1` to `layer/L/clip/8` | Trigger |
| Effects | `layer/L/fx/S/enable` (switch), `layer/L/fx/S/opacity` and `layer/L/fx/S/param/P` (sliders), the same under `master/fx/S/` | Switch and slider |
| Mixer | `mixer/crossfader` (slider), `mixer/to-a` and `mixer/to-b` (triggers) | Slider and trigger |
| Clip sound | `sound/layer/1` to `4`, `sound/group/1` and `2` and `sound/master`, each with `level`, `mute` and (not on the master) `solo`, plus the effect settings, see [Clip sound](#video/clip-sound) | Slider and switch |

L is the layer from 1 to 4, S the effect slot from 1 to 4 and P the parameter from 1 to 4. A knob of the Dashboard and a lane of the Show timeline cannot move a trigger, and no lane and no rule can move `master/bpm`.

## LFOs {#lfos}

An LFO is a repeating movement. NyrexVJ has four, with the shapes Sine, Triangle, Saw, Square, Random and Smooth random. The cycle runs from a quarter beat to 32 beats, and the phase sets where in its cycle the LFO starts. Because an LFO counts beats, Tap, Resync, Pause and the tempo move it along and a sweep never drifts off the beat.

## LFO shapes and rates {#lfo-details}

The LFOs are in the Master window under Macros and LFOs, which is closed at the start. Each of the four has a shape, a rate, a Phase slider and a bar that shows its value right now. The value always runs from 0 to 1.

| Shape | One cycle |
| --- | --- |
| Sine | Smooth, from 0 up to 1 and back to 0. It starts at 0 |
| Triangle | Straight up to 1 and straight back down |
| Saw | Straight up from 0 to 1, then back to 0 at once |
| Square | 1 for the first half of the cycle, then 0 |
| Random | A new random value at the start of every cycle, held until the next one |
| Smooth random | Glides from one random value to the next over the cycle |

The rate is the length of one cycle in beats: 1/4, 1/2, 1, 2, 4 (the start value), 8, 16 or 32 beats. Phase from 0 to 1 moves the start inside the cycle, so 0.25 starts a quarter of the way in. Every LFO has its own random sequence, so LFO 1 and LFO 2 never copy each other. The random values are fixed by the cycle number and not by chance, so after Resync the sequence starts again from its first value. The LFOs, with their shape, rate and phase, are shared in a collaboration session.

## Tempo and the beat clock {#tempo}

In the transport bar you find the BPM field with the buttons minus, plus, /2 and x2, then Tap and Resync, then Play, Pause and Stop. Tap sets the tempo from your taps, also with the `Space` key. Resync restarts the beat count at 1, which is useful when the picture is off by a beat. Play lets the clock run again, Pause freezes the tempo clock and all clip motion, and Stop pauses and restarts the beat count at 1. The tempo can also come from the audio, from MIDI clock, from timecode, from Pro DJ Link or from Ableton Link, see [Show sync and timecode](#sync).

## Tap, Resync and the tempo limits {#tempo-details}

The tempo is always between 40 and 240 BPM. That holds for the BPM field, for the minus and plus buttons (one BPM per click), for /2 and x2 (they stop at the limits) and for every sync source. A source that reports a tempo outside that range is not followed for its tempo.

Tap uses your last taps, at most five, and takes the average gap between them. Two taps give a first tempo and more taps make it steadier. A pause of more than 2 seconds starts a new series. Every tap also moves the beat count to the nearest whole beat. Resync sets the count back to the first beat of a bar. Next to the buttons the bar shows for example Beat 3/4 (the beat inside the bar and the beats per bar), one segment for every beat of the bar that fills as the beat goes by, and Phase, the position inside the beat from 0 to 1. In a narrow window parts of the bar hide: /2 and x2, Resync, the beat counter and the Transition boxes show only when there is room.

## The beat grid {#beat-grid}

The beat grid is in the Trigger window, under Beat grid.

- Beats per bar, from 2 to 8, sets how long a bar is.
- Nudge with the buttons for earlier and later moves the grid by a sixteenth of a beat. Use them when your beat is slightly off the music.
- Snap to beat aligns the grid to the nearest beat without changing the count.
- Bar start here makes the nearest beat the first beat of a bar.

> Tip: When the visuals hit in the wrong place of the bar, press Bar start here exactly on the downbeat of your music.

## More in the Trigger window {#trigger-more}

Beats per bar belongs to the project and is shared in a collaboration session. Quantize under Clip start holds a clip, a column or a deck back until the next beat, bar, 2 bars or 4 bars, and Off starts it at once, see [Starting on the beat](#clip-grid/quantize). While an audio source is on, a section Tempo shows Sync BPM to audio and the detected tempo. Where the tempo can come from is listed in [Where the tempo comes from](#audio/beat-sources).

## Rules that react to events {#event-rules}

A source follows a value all the time. A rule waits for an event first and then moves a control. Event automation (Timeline, Event automation...) watches events such as every beat, every bar, a control that changes, a beat from the audio or a timecode that is lost, and then moves a control after a delay, a condition, a gate or a counter. It moves the same control targets as the Dashboard and the Show timeline, see [Control targets](#modulation/control-targets). The rules are off until you set the mode to Dry run or Live. The nodes, the limits and who wins are in [Event automation](#timeline/timeline-events).

Use a source in a slot when a value should follow a signal, like a layer that breathes with the bass. Use a rule when something should happen at a moment, like the next deck on every fourth bar.

# Video and image clips {#video}

Images and videos are clips like any other: they go into any cell, take effects and blend modes and react to the music. This chapter says which files work, what FFmpeg has to do with it, what the playback controls do, how a video reaches the screen, how much video memory it needs and what to check when a file does not play.

## Adding files {#add-media}

Put images and videos into the media folder, or drag them onto the NyrexVJ window. The Library has a button that opens the media folder, and Scan again looks at it once more after you copied files in by hand. Dragged files are copied into the folder in the background, up to 256 MiB each, and appear in the Library under Media. A second file with the same name but other content gets a number, as in `name (2).png`. The same file twice is added once.

| Kind | File types | Clip name |
| --- | --- | --- |
| Image | PNG, JPG, JPEG, BMP, TGA, GIF (first frame only) | `Image: ` and the file name without its ending |
| Video | MP4, MOV, M4V, MKV, AVI, WEBM | `Video: ` and the file name without its ending |
| Audio | WAV, MP3, FLAC, OGG, Opus, M4A, AAC | `Audio: ` and the file name without its ending |

The ending of the file name decides the kind, and capital letters do not matter. At most 128 media clips are listed, and separately 128 audio clips. A preset keeps the name of the clip, so it works again as long as a file with that name is in the media folder. Audio clips have a sound and no picture, see [Clip sound](#video/clip-sound).

Images with transparency keep it, so a logo with soft edges lies over the layers below without a halo. The picture is fitted into the layer with its own proportions and nothing is stretched. The Scale slider zooms it. The sound of videos plays only when you turn on [Clip sound](#video/clip-sound).

## Formats and codecs {#formats}

The ending of a file name only says that a file is a video. Whether it plays depends on what is inside. NyrexVJ plays what the FFmpeg libraries on your computer can decode, so the list of codecs depends on the FFmpeg build you use. The ready-made build that NyrexVJ can download for you is an LGPL build, see [FFmpeg](#video/ffmpeg).

| Codec | How it plays | Good to know |
| --- | --- | --- |
| HAP, HAP Alpha, HAP Q | The compressed pictures go to the graphics card as they are | The cheapest route: almost no processor time and little video memory. It needs a graphics card with S3TC textures, which NyrexVJ checks at the start. HAP Q with transparency is not supported |
| H.264, HEVC (also 10 bit), AV1 | The graphics card or the processor decodes, see [Choosing the video decoder](#video/decoder) | Tried with test clips, 8 to 16 bit and the chroma formats 4:2:0, 4:2:2 and 4:4:4 are handled |
| VP9 | Like H.264 | Plays when your FFmpeg build decodes it. No VP9 clip was among the test clips |
| ProRes (also 4444 with alpha) | The processor decodes | The graphics card is never asked. Tried with a clip that has alpha |
| DXV (Resolume) | The processor decodes | Costs much processor time, so make a HAP copy, see [DXV videos](#video/dxv) |
| DNxHD, DNxHR, CineForm | The processor decodes | The graphics card is never asked. Whether they play depends on your FFmpeg build |

The picture that goes into the effects is at most 1920 pixels on its longer side. A larger video is decoded in full and scaled down, on the graphics card when the colour conversion runs there. A video that is larger than 16384 pixels on a side is refused with the message "the video size is not supported".

NyrexVJ reads the colour matrix (601, 709 or 2020), the range (limited or full) and the bit depth from the file. Without a matrix tag, a picture of 720 lines or more counts as 709 and a smaller one as 601. The position of the colour samples (chroma siting) is not read. HDR files (PQ or HLG) are detected, and what happens to them is in [HDR videos](#color/color-hdr).

The frame rate can be constant or variable, and every picture is shown from its own time. A video with 30 frames per second on a 60 Hz output shows every picture twice. Optical flow can draw the pictures in between, see [Smoother motion with optical flow](#video/video-flow).

> Tip: For shows, HAP is the safest choice. It needs the least processor time, and it plays backwards cheaply. If you use H.264 or HEVC, export at the size of your output. For backwards playback and scrubbing, export with a key frame at least every 12 pictures, for example `ffmpeg -i in.mp4 -c:v libx264 -g 12 out.mp4`. The file gets a little bigger, and going backwards gets much cheaper.

## FFmpeg {#ffmpeg}

Video clips need the FFmpeg libraries. NyrexVJ does not contain FFmpeg and does not link it. It loads the libraries when it runs, so the program starts and works without them. Without FFmpeg, video clips, the conversion of DXV videos, recording and cameras are missing, and everything else works.

If the libraries are missing, a video cell shows "Load failed" in the Clip window, and the window says "Video clips need the FFmpeg libraries". It lists the exact file names that this NyrexVJ needs and the folder where they belong, and it has three buttons: Set up FFmpeg opens Settings, Performance, Open FFmpeg folder opens the folder, and Check again looks once more. You do not need to restart. In Settings, Performance, the section FFmpeg has a table with FFmpeg libraries, DXV decoder, HAP encoder and QuickTime (MOV) writer. Each says Works or Missing, with the version, the licence and the place it was loaded from.

The button Download and set up FFmpeg downloads a ready-made LGPL build. Nothing is downloaded unless you press it, not after an update and not when NyrexVJ finds a DXV video. Every step shows a progress bar, and you can cancel it:

1. The checksum list of the release is loaded and must contain the file that is about to come.
2. The build is downloaded over HTTPS from the release of the [BtbN FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) project on GitHub. Only addresses of that release are accepted, and the download may be at most 400 MB.
3. The SHA-256 of the download is compared with the published value. A different value stops the setup and nothing is installed.
4. The archive is unpacked into a temporary folder. Only the five libraries and the licence file are taken out. Unsafe paths, links and encrypted entries are refused.
5. The licence file must be the LGPL text, and the build must not say that it was configured with GPL or non-free parts. Otherwise nothing is installed.
6. The folder moves into the NyrexVJ data folder as `ffmpeg`. A folder with that name that was already there is kept as `ffmpeg.previous`.
7. The libraries are loaded and checked again, so the video clips work without a restart.

An FFmpeg that is already installed is never touched. The setup writes only into the data folder, and NyrexVJ looks into that folder first. To remove the libraries, delete the `ffmpeg` folder there.

Set up by hand works too: press Set up by hand in Settings, Performance, FFmpeg, get a shared LGPL build of FFmpeg 8.1, copy its libraries into the `ffmpeg` folder of the data folder (Open FFmpeg folder shows it) or next to the program, and press Check again. On Windows these five files are needed. The versions in the names must match what NyrexVJ was built with, which is why the Clip window always lists the exact names.

```
avutil-60.dll  swscale-9.dll  avcodec-62.dll  avformat-62.dll  swresample-6.dll
```

On Linux the libraries are looked for in the folder that `NYREXVJ_FFMPEG_DIR` names (when it is set), in the `ffmpeg` folder of the data folder, in an `ffmpeg` folder next to the program, in the folder of the program and finally on the system library path. The FFmpeg packages of your distribution work when their version numbers match the list in the Clip window.

The ready-made download exists for FFmpeg 8.1, for Windows and Linux on x64 and ARM64. A NyrexVJ that someone built against an older FFmpeg gets the message that no ready-made build matches, and the manual way is the one to use. It is tried so far on Linux x64 only: the Windows download, loading the libraries on Windows, the ARM64 packages and the package for FFmpeg 9.0 were never run.

> Note: The checksum shows that the file is the one that the release lists. It does not prove that the publisher is honest, and the builds are not signed. If that matters to you, use the manual setup with a build that you checked yourself. The details are in docs/FFMPEG.md.

## Playback controls {#playback}

Every video cell has its own play head. The settings belong to the cell, which is the clip in one column of one layer, and they are saved in the preset. So the same video can run forwards in one column and backwards in another. A preset without these settings plays as before: forwards, the whole video, loop. In the Clip window you find these controls in the section Playback:

| Control | What it does |
| --- | --- |
| Play and Pause | Starts and stops the video. Pause sets the clip speed to 0 and keeps the picture, Play sets it to 1 |
| Step back one frame and Step forward one frame | Moves one picture |
| The position slider | Shows the position as time and frame number. Dragging it jumps to exactly that picture: the decoder goes to the key frame before it and decodes up to it, so you get the right picture, not the nearest key frame |
| In point and Out point | Limit the part of the video that plays. Drag the values, or press Set here to take the current position. An Out point at the end of the video means to the end |
| Loop mode | Loop, Ping-pong (forwards, then backwards), Once, hold last frame, or Once, then disappear (the layer shows nothing after the end), or Random jumps (see below the table) |
| Clip speed and Reverse | From minus 4 to plus 4 times. Negative values play backwards, Reverse flips the sign |
| Clip length in beats | Off, or 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64 or 128 beats. The range from In to Out then plays in exactly this many beats and follows the tempo of the deck |
| Reset playback | Back to the defaults for this cell. It shows only when something was changed |

With Random jumps the play head plays on at the clip speed and jumps to a random place every so often. Jump every sets how often, from a quarter beat to 64 beats, and Jump distance how far a jump may go, as a share of the range from In to Out; at 100 percent it can land anywhere. Duration, under Clip length in beats while that is Off, shows how long one run from In to Out takes at the clip speed. Typing a time there sets the clip speed to match.

The layer clock still decides when a clip starts. A clip starts again at its In point when you trigger it, and the layer Speed, Tap and Pause still move it. The clip speed is multiplied with the layer speed. With Clip length in beats the video stays on the beat when you change the BPM, tap or nudge.

Backwards playback needs more work. HAP and other formats with a key frame on every picture go backwards one picture at a time. H.264, HEVC, AV1 and VP9 only store a whole picture at their key frames, so for backwards the decoder goes to a key frame before the time it needs, decodes forwards into a ring of 6 to 16 pictures and shows them in the opposite order. A video with a key frame every 10 seconds can need up to 10 seconds of decoding for each piece of 6 to 16 pictures. That only keeps up on a computer that decodes much faster than real time. If it cannot keep up, the nearest picture that is not newer than the wanted time stays on screen, and the picture never waits. The video monitor shows when a clip plays backwards and how many pictures are buffered.

- A clip that plays in several layers at once shares one decoder. With the same settings and the same trigger time this does no harm. With different positions or directions the pictures of the layers can jump. For two positions of the same video at once, put two copies of the file with different names into the media folder.
- Ping-pong and backwards loops start the backwards piece again at the turning point. A slow decoder can show a short stutter there.
- Only video clips have these controls. Images, shader clips and 3D scenes have no play head.

## Clip sound {#clip-sound}

Video clips and audio files can play their sound through NyrexVJ. It is off by default and changes neither the picture nor the analysis of your music. Open it with Timeline, Clip sound....

**Turning it on.** Tick Play sound from clips and choose the Sound output. Default output follows the choice of your system. A video then plays its sound whenever it plays on a layer. An audio file in the media folder (WAV, MP3, FLAC, OGG, Opus, M4A or AAC) shows up in the Library as `Audio: name`. Put it into a cell like any other clip: it plays its sound and shows no picture. Without a sound card, the entry Simulated output (no sound device) lets you try everything.

**The sound follows the clip.** Position, speed, loop, In and Out point and pause of the clip decide where the sound is. After a scrub, a loop or a jump the sound starts again at the right place, and small differences are caught up by playing a little faster or slower, which you cannot hear. A clip at double speed sounds an octave higher. A clip that plays backwards, is paused, has ended or sits on a hidden layer is silent. If you only want the sound of a clip, use an audio clip.

**The mixer.** The window has a strip for each of the eight layers, for the four groups and for the master. Each strip has Level (from silent to +12 dB), Mute, Solo (not on the master), Low, Mid and High (plus or minus 12 dB) and a Filter, either Low-pass or High-pass with a Cutoff. Solo on a layer silences the other layers, Solo on a group silences the layers outside it. The master has a Limiter that holds the sum under its Ceiling, so a loud mix does not clip. The meter beside each strip shows its level. Under Details you see for every layer how far the sound is off the picture, how often it had to jump, how many gaps there were, the load of the mixer and how many samples the limiter turned down or, with the limiter off, had to cut.

**Output delay to make up.** NyrexVJ sends the sound earlier by the delay that the output reports. For a delay it cannot know, such as Bluetooth speakers, raise Output delay to make up until sound and picture meet: raise it if the sound comes too late, lower it if it comes too early.

**Metronome.** When it is ticked, the clip sound output plays a click on every beat of the beat clock, with a higher click on the first beat of each bar, and the slider next to it sets its volume. The click goes out after the limiter and is not recorded. It needs the clip sound output to be on, and it takes Output delay to make up into account.

**Effects.** Each of the eight layers, the four groups and the master has an Effects section with a compressor, a delay and a reverb. Order sets the order in which they run (compressor, delay, reverb at first); a change fades the effects out and in again so it does not click. Every effect is off by default. A lane of the Show timeline on a sound control is read ahead by the delay until the sound is heard, so its keys are heard on time with the picture; a change by hand (a slider, MIDI or OSC) is heard that delay after you make it. Bypass switches the whole chain to the unchanged sound without a click, and Dry/Wet of an effect at 0 plays the sound as it is. The effects of a layer work on its sound after Level, the equalizer and the filter, and a delay or reverb dies away after the clip stops.

**Audio plugins.** Each layer, group and the master can also run one CLAP audio effect of another maker, after its own effects. This is experimental and off by default: turn on Load CLAP audio plugins on the Plugins page of the settings, put the `.clap` files into the folder `clap` of the data folder (Open CLAP folder) and press Rescan. Then choose the plugin under Audio plugin in a strip. The first 24 controls of the plugin show up as sliders under it, and Bypass passes the sound through. NyrexVJ does not open the own window of a plugin. The settings of the plugin are saved with the composition. A plugin runs in the sound of NyrexVJ, so a faulty one can crash the program, and a plugin that reports an error is skipped until you choose it again. No real CLAP plugin has been tried yet.

**VST3 plugins.** VST3 audio effects work the same way. Put whole `.vst3` bundles (the folders as they come from the maker) or single `.vst3` files into the folder `vst3` of the data folder (Open VST3 folder) and press Rescan; they appear in the same list as CLAP, with VST3 next to the name. Only 64 bit effects with one stereo or mono input and output are taken, instruments are listed but cannot be chosen. The values of a VST3 plugin are shown from 0 to 1, as the plugin reports them. The settings of the plugin and of its editor part are saved together with the composition. The VST3 interface files come from the Steinberg VST3 SDK under the MIT licence.

**Controls.** Every level, mute and solo has a control id, `sound/layer/1/level` and so on, so MIDI, OSC, the Show timeline and the Dashboard can move them. The same is true for every effect setting: `sound/group/1/fx/delay/mix`, `sound/group/2/fx/reverb/size`, `sound/master/fx/compressor/threshold`, `sound/layer/1/fx/reverb/mix` and so on, 20 per chain. Right click a slider or a switch in an Effects section to learn a MIDI control and to see the OSC address. A change by hand is one step in the undo history; a value that the Show timeline writes is not. The effect settings are not shared in a collaboration session. Bring a project that you save with effects to a program older than 0.108 only with a copy: that program drops them. A project that has effects from a newer program opens in this one with the effects off and a notice. A program older than 0.123 drops the effects of the layers.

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

The next clip of each layer is prepared in the background, so a clip change shows no empty frame. While nothing is changing, NyrexVJ opens the next filled column of every layer and decodes the video up to its first picture, at the In point or, when the clip plays backwards, at the Out point. When you trigger the clip, the first picture is already there. In a test with eight 1080p H.264 clips and 16 switches, 11 switches showed an empty frame without this and none with it. That test ran with software decoding and software rendering.

It costs one more decoder and about 14.5 MB of video memory for each prepared 1080p clip, and there is at most one prepared clip per layer. It is on by default. Settings, Performance, Video playback, Prepare the next clip of every layer turns it off. With a memory budget set, prepared videos are the first clips that NyrexVJ unloads when the estimate is over the budget, see [Graphics memory and warnings](#performance/perf-memory).

A video that is not on a layer for 6 seconds is released and loaded again when it is needed. An image is released after two minutes.

## Image clips and image sequences {#image-clips}

An image clip is a still picture. It is loaded once, has no play head and takes effects, blend modes and the Scale slider like any other clip. It is fitted into the layer with its own proportions, empty areas are transparent, and PNG and TGA files keep their transparency. In the Library, transparent areas of the thumbnail show as a chequerboard.

- NyrexVJ reads PNG, JPEG, BMP, TGA, GIF and TIFF by looking at the content of the file, not at its ending. A TIFF can be uncompressed or packed with LZW, Deflate or PackBits, in grey, RGB, RGBA or with a palette, from 1 to 16 bits, in strips or tiles; CMYK, YCbCr and floating point TIFFs are refused. A file with another ending, such as WebP or SVG, is not listed as an image. Convert it to PNG first.
- An animated GIF shows its first picture only.
- A file can be at most 256 MiB, and a picture can have at most 8192 pixels on a side. A bigger one stops with "Load failed" and the text "image dimensions exceed the limit".
- Other texts that you can meet are "the file is empty", "the file is larger than 256 MiB", "unsupported image format (PNG, JPEG, BMP, TGA, GIF and TIFF are read)" and "image could not be decoded". They appear in the Clip window and in the tooltip of the Library entry, in English in both interface languages. Try again loads the file once more.

There is no image sequence clip. A folder of numbered pictures does not open as one animation. Every file would become a clip of its own, and the Library lists at most 128 media clips, so do not drop hundreds of frames onto the window. Make one video from the frames in your editor or with the `ffmpeg` program and use HAP, or HAP Alpha when the frames have transparency.

> Tip: A video is the better format for anything that moves. A HAP video plays with almost no processor time, and Clip length in beats lets it follow the tempo of the deck, which a pile of single images cannot do.

## Videos with transparency {#video-alpha}

A video can carry an alpha channel, which says how see-through each pixel is. NyrexVJ keeps it: HAP Alpha, ProRes 4444 and other formats whose pictures have an alpha plane work. Every layer is composited with premultiplied alpha, so a clip with soft edges lies over the layers below without a halo. The Clip window says "Has transparency" for such a video.

- H.264 and HEVC files carry no alpha channel. For transparency use HAP Alpha, which is also the cheapest to play, or ProRes 4444.
- HAP Q has no transparency, and HAP Q with transparency is not supported, neither for playing nor for the conversion of DXV videos. A DXV video with alpha becomes HAP Alpha.
- A video with an alpha plane is always decoded by the processor, also with Prefer hardware. The pictures of a hardware decoder have no alpha plane. The video path report names this reason as `alpha-plane`, see [The video path report](#video/video-path).
- Whether the transparency reaches a recording depends on the recording format, see [Offline render](#recording/record-offline).

> Note: Transparency was tried with test clips (HAP Alpha, ProRes 4444 and an FFV1 clip with alpha) on software rendering, not on a real graphics card. Try each new file with its real background before the show.

## DXV videos {#dxv}

DXV videos from Resolume take a lot of processor time. FFmpeg's DXV decoder decodes them on the processor. The graphics card never decodes DXV, and DXV is not uploaded compressed as HAP is. NyrexVJ can make HAP copies of them in the background and plays the copy through the compressed HAP path. That needs almost no processor time and a fraction of the video memory: 0.5 byte per pixel for HAP and 1 byte for HAP Alpha and HAP Q, against 4 bytes for an uncompressed picture. The settings are in Settings, Performance, Convert DXV videos to HAP:

- Import mode: Off never converts. Ask is the default and shows a notice card with the DXV videos that NyrexVJ found in your library. It converts them after you answer, and Not now is remembered. Automatic converts every DXV video it finds. Only `.mov` files are looked at. Convert library now looks at the whole library again, whatever the mode is.
- HAP format: Automatic (recommended) picks the HAP variant from the DXV variant. Normal Quality becomes HAP, Normal Quality with alpha becomes HAP Alpha, High Quality becomes HAP Q and High Quality with alpha becomes HAP Alpha. You can also choose HAP, HAP Alpha or HAP Q yourself, but your choice is only used when it keeps the picture as it is. A video with transparency never becomes HAP or HAP Q. HAP Q with transparency is not supported.
- Cache size limit: the copies live in a cache, 4 GB by default. When the copies need more room, the ones used longest ago are deleted first, and a copy that is playing is never deleted. Open cache folder shows the folder (`cache/hap` in the data folder), and Clear cache deletes all copies.
- What the copy keeps: width and height, every frame with its time (so also a changing frame rate), the alpha channel and the colours. NyrexVJ reads the copy back and checks it against the source before it uses it. A copy is a second lossy step. For the one test file, the average difference was 0.19 of 255 for HAP and 1.05 for HAP Q.
- How it runs: one video at a time on a thread with a lowered priority, with a progress display and a Cancel button. The original keeps playing until the copy is ready and then switches over without a gap. If the copy cannot be opened or played, it is marked bad and the original plays on. A conversion that fails leaves no partial file.
- Originals are never changed. They are only opened for reading. A moved or renamed file finds its copy again, because the name of a copy comes from the size, the beginning and the end of the file and the settings. A changed file does not.
- FFmpeg: the conversion needs an FFmpeg with a DXV decoder, a HAP encoder and the MOV writer. NyrexVJ checks this silently at the start and shows the result in Settings, Performance, FFmpeg, see [FFmpeg](#video/ffmpeg). Without it, the DXV videos play as before.

Only one real DXV file was tried: Normal Quality, without alpha, tiny. High Quality and alpha were tried with stand-in files only. No DXV file of 1080p or 4K was available, so the processor saving on a large file was not measured. If a DXV file shows wrong colours or loses its alpha channel, convert it by hand to HAP in your editor.

> Warning: Convert before the show, not during it. The conversion costs processor time for every video once, and on a weak computer that can show in the picture.

## Choosing the video decoder {#decoder}

A video can be decoded by the processor or by the graphics card. Settings, Performance, Video playback has the choices:

- Video decoder: Automatic is the default. It lets the graphics card decode H.264, HEVC, AV1 and VP9 videos that have at least as many pixels as 1280 x 720, and keeps small videos and light codecs on the processor, because the copy back would cost more than the decoder saves. Prefer hardware always tries the graphics card first. Force software never uses the graphics card for decoding, which is good for comparing or when a driver misbehaves.
- Graphics card for decoding: Automatic tries every card, the one with the most memory first, and the first attempt that decodes the start of the real file wins. Or you choose one card of your computer. A chosen card is the only one that is used, and the processor takes over if it cannot decode a video. The choice is saved by the name that the system reports. If that card is not in the computer any more, Automatic is used and the page says so. This sets the decoder only. It does not change the card that draws the picture.
- Convert video colours on the graphics card: on by default. The processor hands over the raw picture and the graphics card turns it into colours, which saves a lot of processor time. Turn it off only if a video shows wrong colours. FFmpeg then converts to RGBA on the processor.
- Upload HAP videos compressed: on by default. HAP, HAP Alpha and HAP Q go to the graphics card as they are, which is the cheapest way to play video. Below the choices the page says whether colour conversion, compressed textures and pixel buffers are available on this graphics card. If it cannot take compressed textures, HAP videos use the processor.
- Test hardware decoding: tries a tiny built-in test video of H.264, HEVC and AV1 on every interface of every graphics card, which takes a moment. The table says Works, Not supported or Failed for each, and hovering over an entry shows why. VP9 has no test video and is only tried when a VP9 video plays.

The interfaces are tried in this order. On Windows: Direct3D 11 (D3D11VA), DXVA2, NVIDIA CUDA, Intel QSV. On Linux: NVIDIA CUDA (NVDEC), VA-API, Intel QSV, VDPAU. With one chosen card, only the interfaces that can run on it are used: Direct3D 11 and VA-API on any card, CUDA and VDPAU on an NVIDIA card, QSV on an Intel card. DXVA2 is skipped, because it cannot name a card.

Some videos never go to the graphics card, not even with Prefer hardware: DXV, ProRes, DNxHD, DNxHR and CineForm, which no graphics card decodes, and videos with an alpha channel, because the pictures of a hardware decoder have none. The clip says so and does not list a failure for every interface.

If a hardware decoder fails for a video, the processor takes over, and the Clip window names the video format (codec, size, picture format) and lists every interface and card that was tried with the reason it failed. The table of the test uses tiny 8 bit 4:2:0 videos, so a real video can still fail where the table says Works, for example a 10 bit video, a 4:2:2 video, a very large one or a profile that the card does not take. The lines in the Clip window say why. If the decoder stops during playback, the video starts again on the processor after a short gap.

Which graphics card decodes which codec is decided by the card and the driver, so there is no fixed list. The table of the test is the compatibility list of your computer.

> Warning: Hardware decoding has not been tried on a real graphics card. The code is written against the FFmpeg interfaces and falls back to the processor when something fails, but expect to need a correction after the first run on your computer. A decoder that stops during playback could not be tried either. Test your own files on your own computer, in the video monitor and with Test hardware decoding, before a show.

## The video path report {#video-path}

Every video says which path it takes to the screen and why, also when nothing went wrong. You find it in three places: in the Clip window (Path and Why), in the tooltip of a video under Settings, Performance, Videos (Path, Why, Latency along the path, Decoding card and drawing card and the copy counters), and in the text that the button Copy video path report below that table puts on the clipboard. The text is in English and is meant for a bug report.

| Path | What happens to a picture | Copies of one picture |
| --- | --- | --- |
| Processor decodes, the picture is uploaded from memory | The processor decodes. The colour planes go to the graphics card, which converts them. A video that the shaders do not know, or with the colour conversion turned off, is converted to RGBA by the processor | 2 |
| Graphics card decodes, the picture is copied to memory and uploaded again | The graphics card decodes, the picture is copied to memory as NV12 or P010, uploaded again and converted on the graphics card | 3 |
| Compressed HAP pictures are uploaded as they are | The compressed blocks go to the graphics card without being unpacked | 2, of compressed data |

The line Why gives the reason for the path, for example:

- Force software is selected, the graphics card is not used for decoding.
- Automatic keeps pictures under 1280 x 720 on the processor, or keeps a light codec there, because the copy back would cost more than the decoder saves.
- The codec is one that no graphics card decodes, for example DXV or ProRes.
- The video has an alpha channel, and the pictures of a hardware decoder (NV12, P010) have none.
- A HAP video goes through the processor because Upload HAP videos compressed is off, the graphics card cannot show compressed textures, or the file uses a variant or frames that the direct path does not take.
- No hardware decoder worked on this computer, or it stopped during playback. The lines of the interfaces that were tried are in the Clip window.

Latency along the path is the decode time per picture, which includes the copy back to memory and a conversion by the processor, plus the upload time per picture. It is processor time. It is not the time from the decoder to the screen, because the conversion on the graphics card is not timed. Decoding card and drawing card compares the card that decodes with the card that draws and says the same card, different cards or cannot be told. With two cards of one maker the answer is often cannot be told. Keeping pictures on the graphics card (below) needs the answer the same card.

The tooltip also shows the counters of the copies: the copies to memory and the time of one copy (only with a hardware decoder), the copies into the upload buffer, the uploads to the graphics card, the conversion passes on the graphics card, the pictures that the processor converted, and the change of the video memory while the video opened. The video memory change is only filled in for NVIDIA and AMD drivers, otherwise it says not measured. Upload times are shown as median, 95th and 99th percentile and worst of the last 120 pictures.

Zero copy is not built. Normally a picture from a hardware decoder is copied through memory. The interface says so ("Every picture is copied through memory, there is no zero copy path."), and no number in it is called zero copy. With a hardware decoder that costs one copy of the NV12 or P010 picture, about 3 MB for 1080p and 12 MB for 4K at 8 bit, and one upload.

On Windows there is an experimental option in Settings, Performance, Video playback: **Keep hardware pictures on the graphics card (experimental)**. It is off by default. With it on, an 8 bit picture that the Direct3D 11 decoder of an NVIDIA card decodes is turned into colours on the card and copied into OpenGL there, without the trip through memory. That needs the decoding card to be the drawing card. One copy inside the card remains, so the tooltip shows Copy route gpu-interop, Copies per picture 1.0, Copies inside the graphics card and Pictures that stayed on the graphics card, and says that this is not zero copy. 10 bit videos, AMD and Intel cards, Linux, videos with an alpha channel and videos with optical flow keep the copy through memory. If anything goes wrong, the video goes back to the copy through memory and the tooltip says why under Why the copy through memory is used again. Changing the option reopens the playing videos.

> Note: Keeping pictures on the graphics card was built without a Windows computer or an NVIDIA card. It never ran. Before a show, play your videos once with the option on and once with it off and compare the pictures.

> Note: The copy counters and the paths were checked on Linux with software rendering and no hardware decoder. The figures of a hardware decoder, the match of two real cards and the video memory change were never taken from a real graphics card. If you report a problem with a video, paste the text of Copy video path report.

## Video memory and the budget {#video-memory}

Every video needs video memory (VRAM) on the graphics card, and a show with many layers can run out of it. How much a video takes depends on how it gets to the screen. One picture of 1920 x 1080 takes 8.3 MB as plain RGBA (4 bytes per pixel), about 1.0 MB as HAP (0.5 byte per pixel) and about 2.1 MB as HAP Alpha or HAP Q (1 byte per pixel). The video monitor in Settings, Performance, Videos adds the colour planes and the upload buffer that exist next to the picture. These are the estimates it showed in the test environment (software rendering, the estimate is counted from the sizes of the textures NyrexVJ creates):

| Video | Estimated video memory |
| --- | --- |
| H.264, 1080p | 13.8 MB |
| 4 videos H.264, 1080p | 55.4 MB |
| H.264, 4K | 31.6 MB |
| HAP, 1080p | 2.0 MB |
| HAP Alpha or HAP Q, 1080p | 4.0 MB |
| HAP, 4K | 7.9 MB |

The monitor splits the memory of every video into Pictures, Colour planes, Compressed (HAP) and Upload buffers. The figure is an estimate. It does not include what the driver adds on its own or the pictures inside a hardware decoder, and it counts the upload buffers as video memory although drivers often keep them in normal memory.

Settings, Performance has Memory budget (0 = off), which is off at the start. With a budget, clips that are not playing are unloaded when the estimate is over it: prepared videos first, then images, then 3D scenes. A clip that plays is never unloaded. The budget counts only what NyrexVJ allocated and cannot see other programs such as VRChat. How it works and what the warnings mean is in [Graphics memory and warnings](#performance/perf-memory).

If video memory is tight, these help:

- Use HAP. It needs a fraction of the memory, and four HAP videos in 1080p need less than one H.264 video.
- Turn off Prepare the next clip of every layer. It holds about 14.5 MB for each prepared 1080p clip.
- Turn off Convert video colours on the graphics card. The processor then converts and the graphics card only keeps the picture. This saves memory and costs processor time.
- Lower the Layer resolution, see [Render quality](#performance/perf-quality).

> Note: The figures above come from a test computer with software rendering. On a real graphics card the driver decides how much memory is really used. Only NVIDIA and AMD drivers report their own numbers, and the page Performance shows them when they exist.

## When a file does not load or is damaged {#video-failures}

A bad file never stops the show. A clip that cannot play shows nothing, and the program says why. The Clip window shows "Load failed" with a text, and the tooltip of the Library entry shows the same. Try again loads the file once more. The texts of Load failed are in English in both interface languages.

| What you see | What it means | What to do |
| --- | --- | --- |
| The cell shows File missing | The file of the clip is not in the media folder. The clip and the settings of its cells are kept, and playing the cell does nothing | Put a file with the same name back. NyrexVJ looks every 10 seconds. Or link a file in the media manager, see [Media manager](#video/media-manager) |
| "FFmpeg is not available" | The FFmpeg libraries are missing | Set up FFmpeg, see [FFmpeg](#video/ffmpeg) |
| "the video file cannot be opened" or "the video has no readable streams" | The file is empty, has lost its index or is not a file that FFmpeg can open | Copy or export the file again |
| "the file contains no video picture" | The file has no video stream, for example it has sound only | Use an audio clip, or export the video again |
| "this FFmpeg has no decoder for" and a codec name | Your FFmpeg build cannot decode that codec | Export the video as HAP or H.264, or use an FFmpeg build that has the decoder |
| "the video size is not supported" | The video is larger than 16384 pixels on a side | Export it at a smaller size |
| "the file is cut short or damaged, no picture could be read" | The file ends before its first picture, for example a copy that stopped half way or a download that did not finish. With hardware decoding, the processor decoder is asked first and says the same | Copy the file again completely |
| The video monitor says "the file is cut short or damaged, only part of it can be read" | The file gives some pictures and then ends too early. The clip plays what is there and loops over it | Copy the file again completely |

How NyrexVJ judges a file: a file that gives no picture at all stops the clip at once, the layer shows nothing, and the log has a line with the file and the last read error of FFmpeg. A file that gives some pictures counts as cut short when its last picture is more than 0.15 seconds, three pictures or 5 percent of the video behind the length that the file declares. If a whole pass over the file gives no picture, for example because a drive went away, the clip is not stopped. The notice is shown, and the decoder looks again about every 50 milliseconds, so the clip goes on when the file can be read again. Nothing is judged while a clip plays backwards or when it ends at its Out point. A complete file is never reported.

If a video plays but stutters, look at the video monitor in Settings, Performance, Videos. Dropped counts pictures that were skipped to keep up, and Late counts pictures that were not ready in time. The usual fixes are a HAP version of the file, a graphics card that decodes, see [Choosing the video decoder](#video/decoder), or a smaller video.

> Tip: Before a show, play every video once in full on the computer that runs the show. A file on a USB stick or a network drive can fail only when the drive is slow or disconnected. Copy the files to the computer, or use Collect in the media manager.

## Smoother motion with optical flow {#video-flow}

A video with 30 frames per second shown on a 60 Hz output shows every picture twice, and slow motion shows every picture for many frames. Optical flow measures how the picture moves between two video frames and can use that to draw the pictures in between. It is experimental and off by default. While it is off the videos play exactly as before and nothing extra is created.

Open Settings, Performance, Optical flow mode (experimental) and choose a mode:

- Interpolate frames makes a new picture for the time between two real frames. A 30 frames per second clip then moves smoothly on a 60 Hz output, and a clip at speed 0.5 shows new pictures instead of repeating each one.
- Motion blur smears the picture along its motion. Shutter (%) says how long the virtual shutter is open: 0 gives no blur, 100 smears over the whole time between two frames. The default is 50.
- Show motion vectors draws the measured motion as colour. It is only meant for checking what the analysis sees.

Quality chooses Fast, Balanced (the default) or Fine. The processor looks at a small copy of the picture on its own thread: about 160 pixels wide for Fast, 240 for Balanced and 360 for Fine. Finer levels find small and quick movement better but need more time. If the analysis cannot keep up, it drops to the next lower level by itself and switches off for that video at the lowest level. Graphics memory limit (MB) is how much graphics memory all videos together may use for this. It is 256 by default and can be set from 32 to 2048. A video that needs more is shown without optical flow and says why.

The list under the settings shows every playing video with its state, its quality level, the analysis time, the pictures made and held and its memory, and above it how much of the limit is in use. If a video is shown normally, the line Why says the reason, for example that it plays backwards or that the memory limit is too small.

What to expect:

- A picture that sits exactly on a real frame is that frame, unchanged. Only the pictures in between are new.
- A hard cut stays a cut: the current picture is held across it. A quick fade to black can be read as a cut and then also holds the picture. The check box Do not take a fast fade or a change of exposure for a scene cut (off by default) makes the analysis look a second time with the brightness of the two pictures matched, so a fade, a flash or a step of exposure keeps the motion. A real cut to another picture is still a cut. This was tried on generated pictures only.
- Where the motion cannot be measured well, for example at the border of a moving object over another background, the result falls back to the nearer real picture, and a soft halo can show.
- Backwards playback, compressed sources such as HAP uploaded directly, and gaps in the frame times of a variable frame rate video are shown as before.
- Optical flow was tested on generated clips with software rendering only. Try it on your own clips and your own graphics card before you rely on it in a show, and keep an eye on the video monitor next to it.

## Cutting out a person {#person-cutout}

NyrexVJ can find people in a live camera picture and cut them out of it. This is experimental and off by default. While it is off, nothing runs and nothing is created: no thread, no model, no download. You switch it on in Settings, Performance, Person detection (experimental). The mask is made from a live input, which is a camera, an NDI source or a network stream. A video file or an image clip cannot be the source. All the settings are in [Finding people in the camera picture](#live-sources/person-detection). This is what matters for the picture:

- Background difference (no model) is the method that is used once detection is on. It learns what the empty scene looks like in the first moments and calls everything that differs a person. It needs a camera that does not move. Nothing is downloaded.
- AI model (needs a one time download) uses the small network U2-Net-P. It needs no empty scene and also works when someone moves in front of a changing background. But it marks the most prominent objects, not only people. A chair or a plant in front of the camera can be marked, a small or distant person can be missed, and hair and fine edges are rough.
- The file of the model is not part of NyrexVJ. It is 4.4 MB and has the Apache-2.0 licence. The page shows its source, licence and size, and nothing is downloaded until you tick I agree that NyrexVJ connects to github.com once to download this file and press Download the model. NyrexVJ then checks the size and a fixed checksum and removes a file that does not match. Nothing from your computer is sent. You can also put the file into the model folder yourself, Show the model folder opens it.
- The effect Person Key puts the person on a backdrop. The area outside is a backdrop and not transparent. The effect Person Cutout writes the mask into the alpha of the layer: the layer is visible only where the person is, and the layers below show through everywhere else. Softness widens the edge, and Invert shows the layer everywhere except where the person is.

The analysis runs on the processor on its own thread. With Background difference one analysis took between 0.16 ms (Fast) and 1.96 ms (Fine) on the test computer. The AI model takes about 150 ms per analysis there, so it runs at most 5 times per second and the mask is up to about a fifth of a second old. A fast mover trails behind. If the computer is too slow, NyrexVJ lowers the quality and the rate, and with the AI model it falls back to Background difference and says so on the page. The mask stays small and needs a few kilobytes of graphics memory.

> Warning: The mask follows the camera picture as it comes in. If a layer scales, moves or rotates the camera clip, the mask does not follow, so use Person Cutout on an unscaled camera layer. Person detection was tried with computer-made pictures and software rendering on one Linux computer. It was not tried with a real camera, on Windows, on a real graphics card or next to VRChat.

## Cameras, capture cards and streams {#capture-clips}

Cameras, capture cards, NDI, Spout and network streams are not files, so they are not described here. They are clips that show a live picture, and they have their own chapter: [Cameras and capture cards](#live-sources/cameras), [Network streams](#live-sources/network-streams), [NDI input](#live-sources/ndi-input) and [Spout input](#live-sources/spout-input). Cameras and streams also need the FFmpeg libraries, see [FFmpeg](#video/ffmpeg). The path report and the video memory numbers of this chapter are for video files only.
# Your own shaders {#shaders}

A shader is a small program that the graphics card runs for every pixel of the picture. In NyrexVJ a shader file can become a clip, an effect or a deck transition. This chapter shows where the files go, which names a shader can use, what the extra lines do, how ISF files are read, how the shader editor works, and what can go wrong.

## Making a shader clip {#shader-clip}

Any fragment shader can become a clip. Put a `.glsl`, `.frag` or `.fs` file into the shaders folder, or drag the file onto the window. It shows up in the Library as Shader: file name, under the filter Shaders.

NyrexVJ looks at the folder once a second. A saved change reloads the shader while it plays, so you can edit the file in any text editor. If the shader does not compile, the clip stays dark and the Clip window shows the message in red, with the line number counted from the first line of your file. Only the shader editor keeps a last working picture, see below. Library, Create example shader writes a small shader to start from.

## Writing a shader step by step {#shader-writing}

This section walks you through a first shader of your own. You need no programming experience, only a little patience with brackets and semicolons.

1. Open Creator, Shader editor and press New. Choose the template Starter with controls. Every new shader starts with a header like this:

   ```glsl
   #pragma nyrexvj name "My first shader"
   #pragma nyrexvj author "NyrexFur"
   #pragma nyrexvj info "Rings that pulse with the beat"
   #pragma nyrexvj category "Abstract"
   ```

   The author and the info line are shown in the Clip window of the clip, and the shader editor shows all four above the text. All four lines are optional. Add info header in the editor puts them on top of an older file.

2. Below the header comes the program. A NyrexVJ style shader has a function `void main()` that runs once for every pixel and has to set `fragColor`, the colour of that pixel, as red, green, blue and alpha from 0 to 1:

   ```glsl
   void main() {
       vec2 p = centered();
       float ring = ss(0.02, 0.0, abs(length(p) - 0.5));
       fragColor = vec4(vec3(ring), 1.0);
   }
   ```

   `centered()` gives the position of the pixel with 0 in the middle, `length(p)` its distance from the middle, and `ss` a soft edge. The result is a white ring.

3. Let it move with the music. `uBeat` counts the beats, `fract(uBeat)` goes from 0 to 1 within one beat, and `uAudio.x` is the bass:

   ```glsl
       float radius = 0.3 + 0.2 * fract(uBeat) + 0.2 * uAudio.x;
       float ring = ss(0.02, 0.0, abs(length(p) - radius));
   ```

4. Give it colour. `pal(t)` gives a colour of the palette of the layer, so the clip follows Colour A, Colour B and Rainbow of the layer:

   ```glsl
       fragColor = vec4(pal(length(p) + uTime * 0.1) * ring, 1.0);
   ```

5. Add sliders. A line `#pragma nyrexvj param width float "Width" 0.005 0.1 0.02` makes a slider named Width from 0.005 to 0.1 that starts at 0.02; in the code you simply write `width`. The sliders show in the Clip window and can be moved by MIDI, OSC, the timeline and the dashboard. See [Controls for your shader](#shaders/shader-controls).

6. Save. The file goes into the shaders folder and the clip appears in the Library under its name. Drag it onto a cell and play it.

The editor marks every mistake on its line. The most common ones are a missing semicolon at the end of a line, `1` where a decimal number is needed (write `1.0`), and mixing a `vec2` with a `vec3`. The menu Reference lists every name you can use, with a short note, and a click puts the name into your code.

The templates are a good second step: Neon tunnel (3D) and Raymarched shapes (3D) show 3D with ray marching, Transparent background shows how to write alpha, Two passes with a buffer shows a buffer that keeps the last frame, and Shadertoy style shows how to paste a shader from Shadertoy.

## The shaders folder {#shader-folder}

- Library, Open shaders folder opens it. It is the folder `shaders` inside the NyrexVJ data folder, see [Files and the data folder](#files/data-where). Files ending in `.glsl`, `.frag` or `.fs` are used, up to 128 of them and up to 256 KiB each. An ISF file is recognised by its header and works from the same folder.
- A file that you drag onto the NyrexVJ window is copied into the folder.
- A new file appears in the Library, a saved change reloads the shader and its thumbnail, and a deleted file stays in the list with the note that the file is gone.
- Presets and sessions remember a shader clip by its file name.
- Lines that start with `#version` are removed, so a file can keep its own. Characters outside plain ASCII are replaced by spaces before compiling, so umlauts in comments are fine.

A file that has neither `void main()` nor `mainImage`, is larger than 256 KiB or is not a text file is listed with a message that says so.

## Two styles {#shader-styles}

A file with a `void main()` is a NyrexVJ style shader, a file with a `mainImage` function and no `void main()` is a Shadertoy style shader. NyrexVJ finds out by itself. In the NyrexVJ style you write `void main()` and set `fragColor`. These names are ready to use, nothing has to be declared:

| Name | What it is |
| --- | --- |
| `vUv` | The position in the picture, from 0 to 1. |
| `uRes` | The size of the picture in pixels. |
| `centered()` | The position from about -1 to 1 with the right aspect ratio. It follows the Scale slider. |
| `uTime` | The time in seconds. It follows Speed and Pause of the layer. |
| `uBeat`, `uBpm` | The beat counter and the tempo. |
| `uColorA`, `uColorB`, `uRainbow` | The colours of the layer. `duo(t)` mixes the two colours, `pal(t)` gives the palette (the rainbow when it is on) and `rainbow(t)` the rainbow. |
| `uAudio`, `uKick` | A `vec4` with bass, mid, high and level, each from 0 to 1, and the kick. |
| `spec(x)`, `wave(x)` | The spectrum at x from 0 to 1, and the wave form from -1 to 1. |
| `PI`, `hash21`, `h22`, `vnoise`, `fbm`, `ss`, `rot`, `sdBox` | Helpers. `ss` is a smooth step that is safe for equal edges. |

Do not give your own function or variable one of these names, the compiler reports a redefinition.

In the Shadertoy style you paste the `mainImage(out vec4 fragColor, in vec2 fragCoord)` of a Shadertoy shader as it is. Available are `iResolution`, `iTime`, `iFrame`, `iTimeDelta`, `iSampleRate`, `iMouse` (always zero) and `iDate` (a fixed value). `iChannel0` is the audio: `texture(iChannel0, vec2(x, 0.25))` is the spectrum and `vec2(x, 0.75)` the wave form, the same as the sound input of Shadertoy. The NyrexVJ names `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio` and `uKick` work too, but not the helper functions. The Scale slider zooms around the centre of the picture. Without a `#pragma nyrexvj` line, `iFrame` is worked out from the time (`int(iTime * 60.0)`), `iTimeDelta` is fixed at 1/60 and the output is opaque, so the alpha you write is ignored. The file `docs/shaders/spiral_shadertoy.glsl` is an example.

The full list of names, helpers and limits is in the document docs/SHADERS.md of the project.

## Transparency and several passes {#shader-passes}

A line that starts with `#pragma nyrexvj` switches a file to what the program calls Shader 2.0. A file without such a line behaves exactly as it always did, so every old shader, preset and session looks as before. The line is removed before compiling and the line numbers stay the same. The words after it are not case sensitive, and a line inside a comment is ignored. A misspelled line is an error with its line number, so a typo cannot silently turn a feature off.

`#pragma nyrexvj alpha` makes the clip transparent where the alpha you write is below 1. Write the colour straight, NyrexVJ multiplies it. Sections called `buffer a` to `buffer d`, `image` and `channel` turn the file into a multipass shader with feedback, like Shadertoy. These are all the lines:

| Line | What it does |
| --- | --- |
| `#pragma nyrexvj alpha` | Makes the clip transparent. Write `alpha premultiplied` for a shader that multiplies the colour by the alpha itself. Anywhere in the file, in both styles. |
| `#pragma nyrexvj common` | Code that is added in front of every pass. Code before the first section line counts as common code. |
| `#pragma nyrexvj buffer a` to `d` | A buffer pass. An optional `scale 0.25` to `1` draws it smaller than the picture. Every pass has its own `mainImage` or `void main`, and all sections of a file use the same style. |
| `#pragma nyrexvj image` | The picture that is shown. It is needed when a file has sections. |
| `#pragma nyrexvj channel N source` | Inside a buffer or image section: what `iChannelN` (N from 0 to 3) reads. |
| `#pragma nyrexvj plain` | The file gets the declarations of the names but not the helper functions of the NyrexVJ style. For code that brings its own helpers with the same names. |
| `#pragma nyrexvj param name kind "Label" ...` | A control for the shader, see [Controls for your shader](#shaders/shader-controls). |
| `#pragma nyrexvj filter` | The file is an effect, see [Image filters](#shaders/shader-filters). |
| `#pragma nyrexvj transition` | The file is a deck transition, see [Transitions as shader files](#shaders/shader-transitions). |

A channel reads one of these sources: `audio` (the default for channel 0, spectrum and wave form as above), `picture` (in a filter only), `buffer a` to `buffer d`, `media "Image: name"` or `media "Video: name"` (an image or a video of the Library, by its clip name or just its file name), or `none` (transparent black). After the source you can add `nearest` or `linear` (the default is linear) and `clamp` or `repeat` (the default is clamp).

The passes run once per frame in the order Buffer A, B, C, D and then Image, like on Shadertoy. A pass that reads a buffer that was already drawn in this frame sees the new picture. A pass that reads itself or a later buffer sees the picture of the frame before. Buffers hold 16 bit floating point colour, so values above 1 and below 0 survive from frame to frame.

- `iResolution` is the size of the pass you are in, `iChannelResolution[N]` the size of what channel N reads and `iChannelTime[N]` the shader time. In the NyrexVJ style the same names are `uChannel0` to `uChannel3`, `uChannelRes[4]`, `uChannelTime[4]`, `uFrame` and `uDelta`.
- `iFrame` counts the frames this shader has drawn since it started, and `iTimeDelta` is the step of the shader time (it follows Speed and is zero when paused). A trigger, a deck switch and a layer that was hidden for a moment restart the buffers, which are cleared to transparent black, and `iFrame`.
- Scale zooms only the image pass, so the buffers keep their own screen space.
- A video that is used as a channel is drawn with the shader time. Do not play the same video in a layer at the same time, because both would pull the video to different positions.

Limits of several passes:

- A file can have up to 4 buffers, 4 channels per pass and 4 different images or videos.
- Buffers need graphics memory. Each buffer is two pictures (the current and the previous one) of 8 bytes per pixel, so 4 buffers at 1920 x 1080 take about 133 MB for each layer that shows such a shader. All shader buffers together stay inside a budget of 512 MiB. When a new buffer does not fit, it runs smaller, down to a quarter of the size, and the Clip window says so. When even that does not fit, the layer stays transparent, the Clip window shows the reason and the other layers keep running.
- Buffers are freed when the shader has not been drawn for 240 frames (about four seconds at 60 frames per second), on a reload and when the picture size changes. Settings, Performance shows the memory they use in the line Shader buffers.
- An error in one pass is reported with the name of the pass (`Buffer B:`) and the line number of your file.

Not supported: mouse and keyboard input, webcam, cubemaps and 3D textures, mipmapped sampling, sound shaders, and live inputs (NDI, camera, Spout) as a channel.

## ISF files {#isf}

ISF files, the format of VDMX and others with a header between `/*{` and `}*/`, are read from the same folder. A file with an `inputImage` input becomes an effect named ISF: file name. Any other ISF file becomes a clip. The inputs of the file show as controls in the Clip window, or as the four controls of the effect. An ISF file with the inputs `startImage` and `endImage` is a deck transition and shows in the transition list (see [Your own transitions](#decks/custom-transitions)). What an ISF file cannot do, like vertex shaders and audio inputs, is listed in the Clip window.

NyrexVJ turns an ISF file into the same plan as a Shader 2.0 file (buffers, channels, controls) and runs it with the same code, so the memory budget, the release of buffers, the reload, the errors and the thumbnails behave the same. This is what it does with the parts of the format:

| In the ISF file | What NyrexVJ does |
| --- | --- |
| `DESCRIPTION`, `CREDIT`, `CATEGORIES`, `ISFVSN` | Shown in the Clip window under the type of the clip. |
| `float` input | A slider. A default outside the range is moved into it, and the Clip window says so. |
| `long` input (`VALUES`, `LABELS`) | A menu. `VALUES` holds the numbers that the shader gets as `int`. |
| `bool` input | A switch. |
| `event` input | A switch. The program never pulses it, and the Clip window says so. |
| `point2D` input | Two sliders. Without `MAX` the range 0 to 1920 by 0 to 1080 is used. |
| `color` input | A colour with alpha. |
| `image` input named `inputImage` | The picture that the filter works on. |
| `IMPORTED` | A picture from the Library, found by the file name without the ending (as `Image: name`). Copy the picture into the media folder under that name. |
| `PASSES` with `TARGET` | The targets become buffers A to D in the order of the file. Buffers are always kept between frames and always 16 bit floating point, so `PERSISTENT` and `FLOAT` need no setting. The last pass has no `TARGET` and is the picture that is shown. |
| `WIDTH`, `HEIGHT` of a pass | Calculated from `$WIDTH`, `$HEIGHT` and the names of float inputs with `+ - * /`, brackets, `floor`, `ceil`, `round`, `abs`, `min` and `max`. A fixed share of the picture (for example `$WIDTH/2`) becomes the scale of the buffer, from a quarter to the full size. |
| `PASSINDEX`, `TIME`, `TIMEDELTA`, `FRAMEINDEX`, `RENDERSIZE`, `isf_FragNormCoord`, `IMG_PIXEL`, `IMG_NORM_PIXEL`, `IMG_THIS_PIXEL`, `IMG_THIS_NORM_PIXEL`, `IMG_SIZE`, `texture2D`, `gl_FragColor` | Supported. `TIME` is the shader time, which follows Speed and pause. The alpha of `gl_FragColor` is used as straight alpha. |

What is not supported, and what happens instead:

- **Vertex shaders and old OpenGL.** Only the fragment part is read, and NyrexVJ uses OpenGL 3.3. A file that uses `varying`, `attribute`, `isf_vertShaderInit`, `gl_TexCoord`, `gl_Vertex`, the old matrices, `ftransform`, `sampler2DRect` or `texture2DRect` is refused with the name of the first one found. `.vs` files are not read.
- **Audio inputs, cube maps and other image inputs.** The inputs `audio` and `audioFFT`, cube map imports and image inputs other than `inputImage` read transparent black. The shader still runs, and the Clip window lists each one.
- **The date.** `DATE` has a fixed value (year 2026, month 1, day 1, 0 seconds).
- **Too many controls.** More than 8 controls or 16 numbers: the rest keep their default values and the file keeps working.
- **Buffer sizes.** A size that is not a fixed share of the picture (a fixed pixel size, different factors for width and height, an expression that is not understood) uses the full picture size, and the Clip window says so.
- **Too many buffers or pictures, and reserved names.** More than 4 buffers, or more than 4 different pictures (buffers, imported images and the filter picture together) in one file is refused. So is an input name that GLSL 3.30 reserves (`filter`, `input`, `long`, `common`, `smooth` and so on) or a name of NyrexVJ or of ISF, with the name in the message.

When a file is read, the header may be up to 64 KiB and nested 12 levels deep, with at most 64 inputs, 16 passes, 8 imported pictures and 8 categories, texts up to 512 bytes and numbers between -1,000,000 and 1,000,000. The header is read as data and never run. A mistake in the header is reported with the line number inside the header, a mistake in the shader with the line number of the file. A file that fails stays in the Library (or in the effect list) with its message, the picture stays dark (a filter passes the picture through), and every other layer and effect runs on.

The folder `docs/shaders/` of the project has examples: `isf_plasma.fs` (a generator with sliders, a menu, a colour and a switch), `isf_feedback_dots.fs` (a generator with a buffer that fades at half size), `isf_color_shift.fs` (a one pass filter), `isf_blur.fs` (a two pass filter with a half size buffer) and `isf_trails.fs` (a filter with a buffer that is kept between frames).

## Controls for your shader {#shader-controls}

A shader can ask for sliders, switches, colours and menus with `#pragma nyrexvj param` lines. You do not declare anything in the shader: NyrexVJ declares a uniform with the name you give, and you only use it.

```glsl
#pragma nyrexvj param speed float "Speed" 0 4 1
#pragma nyrexvj param flash bool "Flash" off
#pragma nyrexvj param mode list "Mode" 0 "Waves" 0 "Rings" 1 "Checks" 2
```

| Kind | Arguments after the label | In the shader |
| --- | --- | --- |
| `float` | minimum, maximum, default | `uniform float name` |
| `int` | minimum, maximum, default, rounded to whole numbers | `uniform int name` |
| `bool` | `on` or `off` | `uniform bool name` |
| `point` | minX, minY, maxX, maxY, defaultX, defaultY | `uniform vec2 name` |
| `color` | red, green, blue and alpha, each from 0 to 1 | `uniform vec4 name` |
| `list` | the number of the default entry, then pairs of `"Label" value`, 1 to 16 entries | `uniform int name`, the value of the chosen entry |

The name uses letters, digits and underscores, up to 32 characters, and must not be a name that NyrexVJ, Shadertoy or GLSL already use (for example `iTime`, `uTime`, `texture`, `filter` or `input`). The names `uFxBlend`, `nyrexFxBlend`, `uProgress`, `uFrom`, `uTo`, `colFrom` and `colTo` are reserved too. The label has 1 to 40 characters and the numbers lie between -1,000,000 and 1,000,000. A file can have up to 8 controls and up to 16 numbers together (a point is 2 numbers, a colour is 4).

- In a clip, the Clip window shows the controls under Shader controls for the cell that is playing. A right click resets a control to the default of the file, and Reset controls resets all of them. Every cell keeps its own values, so the same shader can sit in two cells with different settings. Presets and sessions store the values of a cell only when you changed one.
- In an image filter the first four controls are the four sliders of the effect, see [Image filters](#shaders/shader-filters). The controls of a clip are set by hand: audio, LFOs, MIDI and OSC cannot move them.

> Note: Shader files are programs for your graphics card. A shader can only draw: it cannot read files or use the network. But a broken or very heavy shader can slow the picture down, freeze it or make the graphics driver reset, and on Windows a reset can also close NyrexVJ. NyrexVJ cannot stop a drawing that the graphics card has already started.

## Image filters {#shader-filters}

A file with the line `#pragma nyrexvj filter` is an effect and not a clip. It shows up in the effect list as ISF: file name (every filter file gets this name, whatever its style) and not in the Library. The picture of the layer, everything before this effect in the rack, is the input: `#pragma nyrexvj channel 0 picture` reads it as `iChannel0`, or `uChannel0` in the NyrexVJ style.

- The result is mixed with the input by the strength of the effect, so a filter fades in and out like every other effect, and the gate of the music reaction uses that strength. Opacity and Blend of the slot are applied after your filter, inside the same pass.
- The first four controls (float, int, bool or list, in the order of the file) become the four sliders of the effect, with the label and the default from the file. They are saved with presets and can follow audio, LFOs and macros like any effect slider. More than four controls keep the value from the file, and the Clip window and the effect panel say so.
- A filter can have buffers and several passes like a clip. Its buffers are held for each effect slot, freed after four seconds without use, and count in the 512 MiB budget.
- An error stays with the effect: the picture passes through unchanged, the effect panel shows the message in red with the line number of the file, and the other effects and layers keep running.
- A filter file that cannot be read at all (a mistake in the ISF header, an unsupported feature) cannot be told apart from a clip.

## Transitions as shader files {#shader-transitions}

A file with the line `#pragma nyrexvj transition` is a deck transition. It shows up in the transition lists under Your transitions, and not in the Library or in the effect list. Up to 32 transition files are listed, and the 15 built-in transitions are not touched. How to choose one is in [Your own transitions](#decks/custom-transitions). This is a complete example:

```glsl
#pragma nyrexvj transition
#pragma nyrexvj param softness float "Softness" 0 0.5 0.15
void main() {
    float t = mix(-softness, 1.0 + softness, uProgress);
    float m = 1.0 - ss(t - softness, t + softness, vUv.x);
    fragColor = mix(colFrom(vUv), colTo(vUv), m);
}
```

Besides the NyrexVJ style names (`vUv`, `uTime`, `uBeat`, `uBpm`, `uRes`, `ss` and the names of your `param` lines) a transition file can use:

| Name | What it is |
| --- | --- |
| `uProgress` | A float from 0 to 1 over the length of the transition. It is the plain progress of the deck switch. The built-in transitions ease it inside their own shader, a file of your own gets it as it is, so ease it yourself, for example with `ss(0.0, 1.0, uProgress)`. |
| `colFrom(uv)` | The finished picture of the outgoing deck: all layers, effects, colour and the look of the deck. |
| `colTo(uv)` | The same for the incoming deck. |
| `uFrom`, `uTo` | The two samplers behind them (`uChannel0` and `uChannel1`). |

The names `uProgress`, `uFrom`, `uTo`, `colFrom` and `colTo` cannot be used for your own controls.

- The file has exactly one image pass. Buffers, `picture`, media channels, `alpha` and `filter` are refused with a message. The lines `channel 0 from` and `channel 1 to` are what a transition file has by itself and are not written.
- The result is always opaque. Whatever alpha the file writes, the picture leaves with alpha 1, because the picture of a deck is opaque before it reaches the transition.
- Controls with `param` work like in a clip. Their values are stored with the deck settings and show in the Trigger window under Shader controls.
- An ISF file with the inputs `startImage` and `endImage` and a float input `progress` is read as a transition too, and `progress` becomes `uProgress`. It cannot also have an `inputImage`, import pictures or use passes with a `TARGET`.
- A file with a mistake stays in the list, marked with `(!)`, and shows its message in red.
- If the file is gone, is changed into something that is not a transition, or does not compile, the deck switch uses the built-in transition that is chosen next to it, the message stays visible and nothing else changes.

A new deck switch while a transition runs freezes the picture you see and fades from there, whichever kind was running and whichever kind starts. A transition can also be built from nodes, see [Transitions from nodes](#nodes/nodes-transitions). The folder `docs/shaders/` has two examples: `transition_iris.glsl` (an opening circle with a soft edge and a centre you can move) and `isf_transition_slide.fs` (an ISF transition that pushes the new picture in from one of four sides).

## The shader editor {#shader-editor}

Creator, Shader editor opens a window with a text editor on the left, a live preview on the right and a list of problems below the text. In the Clip window of a shader file, Edit in shader editor opens that file. New starts from one of seven templates, each with an info header, Open lists the files of the shaders folder, and the buttons Save, Save as, Reload from disk, Undo, Redo and Compile now do what they say. Live preview switches the preview and the compiling off. The templates are Starter with controls, NyrexVJ style, Neon tunnel (3D), Shadertoy style, Raymarched shapes (3D), Transparent background and Two passes with a buffer. Reference lists every name a shader can use, and Add info header puts the four header lines on top of a file that has none. The start option `--shader-editor [FILE]` opens the editor when NyrexVJ starts, see [The command line](#cli).

- The text has line numbers and colours for keywords, types, built-in functions, the NyrexVJ names, `#pragma nyrexvj` lines, numbers and comments. Ctrl+Z and Ctrl+Y undo and redo, Tab and Shift+Tab indent, Ctrl+/ comments a line, Ctrl+S saves and F5 compiles at once. The keys for saving and compiling can be changed, see [Your own shortcuts](#interface/own-shortcuts).
- A mistake is marked on its line in red, with the message as a tooltip on the mark in the margin, and listed below the text.
- The shader is compiled about 0.6 seconds after you stop typing, never while you type. Where the graphics driver can compile in the background, the program only waits for the result. Otherwise the driver compiles on the spot, the window says so, and the program can stutter for a moment. The preview is separate from your clips: it never changes a clip that is playing, and a shader that does not compile leaves the last working picture on screen with the message beside it.
- A shader that is very slow is drawn only every few frames in the preview, and one that needs more than 120 ms for a frame is stopped until you press Resume. Image filters are not shown in the preview, and images and videos used as channels are empty there.
- Save writes the file into the shaders folder in one step, and a clip that uses the file reloads by itself, as described above. The name may use letters, digits, space and `- _ . ( )`, up to 64 characters, and must end in `.glsl`, `.frag` or `.fs`. If another program changed or deleted the file while you were editing, the editor asks whether to keep your version, load the disk version or save a copy.

The editor does not have a search, several open files, autocompletion, a debugger or recovery files for unsaved text. Text over 256 KiB is refused, and lines over 1,500 characters are drawn cut off but kept.

> Warning: A shader that never ends can freeze the graphics driver, in the preview as in a clip, because a drawing that has started cannot be stopped.

> Tip: Keep the editor open next to the Output window while you work on a shader.

## Find, replace, lines and snippets {#shader-editor-tools}

The editor has the tools you know from a code editor. None of them changes how the shader is compiled; they only save typing.

- **Find and replace.** `Ctrl+F` opens the find bar above the text, `Ctrl+H` opens it with the replace field. Every match is marked in the text, the bar shows which match you are on out of how many, `Enter` goes to the next match and `Shift+Enter` to the previous one. Match case decides whether upper and lower case must match. Replace changes the current match and goes on to the next, Replace all changes every match at once and says how many it changed. `Esc` or Hide replace closes the bar.
- **Go to a line.** `Ctrl+G` opens a small field. Type the line number and press `Enter` or Go. A number past the end jumps to the last line.
- **Lines.** `Ctrl+D` duplicates the line with the cursor, or all lines of the selection, below itself. `Alt+Up` and `Alt+Down` move those lines up and down. Both are one step for Undo.
- **Brackets.** When the cursor stands next to a bracket, the bracket and its partner are marked, for `( )`, `[ ]` and `{ }`. A bracket without a partner is not marked.
- **Zoom.** Hold `Ctrl` and turn the mouse wheel over the text to make it bigger or smaller, from 60 to 250 percent. The size is kept while the editor is open.

**Snippets.** The menu Insert holds 17 ready-made GLSL functions in five groups. A click puts the function above `void mainImage` or `void main`, so it can be called from there, and the editor says Inserted. You still write the call yourself.

| Group | Snippets |
| --- | --- |
| Color | HSV to RGB, Cosine palette, Brightness of a color |
| Noise | Hash (random number), Value noise, Fractal noise (fbm) |
| Shapes | Circle distance, Box distance, Line segment distance, Soft edge from a distance, Smooth union |
| Space | Rotate 2D, Mirror into segments (kaleidoscope), Polar coordinates, Repeat space |
| Motion | Ease in and out, Pulse on the beat |

The keys `Ctrl+F`, `Ctrl+H`, `Ctrl+G`, `Ctrl+D` and `Alt` with the arrow keys belong to the text and cannot be given to other actions, like the other keys that edit text. The footer of the editor lists them.

## Plugin effect formats {#shader-plugins}

Since 0.123.0 NyrexVJ can load FFGL 2 video effects, as described below, and CLAP audio effects for the clip sound, see [Clip sound](#video/clip-sound). Both are experimental and off by default. Since 0.125.0 it also loads VST3 audio effects for the clip sound in the same place. The document docs/EFFECT_PLUGIN_FORMATS.md of the project reads the public sources about the three formats and their licences.

What you can use today instead, for a video effect:

| Way | Runs on | Where it shows up |
| --- | --- | --- |
| A shader file with `#pragma nyrexvj filter`, or an ISF filter | The graphics card | The effect list, as ISF: file name |
| A node effect | The graphics card | The effect list, as Node: name |
| An FFGL 2 effect | The graphics card, inside NyrexVJ | The effect list, as FFGL: name |
| A plugin of the category effect.video | The processor, so the result is late by one to three frames; with shader passes (API 1.4, in NyrexVJ itself) the graphics card, without delay | The effect list, see [Video effects](#plugins/plugin-effects) |

> Note: Shader files, ISF filters and node effects run on the graphics card and need no plugin. A plugin video effect has never run on a graphics card. How late it is and what it costs on a real card is not known.

## FFGL plugins {#ffgl-plugins}

FFGL is the plug-in format for video effects that Resolume and other VJ programs use. NyrexVJ loads effects of version 2 (FFGL 2) that take one picture. Sources, mixers and FFGL 1 plug-ins are listed with the reason and not loaded.

1. Open Settings, Plugins, FFGL plugins (experimental) and tick Load FFGL plugins.
2. Press Open FFGL folder and put the plug-in files into it. On Windows these are 64-bit `.dll` files; on Linux and macOS they have to be built for that system.
3. Press Rescan. Every file shows up with its name and how many of its controls NyrexVJ can use, or with the reason why it was not loaded.
4. The effect is now in the effect list as FFGL: name and works like any other effect, with opacity, blend mode, bypass, music reaction, animation and automation.

- The first four controls of the types number, whole number, list or switch are the four sliders of the slot. NyrexVJ does not open the own window of a plug-in, so the other controls keep their default.
- NyrexVJ hands the plug-in the time, the tempo and the place in the bar, so an effect that follows the beat can follow the one of NyrexVJ.
- The setting is saved in the effect by the name of the plug-in. On a computer without the plug-in, or with FFGL plugins off, the slot shows This FFGL plugin is not loaded and lets the picture through. Up to 64 plug-in files are loaded.

> Warning: An FFGL plug-in draws on the graphics card inside NyrexVJ. A faulty one can freeze or crash the program, and NyrexVJ cannot stop it. No real FFGL plug-in has been tried yet, neither on Windows nor on a graphics card. Try every plug-in before a show.

## What can go wrong {#shader-trouble}

Most problems show as a red message in the Clip window or in the effect panel. This table lists what you may see.

| What you see | What it means | What to do |
| --- | --- | --- |
| The clip stays dark and the Clip window shows a message in red with a line number | The shader does not compile. The number counts from the first line of your file. | Fix that line and save the file. A shader that works on one computer can need a small fix on another, because drivers are not equally strict, for example with `int` and `float`. |
| The compiler reports a redefinition | Your file uses a name that NyrexVJ declares already, such as `PI`, `rot` or `ss`. | Rename your function or variable. For code with its own helpers, add the line `#pragma nyrexvj plain`. |
| "The file has sections but no image section (#pragma nyrexvj image)" | The file has `buffer` or `common` sections but none says which picture is shown. | Add the section line `#pragma nyrexvj image`. |
| A multipass layer stays transparent and the Clip window names the video memory budget | The 512 MiB budget of the shader buffers is used up. | Use fewer layers with buffers, give the buffers a smaller `scale`, or lower the resolution of the layer. |
| An ISF file stays in the Library or the effect list with a message | The file uses something that is not supported, for example a vertex shader. | Read the message. The table in ISF files says what is read and what is not. |
| A saved change does not show | The file is not in the shaders folder, has another ending than `.glsl`, `.frag` or `.fs`, or is one of more than 128 files. | Check the folder and the name. The folder is looked at once a second. |
| The picture freezes or the graphics driver resets | An endless loop or a very heavy shader. | Restart NyrexVJ and try loops with small counts first. On Windows a reset can close the program. |
| A transition of yours is not used | The file is gone, does not compile, or is no longer a transition. The deck uses the built-in transition next to it. | Open the Trigger window. A file with a mistake is marked with `(!)` and shows its message in red. |

## Tested and not tried {#shader-tested}

The shader features were tested automatically, with a real render on a software renderer (Mesa llvmpipe on Linux), and by hand with screenshots on the same renderer.

> Note: Nothing was tried on a real graphics card. How strict the drivers of NVIDIA, AMD and Intel are with a broken shader, how long a big shader takes to compile there and how fast shaders run there is not known. Windows was only built, not run in a render test. Not tried either: a video as a channel (only images were), 4K output, an ISF file made by another program in bulk (only the five examples of the project were rendered), a comparison of the picture with VDMX, Resolume or another program that reads ISF, keyboards with dead keys and input methods that compose text, and an editor that stays open through a long show with video and projectors.
# 3D models {#models}

NyrexVJ plays 3D as ordinary clips: built-in scenes, glTF models of your own and scenes from the Clip Creator. This chapter says which model files work, which limits protect the show, how transparency and translucent objects behave, and where music, cameras, worlds and graphs are switched on and off.

## Built-in 3D clips {#builtin-3d}

Besides the shader clips there are clips that draw real 3D meshes: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh and Pulse Columns Mesh. They sit in the Library like every other clip, follow the layer colours, speed and scale, pulse with bass and kick and go through the same effects. They are drawn in the colours of the layer (Color A to Color B, or the rainbow switch). The camera orbits the scene by itself and fits it into the layer. The layer Scale zooms, and the layer Speed drives the orbit and the animation.

## Your own models {#own-models}

Put a `.glb` or `.gltf` file into the models folder. The Library shows the path and has a button that opens it. Press Scan again in the Library, no restart is needed. The model appears as Model: file name. You can also drag a model onto the NyrexVJ window. The sizes that are allowed are under [Limits that protect the show](#models/model-limits). A `.gltf` file keeps its `.bin` file and its pictures as separate files, so copy them all together and keep their relative paths. Paths with a drive letter, with `..` or that lead out of the models folder are refused.

| Area | What works | What does not work yet |
| --- | --- | --- |
| Files | `.glb` and `.gltf` (glTF 2.x) with an external `.bin`, embedded base64 data and relative picture files | Any required extension that is not on NyrexVJ's short list. The message names it |
| Shapes | Triangles, strips and fans, normals (made when missing), the first set of texture coordinates, vertex colours, quantized values, skins, morph targets | Points and lines, a second set of texture coordinates, tangents |
| Materials | Colour, metal and roughness, normal map, emissive colour and map with its strength, alpha modes opaque, mask and blend, double sided. Pictures in PNG and JPEG | Occlusion maps, texture transforms and other material extensions |
| Movement | Animation of nodes, skeletal animation of characters, morph targets (blend shapes), several meshes | Cubic spline animation is played as straight lines |

- Only models that lie directly in the models folder are listed, not those in subfolders, and at most 64 of them. The pictures and `.bin` files of a model may lie in subfolders next to it.
- A model loads in the background the first time a deck contains it, so the picture never stalls. Until it is ready, the layer is empty. There is a time limit of 60 seconds and a Cancel loading button.
- A file that is damaged, too large or uses an unsupported feature is refused. The reason is in the log and in the tooltip of the clip, in English. A picture that cannot be read only gives a warning, and the model loads without it.
- Layers and decks that play the same model share it in memory.
- An animation in the file plays by itself. The layer Speed drives it.

## Compressed models: Meshopt and Draco {#model-compression}

Some tools make a glTF file smaller by compressing its geometry. NyrexVJ knows two ways:

| Compression | Default | If the build does not have it |
| --- | --- | --- |
| Meshopt (`EXT_meshopt_compression`, made for example by `gltfpack`) | On, the decoder is part of the program | The file is refused with a message that names the build option `NYREXVJ_MESHOPT` |
| Draco (`KHR_draco_mesh_compression`) | Off. Draco is large and is only built when someone asks for it with `-DNYREXVJ_DRACO=ON` | The file is refused with the message "the file needs KHR_draco_mesh_compression, which this build of NyrexVJ was made without (CMake option NYREXVJ_DRACO)" |

If you meet the Draco message, export the model again with Meshopt or with no compression. A file that only lists Meshopt as used and brings a plain fallback buffer (`gltfpack -cf`) loads even without the decoder. Compressed data gets the same limits as plain data. Cut-off or tampered compressed data fails with a message and never reaches the graphics card.

## Lighting and materials {#lighting}

Models with metallic-roughness materials, normal maps, emissive maps and cut-out transparency are drawn with physically based lighting. Blended transparency is sorted back to front per mesh. Files compressed with Meshopt are read by default, see [Compressed models](#models/model-compression).

Lights inside a file are counted but not used, and so are cameras unless you pick one in the Clip Creator (see [Cameras and sky](#creator/creator-cameras)); the scene keeps its own lights, sky and camera, so a model that brings its own lights looks the same as before. A blended material is drawn after the solid parts, with the depth test on, from far to near by the distance of the centre of each mesh. It is not sorted per triangle, so two blended triangles of the same mesh can overlap in the wrong order. How translucent objects are ordered and what each choice costs is in [Translucent objects](#models/translucent-objects).

## Limits that protect the show {#model-limits}

Model files come from your disk, but model packs come from the internet, so NyrexVJ treats every file as untrusted. A file that goes over a limit is refused before anything reaches the graphics card, and the reason is in the log and in the tooltip of the clip. These are the limits you can meet:

| What | Limit | What happens |
| --- | --- | --- |
| Model files in the list | 64 models in the models folder and 128 scene packs (`.nyxclip`) in the clips folder | The rest is ignored and the log says so |
| Size of the file | A dragged model is copied up to 256 MiB. The loader takes 192 MiB for all buffers together | The file is refused |
| Vertices and indices | 2,000,000 and 6,000,000 for the whole scene | The file is refused with "vertex limit exceeded" |
| Nodes, meshes and animation keys | 10,000, 4,096 and 200,000 | The file is refused |
| Pictures | 4096 x 4096 pixels each and 192 MiB when decoded, all together | The picture is skipped with a warning, and the model loads without it |
| Skins and joints | 64 skins and 128 joints per skin | The file is refused. In the Clip Creator a model that would go over the limit is left out with a warning |
| Animated figures | 1024 joints per frame for all figures together | A figure that does not fit is skipped, and the log says how many. The others keep playing |
| Morph targets | 32 per mesh and 128 MiB of morph data. The eight strongest weights of a draw are applied | A file with more active targets looks nearly right instead of failing |
| Graphics memory | 640 MiB for one scene | The file is refused with "the scene needs about N MiB of graphics memory, the limit is 640 MiB" |
| Loading time | 60 seconds | Loading stops. Cancel loading stops it earlier |
| Objects in a Clip Creator scene | 64 | Add to scene does nothing beyond that |
| Levels of parents | 8 | The parent setting of an object that nests too deeply is cleared, the object goes to the top level and the warnings name it |
| Instances in one scene | 8,192 | Further instances are not drawn |
| Geometry graph | 48 nodes, 8 graphs per scene, 200,000 vertices, 1,000,000 indices, 1,024 instances, 4 subdivision levels, 4 noise octaves | The graph fails, its object is left out and the rest of the scene plays |

Every instance is a draw call of its own, so a graph with 1,000 instances of a detailed shape costs graphics time in proportion to the instances times their triangles. The limits above protect the memory, not the speed. Watch the numbers in the model information and in Settings, Performance.

## The model information {#model-info}

Select a model clip and look at the Clip window. It shows the loading state (Not loaded yet, Loading..., or Load failed with the reason), the number of Vertices and Triangles, the Skins with their Joints, the Morph targets, the Blended materials, the Lights in the file that are not used, the Cameras in the file (usable in the Clip Creator), the GPU memory and the Load time. If the loading fails, Try again loads the file once more. An animation in the file plays by itself.

> Tip: Models with a lot of triangles cost graphics time on every layer that shows them. Check Settings, Performance if a model slows the show down.

## Music, cameras, worlds and graphs {#scene-features}

Scenes that you build in the Clip Creator can do more than a plain model. The chapter [The Clip Creator](#creator) explains how you work with each of these. Here are the numbers and the switches. All four switches are in Settings, Performance, in the section Memory, and all four are on at the start:

| Feature | What it does | Ranges and limits | Switch |
| --- | --- | --- | --- |
| [Music on materials](#creator/creator-objects) | Every object, light and camera has up to four audio rows, each with a source, a target and an amount. Sources are Bass, Mid, High, Level, Kick, Beat and eight Bands. Rows on the same target add up | Colour shift plus and minus 8 turns, Roughness and Inflate and Ripple plus and minus 1, Texture shift plus and minus 8 | Music moves 3D materials. Off draws the material as authored and leaves the six material targets out |
| [Camera moves](#creator/creator-cameras) | Roll, moving the point the camera looks at, shot lengths and a glide from one camera to the next. A camera of a model file can be taken over as a normal camera | Roll plus and minus 180 degrees, Move X, Y and Z plus and minus 4, Shot length 0 to 32 beats, Glide 0 to 1, at most 8 cameras per scene | Camera moves in 3D scenes. Off gives hard cuts, no roll, no offset and no shot lengths. Cuts and Zoom still work |
| [Shared 3D worlds](#creator/shared-worlds) | Layers in the same world, World 1 to 4, are drawn into one space with one depth buffer, so the objects of two layers hide each other. The lowest visible layer is the owner and sets camera, lights and sky | World position X, Y and Z plus and minus 4 owner sizes, World turn plus and minus 180 degrees, World size 0.1 to 4. The layers need the same picture size | Shared 3D worlds. Off draws every 3D layer on its own scene |
| [Geometry graphs](#creator/geometry-graphs) | A small graph of nodes builds a mesh: Primitive, Subdivide, Transform, Noise, Twist, Merge, Instance (Ring, Line, Grid or Scatter), Material, Audio and Output | The limits are in [Limits that protect the show](#models/model-limits) | Geometry graphs. Off leaves graph objects out of scenes that load afterwards |

A few things to know. The camera of a scene moves inside the scene. It does not follow a real camera. In a shared world, a member layer ignores its own camera and Zoom. A translucent surface blends with what is behind it inside its own layer only, not with the objects of another layer. A layer that is hidden or bypassed, a scene that is still loading and a layer with another picture size draw on their own. Scenes saved with one of these features need a program that knows it: an older program refuses the file with its message about a newer version.

> Note: These features were tried with test scenes and software rendering, not on a real graphics card.

## Transparent background and scene opacity {#scene-transparency}

A 3D scene used to fill its whole picture with black, so a scene clip could only be a full frame. In the Clip Creator, the box Background has Transparent background. It draws the scene with nothing behind the objects, so the layers below show through and the scene can stand as a foreground over a video layer. Background color fills the empty part when Transparent background is off, black by default, and it is greyed out while the background is transparent. Scene opacity, from 0 to 1, fades the whole scene, background included, like the opacity of a layer, but it is stored in the clip, so it travels with the clip. The preview in the Clip Creator shows a chequerboard behind a transparent scene. The thumbnails in the Library are always drawn solid.

The Opacity of an object's material below 1 makes the object translucent. That works for the built-in shapes and for a graph object without a Material node. An imported model keeps the materials of its file. A scene from an older version stays solid black and draws the same picture as before. A program older than 0.110.0 draws a scene with these settings solid and opaque, and it loses the settings when it saves the clip again.

- Most layer effects do not know about transparency. In a test with all 92 effects on a 3D layer with a transparent background, 41 kept the empty area empty and 48 filled it with colour, among them Invert, Duotone, Film Grain, Kaleidoscope, Glow and Light Rays. Three effects cut parts out on purpose: Channel Mask, Edge Mask and Chroma Key. The full lists are in docs/KNOWN_ISSUES.md.
- Glow, Anamorphic Streak and Light Rays add light around the object, and that light reaches into the transparent area of the layer.
- Motion blur and feedback effects read the colour of the previous frame and not its alpha, so a trail fills a little of the transparent area.
- The glow of a material fades with its alpha, so a glowing translucent object glows less.

## Translucent objects {#translucent-objects}

An object is translucent when its material has an alpha below 1 or is a blended material from a model file. Parts with an alpha of 0.98 or more are drawn like solid parts. In the Clip Creator, the choice Translucent objects in the box Background decides how the translucent parts are drawn over each other. Solid and cut-out parts are always drawn first, and translucent parts are drawn after them without writing into the depth buffer. Each choice has a price and a weak spot:

| Choice | How it draws | What it costs | What it gets wrong |
| --- | --- | --- | --- |
| Sorted per object (the default) | From far to near by the distance of the centre of each object. Two objects that are equally far are ordered by their place in the object list | A sort of the translucent objects in every frame | Two translucent objects that cut through each other show in the wrong order in part of the overlap, because the sort is per object and not per triangle. In the test of two planes crossing at 90 degrees the picture differed from the other order by about 27 of 255 levels, only where they intersect. Turning the camera on the spot can change the order |
| Sorted per object, stable order | The same, but the distance is measured from the camera to the centre, and a tie is decided by size, material and position. The order of the list never changes the picture | The same as above | The crossing planes are still drawn in one fixed order, so the overlap can still be wrong. Two objects whose distances really cross swap their order, as they should |
| Weighted blended, no sorting | All translucent parts are drawn in one pass with a weight by depth, without any order. Near parts count more than far ones | Two float buffers the size of the picture, 10 bytes per pixel, about 19.8 MiB at 1920 x 1080. They are made when the first scene with this choice draws and given back after 180 frames without one | It is an approximation. The colour of a far bright object seen through a near dim one is only roughly right, and two surfaces with the same depth and alpha mix evenly whichever is in front. Against the exact order the test was off by up to 16.5 of 255 where layers overlap. How much of the background shows through is exact |

Weighted blended needs a graphics card that can render into float buffers. If it cannot, the log says "3D weighted blending is not available on this graphics card" and the scene is drawn with the stable order from then on. The list order never matters with it.

A scene from an older version uses Sorted per object and draws the same picture. The choice is stored in the scene and travels with the clip. An older program ignores it and sorts per object.

> Note: The picture of every choice was checked against a calculation on the processor, and on software rendering only. A graphics card rounds blends and depth differently. Nobody has judged the weighted mode by eye on a scene with many layers, and nothing here was tried on Windows or a real projector. Look at your own scene with all three choices while the camera moves, before the show.

## The alpha convention and the outputs {#scene-alpha}

Inside NyrexVJ there is one rule for transparency: the picture of a layer is premultiplied, which means its colour is already multiplied by its alpha. That is why a soft edge or a translucent surface shows no dark or light halo. What leaves the program depends on where it goes:

| Where | What you get |
| --- | --- |
| The picture of a layer, the effects and the mix of the layers | Premultiplied. A layer in the normal blend mode keeps its alpha and its opacity, and the layers below show through |
| The output window, Spout, NDI and a live recording | Opaque. A transparent scene is seen over black, without a halo. A receiver cannot get the alpha channel from the live path |
| An offline render with Transparent background | The colour and the alpha belong together, so a 3D layer with a transparent background exports with alpha 0 outside and about 128 on a half transparent object. It needs a format with alpha: ProRes 4444, HAP Alpha, FFV1 or VP9 |
| The thumbnails in the Library | Always drawn solid and at full opacity |

If a receiver needs the alpha channel, make an offline render, see [Offline render](#recording/record-offline). The blend modes from Subtract on, deck transitions and the master colour grade still write opaque pixels in a render, and the report of the render says so.

> Note: The alpha path was checked with software rendering. A real graphics card, a 4K picture, Windows and a real receiver were not checked. Look at an offline render on a light and a dark background before you rely on it: the edge of a translucent object must show no dark ring or light halo.
# The Clip Creator {#creator}

## What it is {#creator-what}

The Clip Creator builds your own 3D scenes from shapes, models and lights. You let everything move with the music and save the result as a portable `.nyxclip` file. Open it from the Creator menu, Open Clip Creator. New 3D scene opens it with an empty scene, and Start from a template starts from one of the built-in scenes.

## Menus, workspaces and areas {#creator-layout}

The Clip Creator is laid out like a small Blender. The menu bar at the top has File (New, Open with the templates and your scenes, Save, Save copy, Use as clip), Edit (Undo, Redo, Duplicate, Delete), Add to scene and View (Grid, Snap, Play or Pause, Restart, Simulate audio, Free camera, Reset camera, Use this view as the clip camera).
- Add to scene has Mesh with Plane, Cube, Sphere, Cylinder, Cone, Torus and Torus Knot, then Geometry graph (see below), Model from the library, which lists the `.glb` files of the models folder, and Light with a Directional light or a Point light, up to four. `Shift+A` opens the same menu at the mouse.
- Next to the menus are the two workspaces. Layout shows the list of objects and lights on the left, the preview in the middle with the playback row under it, and the inspector on the right. Shading shows the preview on top and the material of the selected object below it: Material presets with ready looks such as White plastic, Chrome, Gold, Glass, Neon pink or Lava, a row of Colors, and next to them every material value. On the right it shows World, the scene, cameras and sky.
- Every area can be made bigger or smaller: drag the line between the preview and the area under it up or down, and drag the borders between the columns sideways. The preview keeps its 16:9 picture and grows with its area.
- The list on the left has Scene, camera and sky, the objects and the lights, an Add to scene button and Duplicate, Delete, Move up and Move down for the selected object or light.
- With Free camera on, drag in the preview to orbit and use the mouse wheel to zoom. With it off, the preview plays with the camera of the scene. Simulate audio plays a demo beat so you can see the music reactions; with it off, the preview uses the audio of the program. Under the preview you see the vertices, triangles and graphics memory of the scene, and warnings.
- The inspector on the right shows what you selected. An object has Name, Visible, Counts for camera framing, Parent, Transform (Position, Rotation, Scale and Repeat, a ring or a line of copies), Material with its textures, Animation and Audio. A light has its own settings, and Scene, camera and sky has the cameras, the sky and the Background box.

![The Clip Creator with a sphere, the object list and the material settings](creator.webp)

## Moving, turning and scaling in the preview {#creator-gizmos}

You can work on the scene right in the preview, much like in a 3D program. The column of four icon buttons at the top left of the preview picks the tool: Select, Move, Rotate and Scale, the active one in blue. The three icons at the top right switch the floor grid, the steps (Snap) and the camera between the free camera and the camera of the scene; the text next to the tools says which view you see and what is selected. The list on the left shows an icon for each object and light, an eye that hides or shows an object, and above it small buttons to add, duplicate, delete and move up or down. The play bar under the preview has icons for restart and play or pause and shows the time. The tools work while Free camera is on.

- **Select** (`Q`): a click on an object or a light in the picture selects it, the same as a click in the list on the left. A light is drawn as a small marker. Dragging on empty space orbits the camera.
- **Move** (`G`): three arrows appear on the selected object, red for X, green for Y and blue for Z. Drag an arrow to move the object along that axis only. A point light can be moved the same way.
- **Rotate** (`R`): three rings appear. Red turns around X, green around Y and blue around Z. Drag along a ring to turn the object.
- **Scale** (`S`): three handles with small boxes appear. Drag one to make the object longer or shorter along that axis, or drag the white box in the middle to scale it evenly.

The arrows and rings follow the axes of the scene, not those of the object, so red always points along X of the world. A handle lights up when the mouse is over it. One drag is one step for Undo, and the numbers in the inspector on the right follow while you drag. With Snap on, Move goes in steps of 0.1, Rotate in steps of 15 degrees and Scale in steps of 0.1. Hold `Ctrl` while you drag to get the opposite for this one drag: free movement with Snap on, steps with Snap off.

Grid draws the floor with the red X axis and the blue Z axis through the middle of the scene. With Free camera on, a small axis cross at the bottom left shows where X, Y and Z point from where you look. Dragging with the middle or the right mouse button orbits at any time, also over an object, and the mouse wheel zooms. `Home` puts the view back to the start.

| Key | What it does |
| --- | --- |
| `Q`, `G`, `R`, `S` | Select, Move, Rotate, Scale |
| `Shift+A` | Opens the Add to scene menu at the mouse |
| `Shift+D` | Duplicates the selected object or light |
| `X` | Deletes the selected object or light |
| `Home` | Puts the preview camera back to the start |

The keys work while the Clip Creator has the focus and you are not typing in a field. You can change them in Settings, Shortcuts, in the group Clip Creator. A new object from Add to scene is selected at once, so you can grab its arrows straight away.

> Note: The math behind the handles (projection, picking and dragging) is covered by automated checks, and the preview ran in a scripted test on a software renderer. Dragging with a real mouse on a real graphics card was not tried before this release.

## Objects, materials and animation {#creator-objects}

A material has a colour, Metallic, Roughness, a glow colour and strength, and optional Texture, Normal map and Glow map. A model keeps the materials of its file, so Material is only there for the built-in shapes and for geometry graphs. Opacity below 1 makes the object translucent: it is drawn after the solid objects and sorted by its distance, so the objects behind it show through. Double sided also draws the inside of the shape. Tick Follow the layer colors to let the object take the colours of the layer it plays on, so one scene can be recoloured with one click. Animation has two rows. Each has a tick box and a movement: Spin, Bob, Orbit, Pulse or Sway, with Speed (turns per second, -8 to 8), Height, Radius, Strength or Angle (-50 to 50), an axis X, Y or Z for Spin and Sway, and Offset per copy, which shifts the movement of each copy of a Repeat. A light has a Type (Directional or Point), a Direction (towards the light) or a Position, a Color, an Intensity (0 to 100) and its own Audio rows, which can move its intensity.

Under Audio reactions each object has four rows. The source is Bass, Mid, High, Level, Kick, Beat (a pulse that follows the beat clock, so it also works with tap tempo and without sound) or one of eight Bands that split the spectrum from deep to high. The target is Size, Glow, Twist or Lift, or one that changes the material: Colour shift turns the hue (1.00 is one whole turn, so 0.33 turns red into green), Roughness makes the surface duller or shinier, Texture shift X and Y slide the texture, Inflate pushes the surface out along its normal and Ripple sends a wave over it. Rows on the same target add up, and a child object takes what its parent got. The music can also move the light intensity and the camera: zoom, orbit, tilt, roll, field of view and the point it looks at.

Colour shift, Roughness and Texture shift change what the shader draws; Inflate and Ripple move the points of the shape and keep the old normals, so a deep ripple on a sharp shape is lit as if it were flat. With Simulate audio ticked the preview plays a fixed pretend music, so the same moment always gives the same picture, and a saved scene keeps its rows. A row with a source or target the program does not know is left out and named in the warnings under the preview. The switch **Music moves 3D materials** under Settings, Performance turns the six material targets off; Size, Glow, Twist, Lift, Light and Zoom keep following the music.

**Parent.** Each object has a Parent drop-down, and the list shows children indented under their parent. A child moves, turns and scales with its parent and takes the music reactions its parent got on top of its own, so a small object can ride on a big one. Objects nest up to 8 levels, and the drop-down offers only objects that would not make a loop. Deleting a parent moves its children up one level; Duplicate copies the object without its children. A scene that uses a parent is saved as version 4 and needs 0.70.0 or newer; one that does not is saved as before.

## Cameras and sky {#creator-cameras}

A scene can hold up to eight cameras. Under Cameras, a click on a name selects the camera and plays it (the list says playing), and New, Duplicate and Delete change the list. Pick the one that plays, or let the clip cut between all of them every few beats with Cut (beats), from 0 to 32. A camera has a distance, a height angle, a start angle, a field of view, an orbit speed and a height sway. Roll turns the picture around the line of sight. Move X, Y and Z move the point the camera looks at, in scene radii, and the camera goes with it. Shot length (beats) keeps this camera for its own number of beats; 0 uses Cut (beats). Sky and exposure set the colours of the sky, the horizon and the ground, the sky brightness and the exposure. The sky lights the scene and shows in shiny objects; it is not drawn as the background.

**Background and transparency.** In the Background box of the scene, Transparent background draws the scene without a background, so the layers below show through (the preview shows a chequerboard behind it). With it off, Background color fills the background, black as before. Scene opacity fades the whole scene, background included, like the opacity of a layer, but it is saved in the clip. The live outputs (the output window, Spout, NDI, a live recording) stay opaque: a transparent scene is seen over black there. Only an offline render with Transparent background keeps the transparency, in a format that has it.

**Translucent objects.** The Translucent objects choice in the Background box decides how translucent objects are drawn over each other. Sorted per object is the old way and the default: from far to near by the distance of the centre of each object, with the order of the object list deciding between two that are equally far. Sorted per object, stable order decides such a tie by the objects themselves (their size and material) and takes the distance from the camera to the centre, so the order of the list never changes the picture and turning the camera on the spot never changes the order. Weighted blended, no sorting draws all translucent objects in one pass with weights by depth, so nothing is sorted and the list does not matter; the picture is an approximation of the true order (a near object counts more than a far one, and two crossing objects look the same in both orders), and it needs float render targets on the graphics card, otherwise the stable order is used.

**Glide.** With Glide into the next camera above 0, the camera does not jump at a cut. Over the last part of each shot, 1.00 being the whole shot, it moves to the pose of the next camera, with the Smooth or the Linear curve (the same curves as the keys of the Show timeline). A glide follows the beat clock like the cuts do, so it also works with tap tempo and MIDI clock.

**Music on the camera.** The target list of a camera row has Zoom, Orbit, Tilt, Roll, Field of view and Move X, Y and Z. A value of 1.00 turns the camera 90 degrees around the scene (Orbit), tilts it 45 degrees (Tilt), rolls it 45 degrees (Roll), widens the lens by 30 degrees (Field of view) or moves the point it looks at by half a scene radius (Move). The height angle stays between plus and minus 85 degrees and the field of view between 15 and 110.

**Cameras from a model.** If a model of the scene has cameras, they are listed under Cameras in the models. Use camera adds one as a camera of the scene, with the field of view of the file. It is the pose the file's camera has at rest, relative to the middle and size of the whole scene; an animation of the camera is not played, it does not follow the model if you move the model later, and a camera that is not a perspective one cannot be used.

**On the layer.** For a scene clip the Clip window has a Camera section with Camera orbit (plus and minus 180 degrees), Camera tilt (plus and minus 60) and Camera field of view (plus and minus 30). They add to the camera of the scene and are control targets (`layer/N/camera-orbit`, `camera-tilt`, `camera-fov`), so MIDI, OSC, the web interface and the lanes of the Show timeline can drive them; a camera move over time is a lane with keys.

The switch **Camera moves in 3D scenes** under Settings, Performance turns all of this off: no glide, roll, look-at offset or shot length, and the camera targets and the three layer controls are ignored. Cuts and Zoom keep working. A scene that uses none of it is saved as before and opens in older programs; one that uses it needs 0.69.0 or newer.

## Shared 3D worlds {#shared-worlds}

Normally every 3D layer draws its own scene, and the upper layer covers the lower one. In a shared world the layers are drawn into one space with one depth buffer, so their objects hide each other where they overlap, with the correct one in front, whichever layer is on top. Each layer keeps its own scene, its own animation and its own music reactions, and keeps its effects, blend mode and opacity, because it is still drawn into its own picture.

In the Clip window of a scene clip the section Shared 3D world has a World choice: Own scene (the old way) or World 1 to 4. Put the layers that should meet in the same world. The lowest visible layer of the world is the owner: its camera, lights and sky are used by all of them. The other layers are placed relative to it with World position X, Y and Z (in sizes of the owner, minus 4 to 4), World turn (minus 180 to 180 degrees) and World size (0.1 to 4; 1 fits the layer to the size of the owner). The owner can be moved the same way relative to the camera. The four position and turn sliders are control targets (`layer/N/world-x`, `world-y`, `world-z`, `world-yaw`), so MIDI, OSC, the web interface, macros and the Show timeline can move a layer through the world.

Some things to know. A translucent surface blends with what is behind it inside its own layer only, not with the objects of another layer. A layer that is hidden or bypassed, a scene that is still loading and a layer with another resolution than the owner draw on their own. A layer that is not the owner ignores its own camera and Zoom, because a world has one view. Scenes made in the Clip Creator and glTF models use the lights of the owner; the classic-looking built-in scenes keep their own lights.

The switch **Shared 3D worlds** under Settings, Performance turns it off: every layer draws its own scene again, whatever world it is set to. An example is in `docs/examples/shared-3d-world`: an arm and a cube, two clips that overlap in space, and a preset that puts them in World 1.

## Geometry graphs {#geometry-graphs}

A geometry graph builds a 3D shape in a few steps instead of taking one of the built-in shapes: start with a shape, roughen it, twist it, repeat it in a ring and let the music swell it. It lives in the Clip Creator and is a graph of its own, not the node editor for effects.

Add to scene, Geometry graph adds an object that shows a graph. Pick one in the Graph drop-down or press New graph; Duplicate graph and Delete graph do what they say, and the Graph name can be changed. Below that the graph is a list of nodes. Every row has a kind, one or two inputs (the nodes that come before it) and its values; Add node adds a row and Remove node takes one away. The input drop-down offers only nodes that would not make a loop. A line under the list shows the vertices, triangles and instances of the result and the time it took.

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

The graph is worked out once, when the scene loads, and the result is kept, so the music never builds it again. That is why the music reactions are limited to what the shader can do.

A graph has limits: 48 nodes, 200,000 vertices, 1,000,000 indices, 1,024 instances and 4,000,000 triangles drawn per frame (the triangles of the shape times the instances). Every instance is its own draw call, so a thousand instances of a detailed shape are heavy; use few triangles for the shape you repeat. If a graph breaks a limit, loops back on itself, has no Output or a missing input, the object is left out, the message under the preview names the node, and the rest of the scene plays.

The switch **Geometry graphs** under Settings, Performance turns the feature off for scenes that load from then on: objects with a graph are left out and the warnings say so. A scene that uses a graph is saved as version 5 and needs 0.71.0 or newer; one that does not is saved as before. An example is in `docs/examples/geometry-graph`: a ring of 14 rocks that grows with the kick, and a twisted knot that swells with the bass.

The graph editor has an Open the canvas button that shows the same nodes on a canvas with connections, comments, search, copy and paste.

## Templates, saving and using {#creator-save}

Start from a template (Creator menu, Start from a template, or File, Open in the window) or from an empty scene with New. Save writes a `.nyxclip` file into the clips folder. It contains the scene description and, as copies, the .glb models and the PNG or JPEG textures the scene uses, up to 200 MiB, so one file is all you need to share a scene. It then shows up in the Library under Scenes as Scene: name. Use as clip also puts it into the selected cell of the deck. Save copy saves the scene under a new name.

Only .glb models can be stored in a scene. A .gltf that needs separate files is listed in the Assets view but cannot be used. Undo and Redo (the buttons, Ctrl+Z, and Ctrl+Y or Ctrl+Shift+Z) go back up to 64 steps, and Ctrl+S saves, while the Clip Creator has the focus and you are not typing in a field. You can change the keys, see [Your own shortcuts](#interface/own-shortcuts). A star in the title means unsaved changes, and New or Open ask The scene has unsaved changes. Discard them? first. An unsaved scene is kept in the recovery folder in case the program closes unexpectedly.

## Limits {#creator-limits}

| What | Limit |
| --- | --- |
| Objects in a scene | 64 |
| Lights | 4 |
| Cameras | 8 |
| Audio rows per object or light | 4 |
| Animation rows per object | 2 |
| Copies of a Repeat | 2 to 64 |
| Nesting of parents | 8 levels |
| Undo steps | 64 |
| Names | 64 bytes |
| Models and textures stored in one `.nyxclip` | 200 MiB together |

The limits for models, such as vertices and file sizes, are in [Limits that protect the show](#models/model-limits), and the limits of a geometry graph are above.

> Note: The Clip Creator, its preview and the alpha rules were tested with automated checks and a scripted run on a software renderer (Mesa llvmpipe). Nothing was tried on a real graphics card, at 4K, on Windows or with a real receiver that reads alpha, and no frame times were measured on real hardware. A real card may round blends differently or refuse the float targets of Weighted blended, which then falls back to the stable order.

# Text, particles and effect chains {#generators}

Three tools that make your own content without a shader: text clips for names and messages, particle clips for sparkle, snow and confetti, and effect chains that save the effects of a layer so you can use them again. Text and particles are normal clips. You put them in a cell, play them on any layer, add effects, blend them over other layers and send them to every output like any other clip.

## The window {#generators-window}

Creator, Text and particles... opens one window with two tabs, Text and Particles. Creator, Effect chains... opens the window for chains, and the same window opens from the button Effect chains... under the effect slots of a layer or of the master.

- The top of the Text tab lets you open a saved text, and New starts a fresh one. The top of the Particles tab lets you start from a built-in clip, a graphics card clip or a file you saved. The settings are below, and a live preview is next to them that reacts to the music that is playing.
- Save as clip writes the file and puts the clip in the Library under the filter Generators within a moment. If the clip is already playing on a layer, it changes to the saved version while it plays.
- The Particles tab has Open folder for your files, and the Text tab has Open fonts folder. In the Clip window of a text or particle clip, Edit... opens this window with that file.

![The Text tab of the Text and particles window with a preview](generators.webp)

## Text clips {#text-clips}

A text clip shows a text with a background that is see-through, so the layer below stays visible around the letters. It is saved as a small file in the `texts` folder and shows in the Library as Text: name.

| Setting | What it does |
| --- | --- |
| The text box | Up to 1000 characters, 2000 bytes and 40 lines. Line breaks stay where you put them. A longer text is cut and the window says so |
| Font | The fonts NyrexVJ found, and your own fonts from the fonts folder |
| Size | How tall the text is, as a share of the picture height (0.02 to 0.9) |
| Horizontal and vertical alignment | Left, Center, Right and Top, Middle, Bottom |
| Line spacing, Letter spacing, Pair kerning | Space between lines (0.5 to 3), between letters (-0.5 to 2), and the fine fitting of letter pairs (on or off) |
| Wrap width | Lines break at this share of the picture width (0 to 1). At 0 the text is not wrapped |
| Position X and Y, Shadow | Where the text sits (-1 to 1 on both axes) and how strong the shadow is (0 to 1) |
| Colour | Layer colour (the colours of the layer), White or Rainbow |
| Animation, Animation speed, Animation strength | No animation, Typewriter, Fade in, Slide up, Wave, Pulse, Follow the audio level or Bounce, and how fast (0.1 to 4) and how much (0 to 1) |

The animations run on the clock of NyrexVJ, so they stay in step with the beat.

> Tip: Make a text with just a name, put it on the top layer and use the opacity and a blend mode of that layer to fit it into the picture.

## Fonts and characters {#text-fonts}

Put your own `.ttf`, `.otf` or `.ttc` files into the `fonts` folder (the button Open fonts folder shows it). NyrexVJ also uses the fonts of your system. Text is read as Unicode, so umlauts, accents, symbols such as a music note, Greek, Cyrillic and Japanese or Chinese characters are all possible, as long as the font you chose contains them.

> Note: A character that the font does not have is shown as a question mark, and the window says so. NyrexVJ does not do text shaping: ligatures, Arabic and Indian scripts, right to left text and colour emoji are not supported. Fonts are read by a small library that is not written for hostile files, so only use fonts you trust.

## Particle clips {#particle-clips}

A particle clip shows many small soft dots that are born at a place, move and fade away. Six clips come with the program (Sparks, Snow, Embers, Fountain, Confetti and Bubbles). Your own are saved in the `particles` folder and show in the Library as Particles: name.

| Group | Settings |
| --- | --- |
| Emission | Particles per second (0 to 2000), Burst on every beat (0 to 500), Lifetime (0.2 to 10 seconds) and Lifetime variation (0 to 1) |
| Motion | Speed (0 to 3) and Speed variation (0 to 1), Direction (-360 to 360 degrees), Spread (0 to 360 degrees), Gravity (-3 to 3), Drag (0 to 5), Turbulence (0 to 1), Swirl (-4 to 4) |
| Look | Size (0.002 to 0.25), Size at the end (0 to 3), Size variation, Fade in and Softness (0 to 1), Colour (Layer colours, Rainbow or White), Add light (glow) |
| Emitter | Shape (Point, Line, Ring, Box), Origin X and Y (-1 to 1), Extent (0 to 1), Random seed |
| Music | Level adds particles (0 to 4), Level grows particles (0 to 2), Level speeds particles up (0 to 2) |
| Preview | Play and Restart, next to the preview |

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

> Note: If the setting is off, if the graphics driver cannot do it, if the shaders do not compile or if the driver reports an error, the clip runs on the processor with fewer particles and the window says why. On the processor a GPU clip looks sparser, because far fewer particles fit.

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

> Note: Text and particle clips were tested with automated checks and on a software renderer. They were not tried on a real graphics card or on Windows, and nobody has measured how fast a card draws them.

## Effect chains {#effect-chains}

A chain is the four effects of a layer, or of the master, saved with their settings and their reaction to the music. It is a recipe for the four effect slots that are already there, not a new kind of effect.

1. Set up the effects of a layer, then press Effect chains... under the effect slots.
2. Under Save the current effects as a chain give it a name and a short description (up to 200 bytes) and press Save chain. The button needs a name and at least one effect in the slots.
3. To use a chain later, pick a layer or the Master under Applies to, select the chain and press Apply. It replaces the four slots of that layer and Ctrl+Z undoes it.
4. Search by name, description or effect finds chains, and Show a preview draws the selected chain on a test picture before you apply it.

Export copies a chain to a path you type (a folder, or a file ending in `.nyxchain`) and Import reads a `.nyxchain` file from a path. Open chains folder shows the folder. If a chain uses an effect that does not exist on your computer, for example a node effect from somebody else, the window names it, keeps the other effects and leaves that slot empty. A chain with more than four effects is shortened with a notice. A damaged file, a file over 32 KiB or a file of another format is refused and changes nothing. A chain file is data: it is checked when it is read and nothing in it is ever run.

![The Effect chains window with the list, the search and the preview](effect-chains.webp)

## Files and sharing {#generator-files}

Everything in this chapter is a small text file in the data folder. You can copy it to another computer or send it to a friend.

| File | Folder | What it holds |
| --- | --- | --- |
| `.nyxtext` | `texts` | A text clip |
| `.nyxpart` | `particles` | A particle clip |
| `.nyxchain` | `chains` | A chain of four effects |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Your own fonts |

Show packages do not pack these files yet. The plan of an export lists text and particle clips as clips the other computer has to have, so copy the files by hand. Start options open the windows when NyrexVJ starts: `--generators`, `--chains` and `--gpu-particles`, see [The command line](#cli).

# The node effect editor {#nodes}

The node editor lets you build an effect, or a deck transition, without writing code. You place nodes, connect them with lines, and NyrexVJ turns the graph into a shader. This chapter shows the window, the work in the graph, groups and comments, every node, the files and the limits.

## What it does {#nodes-what}

You connect nodes for pictures, audio, beats, LFOs, maths, colour, distortion, noise and shapes, and NyrexVJ turns the graph into one shader. The result is a normal effect: it shows in the Library as Node: name, goes into any layer or master slot, has up to four sliders and can read the macros, the audio and the beat. The whole graph becomes one shader with one draw, like an effect written by hand.

## Quick start {#nodes-quick}

1. Open the editor with Creator, Node effect editor, or with Edit nodes below a node effect in the effect rack. You can also start NyrexVJ with `--node-editor`, see [The command line](#cli).
2. Press New and choose New effect, or press Create examples for four ready made effects: Wavy Rainbow, Mirror Swirl, Kick Pulse and Trails.
3. Right click in the graph and search for a node. Drag from an output pin on the right of a node to an input pin on the left of another to connect them. The Output node is the end of every effect.
4. The effect is saved and rebuilt 0.35 seconds after your last change, never while you hold the mouse button or type.
5. Press Add to layer to put the effect into the first free slot of the selected layer.

![The node effect editor with a graph of connected nodes](node-editor.webp)

## The window {#nodes-window}

The top bar and the side panel of the editor have these controls.

| Control | What it does |
| --- | --- |
| New | Opens a menu with New effect and New transition. |
| Open an effect... | The list of the files in the nodes folder. A transition has the word transition behind its name. |
| Name field | The name of the effect. It shows in the Library as Node: and the name. A new name is taken when you leave the field. |
| Delete | Asks Delete this effect? and then removes the file from the nodes folder. |
| Arrange | Places the nodes in columns from the inputs to the output. |
| Group | Turns the picked nodes into a group. It is dimmed until you pick nodes. |
| Snap | Nodes snap to a grid of 16 units while you move them. Hold Alt to move freely. On by default. |
| Overview | A small map of the whole graph in the lower right corner, with the visible part as a yellow frame. Click or drag in it to move the view. On by default. |
| Add to layer | Puts the effect into the first free slot of the selected layer. It is dimmed for a transition and inside a group. |
| File path, Export, Import | Type a path. Export copies the open effect to that path, and Import reads an effect from it. Dropping a `.nyxfx` file on the NyrexVJ window imports it too. |
| Create examples | Writes the four example effects into the nodes folder. It tells you when they exist already. |
| Effect controls | In the side panel: four rows, Control 1 to 4. Each has a label and a default value from 0 to 1. |
| Selected node | In the side panel: the name and group of the picked node and how often it reads the picture. |
| Zoom | In the side panel: the buttons for zooming out and in, the zoom in percent and Reset for 100 percent. |

The lower left corner of the graph shows how many nodes and links there are, the zoom (20 to 300 percent) and how many nodes are picked. With two or more nodes picked, the right-click menu of a node has Align left, Align top and Spread out from left to right or from top to bottom. The headers of the nodes have one colour per category: Input red, Shape orange, Noise ochre, Colour yellow, Vector purple, Maths blue, Distort teal, Filter green.

The status line below the graph is green when the graph is fine. It says The effect compiles or The transition compiles, how many texture reads the graph has, and uses the previous frame where that is so. When something is wrong, the line is red and names the node and the problem. The last line says Saved or Saving...

## Working in the graph {#nodes-graph}

| Action | How |
| --- | --- |
| Add a node | Right click on empty space, type to search or open a group of nodes in the menu, then click the node |
| Move a node | Drag it. All picked nodes and comments move together |
| Connect | Drag from an output pin (right side) to an input pin (left side) |
| Remove a link | Drag a connected input away, or right click the node and choose Disconnect inputs or Disconnect outputs |
| Change a value | Drag the value box, or double click or Ctrl+click it and type a number. A list value (Shape, Mode, Edges) opens a menu |
| Delete a node | Select it and press Delete or Backspace, or right click, Delete. The Output node cannot be deleted |
| Duplicate | Ctrl+D or right click, Duplicate |
| Move the view | Middle mouse button, or drag on empty space |
| Zoom the view | Ctrl and the mouse wheel zooms towards the mouse; `=` and `-` zoom in and out, `0` goes back to 100 percent |
| Undo and redo | Ctrl+Z, and Ctrl+Y or Ctrl+Shift+Z |
| Tidy up | The Arrange button places the nodes in columns from the inputs to the output |
| Select several | Ctrl+click nodes, or Ctrl+click or Shift+drag on empty space for a box |
| Select all | Ctrl+A |
| Copy, cut, paste | Ctrl+C, Ctrl+X, Ctrl+V |
| Group | Group the selection or Ctrl+G |
| Open a group | Double click the group node, or right click it and choose Open the group. Back leaves it |
| Comment | Right click on empty space, Add a comment |

Inputs that have a link show no value box, because the link wins. An input without a link shows its own value, which is built into the shader. A new link into an input that already has one replaces the old link.

There are four kinds of values: Number (one value), Vector 2 (a position), Colour (red, green, blue) and Colour with alpha. A number can feed a vector or a colour (it is copied into every part). A colour can feed a colour with alpha (alpha is 1) and the other way round (alpha is dropped). A vector 2 and a colour cannot be mixed. Nodes that work with several kinds, such as Add, Mix and Clamp, take the widest kind of their inputs. A connection that would make a loop or that cannot be converted is refused when you drop it.

## Groups, comments, copy and paste {#nodes-groups}

A group turns a few nodes into one node. Pick the nodes, press Group the selection (Ctrl+G) and name the group. The group node has the inputs and outputs that the picked nodes had to the rest of the graph. Double click a group node to work inside it, and press Back to leave it. Inside a group, Group Input nodes are the inputs of the group node and Group Output nodes are its outputs. The default of a number input is the value that shows on the group node, so it works like a setting of the group. Your groups in the add menu lists the groups of the effect, and you can add one as often as you like.

- A group is saved inside the file of the effect. Copying the file copies its groups, and pasting nodes that use a group into another effect brings the group along.
- When you change a group, every group node of that effect is updated. A link that no longer fits is removed.
- Groups can contain groups, up to 4 levels deep. A group may only use groups that are defined before it, so a loop of groups cannot be written.
- A group is put into the graph before the shader is made, so an effect with groups is still one shader with one draw. The limits below count the nodes after that step.
- Inside a group the editor does not build a shader. It shows a hint, and the whole effect is checked when you go back. Undo and redo work on one level: when you open or leave a group, the history starts again.
- The Output node cannot be put in a group, and Group Input and Group Output nodes cannot be grouped again.

A comment is a coloured box with up to 200 bytes of text, to say what some nodes do. Right click on empty space and choose Add a comment, double click it or right click and choose Edit the text to change the text, and drag its corner to make it bigger. A graph can have 32 comments in 6 colours, and they are saved with the file.

Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste the picked nodes through the clipboard of the system, also into another effect or another NyrexVJ. The clipboard holds plain text that starts with `nyrexvj-graph-fragment`. The text says which kind of graph it comes from, so a part of an effect cannot be pasted into an event graph. Text from another program, a part from a newer program, a part over 256 KiB and a damaged part are refused with a message and change nothing. A paste follows every limit of the graph, leaves out what does not fit and says that some parts could not be pasted. Search in the add menu finds a node by parts of its name, in any order.

## Canvas for the event graph and the geometry graph {#nodes-canvas}

The same canvas is used in two more places. The event automation window has a List and a Canvas view of the same rules, see [Event automation](#timeline/timeline-events). The geometry graph editor of the Clip Creator has Open the canvas, see [Geometry graphs](#creator/geometry-graphs). Both draw the nodes with their connections, with search, comments, a box selection, copy, cut, paste, duplicate, Arrange the nodes, Show everything and the checks of the graph on the nodes (red for an error, yellow for a warning, the message as a tooltip).

- While the canvas has the focus or the mouse is over it, the keys are the ones of the editor: Delete or Backspace, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D, Ctrl+A, Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z, `=`, `-` and `0` for the zoom, and F to fit everything into the view. You can change them, see [Your own shortcuts](#interface/own-shortcuts).
- The canvas changes nothing in the logic.
- Undo and redo in the event canvas have 64 steps. The geometry graph uses the undo of the Clip Creator.
- Groups are not available in these two graphs.

> Note: The canvases of the event and geometry graph were tried through unit tests, a scripted run of the windows and rendered pictures, not with a person at a mouse. Dragging, box selection and the context menu of these canvases were not clicked in a test.

## Transitions from nodes {#nodes-transitions}

New, New transition makes a graph with the nodes From Picture, To Picture and Progress and an Output node. From Picture and To Picture give the colour of the picture the transition leaves and of the one it goes to, at a position, and Progress runs from 0 to 1 while the transition goes. A new graph mixes the two by the progress.

- The transition is saved as a `.nyxtr` file in the nodes folder. A shader file with the same name is written to the shaders folder. The transition shows up in the transition list under Your transitions and is drawn like a transition you wrote by hand, including the fall back to a plain mix if the shader fails.
- The first line of the shader file says that it was made from a transition graph. NyrexVJ only replaces and removes files with that line, so a shader file that you wrote with the same name is never touched, and the editor says so.
- The status line says The transition compiles when the graph is complete. A graph without a connection from both From Picture and To Picture to the Output is refused with a message.
- From Picture, To Picture and Progress exist only in transition graphs. Nodes that read the macros, the audio, the previous picture or a person exist only in effects.

How to choose a transition for a deck is in [Your own transitions](#decks/custom-transitions). Transitions can also be written as shader files, see [Transitions as shader files](#shaders/shader-transitions).

## The 103 nodes {#nodes-catalogue}

The names of nodes, pins and options are English in every language, and so are the messages of the graph. The tables list what a node does, its inputs, its options (the values on the node itself) and its outputs. Nodes read the picture, the audio analysis, the beat, the eight macros and the four controls. An LFO node runs in the shader on the beat clock and follows the sync source without any processor work. Besides the 103 nodes for effects there are three that exist only in transition graphs and eight that exist only inside a group.

### Input {#nodes-cat-input}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Picture | The picture that comes into the effect, with alpha. | - | - | Colour |
| Previous Picture | The finished picture of the previous frame, for feedback. Needs a second picture buffer. | - | - | Colour |
| UV | The position in the picture, 0 to 1 from the lower left corner. | - | - | UV |
| Centered UV | The position with 0,0 in the middle, x corrected by the aspect ratio. | - | - | UV |
| Time | Seconds since the program started. | - | - | Seconds |
| Beat | The beat position, counting up by one every beat. | - | - | Beats |
| Audio | The audio analysis: bass, mid, high, the overall level and the kick pulse. | - | - | Bass, Mid, High, Level, Kick |
| Spectrum | The audio spectrum at a position from 0 (low) to 1 (high). | Position | - | Value |
| Waveform | The audio waveform at a position from 0 to 1. | Position | - | Value |
| Control | The value of effect control 1 to 4, which are the sliders of the effect. | - | Control (1 to 4, whole numbers) | Value |
| Macro | The value of macro 1 to 8 of the composition. | - | Macro (1 to 8, whole numbers) | Value |
| LFO | A low frequency oscillator on the beat clock: one cycle takes the chosen number of beats. | - | Shape (Sine, Triangle, Saw, Square); Beats per cycle (0.25 to 64) | Value |
| Number | A constant number. | - | Value (-16 to 16) | Value |
| Colour | A constant colour. | - | Red (0 to 1); Green (0 to 1); Blue (0 to 1) | Colour |
| Vector 2 | A constant pair of numbers. | - | X (-2 to 2); Y (-2 to 2) | Vector |

### Maths {#nodes-cat-maths}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Add | A plus B. Works with numbers, vectors and colours. | A, B | - | Result |
| Subtract | A minus B. | A, B | - | Result |
| Multiply | A times B. | A, B | - | Result |
| Divide | A divided by B, protected against a division by zero. | A, B | - | Result |
| Minimum | The smaller of A and B for each component. | A, B | - | Result |
| Maximum | The larger of A and B for each component. | A, B | - | Result |
| Mix | A to B by Amount (0 gives A, 1 gives B). | A, B, Amount | - | Result |
| Clamp | Limits the value to the range between Lowest and Highest. | Value, Lowest, Highest | - | Result |
| Absolute | The absolute value. | Value | - | Result |
| Negate | The value with the sign turned. | Value | - | Result |
| Fraction | The part after the decimal point. | Value | - | Result |
| Floor | Rounds down. | Value | - | Result |
| Sine | The sine of an angle in radians. | Radians | - | Result |
| Cosine | The cosine of an angle in radians. | Radians | - | Result |
| Power | Base to the power of Exponent. A base below 0.00001 is raised to that value first. | Base, Exponent | - | Result |
| Smooth Step | A soft step from 0 to 1 between From and To. | From, To, Value | - | Result |
| Step | 0 below the edge, 1 from the edge on. | Edge, Value | - | Result |
| Length | The length of a number, vector or colour. | Value | - | Length |
| Map Range | Maps a value from one range to another and limits it to the new range. | Value, From low, From high, To low, To high | - | Result |
| Modulo | The rest after dividing by the divisor, always positive for a positive divisor. | Value, Divisor | - | Result |
| Sign | -1 below zero, 0 at zero, 1 above zero. | Value | - | Result |
| Square Root | The square root; values below zero count as zero. | Value | - | Result |
| Round | Rounds to the nearest whole number. | Value | - | Result |
| Ceiling | Rounds up to the next whole number. | Value | - | Result |
| Tangent | The tangent, held between -1000 and 1000. | Value | - | Result |
| Exponent | e to the power of the value, the value held between -16 and 16. | Value | - | Result |
| Logarithm | The natural logarithm; values near zero or below count as 0.00001. | Value | - | Result |
| Ping Pong | Goes from 0 up to 1 and back down to 0 every 2 units, a triangle wave. | Value | - | Result |
| Angle | The direction of the point X, Y in turns (-0.5 to 0.5). | Y, X | - | Turns |
| Compare | 1 when the test is true, otherwise 0. | A, B | Test (A greater than B, A less than B, A about B) | Result |
| Switch | B when Choose B is 0.5 or more, otherwise A. | A, B, Choose B | - | Result |
| Random | A random number from 0 to 1 for each position, the same every frame for the same seed. | UV, Seed | - | Value |

### Vector {#nodes-cat-vector}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Make Vector 2 | Builds a pair of numbers from X and Y. | X, Y | - | Vector |
| Make Colour | Builds a colour from red, green and blue. | Red, Green, Blue | - | Colour |
| Add Alpha | Adds an alpha value to a colour. | Colour, Alpha | - | Colour |
| Split Colour | Splits a colour into red, green, blue and alpha. | Colour | - | Red, Green, Blue, Alpha |
| Split Vector 2 | Splits a pair of numbers into X and Y. | Vector | - | X, Y |

### Colour {#nodes-cat-colour}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Hue Shift | Turns the hue. An amount of 1 is one full turn. | Colour, Amount | - | Colour |
| Saturation | 0 gives grey, 1 leaves the colour as it is, above 1 is stronger. | Colour, Amount | - | Colour |
| Brightness Contrast | Adds brightness and scales the contrast around the middle grey. | Colour, Brightness, Contrast | - | Colour |
| Invert | Inverts the colour by Amount. | Colour, Amount | - | Colour |
| Luminance | The brightness of a colour as one number. | Colour | - | Luminance |
| Rainbow Palette | A rainbow colour for a position, the palette of the Rainbow clips. | Position | - | Colour |
| Blend | Blends a top colour over a base colour. | Base, Top, Amount | Mode (Mix, Add, Multiply, Screen, Difference) | Colour |
| Posterize | Cuts each channel into a number of steps. | Colour, Levels | - | Colour |
| Threshold | A mask that is 1 where the brightness is above the level, with a soft edge. | Colour, Level, Softness | - | Mask |
| Gamma | Bends the brightness; above 1 lightens, below 1 darkens. | Colour, Gamma | - | Colour |
| Tint | Colours the picture with one colour by its brightness. | Colour, Tint, Amount | - | Colour |
| Colour Ramp | Three colours along a position from 0 to 1, with a movable middle. | Position, First, Middle, Last, Middle at | - | Colour |
| Hue Saturation Value | Makes a colour from hue (0 to 1 is once around), saturation and brightness. | Hue, Saturation, Value | - | Colour |

### Distort {#nodes-cat-distort}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Rotate | Rotates the position around the middle. 1 is one full turn. | UV, Angle | - | UV |
| Zoom | Zooms into the middle (above 1) or out (below 1). | UV, Amount | - | UV |
| Move | Moves the position. | UV, X, Y | - | UV |
| Mirror | Mirrors the picture around the vertical middle line, the horizontal middle line or both. Each option is 0 (off) or 1 (on). | UV | Mirror left to right (0 to 1, whole numbers); Mirror top to bottom (0 to 1, whole numbers) | UV |
| Kaleidoscope | A kaleidoscope with 2 to 32 segments. | UV, Segments, Rotation | - | UV |
| Swirl | Twists the picture around the middle inside a radius. | UV, Amount, Radius | - | UV |
| Wave | Waves the position with sine and cosine over time. | UV, Amount, Frequency, Speed | - | UV |
| Pixelate | Snaps the position to a grid of the given number of cells. | UV, Cells | - | UV |
| Polar | Turns the position into angle and distance from the middle. | UV | - | UV |
| Tile | Repeats the picture in mirrored tiles. | UV, Count | - | UV |
| Lens | A barrel (positive) or pincushion (negative) lens distortion. | UV, Strength | - | UV |
| Sample Picture | Reads the incoming picture at a position. Edges decides what happens outside the picture. | UV | Edges (Clamp, Repeat, Mirror) | Colour |
| Shear | Slants the picture sideways or up and down. | UV, X, Y | - | UV |
| Ripple | Rings that run out from the middle like on water. | UV, Amount, Frequency, Speed | - | UV |
| Displace | Pushes the position in one direction by a value, for example from a noise node. | UV, Value, Direction, Amount | - | UV |
| Scroll | Moves the picture endlessly with a speed in X and Y, it repeats at the edges. | UV, Speed X, Speed Y | - | UV |
| Flip | Mirrors the whole picture from left to right, top to bottom or both. | UV | Flip left to right, Flip top to bottom | UV |

### Noise {#nodes-cat-noise}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Noise | Smooth value noise that moves over time. | UV, Scale, Speed | - | Value |
| Fractal Noise | Fractal noise of 1 to 5 layers. | UV, Scale, Speed | Octaves (1 to 5, whole numbers) | Value |
| Cells | The distance to the nearest point of a moving cell pattern. | UV, Scale, Speed | - | Distance |
| Static | Fine grain like an old TV, new every frame. | UV, Speed | - | Value |
| Ridged Noise | Fractal noise folded into sharp ridges. | UV, Scale, Speed | Octaves (1 to 5) | Value |

### Shape {#nodes-cat-shape}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Circle | A soft circle as a mask from 0 to 1. | Position, Radius, Softness | - | Mask |
| Box | A soft rectangle as a mask from 0 to 1. | Position, Width, Height, Softness | - | Mask |
| Rings | Moving rings. | Position, Frequency, Speed | - | Value |
| Gradient | A straight gradient from 0 to 1 at an angle. | UV, Angle | - | Value |
| Polygon | A regular shape with 3 to 12 sides. | Position, Sides, Radius, Softness | - | Mask |
| Star | A star with 2 to 16 points; Inner sets how deep the points go. | Position, Points, Radius, Inner, Softness | - | Mask |
| Ring | A circle line with a thickness. | Position, Radius, Thickness, Softness | - | Mask |
| Line | A straight line through the position at an angle. | Position, Angle, Width, Softness | - | Mask |
| Checker | A chess board pattern with square cells. | UV, Cells | - | Value |
| Stripes | Soft stripes at an angle that can move. | UV, Frequency, Angle, Speed | - | Value |

### Filter {#nodes-cat-filter}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Blur | A blur of the incoming picture with 2 to 16 samples on a disc. | UV, Radius | Samples (2 to 16, whole numbers) | Colour |
| Edges | An edge detector on the brightness of the incoming picture. It reads the picture 4 times. | UV, Strength | - | Value |
| Sharpen | Makes edges crisper. | UV, Amount | - | Colour |
| Colour Split | Moves red and blue apart in a direction, like a bad lens. | UV, Amount, Angle | - | Colour |
| Glow | Lets bright parts shine over their surroundings. | UV, Radius, Strength, Threshold | - | Colour |

### Transition (only in transition graphs) {#nodes-cat-transition}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| From Picture | The colour of the picture the transition leaves, at a position. | Vector 2 (the position, the picture position by default) | - | Colour with alpha |
| To Picture | The colour of the picture the transition goes to, at a position. | Vector 2 (the position, the picture position by default) | - | Colour with alpha |
| Progress | How far the transition is, from 0 at the start to 1 at the end. | - | - | Number |

### Group (only inside a group) {#nodes-cat-group}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Group Input (Number, Vector 2, Colour, Colour with alpha) | One input of the group node. | - | Default (Number only) | The type of the node |
| Group Output (Number, Vector 2, Colour, Colour with alpha) | One output of the group node. | The type of the node | - | - |

### Output {#nodes-cat-output}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Output | The result of the effect. There must be exactly one, and its colour is what the effect returns. | Colour | - | - |

## Controls, files and sharing {#nodes-share}

Every effect has four controls. Under Effect controls you give each one a label of up to 24 characters and a default, and a control without a label is not shown on the effect. A Control node reads one of them, a Macro node reads one of the eight macros of the composition, so a graph can follow the macro sliders, MIDI or OSC mapped to them and modulation. Controls, macros and LFO nodes are values that the shader gets while it runs, so changing them costs nothing. A number that you type into an input without a link is built into the shader text, and changing it rebuilds the shader.

An effect is a `.nyxfx` file in the `nodes` folder of the data folder, see [Files and the data folder](#files/data-where). A transition is a `.nyxtr` file in the same folder. The files are plain text (JSON) and hold only nodes of the catalogue, links and numbers. A file cannot contain shader code, so a file from someone else can at worst make a slow or refused effect, within the limits below.

- To share an effect, send the file, use Export to copy it to a path, or drop a file on the NyrexVJ window to import it. Import never overwrites: an existing name gets a number.
- A file that uses no groups, comments, node labels or transition mode is written as version 1. A file that uses one of them is written as version 2. A program older than 0.90.0 reads version 1 and refuses version 2 with a message that names the version.
- A file with a higher version, a wrong format, more than 96 nodes or 256 links, or more than 256 KiB is refused with a message that names the reason, and nothing changes.
- Node effects come after the built-in effects in every place where effects can be chosen: the Effects view of the Library, the rack, presets, the Control page and MIDI. A preset stores the name. If the file is missing on another computer, the preset still loads, that slot stays empty and a warning names the effect. Copy the `.nyxfx` file together with the preset.
- Deleting a `.nyxfx` file while the program runs leaves the effect in the Library with the message "The effect file is gone" until the next start, because the effects on layers must keep their place.

## Limits and what happens when a graph is wrong {#nodes-limits}

| Limit | Value |
| --- | --- |
| Nodes in a graph | 96 |
| Links in a graph | 256 |
| Reads of the incoming picture per pixel | 64 (Blur counts its samples, Edges counts 4) |
| Size of a `.nyxfx` file | 256 KiB |
| Node effects in the Library | 64 |
| Length of a control label | 24 characters |
| Output nodes | Exactly one |
| Groups in one file | 16 |
| Depth of groups inside groups | 4 |
| Inputs and outputs of a group | 8 on each side |
| Nodes and links after the groups are put in | 384 and 1,024 |
| Comments in a graph | 32, 200 bytes each |
| Part on the clipboard | 256 KiB |

- A graph is checked as a whole before a shader is made. An empty graph, too many nodes, an unknown node, a second or missing Output node, a link to a missing pin, an input with two links, a loop, a kind that cannot be combined and too many picture reads are refused with a message on the node that causes it.
- If an edit makes the graph invalid, the last good shader keeps running, the effect shows a red mark in the effect list and the rack, and the message is shown on the node. An effect that never compiled is skipped and the picture passes through unchanged.
- The shader is cached by its text. Moving nodes, the name of the effect and nodes that do not lead to the Output change nothing in the text, so they cause no rebuild.
- Previous Picture needs a second picture buffer for its effect and costs video memory in proportion to the picture size. It is the only node that does this, and the status line says when it is used.

> Note: The node editor was tested with scripts, a benchmark and a scripted run of the editor on a software renderer (Mesa llvmpipe). It was not tried on a real graphics card, and not run on Windows, which was only built. The editor was driven by a scripted mouse and keyboard, not by a person with a tablet or a touch screen, so the feel of dragging was not judged. The examples were looked at on a test picture, not in a real show, and the cost of node effects in a show was not measured.
# Live sources: Spout, NDI and cameras {#live-sources}

## Spout input {#spout-input}

Four clips, Spout Input 1 to 4, show the picture another program sends through Spout, for example Unreal Engine, TouchDesigner or a game. Put one into a cell, select it and pick the sender in the Clip window. Automatic takes the first sender that is not the output of NyrexVJ itself.

The picture is fitted into the layer without stretching and goes through the layer effects like any clip. It reconnects when the sender comes back and shows a placeholder while there is none. If the image arrives upside down, tick Flip the image vertically. Spout works on Windows only.

The Clip window has a Spout sender list with Automatic and every sender it finds, or No Spout senders found. The list refreshes by itself about once a second. Under it you read the state. Connecting... means a sender was found. Connected to, the sender's name, the size and the frame rate mean that pictures arrive. Waiting for a sender. The clip shows a placeholder until one arrives. means there is none. Flip the image vertically is one setting for all four Spout clips.

Spout hands over a shared texture of the graphics card. The sender and NyrexVJ must run on the same computer, with the same Windows user and on the same graphics card. On a laptop with two graphics cards, set the same one for both programs in the Windows graphics settings. The sender has to use Spout 2.007 compatible shared textures. No test has ever run Spout on a real Windows computer, so try it with your sender before the show. To send the picture of NyrexVJ to OBS, see [Sending the picture to OBS](#outputs/obs).

## NDI input {#ndi-input}

Four clips, NDI Input 1 to 4, show the picture of another program or computer on the network. NDI senders are listed automatically. Automatic takes the first sender that is not the output of NyrexVJ. NDI needs the NDI runtime, which NyrexVJ does not ship. Install the free NDI Tools from ndi.video. The Clip window has a button for the download page.

Open the Clip window of an NDI clip and NyrexVJ starts looking for senders in the background. Choose Automatic or pick a name from the list. Sources on the network: shows how many it found. A name that is saved but not on the network stays selected and is searched for again and again, so the picture comes back when the sender does. The search stops about four seconds after the window stops showing the clip. The choice is saved in the program settings and not in the preset, because names differ from computer to computer.

Without the runtime the Clip window says NDI runtime not found and lists the files it looked for. On Windows that is Processing.NDI.Lib.x64.dll, first in the folder that the variable NDILIB_REDIST_FOLDER names, if you set it. On Linux it is libndi.so.6, then libndi.so.5, then libndi.so, first in the folders that NDI_RUNTIME_DIR_V6 and NDI_RUNTIME_DIR_V5 name. The variable NYREXVJ_NDI_LIB can name one file. When it is set, nothing else is tried. The NDI settings under Settings, Output show a line NDI runtime: with the version the runtime reports, or version not reported. Video connections shows it too.

NDI is video only here, the sound of a sender is not read. The picture arrives as UYVY and is converted on the graphics card. A source with alpha is meant to arrive with its alpha, but this never ran with a real source. If the render is slower than the sender, older pictures are dropped and counted as skipped, so the picture on screen is never older than the last one received. A format that NyrexVJ cannot use is shown as unsupported in the Clip window, with the reason.

NDI was only checked against a stand-in library. The real NDI runtime was never loaded and no second NDI computer was used, so NDI 6 stays unverified. Check NDI with the free NDI Tools before the show. For a program on the same Windows computer you can use Spout instead.

## Cameras and capture cards {#cameras}

Four clips, Camera 1 to 4, show a webcam or a capture card. The Clip window lists the cameras with a Refresh button. Resolution and frame rate are requests to the device, and cameras answer with their closest mode. Cameras need the FFmpeg libraries including the device library.

While the Clip window of a camera clip is open, the list is read again every 30 seconds, and every 5 seconds while it is empty. Refresh looks again at once, so plug the device in first and then press it. None leaves the slot empty. A capture card that the system shows as a camera works the same way, and so does an SDI input card that shows up as a camera. The choice of camera is saved in the program settings and not in the preset, because device names differ from computer to computer.

Resolution offers Auto, 640 x 480, 1280 x 720, 1920 x 1080, 2560 x 1440 and 3840 x 2160. Frame rate offers Auto, 24, 25, 30, 50, 60 and 120 fps. The start values are 1280 x 720 at 30 fps. Auto leaves the choice to the device. Both settings are shared by all four camera slots. A camera offers fixed modes and the closest one is used, so it can deliver another size than the one you asked for. The Clip window shows the size that really arrives. For a request above 640 x 480 at 30 pictures a second, NyrexVJ first asks for MJPEG, which needs less bandwidth on USB, and falls back to the format of the camera if that fails.

The picture goes to the graphics card as it comes and is converted there. NyrexVJ uses the BT.709 colour matrix for 720 lines and above and BT.601 below, with the limited range of video. A picture that FFmpeg reports as full range keeps it.

On Linux NyrexVJ opens cameras through Video4Linux2, on Windows through DirectShow. No real camera and no real capture card has been tried. The format negotiation, the MJPEG request, plugging a device in and out and DirectShow on Windows never ran on real hardware. Check your camera with the clip before the show.

## Network streams: RTSP, SRT and UDP {#network-streams}

Four clips, Stream Input 1 to 4, show a video stream from the network, for example an IP camera (RTSP), an encoder or another computer (SRT) or a program that sends MPEG-TS packets (UDP). They are off by default. Select a Stream Input clip and tick Allow network stream inputs in the Clip window. As long as the box is off, no connection is made and no port is opened.

Type the address into the Address field and press Enter. NyrexVJ only accepts three kinds of address: rtsp:// (read over TCP, with user name and password in the address if the camera needs them), srt:// and udp://. Examples: rtsp://192.168.1.20:8554/live, srt://host:9000, srt://192.168.1.5:9000?mode=listener and udp://@192.168.1.5:5000. Anything else, such as a file, a web page or a command, is refused with a message. A password in the address is hidden in the window and in the log. The password and an SRT passphrase are saved in the separate file stream_secrets.json in the data folder and not in settings.json. Do not share that file. It is a plain text file, so whoever can read your user profile can read it.

A UDP address and an SRT address with mode=listener open a port on this computer and wait for a sender. Name the address of one network card in the address (udp://@192.168.1.5:5000), or use 127.0.0.1 when the sender runs on this computer. An address without a host, such as udp://@:5000, would listen on every network card. It is refused with a message and a button, Only this computer, that changes it to 127.0.0.1; the check box Listen on all network addresses next to the address allows it. A settings file that already has such an address keeps working. The Clip window shows the port in orange. Anyone who can reach the computer on that port can send a picture, so use it only on a network you trust and allow the port in the firewall on purpose. If you can, let NyrexVJ connect to the sender instead.

The Profile sets how much delay you accept. Low latency keeps almost no buffer and can stutter on a bad network. Balanced is the default. Smooth buffers about a second and rides out bursts. The state, the size, the codec, the frame rate, the delay from decoding to upload, the jitter and the number of catch-ups are shown in the Clip window. When the stream falls too far behind, NyrexVJ jumps to the next key frame and counts a catch-up. When the sender stops, the last picture or the placeholder stays and the input reconnects by itself.

The profile is one setting for all four stream clips. This is what the three profiles do:

| Profile | Lag allowed before a catch-up | SRT latency |
| --- | --- | --- |
| Low latency | 0.4 s | 120 ms |
| Balanced | 1 s | 250 ms |
| Smooth | 2 s | 800 ms |

The SRT latency counts for SRT only. A catch-up happens when the picture stays later than the allowed lag for half a second. The decoder is flushed and the input waits for the next key frame, for 2 seconds at most. The decoder runs on the processor, not on the graphics card. On a weak network choose Smooth.

A stream has no audio here, only the picture. HDR and 10 bit streams are shown as normal 8 bit video without tone mapping. Streams are limited on purpose: video only, the codecs H.264, H.265, AV1, MJPEG, MPEG-2, VP8 and VP9, a side of 16 to 8192 pixels and at most 8192 x 4608 pixels in all. An address can have at most 1,024 characters. A stream outside these limits is refused with a message. The input needs the FFmpeg libraries, and the FFmpeg build must contain the protocol, for example SRT.

The picture is converted to 8 bit with the colour matrix that the stream names, Rec. 709 or Rec. 601. A stream that names none is read as Rec. 709 from 720 lines up and as Rec. 601 below. Full range is used only when the stream says so. The colours were never compared with another program against a reference.

When an address does not work, the Clip window says why. If NyrexVJ is the SRT caller, it adds a hint after Input/output error, chosen from how fast the connection failed. The limit is half of the connect timeout, which is 4 seconds unless you set connect_timeout in the address.

- No SRT sender answered in time. Check the address, the port, the firewall and the network. The attempt took half the connect timeout or more, so nobody was there.
- The SRT connection failed at once. Check the name of the computer and the passphrase; the sender may have refused the connection. It failed fast and the address names a computer.
- The SRT connection was refused at once. The passphrase is probably not the same on both sides, or the sender does not use encryption. It failed fast and the address has a passphrase.
- The SRT connection was refused at once. The sender may require a passphrase. It failed fast and the address has none.

The hint is a guess from the time. A sender that refuses for another reason, for example a stream ID it does not accept, was not tried and probably gets the same hint as a wrong passphrase. With NyrexVJ as the listener a wrong passphrase shows nothing at all, because a listener waits inside one attempt and the sender is refused quietly. The mode rendezvous is refused with a message: use mode=caller or mode=listener. A refused RTSP login shows Server returned 401 Unauthorized (authorization failed) in the Clip window. That was tried with a small test server only.

An encrypted stream from a sender that uses libsrt 1.5.3 to NyrexVJ as the listener was closed by NyrexVJ after about 4 seconds in the tests, because that older sender never acknowledged a key. Without a passphrase it held, and with NyrexVJ as the caller it held too. Newer sender versions were not tried. If you can, let NyrexVJ connect to the sender.

NyrexVJ was tested with generated senders (FFmpeg and a small test server) on one computer, not with real cameras, a real network, Windows or next to VRChat. Also never tried: H.264 or H.265 over RTSP, multicast, OBS, vMix or a hardware encoder as the sender, and four 1080p or 4K streams at once. The tests with packet loss ran for seconds only. Test your stream before the show. The NDI settings now show which version the NDI runtime reports, or that it reports none. The details, the numbers and the limits are in docs/STREAMS.md of the project.

## Network output: SRT and RTSP {#network-output}

Since 0.93.0 NyrexVJ can send the picture of the main output as a video stream to another computer or to a streaming server. It is off by default and never starts by itself, not even when an address is saved: you press Start network output (Settings, Output, Network output, or the Output menu). While it is off, no encoder, no thread and no connection exists.

Type the address into the Address field and press Enter. Three kinds of address work:

- srt://receiver:9000. NyrexVJ connects to a receiver that is already waiting (SRT caller).
- srt://:9000?mode=listener. NyrexVJ opens the port and waits until a receiver connects (SRT listener). This opens a port on this computer, so use it only on a network you trust and allow the port in the firewall on purpose. The window shows the port in orange.
- rtsp://server:8554/live. NyrexVJ publishes to an RTSP server that is already running, for example MediaMTX, over TCP. The address needs a path and takes no options.

NyrexVJ does not run an RTSP server itself, so nobody can open a stream from NyrexVJ with rtsp://. If you want viewers to pull the picture over RTSP, publish to a server and let the viewers open the server. udp:// and every other address are refused with a message. A password in the address is hidden in the window and in the log, and it is saved in stream_secrets.json and not in settings.json.

The Profile sets the delay you accept. Low latency uses an SRT latency of 120 ms, a key frame every half second and a queue of 3 pictures, and it drops pictures sooner on a weak connection. Balanced uses 250 ms, one second and 6 pictures. Smooth uses 800 ms, two seconds and 10 pictures and rides out more loss. Codec offers H.264 and, when the graphics card and the FFmpeg build support them, H.264 and HEVC on the graphics card; a choice that does not work on this computer is not listed. Size, Frame rate and Quality set the stream. The page shows the bit rate you can expect.

The picture is the same as the recording takes: the main picture at the size you chose, without transparency. There is no sound. The encoder is the one of the recording, so everything the recording says about formats and the graphics card applies here as well. The pictures that wait for the encoder use memory on the processor: with Balanced a pool of 9 pictures of width times height times 4 bytes, about 71 MiB at 1920 x 1080.

If the connection breaks, or no receiver is there yet, NyrexVJ keeps going and tries again by itself, after 0.5 s, 1 s, 2 s and so on up to every 10 s. While there is no connection, pictures are not captured at all, so nothing piles up and the show is not slowed down. When the connection is back, the stream starts again with a key frame, so a receiver can show the picture at once. A receiver that does not take data for a few seconds (1.5, 3 or 6 s by profile) counts as lost. The page shows the state (Connecting, Waiting for a receiver, Sending, trying again in), the number of reconnects, how much was sent and how many pictures were not sent. With SRT the loss of a receiver that disappeared without closing the connection is noticed only after about 5 seconds.

If you send as an SRT caller, the same hints as for the stream inputs are added to the message. If an RTSP server refuses the login, the status says either Server returned 401 Unauthorized (authorization failed) or Invalid data found when processing input. In the tests 8 of 12 runs gave the first text and 4 the second, and why is not known. In one test an encrypted output in the listener role was rejected by a receiver that was FFmpeg 6.1.1 with libsrt 1.5.3. The same two FFmpeg builds fail the same way without NyrexVJ, so this looks like a mismatch between two library versions. Test your receiver with the passphrase before the show.

Video connections, under the network output on the same page, shows three lines on purpose, because each has a different state of evidence. Network (SRT, RTSP) was run against FFmpeg and a test server. NDI shows the version the NDI runtime reports. The NDI code was only checked with a stand-in library, never with the real runtime. SDI says No SDI output: FFmpeg not found, or No SDI output with this FFmpeg (This FFmpeg has no DeckLink support. NyrexVJ does not include the Blackmagic SDK.), or, since 0.121.0, SDI output through DeckLink can be started, when the FFmpeg that NyrexVJ found has DeckLink support.

With such an FFmpeg the SDI section shows Look for SDI devices, a list of the DeckLink devices that FFmpeg reports, SDI mode (1080p from 23.98 to 60, 1080i 50 and 59.94, 720p 50 and 59.94, 2160p 25 and 50) and Start SDI output. The output sends the same picture as the network output: 8 bit 4:2:2 with Rec. 709 colours in limited range, SDR, scaled to the size of the mode when it differs. The card sets the pace: when no new picture is ready, the last one is sent again. If the card does not offer the mode, is in use or goes away, the line says why and the output tries again every two seconds. The section counts the pictures sent, repeated and skipped. No sound is sent over SDI. An 1080i mode sends each picture as both fields, so there is no movement between the two fields.

The SDI output needs an FFmpeg that was built with DeckLink support (and so with the Blackmagic SDK) and a DeckLink card. NyrexVJ contains no part of the SDK. FFmpeg allows DeckLink support only together with its non-free build option, and a build made that way cannot be passed on, so the FFmpeg that NyrexVJ downloads or ships cannot have it: you build or get such an FFmpeg yourself and put it where NyrexVJ looks for FFmpeg. No card and no such FFmpeg were available, so the output was only run against a stand-in that FFmpeg offers for tests. A card that the system shows as a camera still works as a camera input, see [Cameras and capture cards](#live-sources/cameras). That is not an SDI output.

NyrexVJ was tested with FFmpeg as the receiver and with a small RTSP server written for the test, on one computer with software OpenGL, not with a real network, a real streaming server such as MediaMTX, a real NDI runtime, an SDI card, Windows or next to VRChat. The delay between a picture in NyrexVJ and the same picture at the receiver was measured at about 0.3 s (Low latency), 0.45 s (Balanced) and 1 s (Smooth) on that computer, and a real graphics card is expected to be quicker; test your connection before the show. The details, the numbers and the limits are in docs/STREAM_OUTPUT.md of the project.

## Virtual sources inside NyrexVJ {#virtual-sources}

Not every live picture comes from outside. Two kinds of clips take their picture from inside the program or from your own code.

- Route clips and Feedback clips play the picture of another layer, of several layers together or of the master. Find them in the Library under the filter Routing. The details are in [Video routing](#outputs/video-routing).
- Plugin Source 1 to Plugin Source 4 show the picture of a video source plugin: 1280 x 720, about 30 times a second. The details are in [What a plugin is](#plugins/plugin-what).

The Plugin Source clips use the same live path as the other sources, with the same states, the same placeholder and the same three seconds before a source is closed. A route clip opens no device. It only copies a picture on the graphics card.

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

| State | What it means |
| --- | --- |
| Searching | There is no matching source yet: the NDI sender is not on the network, or the camera is not found. |
| Connecting | The source was found and is being opened. |
| Live | Pictures arrive. |
| Signal lost | No picture arrived for 1.5 seconds. |
| Reconnecting | The connection was closed and a new attempt is made. |
| Idle | No layer shows this clip, so the source is closed. The window says: Idle: the source is opened when a layer shows this clip. |

Signal lost and Reconnecting are shown in orange. While the state is Live the window shows the size and the frame rate, Latency with the worst value in brackets, Upload in milliseconds with the number of pictures skipped, and for streams Jitter and the catch-ups. While there is no picture it counts the attempts: Attempt and a number. An error text from the source is shown in orange under it.

After a loss or a failed attempt NyrexVJ waits 0.5 seconds, then 1, 2, 4, 8 and from then on 10 seconds between attempts. A connection that is not up after 6 seconds counts as failed. RTSP over TCP notices a closed connection at once, SRT and UDP notice it by silence. An SRT listener waits inside one attempt for up to an hour. A UDP input opens at once and waits up to 6 seconds for packets.

Latency is the time from the arrival of a picture in NyrexVJ to the end of its upload to the graphics card. It does not include the camera, the cable, the network, a capture card or the display. To measure the whole chain, film a stopwatch next to the screen with a phone.

A source is opened when a layer shows its clip and closed three seconds after the last use, so it costs nothing while unused. The details and what was not tested yet, such as real capture cards, are in docs/LIVE.md of the project.

A lost source leaves its last picture on the layer and shows no warning there, so a pulled cable does not flash a placeholder on stage. If you want a warning, switch on Watch the output picture in [Settings, Performance](#settings/settings-performance). When the frozen picture is the only moving thing on the output, the menu bar says OUTPUT FROZEN after 5 seconds. With a second moving layer it does not. This never ran with a real camera or a real sender.

> Note: NyrexVJ received the first live sources only with test sources and a software setup. If you use a real capture card or a large NDI network, test your setup before the show.

# Outputs, mapping and OBS {#outputs}

## Sending the picture to OBS {#obs}

Spout hands the finished picture to OBS on Windows without a screen capture. You set it up once with these steps.

1. In NyrexVJ tick Send to OBS via Spout in the Output menu or in Settings, Output, and choose a sender name.
2. In OBS install the obs-spout2-plugin once.
3. Add a source called Spout2 Capture and pick the sender from the list.

Spout works on Windows only. The output window with a window capture in OBS keeps working as an alternative, and so does NDI. Send via NDI in the Output menu sends the main picture over the network to OBS with the NDI plugin, Resolume, vMix or NDI Studio Monitor.

The sender name is free to choose. While the sender starts, the page says Starting sender... and then Sending as with the name. Press Enter in the name field to restart the sender under a new name. The button OBS Spout plugin opens the page of the plugin. If Spout or NDI of the main picture was on when you closed NyrexVJ, it starts again by itself at the next start. The network output never does.

Spout and NDI of the main picture carry the composition, or the layer you choose under Video routing. They do not carry what a mapped output window shows, and there is no Spout per output. For the mapped picture use NDI per output. No test has ever run Spout on a real Windows computer.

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

Settings, Output has a tab for each of up to four outputs. Output 1 is always in use, outputs 2 to 4 are switched on with Use this output. Each output has its own display, Open and Close, Fullscreen or Windowed and a test pattern. Open, Open all and the menu item Output, Open output windows always open a normal window with a title bar and the buttons to minimise, maximise and close, a little below and to the right of the main window, even when the output was fullscreen the last time. Drag it to any screen like every other window. The only exception is the window that opens together with the program (Settings, General, Open the output window on start): it comes back the way it was, fullscreen on its display if it was fullscreen. In the main window `F11` switches all open outputs to fullscreen, each on the display chosen for it, and back. In an output window `F11` makes that window fullscreen on the screen where it is, so you can drag it to a projector first. `Esc` leaves fullscreen. A fullscreen output stays in front of its screen when you click another window. This was tried on Linux with a window manager and not on Windows. Two outputs on the same display get a warning because they would lie on top of each other. Open all and Close all and Fullscreen and Windowed above the tabs act on every output. A window that is not fullscreen can be moved and resized freely and keeps its place while NyrexVJ runs.

An output remembers its display by name and size as well as by number, so it finds its display again when the order of your displays changes. If a display goes away while an output is fullscreen on it (a projector loses power, a cable falls out), the output window leaves fullscreen and waits in a window, the status bar shows Output display missing in orange and a message appears. NyrexVJ never moves a fullscreen output to another display by itself. When the display is back, the window goes fullscreen on it again. The Output page shows Display missing in orange under the display list and keeps the setting, so a display that is only switched off for a moment is still selected afterwards. A window that is not meant to be fullscreen is left alone. Two displays of the same model have the same name, so NyrexVJ also compares position, size and the stored number. If only one of the two is connected, the output whose stored position fits it keeps it and the other waits with Display missing. If neither fits exactly, both outputs get the warning Same display as and keep what they remembered. Venue setups carry the display number only. This was tested by switching the only display of a virtual X server off and on, not by unplugging a real projector.

The messages are An output display was disconnected. The window waits for it., An output display is connected again and, when two outputs end up on one display, Two outputs are on the same display. Check the display of each output. A fullscreen output that starts while its display is not connected counts as a lost display too. If you want the output on another display, pick it in the list yourself. Nothing of this ran on Windows.

![The Output page of the settings](settings-output.webp)

## When the window is minimized or moved {#minimized}

The picture does not stop when you minimize the main window. The engine and every output (the output windows, Spout, NDI, the recording, the network sync, MIDI and OSC) keep running; only the interface is not drawn, which saves work. On Windows the system also runs its own loop while you drag the window, change its size or keep a menu open, and the program's own loop stands still in that time. Since 0.78.1 NyrexVJ hooks into that loop through the window itself (a timer of the window and the messages about its position) and keeps the engine running, the outputs fed and the interface drawn, not more often than every 4 milliseconds. After every such loop the log (`nyrexvj.log`) holds a line like `Window move or menu loop: 214 frames in 3.40 s, longest gap 31 ms`. The Windows part has been compiled by the build servers but has not yet been run on a real Windows PC, so if an output stops while you move the window, tell the maintainers and attach that line.

## Test pattern {#test-pattern}

Test pattern in the tab of an output shows a grid with diagonals, a circle, a cross and a gradient instead of the picture. It is drawn with the slices, corners, warp, masks and blending of the output, but without the colour of the output. Use it to line up projectors before the doors open. The option `--output-pattern` starts NyrexVJ with it on, see [The command line](#cli). Sync bars is a second pattern, see [Frame lock and delay](#outputs/frame-lock).

## When the graphics driver resets {#driver-reset}

In Settings, Performance, Graphics driver, the option Detect graphics driver resets is off by default and applies at the next start. With it on, NyrexVJ saves the session and starts itself again after a reset of the graphics driver. There is no limit on restarts in a row, so a driver that reports a reset right after every start makes the program restart again and again. See [Performance](#performance/perf-memory). Whether the drivers of the three vendors accept the option with several output windows is not known, and a real reset was never provoked.

## Slices and picture area {#slices}

An output holds up to eight slices. A slice shows a part of the picture in a part of the output. Add slice, Duplicate and Remove manage them. The Picture area sets which part of the composition a slice shows, as Left, Top, Width and Height in percent, or with the buttons Whole picture and the four halves. That is how one picture is split over several projectors. Fill the whole window stretches it, Mirror horizontally and vertically flip it for rear projection.

Slices are drawn in order, later ones on top of earlier ones. Where a slice has a mask, the slice below shows through. The first slice decides the window: the black bars of a picture with another aspect ratio come from it, and all slices share that frame. With Fill the whole window off the picture keeps its proportions and gets black bars. With it on the picture is stretched over the window, which is right for projectors. From the second slice on, a slice has a name and can be hidden with Show this slice. The canvas shows the outlines and names of the other slices in blue. Removing the first slice makes the second one the first. Reset everything for this output removes all extra slices, the mask and the colour.

## Slice layouts {#slice-layouts}

A slice layout is a saved set of picture areas, for example left, middle and right, that you can use again on any output. Open Settings, Output, Slice layouts. Seven layouts are built in: Whole picture, Left and right, Top and bottom, Three columns, Three rows, Four quarters and Middle and two sides. Under the list the window shows how much of the picture the layout covers and how much of it is covered twice.

Use the picture areas sets the picture area, the name and the visibility of the slices of the selected output, in order, and adds slices when the layout needs more (up to eight). Slices after the last one of the layout stay as they are. Use and remove other slices removes them, with their warp, mask and colour. The corners, warp, masks, colour and blending of the slices that already exist are not changed, and a layout does not set the edge blending of overlapping slices.

Save the slices as a layout keeps the names and picture areas of the slices of this output under a name you type. Your own layouts are saved in `slicelayouts.json` in the data folder, they are not part of a venue setup, and a venue setup still saves the finished slices. A slice always shows a rectangle of the picture. For another shape use the mask of the slice.

## Corners, warp and masks {#warp-masks}

The canvas shows the output as the projector draws it. Drag the squares at the four corners to move them, so a projector that stands at an angle fits a wall. Drag the round points to bend the picture. Warp points sets the grid from 2 x 2 up to 17 x 17. Reset corners and Reset warp go back to the plain rectangle. The points of the warp grid are joined with smooth curves. Moving a point by much more than one grid cell can fold the picture over itself, so bend in small steps.

A mask cuts a slice to a shape, for example around a pillar or a stage set. It is a polygon with 3 to 32 points that can have curved edges, a shape you draw freehand with the mouse, or a picture such as a PNG. Soft edge blurs the border and Invert hides the inside instead of the outside. The mask lives in the space of the output, so it follows the output and not the picture. Soft edge blurs by up to 25 % of the picture height.

- Polygon: switch on Use mask. It starts with a rectangle, and Rectangle and Ellipse are presets. Choose Mask above the canvas, drag the green points, double-click to add a point on the nearest edge and right-click a point to remove it. Add point splits an edge in two, and Clear removes the points.
- Curved edges: Smooth edges turns the corners into curves. Each point gets two blue handles that bend the edge. Hold Alt to move one handle on its own. Straight edges goes back to the polygon.
- Freehand: press, draw around the surface and let go. The stroke is reduced to at most 32 points and becomes an ordinary mask that you can edit. A stroke that is too short or a straight line is refused and changes nothing.
- Mask from image: type the Image file path and press Use image. NyrexVJ copies the file into its mask folder, so you can move the original afterwards. PNG, JPG, BMP and TGA up to 16 MiB and 8192 pixels are read. A picture with transparency uses its alpha, where opaque shows the slice. A picture without it uses its brightness, where white shows the slice. The picture is stretched over the whole output. Until it is loaded, or when the file is missing, damaged or too large, the slice stays hidden and the page says why. Reload image tries again at once, and Remove image goes back to the polygon.

A mask is turned into a texture once when it changes: 1024 x 576 (590 KB of video memory) for a hard edge and 512 x 288 (147 KB) for a soft edge. A slice without a mask has no texture. Dragging curve handles, drawing freehand and typing a picture path were covered by tests through the same functions, but nobody clicked through them in a window yet.

## Edge blending and colour {#blending}

For projectors that overlap, set the blend width of the shared edges in percent of the output. Curve and Gamma shape the fade so the two fades add up to the original brightness in the overlap. Black level raises the black of the picture outside the blend zones, because two overlapping projectors add up their grey, so the overlap looks lighter than the rest. Brightness dims a projector that is brighter than its neighbour.

The blend width is set per edge: Left, Right, Top and Bottom. Set the same overlap on both neighbours. The default Gamma of 2.2 suits most projectors. Black level goes from 0 to 30 %. It raises the black of everything outside the blend zones to that level, does nothing without edge blending and leaves a masked-out area black. In the computer model two overlapping projectors add up to one picture. No two real projectors were ever overlapped, so judge the blend and the black level by eye on your own projectors.

Every slice has its own colour correction and so has the whole output: gain for red, green and blue, saturation, contrast, gamma and black lift. Use it to match projectors of different age.

Colour of this output has these ranges: Red, Green and Blue gain 0 to 150 %, Saturation 0 to 200 %, Contrast 25 to 200 %, Gamma 0.4 to 2.5 and Black lift 0 to 30 %. Reset colour goes back to the defaults. Colour of this slice is applied first and then the colour of the output, so the two add up. Neither is applied to the test pattern. Display of this output tells NyrexVJ which colour gamut and transfer curve the screen or projector expects, see [The display of an output](#color/color-display). The picture of NyrexVJ stays 8 bit SDR; an output window can write a PQ or HLG signal and ask for 10 bits.

## Several projectors at once {#arrange}

Arrange outputs sets up a grid of overlapping projectors in one click. Enter the number of Columns and Rows and the Overlap in percent of the whole picture. NyrexVJ then sets up the picture areas and the edge blending for that grid. Fine tune afterwards. Arrange outputs turns the needed outputs on and replaces their picture area and edge blending. The corners, warp, brightness, mask and black level you made before are kept, and so are extra slices and colour. You get up to four outputs, for example 2 x 2, 4 x 1 or 3 x 1.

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

Surfaces are drawn with a depth buffer, so a pillar in front of a wall hides it. If an output window has no depth buffer, the block says so and the surfaces are drawn in the order of the list. With several projectors give each output its own projector, calibrate each one, and set the edge blending of the overlap on both as usual; the blend does not know which surface the light hits. The markers are drawn on the output window and in a capture, not in NDI. The mesh counts in the output memory budget. To see what your surfaces and projectors cover without being in the room, open Output, Stage simulator..., see [Stage simulator](#stage/stagesim).

Not built: calibration with a camera, lens distortion, surfaces that are not flat rectangles and a projector that moves during the show.

> Warning: 3D mapping was built and tested against a computer model of the projector and the room, with a software renderer. It was not tried with a real projector, a real room or two real projectors. Calibrate with real points before the show and check the result with a tape measure.

## Venue setups {#venues}

A venue setup saves all outputs of a room as a small file, with the displays, slices, warp, masks, blending and colour. Save as, Load, Duplicate, Export and Import manage them, and you can drop a setup file onto the window. `--venue NAME` loads one at start. That way you build the mapping once in a club and load it in one click the next time.

- A setup stores which outputs are in use, the display, fullscreen, the NDI setting and name, and for every slice the picture area, corners, warp, mask, edge blending, brightness and colours.
- Type a Name and press Save as, or Overwrite when the name exists. Pick a setup in the list and press Load. Duplicate, Delete (it asks first) and Open folder manage the list. Export writes a setup to the File path you type and Import reads one.
- Loading changes the outputs but opens no windows on its own. Windows of outputs that the setup turns off are closed, and open windows take the fullscreen state of the setup.
- A setup is a plain file, one per name, in the venues folder of the data folder. A file from a newer NyrexVJ, a damaged file or one over 2 MiB is refused with a message and changes nothing.
- A mask picture is stored by file name only. A setup that you move to another computer needs the pictures in its mask folder, and a missing picture hides its slice.
- The display is stored by number, without a name. A setup from another computer may point to a display that is not there. A fullscreen output then waits in a window and the list shows Display missing, so check the display list after loading.

## NDI per output {#ndi-output}

Each output can send its own NDI source that carries the output exactly as the window shows it, with masks, warp and colour. The NDI library is not shipped with NyrexVJ, install the free NDI Tools. A memory budget of 384 MiB is tracked for masks, delay and NDI readback, and the settings show how much the current setup needs.

Every output tab has the block NDI output with Send this output as NDI and a name. An empty name uses NyrexVJ Output 1 to 4. The sender starts when the window is open and the setting is on, and it restarts when the name changes. The picture has the size of the window and arrives one frame late. Nothing is read back from the graphics card while no receiver is connected, so an NDI source that nobody watches costs nothing. The tab shows Receivers connected, Waiting for a receiver. or Starting NDI.... The window may be at most 4096 pixels wide and high, and a larger window sends no NDI picture. The tab says so. This is separate from Send via NDI of the main picture, and both can run together.

The tab shows Output memory as used of 384 MiB, and a line in orange when the setup would need more. A setup of four 4K outputs with NDI and a long delay does. Only the NDI readback is refused when it does not fit, and the output keeps drawing. Meshes, masks and the delay are never refused. Without the NDI runtime the output works as before, and the tab says The NDI runtime is not installed. NyrexVJ looks again every three seconds.

The NDI source of the main picture has the size of the composition and 8 bit, with no sound and no transparency. It declares 60 frames per second whatever the show renders and sends one picture for each rendered picture. How a real receiver reacts to that was not tried. You cannot name an NDI group. The NDI of an output was tested only against a stand-in library, never with the real runtime or a real receiver.

## Frame lock and delay {#frame-lock}

Frame lock draws all output windows first and swaps them right after each other, so several screens show the same frame. Each output can be delayed by 0 to 8 frames to line up screens with different processing time. The settings show the measured swap skew, and the Sync bars test pattern helps you film several screens to compare them. Below the swap skew, the table **Refresh rate and swap timing** lists every open output with the refresh rate the system reports for its screen, how often its swap was measured per second, and its drift, phase and outliers against the first output; an orange note appears when the screens report different refresh rates, because the software frame lock cannot keep them in step. The numbers are the times at which NyrexVJ's swap call returned, not what the screens do, so a drift near zero is no proof that they are in step. It is not a hardware genlock. Below the swap skew, the line **Genlock** always reads "Not active" and tells you why: the driver was not asked, it cannot be detected here (Wayland and EGL do not list the extensions), reading the driver failed, this computer draws with a software renderer, the driver lists no swap group or genlock extension (normal for most graphics cards), or the driver lists them but NyrexVJ does not use them. The line also lists the extension names the driver reports and says whether the software frame lock is on. NyrexVJ cannot see a sync board or a lock, never says that one is active and does not switch any of it on; set up a sync board in the driver's own control panel and film the Sync bars to see what you get.

Frame lock is on by default and called Show the same frame on all outputs. With it off, each window swaps as soon as it is drawn and nothing keeps the outputs together. The delay of an output copies pictures into a ring of memory that exists only while a delay is set: 23.7 MiB at 1920 x 1080 with a delay of 2, shown as Delay memory. Sync bars shows a frame counter, a flash and a moving bar on every open output instead of the picture. Film several screens at once to see how far apart they are. The counter includes the delay of each output. Nothing about hardware frame lock was ever run on a professional graphics card, a sync board or Windows. The details and the measuring protocol for real sync hardware are in docs/GENLOCK.md of the project.

## Sending the picture over the network {#output-network}

The main picture can also go to another computer or to a streaming server as an SRT or RTSP stream. That is described with the live sources, see [Network output: SRT and RTSP](#live-sources/network-output). Like Spout and NDI of the main picture, it does not carry the mapping of the output windows, and it has no sound and no transparency. The recording is the same. To record what a mapped output shows, send that output as NDI and record it with another program.

An SDI output works only with an FFmpeg that has DeckLink support, which NyrexVJ does not ship. The Output page says under Video connections whether the FFmpeg found has it. A card that the system shows as a camera still works as a camera input, see [Cameras and capture cards](#live-sources/cameras).

## Backup output and failover {#output-backup}

NyrexVJ does not switch projectors, video cables or network streams. For a backup, two PCs can run the same show. One is the main PC. The other is on standby, follows the show and keeps its outputs black. If the main PC stops, the standby can take over. A video switcher in front of the projectors has to move to the standby. The setup is described in [Hot standby: a backup PC that takes over](#sync/sync-failover).

## Transparency on outputs {#output-alpha}

A scene with a transparent background, or a layer that is partly see-through, is not transparent on an output. Spout, NDI, a live recording and the output windows write an opaque picture, so the transparent parts look black, without a halo. A receiver of Spout or NDI gets no alpha. Only an offline render with Transparent background keeps the alpha, see [Transparency in the render](#recording/offline-alpha). That file was not yet opened in another program.

## What was never tried {#outputs-tried}

- Unplugging a real display or projector, on Windows or on Linux, and the messages and the order of events a real system gives.
- A real reset of the graphics driver, and the reset option with several output windows or the drivers of the three vendors.
- 3D mapping with a real projector, a real room or two real projectors, and depth precision on a real graphics card.
- Real projectors in fullscreen on several monitors, the blend of overlapping projectors by eye, and the black level against the grey of a real projector.
- Venue setups made on another computer.
- The real NDI runtime and a real NDI receiver.
- Hardware frame lock and genlock, and the refresh table with screens that have different refresh rates.
- Everything on Windows, including Spout.

> Warning: The mapping features were built and tested with test pictures and a software renderer. There was no real projector or multi-monitor test yet. Try your setup in the venue before the show.

# Colour: LUTs, HDR videos and the display {#color}

Layers, mixing and the main picture in NyrexVJ are 8 bit and use the sRGB look. This chapter covers the optional tools around that picture: a look from a LUT file, tone mapping for HDR videos, a display setting for each output and a composition of the layers in linear light. It also says plainly what is not there: there is no 10 bit output and no HDR output.

## How NyrexVJ treats colour {#color-model}

Every picture inside NyrexVJ is stored in one way. It is 8 bit RGBA with the sRGB curve and the Rec. 709 colours (the same as sRGB), and white is 1.0. Layers, the composition and the main picture are made like this, and layers are blended in these stored values, as they always were. A video is converted into this picture with its own colour matrix and range. The page docs/COLOR.md of the project lists, path by path, what keeps which bit depth and how it was measured.

None of the tools below is needed, and with all of them off a show looks exactly as it did before. The table says what each tool is for and what it is set to at first.

| You want | Use | Where | At first |
| --- | --- | --- | --- |
| A look from a grading program | Colour stage with LUT (experimental) | Settings, Performance, Colour | Off |
| Smoother gradients after a LUT | Dither the LUT output | Settings, Performance, Colour, below LUT strength | Off |
| Flat, grey HDR videos to look normal | Tone map HDR videos to SDR | Settings, Performance, Colour | On after a new installation, off for a settings file that was written before |
| The peak and the colours of an HDR video taken from its file | Take peak and primaries from the video file | Settings, Performance, Colour, below Video peak (nits) | Off |
| Fades and Add that behave like light | Linear light composition (experimental) | Settings, Performance, Colour | Off |
| A screen or projector that is set to Display P3, Rec. 2020 or gamma 2.4 | Display of this output | Settings, Output, in the colour of the output | Rec. 709 and sRGB, which changes nothing |

The colour stage, the HDR options and linear light are settings of the program. A preset or a show package does not carry them, so a show that you move to another computer looks as that computer's settings say. The display of an output belongs to the venue setup, see [Venue setups](#outputs/venues).

> Note: To make two projectors match each other, use the colour controls of the output and of the slice, see [Edge blending and colour](#outputs/blending). The tools in this chapter do not do that.

## A look from a .cube file {#color-lut}

A LUT is a table that turns every colour into another one, and it is how grading programs hand a look to other programs. NyrexVJ reads 3D tables in the `.cube` format that DaVinci Resolve, Adobe programs and many others export.

1. In Settings, Performance, Colour tick Colour stage with LUT (experimental). The LUT controls appear below it.
2. Press Open LUT folder. It creates the `luts` folder in the data folder if it is missing and opens it, see [Where it is](#files/data-where). Copy your `.cube` file into it and press Refresh list.
3. Choose the file in LUT file. The first entry, No LUT, leaves the stage on without a look.
4. Set LUT strength from 0 to 1, the start value is 1. 0 is the original picture, 1 is the look completely, and values in between mix the two. At 0 the pass is skipped.

The look is applied once to the finished main picture, after the deck transition and before the outputs, NDI, Spout and the recording, so everything that leaves the program has it. The transparency of the picture is not touched.

The file is read when you switch the stage on or choose a file. If you replace a file that has the same name, switch the stage off and on again, or choose another file and then the first one again. The controls show LUT loaded with the size of the table, for example 33 x 33 x 33, and active or strength is 0. They also show Extra graphics memory, which is one more picture plus the table. Switch the stage off and nothing is held, and the picture is exactly the same as if it had never been on.

What a file may contain:

- Only 3D tables are read. `LUT_3D_SIZE` must be from 2 to 65 points per side. A table with few points gives a coarser result than one with 33 points.
- `DOMAIN_MIN`, `DOMAIN_MAX` and `LUT_3D_INPUT_RANGE` are read and `TITLE` is kept. Comment lines that start with `#` and a byte order mark are accepted.
- The first table line is red 0, green 0, blue 0, and red changes fastest, as in the files of Adobe and Resolve. Every value must be between -16 and 16.
- A file can be up to 64 MB. The list does not show a bigger file, a file whose name contains `/`, `\`, `:` or `..` or is longer than 120 bytes, or a file that does not end in `.cube`. It shows at most 256 files.

Dither the LUT output adds a fixed fine pattern when the result is reduced to 8 bit, so smooth gradients show less banding. The pattern depends only on the position of the pixel, so a still picture stays the same in every frame and a recording or NDI shows no moving noise. A value that is already an exact 8 bit level is not changed. The option is off by default, and it does nothing while the stage is off, has no LUT or is at strength 0.

> Tip: The table is applied to the picture exactly as it stands, in its 8 bit sRGB values. NyrexVJ does no colour conversion before or after it, so use a table that was made for a normal sRGB or Rec. 709 picture. There is one LUT for the whole program, not one for each layer, output or slice.

## When a LUT is refused {#color-lut-errors}

When a LUT cannot be used, the controls show a coloured line and the picture is not changed. The reason comes from the file reader. It stays in English also in the German interface, and the line number follows it in brackets when the reader knows it, for example (line 12).

| You see | What it means | What to do |
| --- | --- | --- |
| The LUT could not be loaded: 1D LUTs are not supported, use a 3D LUT | The file is a 1D table | Export a 3D table as `.cube` from your grading program |
| The LUT could not be loaded: LUT_3D_SIZE must be between 2 and 65 | The table has fewer or more points per side than are allowed | Export it again with a size from 2 to 65, for example 33 |
| The LUT could not be loaded: the table has ... lines but LUT_3D_SIZE ... needs ... | Lines are missing or too many, the file may be cut off | Copy the file again or export it again |
| The LUT could not be loaded: a table value is outside the range of -16 to 16 | A number in the table is too large or too small | Export the table again |
| The LUT could not be loaded: the file is larger than 64 MB | The table is too big | Export it with fewer points per side |
| The LUT could not be loaded: unknown line: ... | The file has a line that the reader does not know | Open the file in a text editor and look at the line it names, or export again |
| Colour stage unavailable: the graphics card could not create the colour stage target | The graphics card has no room for the extra picture | Free graphics memory, for example by closing other programs that use the graphics card |

## The LUT effect {#lut-effect}

The effect LUT puts a `.cube` look on one layer, one clip or the master, instead of on a whole output. Add it like any other effect. Under its controls a list shows the `.cube` files of the LUT folder; pick one with Choose a .cube file. Amount blends between the picture without the look (0) and the full look (1).

- LUT folder opens the folder `luts` in the data folder. Put the `.cube` files from your grading program there, and they show up in the list right away.
- The file is read with the same rules and limits as a LUT of an output, see [When a LUT is refused](#color/color-lut-errors). A file that cannot be read leaves the picture as it is.
- The slot keeps only the name of the file. If you open the composition on a computer where the file is missing, the effect shows This .cube file is not in the LUT folder and lets the picture through unchanged. Copy the file into the LUT folder there.
- Several LUT effects can use the same file. It is loaded once.

## HDR videos {#color-hdr}

Some videos are made for HDR screens (the transfer curves PQ and HLG). On an ordinary screen they look flat and grey, and the video monitor says that the file is HDR. Tone map HDR videos to SDR in Settings, Performance, Colour turns them into a normal picture while the graphics card converts the colours of the video.

The option is on after a new installation, which means that the program found no settings file at its first start. A settings file that was written before the option existed keeps it off, and so does a damaged one. A show that you set up long ago may therefore still show HDR videos flat until you tick it. The four controls below appear while it is on.

- Reference white (nits) says how bright normal white is inside the video. It goes from 80 to 400 and starts at 203, the usual value. Lower values make the picture brighter.
- Video peak (nits) is the brightest value the video was mastered for. This is where the picture reaches white. It goes from 400 to 4000 and starts at 1000.
- Take peak and primaries from the video file is off at first. When it is on, NyrexVJ reads the brightest value that the file declares (MaxCLL, or the mastering display if there is no MaxCLL) and the colour primaries of the file, and uses them instead of Video peak for that video. A video without such values still uses the slider, and a declared peak below 400 nits is raised to 400. Values that make no sense, such as zero or a minimum above the maximum, are ignored.
- Tone mapping chooses Soft shoulder, which leaves the brightness alone up to 80 percent of normal white and only rolls off the brightest parts, or Filmic, which has more contrast. Soft shoulder is the start value.

What happens to every pixel of an HDR video:

1. The video is converted from YCbCr to RGB with its own matrix and range, as for every video.
2. The curve is undone. PQ is decoded to nits. HLG is decoded and shaped with the HLG system gamma, for which the peak is limited to 400 to 2000 nits.
3. The value is divided by the reference white, so normal white is 1.0.
4. The brightness is tone mapped with the chosen curve and the colour is scaled by the same factor, so hue and saturation are kept. The curve reaches white at the video peak.
5. The colours are converted to Rec. 709 from Rec. 2020, or from Display P3 if the file says so, or from BT.709 if the file says so and Take peak and primaries from the video file is on. A colour that Rec. 709 cannot show is moved towards the grey of the same brightness and not cut off. The result is stored with the sRGB curve.

Tone mapping acts only on videos whose file says PQ (SMPTE ST 2084) or HLG (ARIB STD-B67), and only while Convert video colours on the graphics card is on, which it is by default. Videos that the processor converts and HAP videos are not changed, and an ordinary SDR video looks the same with the option on. Convert HDR material to SDR before the show if you need it as HAP.

The video monitor in Settings, Performance, Videos and the tooltip of a clip in the Library say which of three cases a video is in:

- Shown without tone mapping, so colours look flat. The option is off.
- Tone mapped to SDR on the graphics card, with the peak in nits and whether it comes from the video file or from the setting.
- Tone mapping is on, but the processor converts this video, so it is shown without tone mapping.

It is a sensible conversion, not a calibrated one. Compare a file you know with a reference player and set the two values by eye. If an HDR clip still looks flat, see [A video looks flat and grey](#troubleshooting/hdr-flat).

## What the file says about its colours {#color-tags}

An HDR file can carry numbers about how it was mastered. NyrexVJ reads them from the decoded frame, once per change and not for SDR videos, and shows them in the video monitor and in the tooltip of a clip in the Library. The first line is the headline, for example HDR video (PQ, BT.2020, 900 nit). Under it you can find the brightest pixel (MaxCLL), the average picture (MaxFALL), the minimum and maximum brightness of the mastering display and, when its primaries are valid, its colours if they match Rec. 709, Display P3 or Rec. 2020. Reading and showing these numbers changes nothing in the picture. Only Take peak and primaries from the video file uses them.

Besides these numbers a file says how its colours are written: the transfer curve, the primaries and the matrix, as the numbers of ITU-T H.273, the same numbers that FFmpeg reports. NyrexVJ shows a note for every code it cannot honour. The notes change nothing in the picture, and a code that NyrexVJ does not know is named with its number and never guessed.

| What the file says | What NyrexVJ does | What the note says |
| --- | --- | --- |
| Transfer BT.709, unspecified, gamma 2.2, SMPTE 170M, SMPTE 240M or sRGB (codes 1, 2, 4, 6, 7, 13) | Shows it as SDR | Nothing |
| Transfer BT.2020 for 10 or 12 bit (codes 14, 15) | Shows it as SDR, because the curve is the same as BT.709 for practical purposes | SDR video with the BT.2020 curve (code 14). It is shown as SDR, the curve is the same as BT.709. |
| Transfer PQ or HLG (codes 16, 18) | Treats it as HDR and tone maps it when the option is on | The HDR lines described above |
| Any other transfer, such as linear (code 8), log, xvYCC, gamma 2.8 or an unknown number | Shows it as SDR with the normal curve | Transfer curve linear (code 8) is not handled, the video is shown as SDR and its tones may be off. |
| Primaries BT.2020, DCI P3 or Display P3 (codes 9, 11, 12) on an SDR video | Shows it without a gamut conversion, so the colours look less saturated | SDR video with BT.2020 colours: shown without gamut conversion, the colours look less saturated. |
| Any other primaries, such as generic film (code 8) or an unknown number | Treats them as Rec. 709 | Colour primaries generic film (code 8) are not handled, the video is shown as Rec. 709. |
| Primaries of an HDR video | Uses Rec. 2020, Display P3 for code 12, and the code of the file when Take peak and primaries from the video file is on | With tone mapping on and a code that is not used: Colour primaries ... are not used for this HDR video, Rec. 2020 is assumed. |
| A colour matrix that is not handled, such as SMPTE 240M (code 7), FCC (4), ICtCp (14) or an unknown number | Guesses by height as before: BT.709 from 720 lines up, otherwise BT.601 | Colour matrix SMPTE 240M (code 7) is not handled exactly, the colours of this video may be off. |

Two more things can be found on the frames of a file. Both show as a note and neither is played back.

- Dolby Vision data. The note says Dolby Vision data found and that the video is shown as its base layer. A file with an HDR10 or HLG compatible base layer should look like HDR10 or HLG, which is assumed and was not seen. A profile 5 file has no such base layer and is probably shown with wrong colours. No Dolby Vision file was available, so the detection was never seen to fire.
- HDR10+ dynamic data. The note says that it is ignored and that only the static HDR data counts. This was seen only with a clip made for the test.

## The display of an output {#color-display}

In Settings, Output, open the tab of the output. Display of this output tells NyrexVJ what the screen or projector on that output expects. It sits below Colour of this output and has two controls, a checkbox and a button.

| Control | Choices | At first |
| --- | --- | --- |
| Colour gamut | Rec. 709, Display P3, Rec. 2020 | Rec. 709, the same as sRGB |
| Transfer | sRGB, Gamma 2.2, Gamma 2.4, Gamma 2.6, PQ, HLG | sRGB |
| Ask for 10 bits per channel | on or off | off |

With the defaults nothing is done at all. With other values the picture of that output alone is converted. It is decoded with the sRGB curve, converted from Rec. 709 to the chosen colours in linear light and encoded with the chosen curve. This happens after the colour correction of the slice and the output and before the edge blending, brightness and black level, for a flat output and a 3D mapped one alike. The test pattern and the sync bars are not converted. The NDI source of that output shows the converted picture, because it carries the output as the window shows it.

Choose a setting only if the screen or projector really is set to it, for example a projector in a Display P3 mode. A wrong setting makes colours dull or too strong. Reset display returns to the defaults and is greyed out while the defaults are set. The setting is saved in the venue setup and only when it is not the default, see [Venue setups](#outputs/venues).

The picture of NyrexVJ itself stays 8 bit SDR. The conversion assumes that it is right on a Rec. 709 sRGB screen. NyrexVJ does not read the colour profile or the EDID of a screen, so you set it by hand.

**PQ and HLG (since 0.121.0).** These two curves turn the window of that output into an HDR signal. Picking one of them also sets the colour gamut to Rec. 2020. SDR white is placed at 203 nits as BT.2408 recommends: with PQ white becomes a signal of about 58 %, with HLG about 75 % (HLG assumes a 1000 nit screen). NyrexVJ cannot tell the operating system or the screen that the signal is HDR: no HDR metadata is sent, and Windows and Linux treat the window like any other. Use PQ or HLG only for a screen, an LED processor or a capture device that you set by hand to take PQ or HLG on that input. On a normal desktop the picture looks pale. The test pattern stays SDR.

**10 bits per channel.** Ask for 10 bits per channel opens the window of that output again with a 10 bit frame buffer if the driver gives one. Below the controls the page says what the window really got (Window format and Signal of this window) and warns when 10 bits were asked for and fewer were given, or when an HDR curve runs in 8 bits, which shows bands in soft gradients. The NDI of that output still sends 8 bit SDR video, so with PQ or HLG it carries the HDR curve without saying so, and the page warns about that too. Spout, the main NDI output and recordings are always 8 bit SDR with sRGB and Rec. 709 colours.

> Tip: Most monitors use sRGB. Many video projectors and TVs use gamma 2.4. Look at the picture on the real screen after you change a setting.

## Layers in linear light {#color-linear}

Normally the layers are blended in the stored sRGB values. That is how NyrexVJ has always looked, and it is why a fade to half opacity looks darker than half the light, and why two bright layers added together turn white so quickly. Linear light composition (experimental) blends the layers the way light adds up instead. Switch it on in Settings, Performance, Colour.

- The layers are decoded to linear light, blended in two 16 bit float pictures, and turned back into the normal 8 bit picture in one last step. Normal, Add, Screen and Multiply, and the opacity of every layer, then follow the real light. A fade looks lighter than before, an Add looks softer and keeps colours that used to run into white.
- Values above white are kept until that last step. Values above white sets what happens to them there. Clip, the start value, cuts them off, which is what the normal picture does anyway. Soft shoulder and Filmic bring them back into range and keep the colour balance. White point (times white) sets how many times normal white the tone mapping brings down to white. It goes from 1.5 to 16, starts at 4 and appears only with Soft shoulder and Filmic.
- Everything after the composition is as before: the master effects, the colour grade, the transition, the colour stage, the outputs, NDI, Spout and the recording. The picture that leaves NyrexVJ is still 8 bit.
- The effects of a layer and the modes from Subtract upward are still computed on values between 0 and 1, and the layer pictures themselves are 8 bit. An HDR video is tone mapped or cut off before it reaches the composition.
- It needs two more pictures of graphics memory, 31.6 MiB at 1920 x 1080, and more graphics time. On the software renderer used for the tests four layers at 1920 x 1080 took 132 ms instead of 72 ms per picture. A real graphics card is expected to do much better, but this was not measured. Extra graphics memory shows the number, and when you switch the option off nothing is held and the picture is exactly as if it had never been on.

In an example from the tests, a layer with the colour 51 / 153 / 204 at 50 percent over black came out as 26 / 76 / 102 with the normal blending and as 35 / 111 / 149 in linear light. Added to itself, the same layer gave 102 / 255 / 255 normally and 73 / 209 / 255 in linear light with Clip.

The controls show Pictures in linear light and on the normal path as two counters. NyrexVJ steps aside to the normal path while the crossfader, the groups or the A and B buses are mixing, and while a route needs a picture from the middle of the layer stack. These pictures look as they did before. If a shader of the composition cannot be built, the option stays off and the controls say why. If the two float pictures cannot be made, because graphics memory is full or there is no 16 bit float target, linear light switches itself off for the rest of the session, and switching the option off and on again tries again.

Linear light is a setting of the program and not of the show. A preset, a show package or a venue setup does not carry it. A show that was built with the normal blending changes its look when you switch it on, so decide before you build a look, not during the show.

## What the graphics card reports {#color-depth}

Settings, Performance, Colour ends with Main picture format. It is what the graphics card reports for the main picture, for example 8/8/8/8 bit. On the Output page of Settings every output shows the format of its window as Window format, followed by a verdict, and a line Driver offers with the extensions that the driver lists for pixel formats, float formats, sRGB frame buffers and colour spaces.

The verdict is one of unknown, 8 bit, 10 bit picture reported or float picture reported. It is only a measurement of the window when it was opened. It does not tell what the cable, the screen or the projector does with it, and a listed extension is not proof that a 10 bit or HDR picture reaches the screen. NyrexVJ asks for a 10 bit window only when Ask for 10 bits per channel is on for an output, and never for a float or HDR window. In the tests a window that asked for 10 bits per channel still got 8/8/8/8 on the virtual screen.

## What colour management does not do {#color-limits}

The picture that leaves NyrexVJ stays 8 bit and SDR on every path, also with linear light composition, which keeps its float pictures inside the composition only. In detail:

- There is no 10 bit output and no HDR output. A 10 bit video is reduced to 8 bit when it is shown, and a recording in a 10 bit format such as ProRes still holds an 8 bit picture.
- Nothing is sent as PQ or HLG to a screen, NDI, Spout, the recorder or an SDI card, and no HDR metadata or colour space is written anywhere. The metadata of a video file is read and shown, never passed on. NDI is sent as 8 bit RGBX, and there is no SDI.
- The main picture is not a float picture, and there is no 10 bit window. Linear light for the mixer, the groups, the A and B buses and the transitions is not built.
- NyrexVJ does not read the colour profile or the EDID of a screen. The gamut and the curve of an output are set by hand, and the choice of curves knows four SDR curves and no PQ or HLG.
- Recordings are tagged as Rec. 709 for colours, curve and matrix, although the picture itself uses the sRGB curve. This was left as it is, because a change would alter every old recording.
- There is one LUT for the whole program. LUTs per layer, per output or per slice, 1D tables and `.3dl` or `.look` files are not supported.
- An SDR video with wide colours (BT.2020 or Display P3) is not converted to Rec. 709, so its colours look less saturated, see [What the file says about its colours](#color/color-tags). Whether that should change is open, because it would change the look of every such file in an existing show.

The HDR picture is a sensible conversion, not a calibrated one. The display setting assumes that the screen really is in the gamut and curve you choose, and the peak taken from a file is only as right as the tool that wrote it. An event that needs a true 10 bit or HDR chain cannot be done with this program, see docs/KNOWN_ISSUES.md.

## What was tested and what was not {#color-tested}

The colour code was checked against computer models and against numbers from the standards, not against a screen. This ran on a Linux computer with a software renderer, a virtual screen and no graphics card:

- The curves, the colour spaces and the tone mapping against published reference points. Examples are that 100 nits is the PQ value 0.5081 and that the HLG signal 0.75 at a peak of 1000 nits is about 203 nits.
- The real shaders of the LUT stage, the dither, the display conversion, the HDR conversion and linear light against a model on the processor. The largest difference was one level of 255 for the LUT and none for the display conversion, the dither and linear light. The HDR conversion matched the model on the flat parts of the test clips with a mean error below one level.
- A few short test clips that were made for the purpose. They include HDR clips with and without HDR data, an SDR clip with the BT.2020 curve, a clip with codes that are not handled and a clip with HDR10+ data.

Not tried: a real HDR file from a camera or a streaming service, a Dolby Vision file, an HDR display, a screen or projector with a wide gamut, a capture card, a real graphics card, Windows and Spout, and a comparison with a reference player. docs/HDR_DISPLAY_MEASUREMENT.md is the protocol for the day someone measures on a real HDR display. Its result columns are empty, because nobody has run it. The command line option `--color-selftest` repeats the checks, see [Self tests](#cli/cli-selftests).

> Warning: Colour management was built and tested against a computer model of the colours, with a software renderer and a few short test clips. It was not tried with a real HDR file, a wide gamut screen or projector, a capture card or a real graphics card. Look at the picture on the real screen before the show.
# Recording {#recording}

## Start and stop {#record-start}

NyrexVJ can record the final picture of the show into a video file while it plays. Use the menu Output, Start recording, or `Ctrl+Shift+R`, and the same keys stop it again. Settings, Recording has all options and live numbers. The status bar shows REC, the recorded time and, in orange, the dropped frames.

Stop saves the file. If you close the program while it records, it saves the file first. Cancel and delete stops at once and deletes the file. Files are named with the date and time of the start and are saved in the Recordings folder of the data folder unless you choose another folder.

A file name looks like `NyrexVJ_2026-11-25_20-15-00.mp4`: the date and time of the start and the ending of the format. If that name exists, `_2`, `_3` and so on follow. The folder is created if it does not exist. Open folder opens it, and Default goes back to the Recordings folder. When you close the program during a recording it waits up to 10 seconds for the encoder to finish the file.

Recording needs FFmpeg. If NyrexVJ does not find it, Settings, Recording says so and points to Settings, Performance. Check again repeats the test after you installed or changed FFmpeg, see [FFmpeg](#video/ffmpeg).

Under Recording, Start can be Right away, On the next beat or On the next bar. While NyrexVJ waits for the beat the button says Waiting for the beat, cancel. Length can be Until you stop it, a number of seconds or a number of beats; with a length the recording stops by itself, and beats follow the beat clock, so a tempo change makes the file longer or shorter. Put the recording into an empty cell of the selected layer adds the saved file to the library and puts it into the first empty cell of the layer that is selected at that moment; if the layer is full, the file is only added to the library.

## What is recorded {#record-what}

The picture that the engine renders for the composition, the same picture that goes to the preview, to Spout and to NDI. It has the resolution of the composition and is scaled to the size you choose for the file. What a single output window shows after mapping is not recorded, use NDI per output or a capture for that. The recording has no transparency and no sound from videos. Sound comes from the audio source in Settings, Audio when Record sound is ticked.

The picture is taken before slices, masks, warping and edge blending. The last step of the engine writes alpha 1 for the live show, so a live recording is always opaque. A transparent video is possible only with an offline render, see below. The clip sound is not part of a recording either.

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

The check runs on a worker thread when you open the page. If FFmpeg is missing or no format opens, nothing starts and the page says so. MP4 files and VP9 get AAC sound. ProRes, HAP, Motion JPEG and FFV1 get uncompressed PCM sound. The colours are tagged BT.709, so a player shows what the preview shows. Motion JPEG is tagged BT.601, as its file format requires. HAP needs a picture size that is a multiple of 4 and every other format a multiple of 2, and the size is rounded down.

The formats on the graphics card (NVENC, Quick Sync and AMF) are listed only when they open on your computer. They were never tried on a real graphics card.

## Size, frame rate and quality {#record-size}

The size is the same as the output, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 or a custom size, with up to 3840 x 2160 pixels in total. The frame rate is 24, 25, 30, 48, 50, 60, 90 or 120. Quality sets the bit rate of H.264, HEVC and VP9 and the quantiser of Motion JPEG, the other formats have a fixed quality. Settings, Recording shows the memory that the recording needs.

A custom size can be 16 to 7680 pixels on a side. The picture is scaled on the graphics card. A size equal to the composition is copied one to one. If the output size changes during a recording, the file keeps its size, the picture is scaled, and the page counts the changes as Output size changed. The frame rate is the grid of the timeline in the file. The show itself keeps its own speed.

For H.264, HEVC and VP9 the bit rate is width x height x frame rate x (0.02 + 0.20 x quality / 100), times 0.7 for HEVC and 0.8 for VP9, and it stays between 1 and 400 Mbit/s. A recording needs a pool of 5 to 10 pictures of the file size in main memory, as many as fit into 256 MiB, plus a few pictures on the graphics side. At 1920 x 1080 that is about 110 MiB, at 3840 x 2160 about 380 MiB. It does not count against the output memory budget.

## Sound {#record-sound}

The sound comes from the audio source in Settings, Audio, as the mono signal that the beat analysis also uses, and only when that source is a real input or system audio. The demo signal is not recorded. Without a real source the file has no sound track, and the page says so. The sample rate of the source is used for the file. If a format cannot hold that rate, the sound is left out and the page says why.

Sound and picture follow the clock on the wall. The encoder compares the samples it wrote with the time that has passed. It adds silence when the sound is more than 40 ms behind and drops samples when it is more than 40 ms ahead, so a stalled or restarted audio device does not make the file drift. Sound recorded shows the seconds written, and Sound corrected shows how much silence was added and how much sound was dropped. The audio buffer holds about 11 seconds. If the encoder falls further behind, samples are lost and counted. Stereo is not possible, because the analysis hands out one channel.

## The show comes first {#record-safe}

The recording never makes the show wait. On the render thread only a copy of the picture is made, and everything slow runs on another thread. If the encoder is slower than the show, frames are dropped and counted instead of stalling the picture. The file keeps real time, so video and sound stay in sync even when the show stalls. With the option Keep the file readable after a crash the file survives a crash, and a full disk ends the recording cleanly.

This is how it works:

1. On the render thread only a copy is made. After the engine has drawn the picture, one blit scales and flips it into a recording target and copies it into one of three pixel buffers. A fence marks the copy, and nothing waits for the graphics card.
2. Everything slow runs on another thread. The finished buffer goes into a frame from a pool of limited size and to one encoder thread that runs at background priority. It converts the colours, encodes, writes the file and checks the free disk space once a second.
3. There is no waiting, only dropping. If the pool is full because the encoder is slower than the show, the new frame is dropped and counted. The same holds when all three read buffers are still busy.
4. The file keeps real time. Every frame gets a slot on the frame rate grid from the time it was rendered, and a second frame in a slot is skipped. If the show stalls, the slots in between stay empty and the file shows the previous picture during the gap. The file has a variable frame rate and no duplicated frames, so the video is as long as the real time.

Stop waits for the three read buffers, lets the encoder empty its queue and writes the end of the file. While it records, Settings, Recording shows these numbers.

| Number | What it tells you |
| --- | --- |
| Recorded frames, File size | What is in the file so far |
| Encoder load, Queue | How busy the encoder is, and how many frames wait for it out of the pool size |
| Time in the render loop | What the copy costs the render thread, in milliseconds |
| Dropped frames | Pictures lost because the encoder or the read buffers could not keep up. This points to a slow encoder |
| Repeated frames | Slots without a new picture. This points to a slow show, not to the encoder |
| Output size changed | How often the output size changed during the recording |
| Sound recorded, Sound corrected | Seconds of sound written, and the silence added and the sound dropped to keep it in step |

> Tip: For a long show record with H.264 or a hardware format and a moderate quality. ProRes and FFV1 fill a disk quickly.

## When something goes wrong {#record-failures}

The show is never stopped by a recording problem, and the render thread never waits for the encoder.

| Situation | What happens |
| --- | --- |
| Less than 256 MiB free on the disk | The recording ends cleanly. The file is finished and plays, and the message says the disk is almost full |
| The file cannot be written, for example a disk error or a removed drive | The recording stops with the message, and the partial file stays |
| The encoder or the colour conversion fails | The same, and the text of FFmpeg is in the log |
| The folder cannot be created or no file name is free | Nothing starts, and the message says why |
| FFmpeg is missing or no encoder opens | Nothing starts. Settings, Recording points to the FFmpeg setup |
| The program or the computer stops during the recording | With Keep the file readable after a crash (on by default, for MP4 and MOV) the file is written in fragments that are flushed to the disk, so what was recorded up to a moment before still plays. An MKV file, or a file recorded with the option off, may not open in many players |
| Cancel and delete | The file is deleted |

## Snapshot into a clip {#snapshot}

Output, Snapshot into a clip takes the picture that goes out right now and turns it into an image clip. The picture is saved as a PNG file in the folder `snapshots` of the data folder, is added to the Library and is put into the first free cell of the selected layer in the working deck, and a message names the layer and the column. When the layer has no free cell, the clip goes only into the Library and the message says so.

The snapshot has the size of the composition. Use it to freeze a moment of a feedback effect or a generated scene and bring it back later as a still.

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

## Rendering one clip {#offline-clip}

Right click a cell with a clip and choose Render this clip to a video file.... NyrexVJ puts a job into the offline queue that renders only this clip, with the effects of its layer, on an otherwise empty composition. The Offline render window opens on the Queue tab, and the job runs like any other.

- The length is the length of the clip divided by its speed. A clip without a fixed length, such as a shader or a text, renders 10 seconds.
- Format, size, frame rate and folder come from the Offline render window as they are set there.
- Use it to turn a generated clip into a video that plays on a computer without NyrexVJ, or to bake heavy effects into a file.

## What makes a render repeatable {#offline-same}

A job is built so that the same show, the same options and the same computer, graphics card and driver give the same pictures.

- The render owns the clock. Frame n is the time start + n / frame rate, worked out from the number and never added up, so a long job does not drift. Nothing that is drawn reads the wall clock.
- Every frame waits for its pictures: text, images, 3D scenes, generators and video frames. The wait is limited to 20 seconds per clip and 8 seconds per video frame. Waits and timeouts are counted in the report as Waits for loading and Loading timeouts.
- The beat clock is set to manual at the tempo of the show and moved to the start time. It does not follow MIDI clock, Pro DJ Link or the audio during the job.
- Feedback, shaders and particles start cold. The warm-up frames fill them in a defined way.
- A WAV file (PCM or float, 1 to 16 channels, 8 to 384 kHz) is mixed to mono, cut into the exact samples of each frame and analysed with the same analyser as the live input. A file that is shorter than the job ends in silence.
- The show is locked. MIDI, OSC and the web interface wait. Network sync, the DJ show and event rules that listen to live inputs do not run.
- The encoder never drops a frame. In a job the render waits for a free slot, so a slow disk changes the speed and not the pictures.

| What | What happens |
| --- | --- |
| Clips from NDI, camera, stream or Spout | Skipped. They render as nothing and are counted as Live clips skipped |
| Plug-in sources and plug-in modulation | Not driven by the offline clock and not part of the promise |
| Person tracking | Switched off for the job |
| Optical flow interpolation | Switched off for the job |
| GPU particles | The same only on the same computer, graphics card and driver |
| Video with a variable frame rate or a damaged index | A frame can land on a neighbour. It is counted as Video frames not exact |
| Hardware encoders (NVENC, Quick Sync, AMF) | The pictures before the encoder stay the same, but the bytes of the file may differ |
| Another graphics card or driver | Colours can round differently |
| Timecode input | The job uses its own start time |

The promise is the pictures on the same computer. It is not the same bytes from every encoder, and not the same bytes on every machine.

## Transparency in a render {#offline-alpha}

With Transparent background the engine clears with alpha 0, and the last step writes colour and alpha as they are instead of alpha 1. Layers in the normal blend mode keep their alpha and their opacity: a layer at half opacity gives alpha 128 with the same colour as the full layer. These still write opaque pixels, and the report says so:

- The blend modes from Subtract on.
- Deck transitions.
- The master colour grade.
- Master and group effects, which pass alpha only as far as each effect does, and the light effects of a layer, which throw light into the empty area.

Live Spout, NDI, the output windows and the live recording are not changed. A transparent scene is seen over black there.

## The queue in detail {#offline-queue}

- The states are Waiting, Rendering, Paused, Done, Failed, Cancelled and Interrupted. Pause holds the render and keeps the encoder open. Cancel the render stops it and deletes the file.
- A job can be moved up and down, removed (not while it runs) and tried again after Failed, Cancelled, Interrupted or Done. Clear finished jobs removes the finished ones.
- Run the queue one job after the other is off when the program starts. A job only runs when you start it or switch this on.
- The queue is saved as `offline_queue.json` in the data folder after every change and every five seconds while a job runs. A file that cannot be read is kept as `offline_queue.json.damaged`.
- After a crash or a power loss a job that was running or paused comes back as Interrupted, and the queue is on hold. Try again starts it from the first frame, because a half written video cannot be continued from the middle.
- Every job has a report: the state, the size, the frames, the render time, the file, the counters (Waits for loading, Loading timeouts, Live clips skipped, Video frames not exact), the findings of the check before the job and the error text.
- Starting a job is refused while a live recording runs. A job that fails because of a full disk, a write error, the memory limit or a missing file is marked Failed with the error text, the partial file is removed and the next job runs.

## Offline limits and settings {#offline-limits}

| Limit | Value |
| --- | --- |
| Memory | The job stops with an error when the whole program uses more than the limit: 3,072 MB at the start, 512 to 65,536 MB. Set it as Memory limit in MB. It is checked every 12 frames |
| Disk | The encoder stops the job when less than 256 MiB are free. The window warns earlier |
| Frames | At most 1,500,000 per job |
| Time | The start up to 24 hours, the length 0.05 seconds to 6 hours |
| Size | At most 3840 x 2160 pixels in total, at least 16 |
| Show in a job | At most 4 MiB |
| Queue | At most 64 jobs, one runs at a time |

Warm-up frames can be 0 to 600. The folder is `offline` in the data folder unless you type another one. A file is named after the job and its number, and an existing file is never overwritten. Four values are in `settings.json` and are written only when they differ from the defaults.

| Key | Default | Meaning |
| --- | --- | --- |
| `offlineEnabled` | `false` | Allows jobs |
| `offlineTickMs` | 24 | Work per step in milliseconds (4 to 200) before the window gets a turn |
| `offlineMemoryMb` | 3072 | The memory limit in megabytes (512 to 65,536) |
| `offlineFolder` | empty | The folder for the files. Empty means `offline` in the data folder |

## What was measured and not tried {#record-tried}

- The numbers come from the software renderer (Mesa llvmpipe) of a Linux container with two cores. They say nothing about a graphics card. At 1920 x 1080 with a show that ran at about 6 frames a second there, the processor formats ProRes 422 HQ and ProRes 4444 were slower than the show and dropped 13 and 34 of 90 frames. The other formats dropped none. The show kept rendering, which is what the rule of dropping instead of waiting is for.
- In short test jobs of a few frames the offline render ran at 9.3 frames a second at 1080p and 2.1 frames a second at 4K on that machine. That says nothing about a show computer. `NyrexVJ --offline-selftest` repeats the check on software OpenGL and exits with 0 or 1.
- Never tried: a real graphics card with its drivers, NVENC, Quick Sync and AMF, a recording or a render on Windows (the record tests run there in the automatic build, but nobody started a recording), a sound device that runs for an hour, a drive removed during a recording, a recording next to VRChat, 4K on real hardware, and the files in other players and editors. They were decoded with FFmpeg only.
- Also never tried for the offline render: NDI, camera, stream and Spout clips with a real source, plug-in sources, a job of several hours, a full disk during a job (only the live check of the encoder was tested) and a power loss during a job.

# Control: MIDI, OSC and the web page {#control}

## Where it lives {#control-where}

Everything is under Settings, Control. The mappings and addresses refer to the working deck, the one you see in the clip grid.

![The Control page of the settings](settings-control.webp)

The page has these parts from top to bottom: Network access, OSC, Web interface, OSC output, MIDI, Controller profiles, Mappings and DMX input. A MIDI key, an OSC address and a DMX channel all lead to the same list of controls. A fader on your controller, a message from a script and a click in the web page do the same thing, and the last one to move a control wins.

## Control ids and kinds {#control-targets}

Everything that NyrexVJ lets you control from outside has an id, for example `master/level` or `layer/2/fx/1/param/3`. MIDI mappings, OSC addresses (`/nyrex/` followed by the id), DMX mappings, the REST API and the WebSocket stream all use these ids. The picker under Add mapping and the OSC address list have a Search field that finds a control by its name or by its id. Layers go from 1 to 4, columns from 1 to 8, decks from 1 to 16, effect slots from 1 to 4 and parameters from 1 to 4.

A control is one of three kinds. A value control follows a number from 0 to 1. An on / off control is on at 0.5 and above. A trigger fires when its value reaches 0.5 or more.

| Id | Kind | What it controls |
| --- | --- | --- |
| `master/level`, `master/mix`, `master/bpm` | value | Master level, the master fader for picture and sound together, tempo (0 to 1 maps to 40 to 240 BPM) |
| `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | value | The colour of the master |
| `master/blackout`, `master/feedback-freeze` | on / off | Blackout, freeze the feedback |
| `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | trigger | Tap tempo, restart the beat, stop all clips, reset the feedback |
| `macro/1` to `macro/8` | value | The eight macro knobs |
| `deck/1` to `deck/16`, `deck/next`, `deck/previous`, `column/1` to `column/8` | trigger | Switch the deck, trigger a column |
| `layer/L/opacity`, `speed`, `scale`, `hue`, `saturation`, `brightness`, `contrast`, `mix`, `transition-time` | value | Settings of one layer |
| `layer/L/camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z`, `world-yaw` | value | Camera and world position of a 3D clip |
| `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | on / off | Switches of one layer, the two sides of the crossfader and the Auto Pilot |
| `layer/L/clear`, `clip/C`, `previous`, `next` | trigger | Stop the layer, start the clip of column C, step to the previous or next clip |
| `layer/L/fx/S/enable`, `master/fx/S/enable` | on / off | Effect slot S on or off |
| `layer/L/fx/S/opacity`, `layer/L/fx/S/param/P`, and the same under `master/fx/S/` | value | Opacity and parameter P of the effect in slot S |
| `mixer/crossfader`, `mixer/to-a`, `mixer/to-b` | value, trigger | The crossfader, and moving it to side A or side B |
| `sound/layer/L/`, `sound/group/G/` and `sound/master/` with `level`, `mute`, `solo` | value, on / off | The clip sound strips. The master has no `solo`. The audio effects of a group and of the master have controls under `fx/` |

## MIDI {#midi}

MIDI works on Windows and on Linux. On Linux the controller must show up as an ALSA sequencer port, and `aconnect -l` lists them. Pick your controller under Device, press Add mapping, choose what it should control and then move a knob or press a key on the controller. The two are linked from that moment on.

Knobs and faders (CC) set values. Keys (notes) fire triggers or switch things on while held. Tick Invert to flip a fader, press Learn to give a row a new knob and Remove to delete it. Mappings are saved in `controls.json` in the data folder. A controller that another program has opened exclusively cannot be used by two programs at once.

Add mapping opens a list of every control with its kind. Pick one and the page waits for a message: "Move a knob or press a key for" and the name of the control, with a Cancel button. A knob is taken at once. A key is taken when you press it, not when you let go. NyrexVJ stores the type (CC or Note), the number and the MIDI channel it heard, and the row shows them, for example `CC 7  ch 1`. `any` means every channel. A knob moves its control over its whole range, and Invert turns it round. A key gives 1 while it is down and 0 when it is up. One knob or key can drive several controls if you map it several times.

MIDI clock messages are not mappings. They go to the beat clock, see [MIDI clock](#sync/midi-clock).

> Tip: Map the Blackout switch to a big pad first. It is the control you will want most when something goes wrong.

## Feedback to the controller {#midi-feedback}

Many controllers have lit pads or motor faders that can show what NyrexVJ is doing. Tick Send feedback to the controller under the MIDI device and choose the Feedback device, which is often the same name as the input but listed on its own. Refresh devices looks again after you plug one in.

NyrexVJ then answers each mapping with the same note or control change it listens to. A pad is lit (value 127) while its clip is playing on its layer, while its column has a clip playing, while its deck is the working deck, or while its switch (blackout, bypass, solo, effect on or off) is on, and dark (0) otherwise. A fader or knob mapped to a value follows that value inside its low and high range. Only changes are sent, never the same value twice, and at most 64 messages per frame.

While you are moving a knob yourself, NyrexVJ stops sending fader values until a third of a second after the last movement, so the controller does not fight your hand. Pads are not held back. If the device stops answering, the page shows the message, feedback stops and the program carries on. Feedback works on Windows. On Linux the feedback device is not yet available and the page says so.

> Warning: Not every controller lights the same way. Some wait for a different note value for a colour, or want a special start message. NyrexVJ sends plain note and control change messages with the values 0 and 127, and nothing has been tried with real pads yet.

## Controller profiles {#midi-profiles}

A profile saves all your mappings under a name. Type a name next to Profile name and press Save profile. The list shows your profiles, and Load replaces the current mappings with the chosen profile. Use one profile for each controller or each kind of show, and switch before you start.

Profiles are plain files in the folder `midi_profiles` in the data folder, so you can copy one to another computer or send it to a friend. A file that is too large, damaged, not a profile, or written by a newer version is refused with a message and your current mappings stay as they were. Names can use letters, numbers, spaces, dots, dashes and underscores.

A name has at most 48 characters, and other characters are left out. A name cannot start or end with a space or a dot, and the names that Windows keeps for devices (CON, PRN, AUX, NUL, COM1 to COM9 and LPT1 to LPT9) are refused. A profile file may be 256 KiB at most and hold up to 1,024 mappings.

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

Layers go from 1 to 4, effect slots from 1 to 4 and parameters from 1 to 4. The master has the same effect addresses under `/nyrex/master/fx/S/`. There are more addresses for colour, speed, scale and solo, the Settings page has the complete list. Every address is `/nyrex/` followed by a control id, so the table under [Control ids and kinds](#control/control-targets) covers all of them.

An address that does not start with `/nyrex/` or does not match a control is ignored. For a value control the first number in the message is used, and it is cut to 0 to 1. A text argument is skipped. An on / off control is on at 0.5 and above, and without a value it flips. A trigger fires on every message with a value of 0.5 or more, and without a value it fires once. Messages can come alone or in a bundle. Under OSC the page shows Listening on port and the Last message with a running count in brackets, or Nothing received yet, so you can see what your software really sends. If the port cannot be opened, for example because another program uses it, the page shows the reason.

## OSC output {#osc-out}

Tick Send OSC data under OSC output. NyrexVJ then sends to `127.0.0.1` on port 9011, 60 times a second. Address, port and rate can be changed, only IPv4 addresses and `localhost` are accepted. All messages start with `/nyrex/out/`. You get the audio levels, the spectrum in 32 bands, the clock with tempo and beat position, beat and onset events and up to 16 values of your own, each following one control, for example the opacity of a layer. Programs like Unreal Engine, TouchDesigner or Max can use this to react to the show. The full table is in docs/UNREAL.md of the project.

Updates per second sets the rate, from 10 to 120. NyrexVJ never sends more than one update per rendered frame, so a slow frame means fewer updates. Send spectrum bands switches the spectrum off. For your own values press Add parameter under Parameters to send, choose the control it follows and give it a name of letters, digits, `_` and `-`, up to 32 characters. It is sent as `/nyrex/out/param/<name>` with a value from 0 to 1. Triggers cannot be used.

| Address | When | What it carries |
| --- | --- | --- |
| `/nyrex/out/hello` | Three times after the start, then every 2 seconds | The program name, the schema number (1), the program version and the OSC input port (0 when the input is off) |
| `/nyrex/out/bye` | Once when sending stops | The schema number |
| `/nyrex/out/audio` | Every update | Bass, mid, high, level and kick, each 0 to 1 |
| `/nyrex/out/spectrum` | Every update, can be switched off | 32 bands from low to high, each 0 to 1 |
| `/nyrex/out/clock` | Every update | Tempo, whole beat number and the position inside the beat (0 to 1) |
| `/nyrex/out/beat` | Once per beat | The beat number and the beat inside a bar of four (0 to 3) |
| `/nyrex/out/onset` | Once per detected beat of the audio | A running count of detected beats |
| `/nyrex/out/param/<name>` | Every update | One of your own values, 0 to 1 |
| `/nyrex/out/pong` | As an answer to a ping | The number of the ping, unchanged |

OSC over UDP has no connection. Treat five seconds without `/nyrex/out/hello` as a lost link. If nobody listens, nothing happens and NyrexVJ shows no error. If the address is not valid or the port cannot be opened, the page shows the reason and nothing is sent.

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

## REST API {#web-api}

The web interface server also answers scripts under `/api/v1/`. Every request needs the header `Authorization: Bearer <token>`, and a request with a body needs `Content-Type: application/json`. Replies are JSON, and an error looks like `{"error":{"code":"cell_empty","message":"This cell has no clip"}}`. The token is in the file `api_token` in the data folder.

| Request | What it does |
| --- | --- |
| `GET /api/v1/status` | Program and API version, composition, tempo, active deck, blackout, master level, frame rate and output size |
| `GET /api/v1/controls` | Every control id with its kind and value, or only those that start with a prefix, as in `?prefix=layer/1` |
| `GET /api/v1/controls/{id}` | One control, for example `master/level` |
| `PUT` or `POST /api/v1/controls/{id}` | Set a control with `{"value": 0.5}` or `{"value": true}`. A trigger needs no body |
| `GET /api/v1/layers` | The layers of the show (4 at first, up to 8) with their settings, clips and effect slots. One layer is `/api/v1/layers/{n}` |
| `POST /api/v1/layers/{n}/clips/{c}/trigger` | Start the clip in that cell |
| `POST /api/v1/layers/{n}/clear` | Stop the layer |
| `PUT /api/v1/layers/{n}/clips/{c}`, `DELETE` | Put a clip into the cell with `{"clip": number}` or `{"name": "..."}`, or empty the cell |
| `PUT /api/v1/layers/{n}/effects/{s}`, `DELETE` | Put an effect into slot s with `{"effect": "name"}`, or empty the slot |
| `PUT /api/v1/layers/{n}/blend` | Set the blend mode with `{"blend": "Screen"}` |
| `POST /api/v1/columns/{c}/trigger` | Trigger a column |
| `GET /api/v1/decks` | The 16 decks with their name and whether they are used and active |
| `POST /api/v1/decks/{n}/activate` | Switch to that deck. `POST /api/v1/decks/next` and `previous` step through the used decks |
| `GET /api/v1/clips`, `/effects`, `/presets`, `/outputs` | The clip library, the effect library, the preset names and the four outputs |
| `POST /api/v1/presets/load` | Load a preset with `{"source":"factory","name":"..."}` or with `"user"` as the source |

```
TOKEN=$(cat ~/.config/NyrexVJ/api_token)
curl -H "Authorization: Bearer $TOKEN" http://127.0.0.1:9020/api/v1/status
curl -X PUT -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"value":0.4}' http://127.0.0.1:9020/api/v1/controls/master/level
```

The path in the first line is the data folder on Linux. A write goes through the same control system as an OSC message, so there is no second set of rules. The API cannot save or delete presets, change the structure of a composition, record, upload files or manage several users. The common status codes are 200 for done, 400 for a request that cannot be read or a value out of range, 401 for a missing or wrong token, 403 for a Host or Origin that is not allowed, 404 for something unknown, 409 for an empty cell or deck, 429 for too many requests and 503 when the program did not answer within a second.

## AI assistants over MCP {#mcp}

The same server answers the Model Context Protocol (MCP) at `POST /api/v1/mcp`. An AI assistant that speaks MCP can then read the state of NyrexVJ and start clips, set controls and switch decks, through the same rules as the REST API. The request needs the same token as every other API request.

| Tool | What it does |
| --- | --- |
| `get_status` | Tempo, active deck, which clip plays on each layer and the output |
| `list_clips`, `list_effects`, `list_presets` | The clip library, the effect library and the preset names |
| `list_controls`, `get_control`, `set_control` | Every control with its id and range, one control, or a new value for one control |
| `trigger_clip`, `clear_layer`, `trigger_column` | Start a clip in a cell, stop a layer, trigger a column. Layers and columns count from 1 |
| `activate_deck` | Switch to a deck |
| `load_preset` | Load a factory or user preset |
| `set_cell`, `clear_cell` | Put a clip from the library into a cell, by its number from `list_clips` or by its name, or empty a cell |
| `set_effect`, `clear_effect` | Put an effect into one of the four slots of a layer, with its default values, or empty the slot |
| `set_blend_mode` | Set the blend mode of a layer by its name |

The endpoint speaks JSON-RPC 2.0 with the methods `initialize`, `ping`, `tools/list` and `tools/call`, and answers each request with plain JSON. It does not send a stream of server events, so an assistant that only connects with server-sent events cannot use it. In the assistant, enter the address of the web interface with `/api/v1/mcp` at the end and the header `Authorization: Bearer` with the token.

```
curl -X POST -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' http://127.0.0.1:9020/api/v1/mcp
```

> Warning: An assistant with the token can start and stop clips during a show. Give it the token only when you want that, and keep the web interface on the local machine or behind the TLS proxy described below.

> Note: The endpoint is covered by automated tests of every method and tool. It was not tried with a real AI assistant before this release.

## The WebSocket stream in detail {#web-stream}

The stream runs on the same server, with the same token, the same control ids and the same path to the main thread as the REST API. It is off by default and read-only until you allow changes. A client may offer the subprotocol `nyrexvj.v1`.

- **Sign in.** Send `Authorization: Bearer <token>` with the handshake. A browser page cannot set a header on a WebSocket, so it may open the stream without one and send `{"type":"auth","token":"..."}` as the first message within 5 seconds. The token is never read from the address. A wrong token in the handshake is refused with 401. In the first message it closes the stream with 1008. Either way it counts toward the lockout.
- **Hello.** After signing in the server sends `hello` with the version of the message format, the rights (`read`, and `write` when you allowed changes) and the limits of the connection.
- **Rights.** Without Allow changes through the WebSocket a `control` message is refused with `forbidden`. The stream stays open.

| Client sends | What it does |
| --- | --- |
| `{"type":"subscribe","topics":["status","controls:layer/1/"],"rate":10}` | Follow topics. The answer is `ack` and then the whole content of each topic. `rate` is optional, 1 to 30 updates a second, default 10 |
| `{"type":"unsubscribe","topics":["status"]}` | Stop following topics |
| `{"type":"control","control":"layer/1/opacity","value":0.5}` | Set a control. A trigger needs no `value`. Needs the right to change |
| `{"type":"resync"}` | Send the whole content of every followed topic again |
| `{"type":"ping"}` | Answered by `pong` |

| Topic | Content |
| --- | --- |
| `status` | Version, composition, tempo, beats per bar, active deck, blackout, master level, frame rate, output size, audio active |
| `layers` | The layers of the show, as in the REST API |
| `decks` | The 16 decks with name, used and active |
| `outputs` | The four outputs |
| `controls` | Every control id with its value from 0 to 1 |
| `controls:<prefix>` | The same for the ids that start with the prefix, for example `controls:layer/1/` or `controls:master/` |

A client gets the whole content of a topic once, as `state`, and after that only what changed, as `delta`. The server does not keep a queue of old changes. It compares what it last sent that client with the current state, at most `rate` times a second, and sends the difference, so a slow reader gets fewer and larger messages, never old ones. Every message of a topic carries a `seq` number that counts up by one. A client that finds a gap, a delta for something it does not know or any message it cannot apply sends `resync`. Control values are rounded to four decimals.

After a lost connection a client signs in again, subscribes again and replaces its copy with the new `state`. It does not send its last commands again, because it cannot know whether the last one ran. It waits 1, 2, 4 and so on up to 30 seconds, with some random spread, before it tries again.

| What | Limit |
| --- | --- |
| Open streams | 16 for the program |
| Size of a message | 8192 bytes |
| Messages from one client | 50 a second, in a burst up to 100 |
| Topics followed | 16 |
| Updates a second | 1 to 30, 10 at the start |
| Commands waiting | 16 per connection, 64 for the server |
| Time to sign in | 5 seconds |

A client that does not read fast enough is closed with 1013, and the server pings a silent client after 20 seconds and closes it after 10 more seconds without an answer. A command that was not run within one second is cancelled with `timeout` and is never run later. The Settings page shows the address, the number of clients, the messages sent and received and how many clients were closed as too slow.

## Security of the web interface {#web-security}

- The server listens on `127.0.0.1` only. Allow other devices on the network makes it listen on all addresses and shows a warning. On Windows the port is opened exclusively, so no other program can share it.
- The token is 256 random bits from the operating system, kept in the file `api_token` in the data folder and not in `settings.json`, and it is never written to the log. It does not expire. New token replaces it and signs out every open page.
- Whoever has the token can do everything the API does, including loading a look in the middle of a show. A program that runs as you can read the token file.
- A browser page must come from the server itself. The Host header must be `localhost`, `127.x.x.x` or `[::1]` with the right port (or the IPv4 address of this computer when other devices are allowed), and an Origin from another site is refused with 403 unless you listed it under Allowed web origins. That keeps a web page in your browser from pressing buttons in your show.
- A request needs a valid token even from a listed origin. A listed site can do everything the token can do, so list only sites you control.
- One address may send 40 requests a second (a burst of 80). Five wrong tokens within a minute lock that address out for a minute. At most 32 connections and 8 per address are open, and a request body over 64 KiB is refused.
- The server runs on one extra thread at background priority and never touches the picture. It reads a snapshot that the main thread makes, and it hands commands to a queue. A stuck main thread cannot block the server, and the server cannot block the picture. A request that waits longer than one second is answered with 503.
- There is no encryption. On a shared network someone can read the token and everything that is sent.

## Remote access behind a TLS proxy {#web-remote}

To reach the web interface over `https://` and `wss://`, put a reverse proxy with TLS in front of it on the same computer, or use a VPN or an SSH tunnel. Keep Allow other devices on the network off, so that only the proxy can reach the program. The proxy must send `Host: 127.0.0.1:<port>`. It must also check the Origin of the page itself and refuse a page from another site before it rewrites the Origin, because the program cannot see the original any more. Or list the origin of the page under Allowed web origins and let the proxy pass the Origin on unchanged. The program reads no `X-Forwarded-For`, so every client looks like `127.0.0.1`. The lockout and the limit of 8 connections are shared by everybody behind the proxy, and one person who guesses wrong tokens locks everybody out for 60 seconds. Do not log the Authorization header in the proxy, and do not put the token in a link.

docs/API.md has an example for nginx and one for Caddy. Both were written from the documentation of the two programs and **never run against nginx or Caddy**. What did run is a stand-in proxy written in Python, with a certificate that a script made, in front of the real program. Check the syntax with `nginx -t` or `caddy validate` and test the Origin rule yourself. A proxy that is set up wrongly can leave the program less safe than without one.

## Collaboration {#control-collab}

Live collaboration, where several people edit one project from their own computers, has its own section: [Collaboration: working on a project together](#sync/sync-collab). For control it matters in two ways. It opens a port only while someone is hosting, and it is listed under Network access with the note that it needs a key and that its messages are signed. And it is not encrypted, like the web interface. The same advice applies: a network you trust, a VPN or an SSH tunnel, and no forwarded port on a router.

## What stays out of reports {#control-redact}

The log file, the crash report and the text under Details for bug reports in the recovery window go through one filter. It hides invitations (`nvjc1-...`), the keys that NyrexVJ holds, the token of the web interface, stream passwords, Authorization headers and values such as `password=`, `token=` or `passphrase=` in an address or a line. It writes `[hidden]` in their place.

- The filter works on text. A secret in a form it does not know, for example an invitation split over two lines, would pass.
- The copy buttons (Copy token, an invitation, the key of network sync) copy exactly the one value you asked for and are not filtered, on purpose.
- Passwords and passphrases of stream addresses are not in `settings.json`. They are in `stream_secrets.json` in the data folder, as plain text. The token of the web interface is in `api_token`, and the invitations are in `collab_users.json`. Do not share these files, and do not share a backup of the whole data folder.

## What was not tried {#control-tried}

- MIDI was tested with a simulated ALSA and with injected messages. Nobody has tried it with a real controller or interface, or MIDI on Windows. The feedback to the controller was not tried with real pads either.
- OSC was tested with test programs. It was not tried with Unreal Engine, TouchOSC or VRChat.
- The web interface and the WebSocket stream were tested with scripts, with Chrome driven by a script, and on Linux. On Windows only the unit tests ran. Nobody tried them from a second computer, a phone or a tablet, with Firefox or Safari, or through nginx or Caddy.
- There is no TLS in the program, for the web interface, the stream, collaboration and network sync alike.
- DMX input and Art-Net are described in the warning above: only test packets from the same computer were used.

# Show sync and timecode {#sync}

## One beat clock {#sync-clock}

One beat clock drives everything that follows the beat. Settings, Sync chooses its source. Automatic takes the best source that is present, in this order: Network, Pro DJ Link, Mixxx, timecode, a sync plugin, Ableton Link, MIDI clock, audio, manual. Or you fix one source. The clock corrects a phase error gradually, so a picture on the beat does not stutter.

The page shows the active source, a lock state (Free running, Searching, Acquiring, Locked or Lost), the phase error in milliseconds and a latency offset from minus 500 to plus 500 ms that you can set if the picture is a little early or late against the sound.

![The Sync page of the settings](settings-sync.webp)

## Sources and priority {#sync-sources}

Settings, Sync, Clock source offers Automatic, Manual, Audio, MIDI clock, Timecode, Pro DJ Link, Network, Ableton Link, Mixxx and Plugin sync. Automatic takes the first source of this table that is present. A source counts as present only while it keeps reporting. For every source the page shows Present or Not present.

| Priority | Source | Counts as present while | Gives |
| --- | --- | --- | --- |
| 1 | Network | the clock of the master is live | tempo, beat, jumps |
| 2 | Pro DJ Link | a beat packet arrived in the last 2 seconds | tempo, beat in the bar, phase |
| 3 | Mixxx | the heartbeat of the script arrived in the last 3 seconds and the followed deck plays | tempo, position inside the beat |
| 4 | Timecode | a timecode position arrived in the last half second | position, so phase and bar |
| 5 | Plugin sync | the chosen plugin reports a tempo as active and its data is less than 1.5 seconds old | what the plugin says it has |
| 6 | Ableton Link | at least one other program is connected | tempo, position inside the bar |
| 7 | MIDI clock | a clock tick arrived in the last second | tempo, phase after a Start |
| 8 | Audio | the audio is running and Sync BPM to audio is on, or Audio is the chosen source | tempo and a nudge towards the beat |
| 9 | Manual | always | tap tempo, the BPM field, Resync |

The beat clock takes tempos from 40 to 240 BPM, and a source that reports a tempo outside that range is not followed for its tempo. When a source is lost, Automatic falls back to the next one and comes back when the better one returns. A fixed choice stays on its source and shows Searching or Lost. The old tick Sync BPM to audio still works: with the clock source on Manual it blends the audio tempo in as before. The state on the page is one of these:

- **Free running.** Automatic or Manual, and no source is present. Only the manual clock runs.
- **Searching.** A fixed source was chosen and has never been seen.
- **Acquiring.** A source is present, but the phase error is not small yet.
- **Locked.** At least three observations in a row were within 0.06 beat of the clock.
- **Lost.** A fixed source was seen before and is gone.

The clock never jumps while a source is stable. Each observation corrects at most a quarter of the phase error, so a picture on the beat does not stutter. Only an error of more than one beat, or a source that says that the position jumped (a start, a song position, a timecode jump), moves the clock at once. Sources that know the position inside the bar (Pro DJ Link, Ableton Link, MIDI clock after a start, timecode) also set the bar start. Switch off Align to the bar start to follow only tempo and beat. Mixxx only knows the position inside the beat. Latency, from minus 500 to plus 500 ms, shifts the whole clock: positive values move the beat forward, negative values hold it back. Use it for delay in cables, a network or screens.

## Timecode {#timecode}

Timecode can come as LTC from an audio input of its own, with 24, 25, 29.97 drop frame or 30 frames a second, or as MTC over MIDI. Use a line input that only carries the timecode signal for LTC. If LTC and MTC both run, LTC is used. Timecode drives the clock position, two modulation sources (TC second and TC minute) and the cue list.

## Setting up timecode {#timecode-setup}

Timecode gives a position in seconds. The clock turns it into beats as seconds times BPM divided by 60, counted from zero. Keep the BPM fixed while a timecode runs, because a tempo change in the middle of a show would move every later position.

- **LTC.** Settings, Sync, Timecode has the box LTC input. Choose Off or an input device, and press Refresh to look again. System audio entries are not in this list. LTC has its own capture, separate from the device of the audio analysis, and it reads a mix of the channels, so a line input that carries only the timecode is the right choice. The page shows Signal detected or No signal and counts frames, resyncs and rejected frames. A sample rate of 44.1 kHz or more is recommended.
- **MTC.** MTC arrives as MIDI quarter frame messages on the MIDI device that you chose on the Control page. The page counts fixes, jumps and dropped pieces under MTC statistics.
- **Frame rates.** 24, 25, 29.97 drop frame and 30 frames a second are read. 29.97 without drop frame shows as 30 and drifts by 0.1 percent against real time. LTC at 25 frames played 4 percent slow looks like 24 and cannot be told apart. A tape that runs 1.5 percent fast or slow is followed, more is not guaranteed. LTC played backwards is not supported.
- **A device that goes away.** LTC does not reopen a device that vanishes while it runs. Set the input to Off and back to the device.
- **What it drives.** The clock position, TC second and TC minute as modulation sources, the cue list and the Show timeline.

## MIDI clock {#midi-clock}

MIDI clock, start, stop and song position are followed. The MIDI device is chosen on the Control page and the Sync page shows whether clock is received, whether the transport runs and the position.

The ticks come 24 to a quarter note. They are time stamped when they arrive and not when a frame is drawn, so the frame rate adds no jitter, and the tempo comes from the gaps between the ticks of a short window. A Start or Continue makes the position known, Stop ends it and a song position sets it. Without a Start only the tempo is used, and the page says Unknown, tempo only. It counts Ticks and Gaps. With no MIDI device chosen it says No MIDI device is selected.

## Pro DJ Link {#prodjlink}

Tick Listen for Pro DJ Link beats to follow the beat packets of DJ players that use Pro DJ Link in your local network. NyrexVJ opens a UDP listener on port 50001. It never announces itself as a player and sends nothing, so there is no play state and no master flag, only the beats. Choose which player to follow.

The packets give the tempo as the player plays it, with its pitch change, the beat in the bar and the time to the next beat. Follow player set to Automatic takes the first player that is heard and sticks to it. Player 1 to 6 follows only that one. The port is opened only while the tick is on, and it is shared, so other programs that listen on it can run at the same time. The players have to be in the same network segment, because the packets are broadcasts that routers do not pass on, and a firewall that blocks incoming UDP on port 50001 stops them. The page shows whether the listener runs, whether beats arrive, the player, the tempo, the beat in the bar, the players seen and the packet counts (packets, ignored, malformed).

## StageLinq {#stagelinq}

Tick Listen for StageLinq devices to see which Denon DJ devices are on your network. NyrexVJ opens a UDP listener on port 51337 and lists every device that announces itself: its name, its software and version, its address and service port and how long ago it was last heard. A device disappears from the list after ten seconds of silence or when it says it is going offline. The listener only receives. It never announces itself, never connects to a device and sends nothing, and it does not read beats, so it is **not a sync source**: the beat clock does not use it. Use MIDI clock or the audio analysis for the tempo of Denon equipment.

> Note: the listener was written from a public description of the announcement of one device and was tested with frames made by the tests. It has not been tried with a real Denon player or mixer. If your device does not show up, the page counts the frames that were refused as malformed or ignored; a device on another subnet or behind a router is not heard.

## Ableton Link {#ableton-link}

Ableton Link keeps tempo and beat in time between programs in the same network, for example a DJ program or a music program that has Link. It needs a build of NyrexVJ that contains the Link SDK. The official downloads do not, because the SDK is licensed under the GPL (see the end of this section). In a build without it the page offers the Link bridge instead, see [The Link bridge](#sync/link-bridge).

Tick Follow Ableton Link to join the Link session of your network. NyrexVJ then follows the tempo and the position inside the bar, and every other Link program in the network can see this PC. Link counts as a source only while at least one other program is connected, and the page shows No peers until one is. In Automatic, Link is used before MIDI clock and audio, and after Network, Pro DJ Link and timecode. Beats per bar is the length of the bar in the session; set the same number as in the other program (4 is the usual one) so that the bar start matches.

NyrexVJ sends nothing to the other programs unless you switch one of two options on. **Send my tempo to Link** shares the tempo of the beat clock once and again every time you change it, and never moves the beat of the others. It does nothing while Link is the source the clock follows, so a PC that should lead the tempo uses a fixed source (Manual, MIDI clock, audio or Pro DJ Link) and not Automatic, which follows Link as soon as another program is connected. **Share play and pause** links Play and Pause of NyrexVJ with start and stop in the session, in both directions; only programs that also have start and stop sync on take part. When two sessions meet, Link decides which tempo is kept, so your tempo may be replaced by the one of the other session.

**Half and double time.** The beat clock runs from 40 to 240 BPM, Link allows 20 to 999. Settings, Sync, Half and double time decides what happens with a session outside the clock range: Automatic follows it at double or half its tempo (30 BPM at 60, 300 at 150) and keeps the bar in step, Half time and Double time always follow at half or double the tempo (174 BPM at 87 with Half time), Off treats such a session as not present, so the clock goes to the next source. When the factor changes, the clock aligns once to the new bar. The same setting applies to sync plugins and the Link bridge. A tempo that NyrexVJ sends back is turned into the tempo of the session.

**What the page shows.** Clock says whether the clock really follows this source: Locked, Following, not locked yet, Not followed (another source, no peers, a tempo outside the range with Off, or a beat that stands still), or Tempo only when the transport of the source is stopped. Peer tempo shows the tempo of the session and, with half or double time, the tempo the clock uses. Also shown: beats per bar, the beat position, the phase error while it is the active source, the age of the data, and whether tempo and start and stop are sent. A source whose beat stands still while it keeps sending is not followed until it has moved with its tempo again for half a second.

If another program is not found, check that both PCs are in the same network, that the firewall lets UDP multicast (address 224.76.78.75, port 20808) and UDP between the PCs through, and that the Wi-Fi does not block multicast.

To build NyrexVJ with Link, clone the SDK yourself (`git clone --recurse-submodules https://github.com/Ableton/link`) and configure with `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<the folder>`. The SDK is GPL version 2 or later, so a program built this way is GPL and whoever passes it on has to follow that licence.

## The Link bridge {#link-bridge}

The official NyrexVJ downloads have no Link SDK inside, because the SDK is GPL and NyrexVJ is MIT. Instead NyrexVJ can download the Link bridge on request: a small separate program, `nyrexvj-link-bridge`, that contains the SDK and joins the Link session. It is licensed under the GNU GPL version 2 or later and has its own repository with the full source, https://github.com/MarlonXDev/nyrexvj-link-bridge. NyrexVJ reads its data through an adapter that is built into NyrexVJ, is MIT and has no Link code.

- **Install.** Settings, Sync, Ableton Link, Install Ableton Link.... A window shows the full GPL text, the version and where the file comes from. Only after you tick I accept the GNU GPL v2 or later for the Link bridge and press Accept and install does NyrexVJ download the bridge (about 220 KB) from the releases of that repository. The file is checked against a checksum that is built into NyrexVJ, so a changed or damaged file is refused. It goes into the folder `link-bridge` of the data folder.
- **Use.** After the download Use Ableton Link is on. NyrexVJ starts the bridge in the background, writes the adapter into the plugins folder, switches it on and chooses it under Plugin sync, unless another sync plugin is chosen already. The clock follows it with the clock source Automatic or Plugin sync, see [Plugin sync](#sync/plugin-sync). When NyrexVJ closes, the bridge closes too. Untick Use Ableton Link to stop it.
- **Listening only.** The bridge joins the session, which other Link programs can see, and sends nothing to it. Send my tempo to the plugin and Share play and pause on the Plugin sync block let NyrexVJ change the tempo or start and stop the session; NyrexVJ then restarts the bridge with the matching options. Both are off by default.
- **Where it listens.** The bridge listens on `127.0.0.1` port 20812 only, for one client at a time. Since bridge 1.1.0 NyrexVJ gives it a new random access token at every start, and only the adapter of this NyrexVJ, which knows the token, gets data and may change anything (Access check: On). Programs of other users and programs that only know the port are kept out; programs of your own user account are not, because they could read the token. A bridge started by hand without the token has no check. If another program uses the port, the page shows that the bridge stopped.
- **Updates.** Update the Link bridge... installs the bridge version this NyrexVJ was made for. Look for a newer Link bridge asks GitHub for the list of versions; a newer version is offered only when that list is signed with the key built into NyrexVJ, speaks the same protocol and works with this adapter. Each new version shows its license first. The version you had stays next to the new one, and NyrexVJ goes back to it when the new one stops three times in a row.
- **macOS.** Since bridge 1.1.1 there is a program for macOS (Apple silicon and Intel in one file). It was built and checked in CI, not on a real Mac.
- **Remove.** Remove the Link bridge deletes its folder and switches the adapter off. Source and license opens the source of exactly this version.
- **By hand.** The bridge can also be built from its repository and started by hand with `--port`, `--quantum`, `--tempo`, `--allow-tempo` and `--start-stop`, as its README describes.
- **One Link peer.** A NyrexVJ build with the Link SDK inside and the bridge would be two Link peers on one computer. A build with the SDK inside does not offer the download. If both run anyway, the clock follows only one of them, and neither sends tempo or play and pause.

> Note: on Linux the download from GitHub with the checksum, the start by NyrexVJ and a real Link peer of the SDK on the same computer were tried, and the clock followed its tempo. The bridge was built in the CI of its repository on Windows, where its tests passed with two real Link instances, but NyrexVJ with the bridge was not tried on a real Windows PC, with Ableton Live or another Link program, or with two computers. Check it at the venue before you rely on it.

## Mixxx {#mixxx}

Mixxx is a free DJ program. NyrexVJ can follow the tempo and the beat of a Mixxx deck, its play state, its cue and the crossfader. Mixxx has no MIDI clock output and no Ableton Link in its stable versions and gives no track name to scripts, so the data goes through a small script that runs inside Mixxx (Mixxx 2.4 or newer) and sends it over a MIDI port that only the two programs use. The two files of the script are in the folder `integrations/mixxx` of the source and in the folder Mixxx of the download packages.

To set it up, copy `NyrexVJ-Bridge.midi.xml` and `NyrexVJ-Bridge-scripts.js` to the controllers folder of the Mixxx settings directory (Windows `%LOCALAPPDATA%\Mixxx\controllers`, Linux `~/.mixxx/controllers`, macOS `~/Library/Application Support/Mixxx/controllers`). Make a virtual MIDI port: on Windows a loopback port such as the free loopMIDI, on Linux `Midi Through` or the virtual ports of `snd-virmidi`. Do not use the port of your DJ controller. In Mixxx open Preferences, Controllers, choose the virtual port, pick the mapping NyrexVJ Bridge and tick Enabled. In NyrexVJ tick Follow Mixxx in Settings, Sync, choose the same port in MIDI port (Refresh devices updates the list) and choose the deck.

Automatic follows the playing deck that is the most audible, judged by its channel fader and the crossfader, and keeps it until another deck is clearly louder. Deck 1 to 4 follows that deck whether or not it is audible. The page shows Waiting for Mixxx until the script's heartbeat arrives (once a second), Connected, no deck playing, and Following while the deck plays. When the heartbeat stops for 3 seconds the page shows Lost, trying again, Automatic uses the next source and the port is opened again. Mixxx has no bar information, so only the beat is followed and the bar start stays where it is; press Resync on the first beat of a bar to set it. Mixxx also gives no track name, no MIDI clock and no Link.

Three modulation sources, Mixxx crossfader, Mixxx playing and Mixxx cue, are in the list while Follow Mixxx is on. NyrexVJ sends nothing to Mixxx. The sound leaves Mixxx a little after the position that it reports; set Latency in Settings, Sync until the picture sits on the beat.

Since 0.111.0 a real Mixxx 2.4.0 has been run on Linux, without a sound card and with a stand-in for its MIDI library. It was driven through two decks, the rate, the crossfader and the channel volume, and a recording of that run is replayed in the tests. What was not tried with a real Mixxx: a real MIDI port between the two programs (loopMIDI, Midi Through or `snd-virmidi`), Windows, the decks 3 and 4, a deck in cue preview, an empty track, a changed number of decks and a real show. Those cases only ran against a simulation. Check that the page goes to Connected before you rely on it at a show.

## When Mixxx does not connect {#mixxx-help}

The Mixxx block of the page shows one line of advice when it can tell what is missing:

- **The port does not open.** Check that the port still exists and that no other program has it open exclusively, or choose another port.
- **The port is open, but nothing arrives.** In Mixxx open Preferences, Controllers. Check that NyrexVJ Bridge is enabled on this port and that its script loaded without an error.
- **MIDI arrives, but none from the script.** Another device probably uses this port. Choose the port that the NyrexVJ Bridge mapping sends to.
- **Wrong script version.** Install the two mapping files that come with this NyrexVJ again and reload the controller in Mixxx.
- **Lost, trying again.** The heartbeat of the script stopped. Mixxx was closed, the controller was switched off or reloaded, or the port was lost. NyrexVJ keeps trying.
- **A deck is not reported.** The script reads the number of decks only when it starts, so reload the controller in Mixxx after you change the number of decks.
- **Connected, but nothing plays.** Load a track into a deck in Mixxx, then start it.
- **A deck plays but reports no usable tempo.** The track has no beat grid. Analyze it in Mixxx first.

The closed block Mixxx diagnostics lists the messages on the port, the other MIDI messages, the time since the last message, the heartbeat and phase intervals (mean, p95 and max), the decks reported (loaded and playing) and the status history. Copy diagnostics copies all of it as text for a bug report, and the text contains the name of your MIDI port.

## Plugin sync {#plugin-sync}

A plugin of the category sync.provider can give the beat clock the tempo, the beat position and the play state of another program or device. It does nothing until you enable the plugin in Settings, Plugins (see [Plugins](#plugins)) and choose its source in Settings, Sync, Plugin sync. That block has the box Sync provider (None until a plugin offers a source), Beats per bar (1 to 16, the bar length that is passed to the plugin), the two options Send my tempo to the plugin and Share play and pause, which are off, and a status.

- **One source of the clock.** It sits between timecode and Ableton Link in Automatic, or you fix it with Clock source, Plugin sync. A plugin never sets the tempo while another source is the one that the clock follows.
- **Only what the plugin has.** A source without a beat position gives a tempo and nothing else, and the clock keeps its own phase.
- **Present only with data.** The source counts while the plugin reports at least one other participant and a tempo. Alone is shown but never takes over the clock. A plugin that goes offline, fails or does not change its data for one second shows No answer, and Automatic falls back to the next source 1.5 seconds after the last data, without a jump of the tempo.
- **Sending back.** Send my tempo to the plugin passes the tempo once and again at a change of 0.1 BPM or more, at most twice a second, and never while the plugin is the source the clock follows. Share play and pause lets the play state follow the plugin and passes your play or pause on. Both only work when the plugin says it can, and the page counts what was sent.
- **Crashes.** A plugin that runs in a process of its own is started again after a crash, at most 3 times in 60 seconds. The source shows No answer while it is down.
- **The page.** It shows the status (No answer, Offline, Connecting, No peers, Connected or Failed), Participants, Tempo, the beat in the bar, Playing, where the plugin runs (Own process or In NyrexVJ), Last call, Restarts and what was sent.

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

## Network sync in detail {#sync-network-details}

This is for people who want to know what runs on the wire. The numbers come from the protocol description and from tests on one computer.

- **Packets.** UDP datagrams of at most 1200 bytes. Each one has a 26 byte header and a 16 byte HMAC-SHA256 tag made with the key. A packet with a wrong tag gets no answer. The messages are Hello, Welcome, State, Delta, Clock, Ping, Pong, Resync, Manifest, Bye and Reject.
- **The state.** 159 values: 150 controls (master, layer, colour, effect and macro controls and blackout), the deck, and for every layer the active column and a start counter. Triggers and the tempo are not among them.
- **What is sent when.** The master sends what changed at most 30 times a second, a full state every 5 seconds and whenever a follower asks, a clock beacon every 0.1 seconds, and the names of its decks and clips every 5 seconds and when they change. Every packet has a sequence number that only grows. A follower drops duplicates and old packets and counts them. When it sees a gap it asks for a fresh state, and a check at the end of a burst catches a lost last packet.
- **Versions.** The Hello carries the protocols that the follower speaks and a hash of the list of control names. The same hash gives the full show state. A different hash with a protocol in common gives Clock only, so only the beat is followed. With no protocol in common the master refuses and says why.
- **The clock.** The follower pings once a second and keeps the last 40 round trips. It uses the third with the shortest round trip to find the offset, and it fits a drift only when the samples span at least 10 seconds and the slope is clearly not zero, at most plus or minus 200 ppm. The beat of the master is predicted from the last beacon and handed to the beat clock once per frame, so the smoothing and the lock states of the beat clock apply.
- **A lost master.** After 3 seconds without packets the follower is Lost. It tries again with a pause of 0.5 to 5 seconds between tries.
- **The key.** It comes from the secure random source of the system and lives in the file `netsync_key` in the data folder. It stays hidden on the page until you press Show, and it is not part of settings, presets, packages or the log. A master serves up to 8 followers and takes at most 400 packets a second from one address.
- **Traffic.** One follower takes about 1.1 kB a second while nothing moves and about 2.9 kB a second with three faders moving.

## How well the clocks hold {#sync-drift}

Two computers never run on exactly the same clock. The test `nvj_netsync_drift_tests` runs the real master, follower, beat clock and timecode code against simulated clocks, frame loops and networks. No second computer, no real network and no real quartz clock took part. Every row ran 600 simulated seconds. The error is how far the beat of the follower is from the beat of the master at the same moment.

| Case | Mean error | Worst error |
| --- | --- | --- |
| No drift, both at 60 frames a second | 1.0 ms | 2.9 ms |
| Follower clock 200 ppm fast | 3.4 ms | 8.2 ms |
| Follower at 30 frames a second, 80 ppm fast | 5.6 ms | 12.5 ms |
| Wireless: 2 to 40 ms delay, 5 percent lost | 3.6 ms | 8.9 ms |
| Bad network: 5 to 120 ms delay, 10 percent lost | 4.4 ms | 14.3 ms |
| One way 1 to 3 ms, the other way 10 to 14 ms | 4.8 ms | 8.8 ms |

In every row of the test the worst error stayed under 15 ms, and under 9 ms with a follower at 60 frames a second or more on a wired or wireless network. The correction matched the injected clock difference to within 16 ppm and did not swing up and down. A constant offset of 1 to 6 ms remains, because a packet carries the time of the frame in which it was sent and is read in the frame in which it arrives, and a path with different delays each way shifts the estimate by half the difference. In a simulated hour with a drift ramp, a jump of 16 beats, two tempo changes, a delay spike of 200 ms and an outage of 4 seconds, the mean error was 2.18 ms and after every event the beat was back under 5 ms within 0.13 seconds. The network timecode stops at the last position and took about 8 seconds to come back after the outage.

Two programs on one computer over the loopback network gave a follower beat within 2 to 17 ms of the master on average and 31 ms at worst, also with 25 percent of the packets lost, up to 25 ms of added delay and an outage of 6 seconds. Real computers, real clocks and a real network were not measured. How to do it, with runs of 1 and 8 hours, is in [The measurement protocol](#sync/measurements).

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

## Hot standby: the checks and the numbers {#sync-failover-numbers}

The table Readiness of this PC has eleven checks. One check that fails makes the standby Not ready and blocks the automatic takeover. The primary sees the readiness of the standby in its own window.

| Check | Fails when | Warns when |
| --- | --- | --- |
| Connection to the primary | there is no master, or it is not in sync yet | never |
| Same program version | the control lists differ (Clock only) or there is no common protocol | never |
| Clock | there is no usable offset | the round trip is over 50 ms or the jitter over 15 ms |
| Show state is current | there is no state yet, or the newest one is older than 1 second | never |
| Clips match the primary | a clip named in a cell of the master is missing here | another clip sits in a cell, or a deck is not in use here |
| Clip files on this PC | a clip file is missing on the disk of this PC | never |
| Same show as the primary | the fingerprint of the deck and clip names differs | the primary does not report one yet |
| Outputs | outputs are wanted and none is open | fewer are open than wanted, or none is wanted |
| Playing clips work | a clip that plays failed to open or to run | never |
| The primary reports no fault | never | the primary reports a fault of its own |
| Session snapshot | never | there is no session snapshot yet, or it is older than 150 seconds |

The fingerprint compares names: two files with the same name and different content pass. The output check is strict on purpose, because a PC that wants its output and has no window open is not a standby. For a hot standby you need two PCs with the same show files in the same folders, the same key, open output windows on the standby and a video path of its own to the audience: one input on a video switcher, a matrix, an NDI router or a capture device for each PC. Both PCs should use the same resolution, refresh rate and output mapping, or the picture jumps at the switch.

What it does not do:

- It never opens windows, changes monitors or touches a switcher. A signal from NyrexVJ to a switcher (tally, GPIO or a control command) is not built. A person or an operator presses the button on the switcher after the page says that the standby is the leader.
- It does not move OSC, MIDI or the web page. Point your controllers at the new leader, the page shows its address.
- It does not copy media, the timeline position, presets, settings or the state of the cue list.
- It has no third voter. When the network between the two PCs is really cut, both may think that they lead.

RTO is the time from the last packet of the old master until the leader answers a follower. It has three parts: the detection (the lost-after time plus up to one frame), the decision (none for an automatic takeover, at least 0.6 seconds by hand because of the confirmation) and the serving. RPO is how far the new leader may be behind: the age of the newest state the standby had. Both are measured here and not promised.

| What | Measured | Conditions |
| --- | --- | --- |
| Detecting the loss | 3.02 s | lost-after at 3 seconds, the minimum, simulated primary |
| Serving after the decision | 0.035 s in the self test, 0.08 to 0.13 s with two real programs | loopback network |
| Frozen primary until a leader serves | 3.2 to 3.6 s | two real programs, polled every 0.5 s, so an upper bound |
| Killed primary until a leader serves | 3.3 to 3.5 s | the same |
| Standby ready before the loss | 10.5 s | the rule says at least 10 s |

The faults that were simulated, with `NyrexVJ --failover-selftest` and a script with two programs, are a killed primary, a frozen primary, a clean close (no automatic takeover, takeover by hand works), a decoder failure on the standby (no automatic takeover), a show that differs and a primary that is silent while its process lives. Not measured: the start value of 5 seconds for the lost-after time, a network cable that is really pulled, a switch that dies, two real PCs, real projectors and 60 frames a second.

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

## Collaboration: network, TLS and limits {#collab-limits}

Collaboration listens only on this computer until you tick Allow other computers to join, and that switch is off in a new installation. At the top of the page Control in the settings, the section Network access lists every part of the program that accepts connections from other computers right now (the web interface and its stream, collaboration, network sync, OSC input and DMX input), each with its port and with what protects it. It also says that none of them is encrypted and that NyrexVJ has no TLS of its own. An open public address through Cloudflare has a line of its own, with the note that the traffic is encrypted on the way but that Cloudflare can read it.

Since version 0.121.0 the collaboration has TLS of its own. **Encrypt the connection with TLS** in Settings is on from the start. When you host, guests from other computers must use TLS, and each invitation you show carries the fingerprint of the certificate after `-tls-`, so the guest's NyrexVJ checks that it really talks to your computer. NyrexVJ makes that certificate itself, or you give your own certificate and key as PEM files. Programs on this computer may still join without TLS. The line Connection shows Encrypted with TLS on the host and Encrypted with TLSv1.3 on the guest once the connection is set up, and Not encrypted or Encryption failed otherwise. A guest whose invitation has no fingerprint can tick Use TLS even when the invitation has no fingerprint, for a host behind a TLS proxy with a certificate the guest's computer trusts. TLS needs OpenSSL 3 on the computer (on Linux it is usually there; on Windows put `libssl-3-x64.dll` and `libcrypto-3-x64.dll` next to NyrexVJ or on the PATH). Without it the session is not encrypted and the page says so. An invitation with a fingerprint does not work in versions before 0.121.0.

> Warning: Without TLS, do not forward the port of the collaboration on a router to the internet. The invitation protects who may join, but the project and every change travel as clear text, and the lockout is no defence against someone who has the time.

Without the built-in TLS, to work together over a network that you do not trust, use one of these:

- **A VPN** that both computers are in, one that you run or trust. The host uses the address that the VPN gives it, or keeps Allow other computers to join off and lets the VPN be the only door.
- **An SSH tunnel.** The host keeps Allow other computers to join off and runs an SSH server. The guest opens the tunnel with `ssh -N -L 9040:127.0.0.1:9040 you@host.example.org` and then joins the address `127.0.0.1` with port 9040. If the host chose another port, use that number on both sides of the `-L`.
- **A TLS wrapper at both ends.** The collaboration is its own protocol over TCP and not HTTP, so encryption needs a TLS program on the host computer in front of the port, which then keeps Allow other computers to join off, and a TLS client on each guest computer that the guest joins instead of the address of the host. Behind such a wrapper every guest has the address `127.0.0.1` for the host, so they share the lockout: five wrong attempts of one person lock out everybody for a minute.

- **A Cloudflare quick tunnel.** While you host, press Open the public address in the section Public address through Cloudflare. NyrexVJ starts the helper program cloudflared, which gets a temporary address like `some-words.trycloudflare.com`, so guests can join over the internet without a port on your router. A guest types that address into Address of the host under Join a session and uses their own invitation; NyrexVJ then joins through cloudflared on the guest's computer. cloudflared is not part of NyrexVJ: a button downloads it once after you agree (Windows and Linux, from github.com/cloudflare/cloudflared, checked against a fixed checksum), or you set the path of your own copy in the environment variable `NYREXVJ_CLOUDFLARED`. The traffic is encrypted on the way, but Cloudflare can read it. The address is new every time, a quick tunnel comes without a guarantee that it stays up, and all guests appear to come from the host computer, so they share the lockout. The public address closes when hosting ends.

None of the first three was tried with real programs. Only stand-ins written for the tests ran, with a certificate made on the spot. No VPN, SSH tunnel, router, firewall, stunnel or nginx took part. The Cloudflare tunnel ran only with a stand-in for cloudflared that is part of the tests, never against the real Cloudflare network. This is not legal advice and not a promise of security. Who may reach your show, and what the network of a venue allows, is for you to decide.

The limits, all counted by the host:

- **People and connections.** At most 8 invited people and 16 connections at a time. At most 4 connections from one address may be unfinished, and a connection that does not finish signing in within 5 seconds is closed.
- **Wrong sign-ins.** Five failed attempts from one address within 60 seconds lock that address for 60 seconds. The guest is told Too many wrong attempts, try again later, and even the right invitation is refused during the lockout. An unknown name and a wrong key get the same answer, so the answer does not say which names exist.
- **Per person.** At most 400 changes a second with a burst of 800, counted for the person and not for the connection, so signing in again does not give a fresh burst. At most 30 sign-ins in 60 seconds.
- **Size.** The project can be up to 1 MiB.
- **Cost.** Applying changes from others rebuilds the show for a moment, about 12 to 26 ms in the worst case on the test computer, which can cost one frame.

The invitations are stored in the file `collab_users.json` in the data folder. On Linux and macOS only its owner can read it, on Windows it has the permissions of the data folder, so keep it out of repositories and shared folders. The settings are in Output, Collaboration... and in `settings.json`: `collabPort` (1024 to 65535, 9040 at the start), `collabAllowRemote` (off), `collabAutoShare` (off) and `collabProtectLive` (on). Whether you host or join is not stored, so after a restart you are in no session.

## The Unreal link {#unreal}

Unreal Engine, TouchDesigner, Resolume or a game of your own runs next to NyrexVJ and talks to it over two channels:

- **Picture to NyrexVJ.** The other program sends its picture through Spout and NyrexVJ shows it as a clip. This is Windows only, see [Spout input](#live-sources/spout-input). Epic does not ship a Spout sender for Unreal, so you need a community plugin. In the Library filter by Spout and put Spout Input 1 to 4 into a cell. Both programs must use the same graphics card.
- **Music and control data from NyrexVJ.** Tick Send OSC data under OSC output in Settings, Control. It sends tempo, beats, audio levels, spectrum bands and up to 16 values of your own to `127.0.0.1` port 9011, 60 times a second, to addresses that start with `/nyrex/out/`. In Unreal you turn on the built-in OSC plugin, create an OSC server on that address and port and bind events to the addresses that you need. The other way round works too: send to `/nyrex/...` on port 9010, see [OSC input](#control/osc) and [OSC output](#control/osc-out).

NyrexVJ also answers a ping. A message to `/nyrex/ping` is answered with `/nyrex/out/pong` and the same number, but only while Receive OSC messages and Send OSC data are both on. That gives a round trip, and it contains up to one frame of NyrexVJ, because the answer is sent in the frame that reads the ping. It is not the delay from a beat in the music to a picture on a screen.

The folder `integrations/unreal/NyrexVJ` holds an experimental Unreal plugin with Blueprint nodes for the levels, the spectrum, the tempo, the beat and your own values, and for sending controls back. It is not built or released by NyrexVJ. You copy the folder into your project, or run `python3 scripts/package_unreal_plugin.py stage --out <folder>` in the project to get a clean copy and a zip with the licence. The same script runs the engine's `BuildPlugin` step when you have Unreal Engine installed, and keeps the log and a short record. The plugin is meant for Unreal Engine 5.0 and newer on Windows, Linux and Mac. It reports the state of the link as Stopped, Waiting, Connected, Lost, Ended or Incompatible, says when it is not available (on a dedicated server, unless you allow it, or without network support), and sends no pings to a NyrexVJ older than 0.58.0, which cannot answer them.

> Note: the plugin has never been compiled with any Unreal Engine version, so the range above is intended, not tested. Expect compile errors, especially before Unreal Engine 5.3. Spout to NyrexVJ was only run on Linux with a test pattern and compiled for Windows, and nothing was run with a real Unreal sender. Nothing is known about delay or frame timing inside a real Unreal project. The details and the Blueprint recipes are in docs/UNREAL.md.

## Hardware frame lock and genlock {#genlock}

NyrexVJ does not control a genlock, and it says so. In Settings, Output, below the frame lock, the line Genlock always reads Not active and gives the reason in words. There is no state in which it says that a genlock is on. The reasons are:

- The graphics driver was not asked, because no graphics context was available at the start.
- It cannot be detected here, because Wayland and EGL do not list the swap group extensions.
- Reading the graphics driver failed, and the text of the error is shown.
- This computer draws with a software renderer, so there is no sync hardware to use.
- The driver lists no swap group or genlock extension, which is normal for most graphics cards.
- The driver lists swap group extensions. NyrexVJ joins a swap group only when it is turned on below, and changes no driver setting.

Below that the line Driver extensions names what the driver reports, and one more line says whether the software frame lock is on. NyrexVJ cannot see a sync board or a lock. A genlock needs a professional graphics card with a sync board, cables and a setup in the driver's own control panel, and what a lock does with the outputs that NyrexVJ draws comes from that setup and not from NyrexVJ. The only lock that runs, on every computer, is the software frame lock: it draws all outputs and then swaps them one after the other. It is not a genlock, see [Frame lock and delay](#outputs/frame-lock).

With a professional graphics card and a sync board you can turn on **Join a hardware swap group**. It is off by default. Then the first open output window joins swap group 1 of the driver (on Windows and on Linux with X11, not on Wayland) and waits for the vertical blank of its screen. **Bind the group to the barrier of the sync board** also ties it to the other computers on the same sync network; turn it on on every computer that should swap together. Only this one window joins, the other outputs stay on the software frame lock. Below the switches four lines show what the driver answered:

- **Swap group:** off, not offered by this graphics driver, the driver offers no swap group, no output window is open, joined, joined with barrier, or failed. An orange line gives the reason when the driver refused something.
- **Frame pacing:** whether the software frame lock draws all outputs first and then swaps them.
- **Swap sync:** whether the driver swaps the joined window in its group, with or without barrier, and whether the frame counter of the barrier goes up. NyrexVJ reads it about once a second.
- **Genlock:** not controlled by NyrexVJ. Whether the board follows a house sync is set and shown in the driver's own tool.

If anything is refused, the software frame lock carries on and the log says why. The joined window leaves the group before it closes and joins again when it goes fullscreen or to another screen through NyrexVJ.

Two screens with different refresh rates slip against each other whatever the program does, because the outputs are not tied to the vertical blank. As a calculation and not a measurement, 60 and 59.94 Hz slip by about 3.6 pictures a minute, so a picture is repeated or lost about every 17 seconds. 60 and 75 Hz slip by 900 a minute. The table Refresh rate and swap timing in Settings, Output warns when the screens report different rates. The test pattern Sync bars shows a frame counter on every open output, so you can film the screens and compare the numbers.

> Warning: Hardware frame lock was never tried on a sync board, a professional graphics card, two computers or Windows. Joining a swap group and the barrier were never run on hardware that offers them. For several computers, the network sync follows beat and show state, but each PC still draws at its own frame time.

## The measurement protocol {#measurements}

The protocol in docs/GENLOCK.md says how a person with the hardware can measure what the screens and the network do, and how to read the result. **Nothing in it has been run.** The four checklist entries M-GENLOCK-6, M-GENLOCK-7, M-GENLOCK-8 and M-MS-6 are open. They are the way to turn the simulated numbers above into real ones.

- **One computer with several screens.** Open all outputs, switch on the test pattern Sync bars, film the screens for 5 minutes with a camera that runs at least twice as fast as the screens and note the text of the Genlock line. Cells: a consumer card with two screens at the same rate with the frame lock on and off, two screens with different rates, a professional card with a sync board with and without the driver's lock, the same machine under Windows and Linux, and a Wayland session.
- **Two computers.** Both run the same version. Set the clocks with NTP or PTP and measure the rest of the offset before each run. Start the master and the follower with `--netsync-report` and `--run-seconds`, for 10 minutes and for 1 hour, and for 8 hours with the machines left alone. Cells: wired, wireless, a follower on a 59.94 Hz screen and at 30, 120 and 144 frames a second, and the hot standby clock check.
- **Reading the result.** `scripts/genlock_evaluate.py` reads the counters from the camera pictures (`bars`) or two report files (`netsync`). For the screens it gives the share of pictures with equal counters, the usual difference in frames, the slips per minute and a verdict: in step, a constant offset of N frames, or not in step. For the computers it gives mean, 99th percentile and worst beat error, the slope in ppm and the creep per hour, and calls it steady when the slope is within 5 ppm and the creep within 1 ms an hour.
- **What counts as passed.** There is no pass for hardware frame lock, because the program does not use it. A result is written down as measured, per cell, with the numbers, the set-up and the date. A drift of the clock offset over a run is not a drift of NyrexVJ, so report both numbers.

## The cue list {#cues}

The cue list fires any control target at a time of the timecode: a clip, a column, a deck or a value. Add cue creates a cue at the current timecode, or after the last one if there is no timecode. Each cue has a time, an action and, for values, a value. Test fires it at once. Run cues turns the list on, and each cue fires once when the timecode passes its time. Cues do not fire after large jumps, so skipping through the timecode does not fire everything in between.

The cue list holds up to 512 cues and is saved in `cues.json` in the data folder. The table has the columns Time, Action and Value, and every row has Test and Delete. A cue can move any control target, see [Control targets](#modulation/control-targets): a trigger needs no value, a switch is on or off and a slider takes a value from 0 to 1. Times are written like `00:01:12:05` and use the frame rate of the timecode that was seen last, and 25 frames a second before any timecode was seen. After a jump or a gap of more than half a second, the cues in between are skipped and counted under Skipped after jumps. Cues work the same from LTC, MTC and the network timecode, and do nothing while no timecode runs. When the list is full the page says so. The Show timeline draws the same list on its ruler. There is still only one list and one runner at a time, see [The show timeline](#timeline).

> Note: Pro DJ Link, LTC and MTC were tested with generated signals and not with real players, mixers or timecode generators. Ableton Link was tested against a second Link instance inside the test program, not against other programs on other computers. The Mixxx bridge ran with a real Mixxx only without a sound card and with a stand-in for its MIDI library. The network sync and the hot standby were tested on one computer and with simulated networks. Test your chain at the venue.

# The show timeline {#timeline}

## What it is for {#timeline-what}

The show timeline is an optional window that automates sliders and switches along a time line. You fade a layer or the master level over a song without touching a slider, or you run a prepared show against a timecode. It shows the cue list of Settings, Sync on the same ruler. It is off by default.

## Turning it on {#timeline-on}

The menu Timeline has Run the timeline, a tick that turns the timeline on (the window has the same tick in its toolbar), and Show timeline window, which opens it. Until it is on, nothing is written and no cue is fired by the timeline, but you can open the window and prepare lanes. The tick is remembered, so a program that was closed with it on starts with it on.

Place the timeline docks the window at the bottom or on the right, or lets it float as a window. The place is saved with the layout, and Reset window layout takes the timeline out of the layout again. Below the line in the menu are Play the timeline (it reads Pause the timeline while it plays), Stop the timeline and Release hand moves. They stay grey until Run the timeline is on, and Release hand moves stays grey as long as no lane has been moved by hand. The same menu also opens Dashboard..., Clip sound..., Media manager..., Event automation... and DJ show automation..., described in their own chapters and further down.

## The window {#timeline-window}

From top to bottom the window has these parts:

1. **Toolbar, first row.** The tick Run the timeline, Play or Pause, Stop, the position as minutes, seconds and milliseconds, and the state: Stopped, Playing, Paused, Following the timecode, Waiting for timecode, Timecode lost, holding the position or Timecode lost, running on. Play and Stop are grey while the timeline is off, while a timecode sets the position and when the position source is Timecode only. A button Release hand moves with a number in brackets appears as soon as a lane was moved by hand.
2. **Toolbar, second row.** Undo, Redo, Add lane (grey at 32 lanes), Add cue (puts a cue at the playhead and asks what it does; grey at 512 cues), the tick Loop, Settings, Follow (the view scrolls along with the playhead) and Fit.
3. **Ruler.** Click or drag on it to move the playhead. Shift and drag marks the loop. A right click offers Set loop start here, Set loop end here, Clear the loop and Move the playhead here. Turning Loop on when no region is marked makes one of 8 seconds from the playhead.
4. **Cue lane.** One diamond per cue of the cue list. Drag a diamond to move the cue. Double click an empty place, or right click it and choose Add cue here, and a picker asks what the cue does. A right click on a diamond offers Fire this cue now and Delete cue.
5. **Lanes.** One row per automated control. On the left are a tick that mutes the lane, the name of the control, a status and an X that removes the lane. The status is Following, Muted, Moved by hand (with a Release button), Waiting or Not available, and Value or On / off while the timeline is off. On the right is the curve with one handle per keyframe.
6. **Edit strip and counters.** The time, value and shape of the selected keyframe, or the time and action of the selected cue, with a button to delete it. Under it a scroll bar for the time. The counters Jumps, Cues skipped, Cues fired, Loop passes, Source changes, Timecode lost, Hand moves and Writes are hidden until Show counters is ticked in the Settings popup of the window.

## Mouse and keys {#timeline-keys}

| What you do | What happens |
| --- | --- |
| Double click on a lane | Adds a keyframe at that time and value. It is Linear. |
| Drag a keyframe | Moves it in time and value, and times round to milliseconds. Shift keeps the value, Ctrl keeps the time. |
| Right click a keyframe | Linear, Smooth, Hold or Delete keyframe |
| Right click on a lane | Add keyframe here, or Add keyframe at the playhead, which takes the value the control has now and only works while the timeline is on |
| Ctrl and mouse wheel | Zooms around the pointer |
| Shift and mouse wheel, or drag with the middle button | Scrolls the time |
| Mouse wheel | Scrolls the lanes up and down |
| Delete or Backspace | Deletes the selected keyframe or cue |
| Space | Play or pause |
| Home | Stop and go to the start |
| Ctrl+Z | Undo |
| Ctrl+Y or Ctrl+Shift+Z | Redo |

The keys work while the timeline window has the focus and no text field is being edited. Space and Home also need Run the timeline to be on. Elsewhere Space is still Tap tempo, and Ctrl+Z and Ctrl+Y still undo the composition. Undo, Redo, Play or pause, Stop and the two Delete keys can be changed in Settings, Shortcuts, and the hint at the bottom of the window names the play key that is set now. Ctrl+Shift+Z always redoes and cannot be changed.

## Lanes and keyframes {#timeline-lanes}

Add a lane for any slider or switch with Add lane. Double click a lane to add a keyframe, drag it to move it in time and value, and right click it to choose Hold, Linear or Smooth. A square handle is a hold, a circle is smooth and a diamond is linear. Shift while dragging keeps the value and Ctrl keeps the time. The tick on a lane mutes it and the X removes it.

Clips, columns and decks are triggers and belong on the cue lane, not on a lane with a curve. The controls of shader clips cannot be automated yet.

![The show timeline with three lanes, keyframes and cues](timeline.webp)

## What a lane can do {#timeline-lane-rules}

A lane has one control as its target: any control of the Control page that has a value, such as a layer opacity, the master level, an effect setting, a macro, a colour control or a switch like blackout. The list is the one in [Control targets](#modulation/control-targets). These rules apply:

- **One lane per control.** The picker says This control already has a lane, and a second lane is refused.
- **Triggers are cues, not lanes.** Clips, columns, decks and presets have no value to follow, so they go on the cue lane.
- **The tempo cannot be a lane**, because the beat clock and its sources own it.
- **Switches** flip at the keyframe, whatever its shape, and count as on from one half up.
- **Shapes.** Hold keeps the value until the next keyframe, Linear goes straight and Smooth eases in and out. The shape belongs to the keyframe where it starts and applies up to the next one.
- **Limits.** 32 lanes, 2048 keyframes per lane, 16,384 keyframes in all, and times from 0 to 86,400 seconds (24 hours).

A lane writes through the same path as OSC, MIDI, the cue list and the web page, so it has no private way to a slider and it can move whatever those can move. A lane whose control does not exist in this program, for example from a file of a newer version, is kept and shows Not available. Nothing is written for it.

## Position, loop and hand moves {#timeline-position}

The position follows a timecode when there is one, and otherwise runs on the Play, Pause and Stop buttons of the window. Click or drag on the ruler to move the playhead, and Shift and drag on the ruler marks a loop. If you move a controlled slider by hand, the timeline lets go of it until the next keyframe segment or until you release it. Release hand moves gives all controls back to the timeline.

Ctrl and the mouse wheel zoom around the pointer, Shift and the wheel scroll. Fit zooms so that every keyframe and cue is visible. Undo and Redo work for the timeline while it has the focus.

## Where the position comes from {#timeline-time}

The position comes from one place at a time, never from two. With a timecode (LTC or MTC, see [Timecode](#sync/timecode)), the position is the timecode time and Play and Stop are ignored. Without one, the timeline has its own transport: Play, Pause, Stop and moving the playhead. It runs on the time of the beat clock and stands still while the program is paused, so there is no second clock. The Settings popup of the window has Position source:

- **Automatic** (the start setting) follows a timecode when there is one and uses its own transport when there is none.
- **Timecode only** waits for a timecode and shows Waiting for timecode until one comes.
- **Own transport only** ignores a timecode.

When the timecode is lost, When the timecode is lost decides what happens. Hold the position (the start setting) keeps the position where it was and waits. Keep running on its own transport carries on from there. When a timecode comes back, the position jumps to it.

A change of more than half a second between two frames, forward or backward, is a jump: a seek, a loop wrap or a timecode jump. The cues between the old and the new position are not fired and are counted under Cues skipped, so moving around does not fire a burst of cues. Lanes do not skip. They take the value of the new position at once.

The loop region must be at least 0.05 seconds long, and the fields Loop start (s) and Loop end (s) in the Settings popup set it by number. It repeats only on the timeline's own transport, never on a timecode, and cues inside it fire on every pass. A cue exactly at the position where Play starts fires once. After a Stop or a seek the cues at the start position are armed again.

## Cues on the timeline {#timeline-cues}

The cue lane draws and edits the normal cue list of Settings, Sync, see [The cue list](#sync/cues). There is no second list and no second engine. While a timecode runs, the cue runner of the sync system fires the cues, as before. While the timeline's own transport runs, the timeline fires them. It is never both for the same moment. Cues fire only while Run cues is ticked in Settings, Sync, and the window says so when it is not. A PC that follows another PC in the network sync pauses the timeline and its cues.

## Hand moves and who wins {#timeline-hand-moves}

If you move a controlled slider yourself while the timeline plays, with the mouse, MIDI, OSC or the web page, the timeline notices when the value it reads back is more than 0.004 away from the value it wrote. It lets go of that lane, which then shows Moved by hand. The drop-down How long a hand move wins in the Settings popup has two choices:

- **Until the next keyframe segment** (the start setting): the lane takes over again when the playhead enters another segment, or after a seek.
- **Until I release it:** the lane stays yours until you press Release on the lane, or Release hand moves in the toolbar or the menu.

When several things write the same control in one frame, what you move by hand wins. After that the writes come in this order, and the later one wins: the timeline, then the event rules, then the DJ show. A rule skips a control while an unmuted lane holds it, and that stays true after Stop for as long as the timeline is on. The rules and the DJ show also leave a control alone that you moved by hand, until you give it back (the DJ show also takes it back when the next song starts). Your hand move is never recorded as a keyframe.

## Undo and redo {#timeline-undo}

Edits of lanes, keyframes and cues are one history of 64 steps, 8 MiB at most, with its own Undo and Redo buttons. Two things to know:

- A timeline undo restores the cue list as it was at that step. Cue edits made in the table in Settings, Sync are not steps of this history, but a timeline undo can step back over them.
- A value that a lane writes into a layer or an effect is not a step of the undo history of the composition. For effect settings, Undo also leaves a value alone that a lane has moved since.

## Saving {#timeline-save}

Lanes and the loop are saved in `timeline.json` in the data folder, separate from presets and from `cues.json`. Settings of the window, such as what happens when the timecode is lost, are in its Settings popup and in `settings.json` as `timelineEnabled`, `timelineSource`, `timelineLost` and `timelineOverride`. Details, limits and what was not tested are in docs/TIMELINE.md of the project.

Saving waits half a second after the last change, writes `timeline.json.tmp` and renames it, so a crash leaves the old file whole. The program also saves when it closes. A file that cannot be read, or one with a version above 1 from a newer program, is copied to `timeline.json.damaged`, the log says so and the timeline starts empty. The reader is strict: at most 4 MiB, 32 lanes, 2048 and 16,384 keyframes, times from 0 to 86,400 seconds, values clamped to 0 to 1, and a second lane for the same control and entries of the wrong type are skipped. Presets do not carry the timeline, so loading a look does not change lanes. A show package can carry it when you tick Pack the timeline, and importing replaces yours only with Also replace my timeline, after the next start. See [Show packages](#presets/show-packages).

## Limits, cost and what was not tried {#timeline-limits}

With the timeline off, the cost is one check of a flag per frame. The largest timeline (32 lanes of 512 keyframes, 64 cues, playing) took 5.6 to 6.2 microseconds per frame on the build machine with a stand-in for the program. The real reads and writes through the control system were not timed separately.

Not built, and waiting for the maintainer to decide: controls for the timeline itself (play, pause, stop and seek from OSC, MIDI or the web page), named timeline files and export of a single timeline, recording hand moves into lanes, keyframes in beats instead of seconds, and automating the controls of a shader clip, which have no control id yet. The four controls of an ISF filter can be automated.

Not tried: a real graphics card (every run used the software renderer), Windows at run time, real LTC or MTC sources, a DAW, a timecode generator, VRChat or a projector, and a show of hours with the timeline running. The window was driven with scripted input on a software renderer (play, pause and stop, adding and dragging keyframes, undo and redo, deleting, moving a cue, the pickers, the right click menus, zoom and marking the loop), but it was not used by hand on a real screen. The Settings popup, the Release buttons, the counters, the scroll bar and panning were not driven at all. The keys were checked by reading the code and by table tests, and not by pressing them, with another keyboard layout or on Windows.

## Show notes {#show-notes}

Timeline, Show notes... opens a text window for the composition. Write down the running order, the names of the DJs, cues for the light desk or anything you must not forget. The notes are saved with the composition and come back when you load it, so they travel with a show package.

The window counts the characters, and Clear empties it. A note can be up to 64 KiB long, which is far more than a few pages of text.

## Clip clock {#clip-clock}

Timeline, Clip clock... opens a large clock for one layer, readable from a distance during a show. It shows the name of the clip, the time it has played in big numbers and a bar for the whole length. Under it the window shows the length of the clip and the time of day.

- The list at the top picks the layer: Selected layer follows the layer you selected in the strip, or pick Layer 1 to 4 to keep one.
- Remaining shows the time that is left instead, with a minus. In the last 10 seconds the numbers turn red.
- A clip without a fixed length, such as a shader or a camera, shows the time since it started.
- The clock follows the in and out points and the speed of the clip, also when it plays backwards.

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

# More control for big shows {#show-tools}

This chapter collects the tools of version 0.126.0 that help with bigger shows: tracks on the timeline, track titles for the DJ show, more precise mixing, more ways to start clips and more ways to control them.

## Tracks and blocks on the timeline {#tracks}

Next to the lanes the Show timeline has tracks, like a small video editor. Add track in the toolbar makes a Clip track, an Effect track, a Column track or a Sound track (see [The timeline](#new-133/new-133-timeline) for the Library, the Inspector and the keys). A double click on an empty place of a track, or a right click there, opens a list to pick from; the block appears at that time.

- A **clip block** plays a clip of the Library on the layer of its track while the playhead is inside it, without putting it into a cell. The clip uses a free column outside the shown grid and leaves again at the end of the block. That way a countdown or an intro can open the show without taking a cell.
- An **effect block** puts an effect into a free slot of a layer or of the master (Layer 0 is the master) for as long as it lasts. Fade in and Fade out let it come and go softly.
- A **column block** starts a column of the deck at its start.

Drag a block to move it and its left or right edge to make it shorter or longer. It snaps to the ruler, to the playhead and to the edges of other blocks; hold Alt to move it freely. Blocks on one track never overlap. The right-click menu of a block sets its name and colour (ten colours or any colour), Split at the playhead, Duplicate after it and Delete block; Delete removes the selected block too. The eye of a track switches it off, the lock keeps its blocks in place, and a click on the name of a track renames it, changes its layer or deletes it. Clips and effects that a block put in are not saved with the show and do not end up in the undo history. Tracks are saved in the timeline file.

## Starting songs by track title {#dj-titles}

A song of the DJ show can start when the title of the playing track contains a text: type a part of the title under the triggers of the song and click Add title trigger. Upper and lower case do not matter. The title comes from two places, shown under Track titles in the DJ show window:

- a text file: many now-playing tools for DJ software write the current track into a file; NyrexVJ reads its first line once per second;
- OSC: a message to `/nyrexvj/dj/title` with a text argument.

NyrexVJ does not read titles from Denon devices over StageLinq, because that could not be tried with a real device.

## Composition with 16 bit per channel {#deep-compose}

Settings, Colour, 16 bit per channel composition blends layers, groups, the A/B buses, the decks and the fades in 16 bit float pictures instead of 8 bit. Soft fades and dark gradients then show fewer steps. The finished picture for the outputs stays 8 bit. These pictures need twice the graphics memory. Linear light (see [Layers in linear light](#color/color-linear)) is separate and can be on at the same time.

## Where a clip plays and clips that keep playing {#clip-target}

Plays on in the Trigger window decides where a clip plays: Own layer plays it where it is, Selected layer and First free layer put a copy into an empty cell of that layer for as long as it plays, which works well with Piano. When that layer has no empty cell, the clip plays on its own layer. Keep playing on deck change lets a clip go on at the same spot on the same layer of the new deck when the deck changes.

## Cue points {#cue-points}

A video clip has eight cue points under its play head. An empty one is set with a click at the current spot; a set one jumps there, its right-click menu moves or removes it. MIDI, OSC and DMX reach them as Layer, Cue point 1 to 8, and as Selected layer, Cue point 1 to 8.

## Clips that follow timecode {#clip-timecode}

Follow timecode in the play head of a clip lets the clip jump to the spot that matches the timecode and play on from there. Timecode 1 is the timecode of the Sync window (LTC, MTC or network), Timecode 2 a second LTC input that only drives these clips. Starts at timecode sets where the clip begins, Now takes the timecode that runs at that moment, and Delay in frames makes up for a projector or LED processor.

## The column autopilot {#column-pilot}

The Trigger window has a Column autopilot that starts the columns one after another on all layers, like a column trigger. Change after sets the time in beats or bars, or until a clip of the column has played once (Longest, Shortest, Top or Bottom clip). The order is forwards, backwards, random or random with each column once; Start again after the last column loops. Each layer group can run its own autopilot that only plays its layers.

## Monitors {#monitors}

Windows, Monitors opens up to four small preview windows. Each shows the composition, the selected clip, side A or B, the crossfader mix, one layer or one layer group.

## MIDI modes and feedback colours {#midi-modes}

Each MIDI mapping has a mode: Automatic (knobs set the value, keys press), Toggle, Hold, Set value, Endless knob for relative encoders, and Step through, where every press starts the next of several targets. Use velocity scales the value by how hard you hit. The feedback colours for the lights of the controller (empty, loaded, playing) can be set per mapping. All devices lets one mapping listen to every MIDI input.

## Keys on controls {#keys}

Settings, Control, Keys on controls puts a key of the computer keyboard on any control. Press, Toggle and Hold work like on a MIDI controller; Mouse X and Mouse Y move the control with the mouse while the key is held.

## Animations on any control {#animations}

Windows, Animations animates any control: opacity, speed, colour, transform, switches, the crossfader and more. An animation works like the animation of an effect value (see [Effects](#effects)): a source, a range, a curve and a play mode. Phase lock keeps it on the beat grid. It writes the control every frame, like a hand on the knob.

## Knobs for groups and clips {#knob-scopes}

A knob can belong to the project, a deck, a layer, the master, a layer group or a clip. Group and clip knobs also show at the top of that group or clip.

## Copying effect chains {#copy-chains}

Copy effects above an effect rack copies all effects of that chain with values, names, colours and animations. Paste effects replaces the effects of another layer, group or the master with them, Add effects puts them into the free slots.

## The Text effect and ten more effects {#more-effects}

The effect Text writes a text over the picture. A | starts a new line; size, position and colour are the four values. Ten more effects came with it: Audio Bloom, Beat Drops, Eclipse Ring, Snake Slices, Frame Slices, Melt, Spike Sphere, Bit Crush, Meltdown and Block Blur. There are 114 effects now.

## Outputs: snapping, keys and corners {#output-tools}

The output editor snaps points to a grid and to other slices, can select several mask points with a box and move them with the arrow keys or remove them with Delete, shows the corners as numbers and can take the corners from the input area or the input area from the corners. Black background makes a slice cover what lies under it, also where its picture is transparent; Is key hides the slice and uses its picture as a mask for the slices under it.

## DMX: colour channels, ranges and ArtPoll {#dmx-more}

Fixture personalities know Cyan, Magenta, Yellow, Amber and Luminance channels and a gamma for the colour channels. DMX input has an own range per mapping. NyrexVJ answers ArtPoll, so lighting desks find it on the network.

## NDI cameras {#ptz}

An NDI source that offers camera control shows Camera control (PTZ) in the Live window: pan, tilt, zoom, focus with Auto focus, and presets you save with a right click.

## Recording only the sound {#sound-only}

Record only the sound in the Recording window writes the sound that goes to the recorder into a WAV file, without a picture. The sound source is chosen under Audio.

## Defaults and small helpers {#defaults}

Settings, General, Defaults sets the loop mode and the start mode that every clip gets in an empty cell and the blend mode of every new layer. The same page sets how much the tempo nudge buttons change the tempo. Layers can have names (a # becomes the layer number), colours and can be folded. Ten built-in colour looks (LUTs named NyrexVJ and a name, such as NyrexVJ Warm) are in the LUT list from the first start.

## Thumbnails, REST and your own web page {#web-more}

The REST API gives the thumbnail of a clip at `GET /api/v1/clips/{n}/thumbnail` and imports files with `POST /api/v1/clips/import`; MCP has the tool import_files. A folder `web` in the data folder with an `index.html` is served under `/custom/` by the web interface, for your own control page.

## Limits {#show-tools-limits}

- None of this was tried on Windows, on a graphics card or with real hardware: NDI cameras, a second LTC input, a lighting desk that sends ArtPoll, MIDI controller lights and the 16 bit composition on a GPU are untested.
- Clip blocks and effect blocks need a free column or a free effect slot; when there is none, the block does nothing.
- A block clip has no fade; only effect blocks fade.

# Stage: DMX, VRSL and VRChat {#stage}

## What it does {#stage-what}

Settings, Stage turns any control into lighting data. Three parts work independently of each other. Art-Net sends DMX channels over the network, for example to HNode, QLC+ or a lighting console. The DMX strip draws the same channels as a row of grey blocks into the output video, the way VRSL reads DMX inside a video stream. VRChat parameters send values to your avatar over OSC.

![The Stage page of the settings](settings-stage.webp)

## A first test {#stage-first}

Nothing here is switched on at the start. This is the shortest way to see a channel arrive:

1. Open Settings, Stage and tick Send Art-Net. The Address starts as 127.0.0.1, which stays on this computer. Type the address of your node, or of the PC that runs QLC+, instead. Leave Port at 6454, Net at 0, First universe at 0 and Packets per second at 30.
2. Press Add channel. The new row is called Channel 1, sits on universe U1 and channel 1 and has the source Fixed. Pick Level, Kick or a macro as its source.
3. Look under the Art-Net settings. A green line says Sending to and the address, with a packet counter that grows. A red line is an error, for example an address that is not valid.
4. Set the receiver to the matching Art-Net universe, which is 0 with the start values (see Art-Net in detail), and watch channel 1.
5. Pick the test pattern Chase to see one channel run through universe 1, and Off to go back.

## Channels {#channels}

Each channel row has a name, a universe from 1 to 4, a channel from 1 to 512 and a source. The source is Fixed, with a value you set, or any modulation source: Bass, Mid, High, Level, Kick, an LFO, a macro, Beat or Bar. Two numbers set the value at source 0 and at source 1, and Invert reverses it. 16 bit uses the chosen channel and the next one. You can set up to 128 channels. A macro moves a light exactly like it moves an effect.

The list of sources is Fixed, Bass, Mid, High, Level, Kick, LFO 1 to 4, Macro 1 to 8, Beat and Bar. A row works out its value like this:

- **Source.** The source gives a number from 0 to 1. For Fixed it is the value you set. Invert turns it around first.
- **Range.** The two numbers set what the row sends at source 0 and at source 1. Values of 0.2 and 0.8 keep a light between 20 and 80 percent. The result from 0 to 1 becomes 0 to 255.
- **16 bit.** The value is spread over 65,535 steps. The chosen channel gets the high byte and the next channel gets the low byte, so leave that one free. 16 bit is switched off again on channel 512.
- **Other channels.** A channel without a row sends 0. A new row takes the channel after the last row (two further after a 16 bit row) and is named Channel and its number. A name can be 48 characters long.

At the right of every row a small grey text shows the block of the strip that the channel lands in, as column / row for the layout you chose, or a dash when there is none.

## Art-Net {#artnet}

Send Art-Net turns the output on. Set the Address of the node, the Port, the Net and the First universe. Universe 1 of NyrexVJ is sent as the first Art-Net universe and the next ones follow. Packets per second sets the rate. NyrexVJ only sends and does not answer polls from other devices.

## Art-Net in detail {#artnet-details}

These are the numbers behind the settings above.

- **Universe numbers.** The Art-Net universe is Net times 256 plus First universe plus the universe of the row minus 1. With the start values, universe 1 of NyrexVJ goes out as Art-Net universe 0, universe 2 as 1 and so on. Net goes from 0 to 127 and First universe from 0 to 251.
- **What is sent.** One ArtDmx packet of 512 channels per universe, with a running sequence number, and only for the universes that have a channel row. While a test pattern runs, all four universes are sent. Packets per second go from 1 to 44 and start at 30.
- **Address and port.** An IPv4 address or localhost, 127.0.0.1 at the start, and a port from 1 to 65535, 6454 at the start. Unicast to one node is the safe choice. A broadcast address such as 2.255.255.255 also works. For any address except 127.0.0.1 and localhost the page warns that the data goes to another address and that you should only use addresses in a network you trust.
- **Polls.** A node or program that lists controllers only after a poll reply will not list NyrexVJ, because it does not answer ArtPoll. Most receivers take ArtDmx sent to their address anyway, but this was not tried with HNode. The toolkit below can send one ArtPoll of its own, which is not the same as answering.
- **Limits.** Four universes of 512 channels and 128 channel rows. For more universes use [LED pixel mapping](#stage/pixelmap), which can use up to 64.

Sending goes one way only. To move NyrexVJ from a lighting desk or QLC+, see [DMX input](#control/dmx-in).

## sACN and ArtSync {#sacn}

Besides Art-Net, NyrexVJ can send the same DMX channels as sACN (E1.31), which many lighting consoles, nodes and LED controllers use. The settings are in Settings, Stage, under sACN output (E1.31), below the Art-Net settings.

- **Send sACN** switches it on. It uses the packet rate of Art-Net and sends all four universes.
- **Multicast**, on at first, sends each universe to its own group address `239.255.x.y`, as the standard asks, so every receiver on the network that listens for that universe gets it. Switch it off to send everything to one Address, an IPv4 address or `localhost`.
- **First universe** is the sACN universe that universe 1 of NyrexVJ goes to. The next ones follow, so with 10 the four universes go out as 10 to 13.
- **Priority** goes from 0 to 200, 100 is normal. When two sources send the same universe, the receiver takes the one with the higher priority.
- The line under the settings says where it sends and counts the packets, or says sACN is off.

sACN uses UDP port 5568. Art-Net and sACN can run at the same time.

**ArtSync.** Send ArtSync after each frame, in the Art-Net settings, sends an ArtSync packet after the universes of each frame. Receivers that understand ArtSync wait for it and then show all universes at the same moment, so a fixture that spans two universes does not tear. Receivers that do not know ArtSync ignore it.

> Note: The packets are checked byte for byte against the standards by automated tests. sACN and ArtSync were not tried with real lighting hardware before this release.

## The strip in the video {#strip}

Draw the strip into the video puts a strip of 120 by 13 blocks at the top or bottom edge of the output picture. Every block shows one channel as grey, from black for 0 to white for 255. Use Channel layout to choose how the channels are arranged. At 1920 x 1080 every block has exactly 16 x 16 pixels. The strip covers the picture below it, so keep that edge free in your visuals.

## Strip layouts and size {#strip-layouts}

Channel layout has two choices, and Position puts the strip on the Top edge or the Bottom edge:

- **Universes back to back (512 cells).** The cell of a channel is (universe - 1) x 512 + channel - 1. The strip has 1,560 cells, so universe 4 has room for only 24 channels.
- **40 columns per universe (520 cells).** Every universe gets 40 columns of 13 blocks: universe 1 is columns 1 to 40, universe 2 columns 41 to 80 and universe 3 columns 81 to 120, and universe 4 does not fit. A fixture with 13 channels (39 per universe) never crosses a universe border here. This layout is an assumption and is not confirmed.
- **Order of the cells.** In both layouts cells run down a column first. Cell 0 is column 1 row 1, cell 1 is column 1 row 2 and cell 13 is column 2 row 1.
- **Size.** The strip is as wide as the output picture and 13 over 120 of that width high, so 1920 x 208 pixels at 1920 x 1080. The page shows the size and warns when the output width is not a multiple of 120, because then the blocks are not whole pixels.
- **Value.** A block holds the DMX value divided by 255 as grey. No gamma is applied. Spout, NDI, the preview and every output window carry the strip.

A stream that is compressed hard shifts grey values a little, so keep the bitrate high. To use only the strip in OBS, crop the Spout capture, for example the bottom 872 pixels of a 1920 x 1080 picture when the strip is at the top. An RGB mode and a vertical strip are not built.

## VRChat parameters {#vrchat}

Send to VRChat sends values to VRChat over OSC. Add a parameter, type its name as it is in the avatar and choose the source. Updates per second sets the rate.

## VRChat in detail {#vrchat-details}

- **Where it goes.** VRChat listens for OSC on port 9000 of the PC it runs on. The Address and Port of the page start as 127.0.0.1 and 9000, which is right when NyrexVJ runs on the same PC. In VRChat, turn OSC on in the action menu under Options, OSC, Enabled.
- **Types.** Every row sends `/avatar/parameters/` and its name. Float sends 0 to 1. Int sends 0 to 255, the value times 255 rounded. Bool sends true from 0.5 up.
- **Names.** Letters, digits, `_`, `-` and `.`, at most 64 characters, no duplicates. A name that is not valid shows Invalid name in red. A new row is called Nyrex1, Nyrex2 and so on and starts with the source Level. There can be 32 parameters.
- **When it is sent.** A value goes out when it changes (a float by at least 0.002) and all values go out once a second as a refresh. Updates per second go from 1 to 60 and start at 30.
- **What VRChat does.** VRChat decides which parameters of an avatar may be driven and how they are synced, and it ignores a name that the avatar does not have. The Overview tab of the toolkit shows the value each parameter would send.

## Test patterns {#stage-test}

The test patterns override the channels with a signal on Art-Net and on the strip until you choose Off. Use them to check the cabling and the world before you build a show.

The choices in Settings, Stage are Off, All 255, Ramp and Chase. Ramp goes from 0 to 255 over the 512 channels of every universe. Chase lights one channel after the other in universe 1, 24 channels per second, so one round takes about 21 seconds. While a pattern runs, the page says that the channels below are ignored. A pattern is not saved and is off at every start.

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

**Output.** The Art-Net address (an IPv4 address or localhost, 127.0.0.1 at the start, and a broadcast address also works) and the Port (6454 at the start) belong to the mapper alone, not to Settings, Stage. Frames per second go from 1 to 44.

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

## Limits and what is not built {#stage-limits}

What the stage part does not do:

- **sACN.** Only Art-Net is sent. sACN (E1.31) does not exist in NyrexVJ.
- **Replies.** There are no ArtPoll replies. The DMX input reads ArtDmx only.
- **Channel rows.** Not more than 4 universes. For more, use the LED pixel mapping.
- **Lights with other jobs.** Pan, tilt and gobo channels, and a library of moving lights, are not built. Every pixel of the mapping gets its channels from the picture.
- **VRSL.** An RGB mode, a vertical strip and BinaryStageFlight are not built. The RGB and vertical layouts wait until the order of the blocks is checked against a real VRSL world.
- **Other.** A gamma option, OSCQuery, finding nodes by broadcast and a switch that hides the toolkit are not built.

Nothing on this page was tried with a real Art-Net node, HNode, QLC+, a lighting desk, an LED controller or panel, a real VRSL world, VRChat itself, the strip after video compression, or a long run next to VRChat. It was tested with programs on the same computer that stand in for them, with packets over the loopback address and with software graphics. The open manual test for this is M-VST-1 in the hardware list of the project.

# Plugins {#plugins}

## What a plugin is {#plugin-what}

A plugin is a library with a small C interface that adds modulation sources and image sources from your own code. A modulation source is a number from 0 to 1 about 60 times a second. It appears as Plugin 1 to Plugin 8 next to the audio bands, so you can use it anywhere that accepts a band. An image source delivers a picture of 1280 x 720 about 30 times a second, and it shows up as the clips Plugin Source 1 to Plugin Source 4.

> Warning: A plugin is native code and runs with the same rights as NyrexVJ. There is no sandbox. Enable only plugins from sources you trust.

Two more kinds exist. A sync source reports the tempo, the beat position and the play state of another program or device, and it can feed the beat clock. A video effect changes the picture of an effect slot and shows up in the effect list as `plugin:<plugin id>/<source id>`. The sections below say how each kind works.

## API versions and categories {#plugin-versions}

The interface is a C header with a version number. This build has API 1.3. Every 1.x version is stable: a plugin built for 1.0, 1.1 or 1.2 loads and behaves as before. A plugin that needs a higher minor version than the program has is listed as Not compatible, and none of its code runs. A different major version is refused the same way.

| Version | What it added |
| --- | --- |
| 1.0 | Modulation sources and image sources, up to 8 sources per plugin and 4 sliders per source. |
| 1.1 | Capabilities (`requires` in the manifest and `has_capability`), `get_limits` and `set_error`. |
| 1.2 | Sync sources, categories, typed parameters, and up to 32 sources with up to 16 parameters each. |
| 1.3 | Video effects. |

A category says what a plugin is for. It is optional in `plugin.json` and needs API 1.2. Without one, the plugin gets its category from its sources, and a plugin that mixes kinds shows every category that fits. The page shows it in the line Category.

| Category | What it is for | Runs in this version |
| --- | --- | --- |
| Control input (`control.input`) | A controller value, such as a sensor or a fader. These are the modulation sources. | Yes |
| Video source (`source.video`) | Image sources. | Yes |
| Sync provider (`sync.provider`) | Sync sources for the beat clock. | Yes |
| Video effect (`effect.video`) | Video effects. The manifest must say API 1.3. | Yes |
| Audio source, Control output, Audio effect, Background service | Names kept free for later (`source.audio`, `control.output`, `effect.audio`, `service.background`). | No. A plugin that declares one is listed as Not compatible. |

## Enabling plugins {#plugin-enable}

Plugins are off until you tick them. Settings, Plugins lists the plugin folders found in the plugins folder of the data folder. A folder needs a `plugin.json` file. Tick Enable for a plugin, then pick its source for Plugin 1 to Plugin 8 or for one of the four image slots. A sync source is picked in Settings, Sync, see [Sync](#sync). Sources have parameters, see [Parameters](#plugins/plugin-parameters). The start option `--no-plugins` switches all plugins off for one run. A plugin can also arrive in a community package, which copies it here and leaves it off, see [Community packages](#presets/community-packages).

## Install and remove {#plugin-install}

A plugin is a folder with a `plugin.json` and a library file. There is no installer.

1. Open Settings, Plugins and press Open plugins folder. It is the folder `plugins` in the data folder.
2. Put the plugin folder into it, so that you have `plugins/<folder>/plugin.json` with the library next to it (`.dll` on Windows, `.so` on Linux).
3. Press Rescan. The plugin appears in the list with its state.
4. Tick Enable. NyrexVJ opens the library only now.
5. Pick one of its sources for a slot, in Modulation sources or Image sources on the same page, or in Settings, Sync for a sync source.

At most 16 plugin folders are read. Before any code runs, NyrexVJ checks the manifest: the format, the id, the API version, the capabilities it asks for and the library name for your system. A folder with a damaged manifest is listed with the reason and nothing else happens.

To remove a plugin, untick Enable, close NyrexVJ and delete the plugin folder. A library is never unloaded during a run, so a plugin that was loaded stays in memory until you quit. A plugin that came in a community package is removed together with its package, and it must be switched off first. A project that uses a plugin effect keeps the slot when the plugin is gone. The effect passes the picture through, and the effect list shows it as broken with the reason.

## The Plugins page {#plugin-manager}

Settings, Plugins is the plugin manager. The warning about native code stays at the top. Under Installed plugins every plugin has a block with these parts:

- The name and the version. A tooltip shows the folder and the API version the plugin asks for.
- The lines Category, Needs and Uses. Needs is what the manifest asks for. Uses is what the sources of a loaded plugin rely on. NyrexVJ reads it from what the plugin declared, it does not trace the calls the plugin makes.
- Enable and the state next to it. A plugin in Safe mode or Not compatible cannot be ticked.
- Run in its own process, see [Running a plugin in its own process](#plugins/plugin-process).
- For a failed plugin, the kind and the reason, for example [Time budget exceeded] frame took 140 ms, the limit is 100 ms.
- For a loaded plugin, the Mode (Own process or In NyrexVJ) and every source with its kind (Modulation source, Image source, Sync source or Video effect) and its parameters.

| State | Meaning |
| --- | --- |
| Not enabled | Found and switched off. None of its code has run. |
| Loading | The library is being opened on a separate thread. |
| Loaded | The library is open and its sources can be used. |
| Failed | The plugin broke a rule. It stays off until you restart NyrexVJ. The reason is shown. |
| Not compatible | The manifest or the API version does not fit. None of its code has run. |
| Safe mode | The plugin was running when NyrexVJ crashed. Press Enable again after you have dealt with the cause. |

Below the list the sections Modulation sources and Image sources hold the slots. Next to a slot you see how the source runs: Idle when nothing reads it, the slowest call in milliseconds, Slowed down when the plugin uses more than 80 % of its thread, or Failed with the reason. A source only runs while something uses it. A modulation source that nobody has read for 3 seconds is stopped and starts again at the next read. An image source runs while its clip is on a layer.

## Parameters {#plugin-parameters}

A plugin written for API 1.0 or 1.1 has up to four parameters per source. They are sliders from 0 to 1 with the default 0.5. A plugin for 1.2 describes up to 16 typed parameters per source, and the page draws the right control for each one.

| Type | Value | Control |
| --- | --- | --- |
| Number | A number inside a range, with a unit when the plugin gives one | Slider |
| Whole number | A whole number inside a range | Slider with whole steps |
| Switch | On or off | Check box |
| List | One of up to 8 options | Drop-down list |
| Text | Text of at most 63 characters | Text field |

- Reset to defaults sets every parameter of the source back.
- The values are saved in `plugins/config.json` and come back after a restart. A value that no longer fits, because a plugin update changed the range or a list got shorter, is replaced by the default. A parameter that the plugin no longer has is dropped.
- NyrexVJ sends all values to a new instance before its first call, and afterwards only the ones that changed. A value is never sent from the render thread. A value that the plugin refuses fails the source and names the parameter.
- The sliders of an older plugin keep working as before.

## Sync sources {#plugin-sync}

A sync source connects NyrexVJ to something with its own clock, such as another program or a device. The plugin does the talking and only reports the tempo, the beat position, the play state and how many take part. NyrexVJ keeps the clock. The beat clock decides with the same priority, smoothing, fallback and bar alignment as for every other source. You choose the source in Settings, Sync, Plugin sync, see [Sync](#sync).

- In the Automatic order the plugin comes after Timecode and before Ableton Link. A fixed choice in Settings, Sync, Source always wins.
- The plugin drives the clock only while at least one other participant is there and it reports a tempo. A session with nobody else is shown and never takes the clock over. When the data does not change for 1 second the source shows No answer, and Automatic falls back to the next source 1.5 seconds after the last data.
- When the plugin goes offline, fails, is switched off or is removed, the clock keeps its last tempo and the internal sources take over. The tempo does not jump.
- Send my tempo to the plugin and Share play and pause are off by default. They pass the tempo and the play state of NyrexVJ on, and only when the plugin says it can take them.
- A plugin written before API 1.2 has no sync source. Choosing one of its sources for the clock is refused, and the message names the kind of the source.

An adapter for Ableton Link through a separate bridge program exists and is installed from Settings, Sync, see [The Link bridge](#sync/link-bridge) and docs/LINK_BRIDGE.md. Do not run it together with the built-in Link source: both stop sending while both are on.

> Note: Sync plugins never talked to a real peer. They were run on Linux against simulated sessions, test programs on the same computer and the Link SDK as the only peer. Nobody tried them with Ableton Live, another computer, a DJ program or Windows. The example sync plugin is a simulation.

## Video effects {#plugin-effects}

A video effect takes the picture of its effect slot on the processor, changes it and gives it back. It works like any other effect: opacity, blend mode, bypass, reaction to audio and automation. Under a loaded plugin the page shows the effect name. The buttons Add to the selected layer and Add to master put it into an effect slot.

- The result is late. The picture is read back from the graphics card, the plugin works on it on its own thread, and the result is uploaded when it is ready. Under the effect the page shows Plugin time and the line Delay on screen, measured while the effect runs.
- When the plugin is slower than the frame rate, pictures are dropped and the effect repeats its last result. Until the first result is there, and whenever the plugin is stopped or failed, the effect passes the picture through.
- Pictures up to 1920 x 1080 are processed. A larger picture passes through unchanged.
- The first four parameters of the type number, whole number or switch are the four sliders of the effect slot. Automation and modulation reach only those four. All other parameters are set on the Plugins page.
- The offline render does not run plugin effects. The picture passes through, because a render has to give the same pictures every time.
- A call that takes longer than 100 ms fails the plugin for the session.

Since NyrexVJ 0.121.0 a plugin of API 1.4 can also hand NyrexVJ shader passes for its effect. NyrexVJ draws them itself on the graphics card, so the effect is not late. The page then says Runs on the graphics card with the time of the passes, or Can run on the graphics card before the effect is used. The effect goes back to the processor when a pass does not compile or when the passes take longer than 6 ms three frames in a row, and the page says why. A plugin in its own process always runs on the processor. The example is plugins/example-gpu-effect (Colour Split).

> Note: Video effects never ran on a graphics card, neither on the processor path nor with shader passes. The measured delay of two frames and the 25 ms of the example passes come from a software renderer on Linux. How late the effect is on a real card and what it costs there is not known. Read the line Delay on screen before a show, and use a built-in effect or an [ISF](#shaders/isf) effect where the timing has to be exact.

## Safety {#plugin-safety}

Plugin code never runs on the render thread. Every call has a time budget. A plugin that is too slow, hangs or fails is switched off for the session without stopping the picture, and the list shows why. A plugin that was running when the program crashed is put into safe mode and stays off until you enable it again. Plugin bands are not available in the stage output.

These are the time budgets. A call that takes longer fails the plugin for the session. A call that never returns is abandoned: its thread stays behind and the plugin is switched off.

| Call | Time allowed |
| --- | --- |
| Modulation value, sync update, setting a parameter | 20 ms |
| A picture of an image source or of a video effect | 100 ms |
| Creating and destroying an instance | 500 ms |
| Loading the library | 1 s |

Every failure has a kind and a text, and the page shows both. A plugin can add its own reason to the text.

| Kind | Meaning |
| --- | --- |
| Load error | The library or the entry function could not be loaded, or the table the plugin filled in is wrong. |
| Not compatible | The manifest says the plugin does not fit this program. None of its code has run. |
| Call failed | A function returned an error code, or an instance could not be created. |
| Exception | A C++ exception left a plugin function. |
| Time budget exceeded | A call took longer than allowed or never returned. |
| Invalid result | The result is not valid, for example a changed image description. A modulation value outside 0 to 1 is cut to that range and is not an error. |
| Memory guard | The program found a write behind a table or the image buffer. The plugin is switched off at once, because the memory behind it may be damaged. |
| Limit reached | One of the limits below. |
| Process stopped | The plugin process ended and could not be started again, see below. |

The crash report names the plugin that was running (a line `plugin: <id>`). At the next start that plugin is listed in `plugins/disabled.json` and stays off. Safe mode does not make the crash harmless, the program still ends. It only makes sure that a plugin that crashes does not crash the program at every start.

## Limits {#plugin-limits}

These limits protect the picture and the thread count. In the program itself nothing limits the memory, the processor use of the plugin's own threads or anything else a plugin can do with the rights of the program. A plugin in its own process has a memory limit. On Windows and Linux a request for more memory than the limit fails inside the plugin. On macOS the limit counts the memory the plugin really uses, and the plugin process is ended when it goes over it.

| Limit | Value | What happens |
| --- | --- | --- |
| Plugin folders read | 16 | The rest is not read. |
| Sources per plugin | 8, or 32 with API 1.2 and typed parameters | The plugin fails. |
| Parameters per source | 4, or 16 with API 1.2 and typed parameters | The plugin fails. |
| Instances | 12 per plugin, 24 in total | The next instance is refused. The plugin and the other slots go on. |
| Share of one thread | 80 % | The source waits between calls and the page shows Slowed down. It does not fail. |
| Log lines | 20 a second per plugin, 400 characters each | The rest is dropped. |
| Calls that never returned | 16 in a session | No plugin is loaded any more. Restart NyrexVJ. |

## Running a plugin in its own process {#plugin-process}

Settings, Plugins has a box Run in its own process for every plugin. It is off by default. When it is on, the plugin runs in a second NyrexVJ process that is started for it. If the plugin crashes, hangs or asks for too much memory, only that process is stopped and NyrexVJ goes on. A process that ended by itself is started again up to 3 times within a minute, and then the plugin is switched off for the session with the reason *Process stopped*. A plugin in its own process is not put into safe mode, because the program did not crash.

This protects the show from the mistakes of a plugin. It is **not a sandbox**: the plugin has the same rights as NyrexVJ and can still read files, use the network and start programs. Running in its own process costs a little time for every call. If the system can not start the process, the plugin is not loaded and the list says so.

The details:

- The extra process is NyrexVJ itself, started with `--plugin-worker`. You see it in your task list. It ends when NyrexVJ ends, also after a crash.
- A call that does not answer within its time plus 250 ms is not abandoned. NyrexVJ stops the plugin process, and nothing stays behind. Such calls do not count towards the 16 calls that never returned.
- After a crash the process starts again after 0.25 s, 1 s and 2 s. The state inside the plugin is lost every time. The fourth stop within 60 seconds fails the plugin for the session.
- A call that returns an error, takes longer than allowed or breaks the picture rules is not restarted. It fails the plugin as it would in the program.
- The process has a memory limit of 2 GiB. A plugin that asks for more gets no memory, and it cannot take the memory of the computer. This is the only limit of resources.
- Loading may take up to 3 seconds, because a process has to start. In the program the limit is 1 second. The library of such a plugin is never loaded into NyrexVJ itself.
- The plugin has its own memory, files and global variables. The audio values, the beat and the slider values it reads are the ones that came with the last call.

It costs time. Measured on Linux with the example plugin: a modulation call takes about 0.19 ms instead of a few microseconds, and an image source about 1 ms more per frame. Windows was not measured.

## Writing a plugin {#plugin-write}

The C header, an example plugin and the full reference are in docs/PLUGINS.md of the project. The interface is stable for every 1.x version. A plugin does not need to be changed to run in its own process.

A plugin is one library with one exported function, `nyrexvj_plugin_entry`. NyrexVJ calls it once after loading, and the plugin fills in a table: its id, its name, the lowest API version it needs, up to 8 sources (32 with API 1.2) and the functions it offers. The header is plugins/include/nyrexvj_plugin.h.

1. Write `plugin.json`: the format `nyrexvj-plugin`, a unique id, a name, a version, the API version, the capabilities the plugin cannot work without and the library file for each system (`linux-x64`, `windows-x64`). The file may be 16 KiB at most.
2. Write the entry function. Describe every source with its kind (modulation, image, sync or video effect) and its parameters.
3. Fill in the function of each kind. A modulation source writes one number from 0 to 1. An image source writes a picture of 1280 x 720 as RGBA with straight alpha, first row on top. A sync source writes the tempo and the status. A video effect turns an input picture into an output picture.
4. Build a shared library. The example is plain C99 with no dependency.
5. Copy the folder into the plugins folder, then check it with `--plugin-selftest`, once with and once without `--plugin-isolated`.

The program gives a plugin a few functions: a log line, the audio values bass, mid, high, level and kick, the beat clock, the slider values, and `has_capability` and `get_limits` to ask what this NyrexVJ offers. A plugin that cannot work without a capability lists it under `requires` in the manifest, and an unknown name makes it Not compatible. Calls run on threads of their own, so a plugin must not keep global state without a lock, must not block for ever and must not start threads that outlive `destroy`.

## Example plugins {#plugin-examples}

The project has working plugins in C. A normal build makes them under `build/plugins/`.

- plugins/example/example_plugin.c: the source Pulse (modulation, with the parameters Rate and Kick mix) and the source Plasma (image, with Speed, Color shift and Zoom).
- plugins/example-sync/example_sync_plugin.c: a simulated session with the typed parameters Session tempo, Other participants and Connected. It has no connection to any real program and exists to show the interface and to run the tests.
- plugins/example-effect/example_effect_plugin.c: the video effect Tone with the parameters Gain, Invert and Flip upside down (the three sliders) and Channels (a list, set on the page).
- plugins/link-bridge-adapter/link_bridge_adapter.c: the adapter for the Link bridge program.

```
cmake -S . -B build
cmake --build build --target nyrexvj_example_plugin
```

The result is the folder `build/plugins/nyrexvj-example` with `plugin.json` and the library. Copy it into the plugins folder.

## Official plugins {#official-plugins}

Official plugins made by the NyrexVJ project are collected in their own repository, [NyrexVJ-Plugins on GitHub](https://github.com/MarlonXDev/NyrexVJ-Plugins). There are three so far:

- **Beat Patterns** adds five modulation sources that follow the beat: a pulse on every beat or bar, an offbeat pulse, a gate pattern, a build that rises over several bars and a random value that changes on the beat.
- **Countdown** is an image source with large glowing digits on a transparent background. It counts down to a time of day, runs as a timer or shows the clock, and blinks when the time is up.
- **VHS** is a video effect with colour bleed, tracking errors and scan lines. It runs on the graphics card and has a slower fallback without one.

In Settings, Plugins, the block Official plugins installs them. Nothing is loaded until you press Show the official plugins. The list then comes from the latest release of the repository and shows each plugin with its version and a short description. Install downloads the file for this system, checks its size and SHA-256 checksum against the list and puts it into the plugins folder. A newly installed plugin is switched off; switch it on below like any other plugin. When a newer version is in the list, the button reads Update to and the version. Switch the plugin off first, then update it. If the list cannot be loaded, the block says so and the rest of the program keeps working.

You can also download a zip from the release page of the repository and unpack it into the plugins folder, see [Install and remove](#plugins/plugin-install). The downloads exist for Windows and Linux (64 bit).

The plugins in that repository may be used free of charge with NyrexVJ, at private and at paid shows. Changing them, passing them on or publishing them somewhere else needs the written permission of MarlonXDev; link to the repository instead. The licence file of the repository has the exact terms. This is different from NyrexVJ itself, which is under the MIT licence.

## Files and start options {#plugin-files}

- `plugins/<folder>/plugin.json` is the manifest of a plugin.
- `plugins/config.json` holds which plugins are enabled, which of them run in their own process, which source sits in which slot, the parameter values and the sync choice.
- `plugins/disabled.json` lists the plugins in safe mode.
- `--no-plugins` switches all plugins off for one run, and the page says so.
- `--plugin-selftest FOLDER` loads the plugin in FOLDER, runs the checks and exits with 1 on an error. With `--plugin-isolated` the plugin runs in its own process. See [Command line](#cli).

## What is not checked and not tried {#plugin-tried}

- NyrexVJ does not stop a plugin from doing something harmful, only from blocking or damaging the picture by mistake. A plugin that writes into memory that is not its own can still crash the program. The program checks the image buffer, not the rest of the memory.
- Plugins were tried on Linux with the example plugins and with test plugins that break every rule on purpose. The plugin tests also pass on Windows in the automatic build (loading a `.dll`, the crash handler, the hang test). Nobody has used a plugin by hand on Windows.
- The own process was tried on Linux with test plugins that crash, hang, ask for too much memory and break the protocol. On Windows it is built the same way and runs the same automatic tests. Nobody has measured it or used it by hand there.
- No plugin from outside has used the interface so far, only the examples and the test plugins.
- Sync plugins and video effects have the open limits described in the notes above: no real peer, no graphics card.

# Settings reference {#settings}

## Opening Settings {#settings-open}

Open Settings with the menu Settings or with `Ctrl+,`. The window has a list of pages on the left.

There is no Apply or Save button. A change works at once and NyrexVJ writes it to `settings.json` right away, see [Files and the data folder](#files). Only two options wait for the next start, and the tables below say which. The window opens at most 880 by 580 pixels, shrinks on a small screen, and `Esc` closes it when no text field is active. With `--settings IDX` you can open it on a page from the command line, counting the pages from 0 in the order of the table, see [The command line](#cli/cli-windows).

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
| Problem report | System details, errors of the log, a report file for GitHub |

![The General page of the settings](settings-general.webp)

Every table below has the same columns: the name as the page shows it, what it does, and its default with the range or the choices. Settings that have their own window, such as the clip window or the Audio input window, are not repeated here. They link to the chapter that explains them.

## General {#settings-general}

Language, start-up behaviour and decks.

| Option | What it does | Default and range |
| --- | --- | --- |
| Language | The language of the interface. English, German, Spanish, French, Italian, Portuguese, Dutch, Japanese, Polish, Russian, Turkish, Swedish, Czech, Danish, Korean, Chinese, and every file in the languages folder | English. Changes at once |
| Open languages folder | Opens the folder for your own `.json` language files | Button |
| Export translation template | Writes `template.json` into the languages folder, to copy, give a code and a name and translate | Button |
| Reload languages | Reads the language files again, after you added or changed one | Button |
| Restore last session on start | Opens the decks and layers exactly as you left them | On |
| Open the output window on start | Opens the output window when NyrexVJ starts. It does not apply when you start with `--no-update-check` or `--frames` | Off |

The translations other than English and German are machine assisted and not reviewed by native speakers, and Japanese, Korean, Chinese, Russian, Polish, Czech and Turkish need a system font with their letters. How to write your own language is in [Languages](#languages). The page ends with a note that you can set up to 16 decks, see [Decks](#decks).

## Appearance {#settings-appearance}

The theme colour changes the accent of the whole interface, and nothing else. There are eleven themes: Arena (the default, a dark teal), Studio, Orange, Blue, Red, Green, Purple, Pink, Cyan, Gold, Mono. All of them have the look of Resolume Arena: neutral greys, flat corners and the sans-serif font of the system. A setup that used Studio before 0.60.0 is moved to Arena once. High contrast keeps its own bright outlines. The same page holds high contrast, keyboard navigation, the reset of the window layout and the workspaces; see [Interface, workspaces and accessibility](#interface). The interface size and the display scale are on the same page, see [Interface size and display scale](#interface/interface-size).

| Option | What it does | Default and range |
| --- | --- | --- |
| Theme | The accent colour of the interface, with a preview of the widgets | Arena. Eleven themes |
| Remember the window position | Opens the main window where you left it | Off |
| High contrast | Bright outlines and stronger colours for readability | Standard |
| Keyboard navigation | Move through the interface with the keyboard, see [Keyboard navigation](#interface/keyboard-nav) | Off |
| Show status bar | Shows or hides the bar at the bottom | On |
| Reset window layout | Puts all panels back to their default places | Button |
| Workspaces | Save the layout under a name, load it, export it as a `.nyxlayout` file, import one by its path, delete one (it asks Really delete?) and open the export folder | |

## Audio {#settings-audio}

Audio source, level and beat detection. The same controls are in the Audio window, and [Audio input and analysis](#audio) explains what they do. The page starts with the source and its meter.

| Option | What it does | Default and range |
| --- | --- | --- |
| Audio source | Where the sound comes from: Off, Demo signal, System audio (what your PC plays) or an input such as a microphone or a line-in. Refresh devices looks for devices again | Choose one |
| Gain | Raises or lowers the level that the analysis sees | 1.0. 0.1 to 8.0 |
| Smoothing | Makes the bands calmer | 0.5. 0 to 1 |
| Beat sensitivity | Decides how easily a beat is found | 0.5. 0 to 1 |
| Sync BPM to audio | Sets the BPM of the show to the detected tempo | Off |
| Beat tracking | Classic or Improved | Classic |
| Audio latency | Moves the beat against the sound. Only with Improved | 0 ms. -250 to 250 ms |
| Channel | Analyse Mix, Left or Right | Mix |
| Bass and mid split | The frequency where Bass ends and Mid begins | 150 Hz. 60 to 400 Hz |
| Mid and high split | The frequency where Mid ends and High begins | 2000 Hz. 800 to 6000 Hz |
| More inputs and mix | Up to four inputs and a mix of all of them. Each extra input has a gain (0.1 to 8), In mix, and Drives the show. Recorder source picks the input that goes into recordings and is locked while a recording runs | |
| Connect lost devices again | Connects an input again when it comes back | On |

## Output {#settings-output}

Output windows, resolution and Spout. The first part is the output control that also sits in the Output panel. It is explained in [Outputs, projectors and streams](#outputs). The second part is the picture quality and the ways to send the picture to other programs.

| Option | What it does | Default and range |
| --- | --- | --- |
| Output windows | Open all and Close all, Fullscreen or Windowed. In an output window `F11` switches fullscreen on the screen where the window is and `Esc` leaves it | |
| One tab per output | Up to four outputs. Each has Use this output, Open or Close, Test pattern, the display it opens on, Delay in frames, an NDI name and the slices, mapping and blending of the output | |
| Frame lock | Show the same frame on all outputs, Sync bars to film the swap timing, and a genlock line. The genlock line always says Not active and why, because NyrexVJ has no genlock | On |
| Several projectors | Columns, Rows and Overlap (0 to 40 percent), and Arrange outputs puts the outputs in a grid | |
| Venues | Save and load the whole output setup under a name | |
| Resolution | The picture size of the show: 960 x 540, 1280 x 720, 1920 x 1080, 2560 x 1440 or 3840 x 2160. It is saved with the show, so a preset can set it | 1920 x 1080 |
| Sync to display refresh (VSync) | Waits for the display. Turn it off to render as fast as possible | On |
| Frame rate limit | 30, 60, 90, 120, 144 or Unlimited | 60 |
| Spout (OBS) | Windows only. Send to OBS via Spout, Sender name and the OBS Spout plugin button | Off, name NyrexVJ |
| NDI | Send via NDI, NDI name. If the NDI runtime is missing the page says so and offers Download NDI Tools and Search again | Off, name NyrexVJ |
| Network output (SRT, RTSP) | Address, Profile (Low latency, Balanced or Smooth), Codec (h264, h264-gpu or hevc-gpu, as far as your computer has them), Size (640 x 360, 854 x 480, 1280 x 720 or 1920 x 1080), Frame rate (24, 25, 30, 50 or 60), Quality (0 to 100) and Start network output and Stop network output | Balanced, h264, 1280 x 720, 30, quality 60 |
| Video connections | One line each for Network, NDI and SDI (Blackmagic DeckLink) with their state; with an FFmpeg that has DeckLink support, the SDI device, mode, Start and the counters | |

The network output sends the picture only, without sound. NyrexVJ does not run an RTSP server of its own, so the address is one that a receiver offers, and the page warns when your choice opens a port on this computer. See [Network output: SRT and RTSP](#live-sources/network-output), [Outputs, projectors and streams](#outputs) and docs/KNOWN_ISSUES.md for what is open.

## Recording {#settings-recording}

Record the final picture to a video file. [Recording the output](#recording) has the details.

| Option | What it does | Default and range |
| --- | --- | --- |
| Format | H.264 MP4, H.264 MP4 (GPU), HEVC MP4 (GPU), ProRes 422 HQ MOV, ProRes 4444 MOV, HAP MOV, HAP Alpha MOV, HAP Q MOV, Motion JPEG MOV, FFV1 MKV, VP9 MKV. Only the formats that work on this computer with its FFmpeg are listed | H.264 MP4 |
| Size | Same as output, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 or Custom up to 7680 | Same as output |
| Frame rate | 24, 25, 30, 48, 50, 60, 90 or 120 | 60 |
| Quality | For the formats that use it | 70. 0 to 100 |
| Record sound | Adds the audio input to the file. The demo signal is not recorded | On |
| Keep the file readable after a crash | Writes in pieces, for the formats that allow it | On |
| Folder | Where recordings go. Open folder, Default and Free space help | `Recordings` in the data folder |
| Start recording and Stop recording | `Ctrl+Shift+R` does the same. Cancel and delete throws the file away | Buttons |

## Control {#settings-control}

Play NyrexVJ with OSC and MIDI, and open it to other devices. The top of the page, Network access, lists every part that accepts connections from other computers. None of these connections is encrypted, so use them in a network you trust, see [Control](#control).

| Option | What it does | Default and range |
| --- | --- | --- |
| Receive OSC messages | Listen for OSC. The addresses start with `/nyrex/`, and a click on one copies it | Off |
| Port (OSC) | The UDP port to listen on | 9010. 1 to 65535 |
| Accept messages from other computers | Without it only this computer can send | Off |
| Web interface | Switches the web interface and its REST API and WebSocket on | Off |
| Port (web) | The port of the web interface | 9020. 1024 to 65535 |
| Allow other devices on the network | Without it only this computer reaches the web interface | Off |
| Allow changes through the WebSocket and Allowed web origins | What the WebSocket may do and which web pages may connect | |
| Token | Show or Hide, Copy token, Open web interface and New token | Made for you |
| OSC output | Sends values out. Address and Port, Updates per second, Send spectrum bands and the parameters to send, each as `/nyrex/out/param/<name>` | Off, 127.0.0.1, port 9011, 60 per second (10 to 120), bands on |
| MIDI | Device and Refresh devices. Send feedback to the controller and the Feedback device light buttons on the controller. Feedback only works on Windows | Feedback off |
| Controller profiles | Save and load a set of mappings as a profile | |
| Mappings | The list of MIDI and OSC mappings with learn, Invert and Remove, and Add mapping | |
| DMX input | Receive DMX over Art-Net, Port, Accept packets from other computers, Add DMX mapping, Add by number and 16 bit. Up to 16 universes can be learned, with numbers 0 to 32767 | Off, port 6454 |

## Stage {#settings-stage}

DMX for stage lights, the VRSL strip and VRChat. [Stage, DMX and VRChat](#stage) explains how to use it. Nothing is sent while the switches are off, and none of this has been tried with real lights or a real VRSL world.

| Option | What it does | Default and range |
| --- | --- | --- |
| Send Art-Net | Sends the pixel mapping and the channels as Art-Net | Off |
| Address, Port, Net, First universe | Where to send and from which universe | 127.0.0.1, port 6454, net 0, universe 0 |
| Packets per second | The send rate | 30. 1 to 44 |
| Draw the strip into the video | Draws the DMX strip of VRSL into the picture. It is 120 x 13 blocks, so the output width should be a multiple of 120 | Off |
| Position | Top edge or Bottom edge | Top edge |
| Channel layout | Universes back to back (512 cells) or 40 columns per universe (520 cells) | Back to back |
| Open the VRChat stage toolkit | Opens the toolkit window | Button |
| Test patterns | Off, All 255, Ramp or Chase | Off |
| Channels | The lanes (up to 128 over 4 universes of 512 channels), each with a source and optionally 16 bit | |
| Send to VRChat | Sends avatar parameters as OSC. Address, Port, Updates per second, and a list of up to 32 parameters, each a Float, Bool or Int. A name that VRChat would not accept shows Invalid name | Off, 127.0.0.1, port 9000, 30 per second (1 to 60) |

## Sync {#settings-sync}

Beat clock, timecode, DJ players and cues. [Sync, tempo and DJ gear](#sync) explains each source. None of the DJ gear sources was tried with real devices.

| Option | What it does | Default and range |
| --- | --- | --- |
| Clock source | Where the beat comes from: Automatic, Manual, Audio, MIDI clock, Timecode, Pro DJ Link, Network, Ableton Link, Mixxx or Plugin sync | Manual |
| Latency | Moves the beat against the source | 0 ms. -500 to 500 ms |
| Align to the bar start | Waits for the start of the bar when the clock changes | On |
| Timecode | The LTC input device, and MTC. When both run, LTC wins | |
| Listen for Pro DJ Link beats | Listens on UDP port 50001. Follow player takes Automatic or Player 1 to 6 | Off |
| Listen for StageLinq devices | Listens for Denon devices | Off |
| Follow Ableton Link | Beats per bar (1 to 16), Send my tempo to Link and Share play and pause. The official builds leave Link out and offer Install Ableton Link... and Use Ableton Link for the Link bridge | Off, 4 beats |
| Follow Mixxx | The device, the Deck (Automatic or 1 to 4) and Copy diagnostics | Off |
| Network sync | Role (Off, Master or Follower), a name, the address of the master, Port (1024 to 65535), Allow other PCs in the network, what to follow (the controls, decks and clips, beat, tempo and timecode) and the key | Off, port 9030 |
| Cue list | Run cues switches the cue list on or off | On |

Hot standby and collaboration have their own windows. See [Network sync](#sync/sync-network), [Hot standby](#sync/sync-failover) and [Working together](#sync/sync-collab).

## Updates {#settings-updates}

Update channel and automatic updates. Details are in [Updates](#install/updates-intro).

| Option | What it does | Default and range |
| --- | --- | --- |
| Channel | Latest build (every commit) or Stable releases | Latest build |
| Check for updates on start | Looks for a new version when NyrexVJ starts | On |
| Download updates automatically | Needs the check. The new version is prepared in the background, and you decide when to restart | On |
| Check now, Download and install, Restart now, Open download page | The buttons for the status that is shown, with the release notes | |
| Versions | The list of all versions with the buttons Load version list, Go back to version, Switch to version and Install the newest build, see [Updates](#install/updates-intro) | Nothing is loaded before you press Load version list |

An update card also appears at the top right when one is available, downloading or installed, and Later puts it away.

## Shortcuts {#settings-shortcuts}

Keyboard shortcuts for live use. The page lists every action by area. Click a field, press the new key, and `Esc` cancels. Clear removes a key, Default restores one, Reset all shortcuts restores all, and Presets switches between sets of shortcuts. A list of Fixed shortcuts shows the keys that cannot be changed. All keys are in [Keyboard shortcuts and mouse](#shortcuts), and the way to change them is in [Your own shortcuts](#interface/own-shortcuts).

## Performance {#settings-performance}

Frame time, budget and memory. This page is long, and [Performance](#performance) explains each group and what it costs. The groups, in the order of the page:

| Group | What it holds | Default and range |
| --- | --- | --- |
| Frame rate | Frame rate limit and VSync, as on the Output page | 60, VSync on |
| Video playback | Video decoder (Automatic, Prefer hardware or Force software), Graphics card for decoding, Convert video colours on the graphics card, Prepare the next clip of every layer, Upload HAP videos compressed, Test hardware decoding, and the Videos monitor | Automatic, the other four on |
| Colour | Colour stage with LUT (experimental), LUT strength, Tone map HDR videos to SDR, Reference white (80 to 400 nits), Video peak (400 to 4000 nits), Take peak and primaries from the video file, Tone mapping (Soft shoulder or Filmic), Linear light composition (experimental), Values above white (Clip, Soft shoulder or Filmic) and White point (1.5 to 16 times white) | LUT off, HDR tone mapping off for an old settings file and on for a new installation, 203 nits, 1000 nits, linear light off, Clip, 4.0 |
| Optical flow | Off, Interpolate frames, Motion blur or Show motion vectors, Quality (Fast, Balanced or Fine), Graphics memory limit (32 to 2048 MB), Shutter (0 to 100 percent) and the scene cut rule | Off, 256 MB, 50 |
| Person detection | Off, Background difference or AI model, with a one time download that needs your consent, and Picture source, Quality, Analysis rate, Sensitivity, Softness and Stability (0 to 100) | Off, 50 each |
| Depth for effects | Off or on, with a one time download of the depth model that needs your consent, and Depth pictures per second (1 to 30), see [Depth effects](#effects/depth-effects) | Off, 5 |
| Convert DXV videos to HAP | Import mode (Off, Ask or Automatic), HAP format, Cache size limit (256 to 51200 MB), Open cache folder, Clear cache and Convert library now | Ask, 4096 MB |
| FFmpeg | Status, Download and set up FFmpeg, Set up by hand, Open FFmpeg folder and Check again | |
| Graphics driver | Detect graphics driver resets. It applies the next time NyrexVJ starts | Off |
| Output and memory watch | Watch the output picture and Warn when memory runs low | Both off |
| Frame budget | Target frame rate (30, 45, 60, 90, 120 or 144) and Show timings in the status bar | 60, on |
| Render quality | Layer resolution: Full quality, Balanced (75 %), Performance (50 %) or Automatic | Full quality |
| Text and particles | Particle limit per layer (64 to 16384), Experimental GPU particles, Graphics memory for GPU particles (8 to 512 MB) and Show text and particle clips in the library. The last one applies the next time NyrexVJ starts | 2048, off, 64 MB, on |
| Measured | Frame interval, CPU work and GPU time as Average, Slowest 5%, Slowest 1% and Worst, and the share of frames within the budget. Restart measurement starts again, and Measure every render pass shows Where the GPU time goes | The pass measurement is off at every start |
| Memory | An estimate of graphics memory, video memory and program memory, and four switches for 3D scenes: Music moves 3D materials, Camera moves in 3D scenes, Shared 3D worlds and Geometry graphs | All four on |
| Feedback | The memory budget for feedback buffers (0 is off, 64 to 8192 MB), Reuse feedback buffers, Trails and Hue Feedback fade by time, Exact fade by time, Freeze feedback and Reset feedback | 256 MB, reuse on, the two fade switches off |
| Render graph | Skip passes that only copy | On |
| Graphics memory and traffic | What the driver says against NyrexVJ's estimate, Memory budget (0 = off, 256 to 65536 MB), Release clips that are not in use when over the budget and Also lower the layer resolution when it is still too much | Budget off, release on, lower resolution off |
| Warnings | Show warnings in the status bar, and the Warning limits: slow frames (110 to 400 percent of the budget), dropped frames per minute (1 to 120) and memory budget used (50 to 99 percent) | On, 150, 5, 85 |
| Load | Layers on air, Effect passes and Render passes per frame | Numbers only |

## Plugins {#settings-plugins}

Extra modulation sources and image sources from plugin files. A plugin is native code that runs inside NyrexVJ, so only use plugins from sources you trust, see [Plugins](#plugins).

| Option | What it does | Default and range |
| --- | --- | --- |
| Open plugins folder and Rescan | Opens the folder and reads it again | Buttons |
| Installed plugins | Each plugin has Enable, and Run in its own process. A plugin that failed has Enable again | Plugins start off |
| Modulation sources | Plugin 1 to 8, for use like any other modulation source | |
| Image sources | Source 1 to 4, which feed Plugin Source 1 to 4 in the library, and Add to the selected layer or Add to master for plugin effects | |
| FFGL plugins (experimental) | Load FFGL plugins, Open FFGL folder, Rescan and the list of the files, see [FFGL plugins](#shaders/ffgl-plugins) | Off |
| Audio plugins, CLAP and VST3 (experimental) | Load audio plugins (CLAP and VST3), Open CLAP folder, Open VST3 folder, Rescan and the list of the plugins, see [Clip sound](#video/clip-sound) | Off |

## About {#settings-about}

Version and links. It shows the version and the build number, What's new, GitHub and Releases, and the Data folder with its path. The path is the folder described in [Files and the data folder](#files).

## Problem report {#settings-report}

The system details, the errors and warnings of the log, a crash of the last session, and Create report file, Show file, Copy text and Report on GitHub. [Collecting a report](#troubleshooting/trouble-report) explains them.

# Interface, workspaces and accessibility {#interface}

This chapter is about the program around your clips: the windows on the screen and where they sit, workspaces that you can save and send to others, the look and the colour themes, the size of the interface, contrast and keyboard use, your own shortcuts, the Recover your work window after a crash and what to do when a layout or settings file is damaged. It also says what does not work for people who need more than this, and what has not been tried on real screens.

## Tool windows {#tool-windows}

Windows that you open for a single job (Settings, Creator, the manual, the shader editor, the node editor, the timeline and similar) have a close button, a small X, at the right of the title bar. Click it, or press `Esc` while such a window is in front and no field is being edited, to close the window. The windows that have a menu entry with a check mark (video routing, hot standby, the timeline window and the node effect editor) can also be closed by choosing that entry again; the others open again from the menu that opened them.

## The View menu {#view-menu}

The View menu sits between Edit and Output. It holds everything in this chapter that you want to reach in a second:

| Entry | What it does |
| --- | --- |
| Workspaces | Lists your saved workspaces, lets you save the current layout under a name and opens the place where you manage them |
| Windows | A check mark for each of the 10 main windows switches it off or on, and Show all windows brings back every window, see [The windows and where they sit](#interface/default-layout) |
| Reset window layout | Puts the main windows back into the default arrangement and switches every window on, see [The windows and where they sit](#interface/default-layout) |
| Larger interface, Smaller interface, Normal interface size | Change the size of the whole interface in steps of ten percentage points (`Ctrl+=`, `Ctrl+-`, `Ctrl+0`) |
| High contrast | Switches the high contrast look on or off |
| Keyboard navigation | Lets you move between controls with the keyboard |
| Show status bar | Shows or hides the bar at the bottom |

## The windows and where they sit {#default-layout}

NyrexVJ has 10 main windows: Deck, Output, Preview, Master, Layer, Clip, Trigger, Browser, Audio and Status. [Every window and where it starts](#tour/all-windows) shows where each one sits at the first start, after View, Reset window layout and after a damaged layout file. The Deck window takes a little more than half of the height, over the full width. The status bar at the bottom is a bar and not a window; you can hide it with View, Show status bar.

The 10 main windows have no close button, so none of them is closed by a slip in the middle of a show. To work with fewer windows, switch some of them off in View, Windows: every window has a check mark there, and Show all windows brings them all back. A window that is switched off is not drawn and the windows next to it use its place; the program keeps running as before. The choice is saved with the layout, so a workspace remembers which windows were on. You can drag the main windows by their title bar. Drop one on the edge of another window to put it beside that window, on the middle of a window to make it a tab there, or on a free place to let it float. NyrexVJ keeps the arrangement in `layout_v9.ini` in the data folder. If a window is lost or the arrangement is a mess, View, Reset window layout puts all 10 back and switches every window on.

The multi-window option of the interface library is switched on, so a window can also be pulled out of the main window. Doing this on a second real screen has not been tried.

When the main window is narrow, the Deck window changes: the deck buttons turn into one button with the active deck, and controls at the right end of the transport bar drop out. See [Switching decks](#decks/deck-switch) and [The transport bar](#decks/transport-bar). The layer strip next to the grid can be made narrow in its settings, see [Size, width and saving](#clip-grid/layer-strip-settings).

## Placing the timeline {#timeline-dock}

The Show timeline opens as a window that floats above the rest. Timeline, Show timeline window opens it and closes it again. Timeline, Place the timeline puts it where you want it:

- **Dock at the bottom** and **Dock on the right** make a new block at that edge of the whole dock area. The block takes about a third of the height or the width (34 percent), and the other windows get smaller by that much.
- **Float as a window** makes it a floating window again.
- You can also drag the timeline by its title into any block, like the main windows.

When the timeline leaves its block (it floats again, moves to the other edge or is closed), the other windows get their old sizes back. This works while the timeline is alone in its block. If you dragged it into a group of tabs by hand, the sizes are not given back and the last window of the arrangement takes the free room. View, Reset window layout restores the default sizes in every case. Docking the timeline was tested on a virtual screen, not on a real one.

## Workspaces {#workspaces}

A workspace remembers where every panel sits and how big it is: which panels are docked next to each other or stacked as tabs, and the position and size of the windows that float. It does not hold clips, decks, presets or settings. Loading a workspace changes the arrangement and nothing else.

To save one, choose View, Workspaces, Save current layout as..., type a name and press Enter. You can also do it in Settings, Appearance, in the block Workspaces, which also lists every workspace with its screen size, a Load button, an Export button and a Delete button. Delete asks once more (Really delete?) before it removes the file.

- A name is cut to 40 bytes. Characters that a file name cannot hold (`/ \ : * ? " < > |`) turn into spaces and repeated spaces become one. A name that is empty after that, or that Windows reserves (`CON`, `PRN`, `AUX`, `NUL`, `COM1` to `COM9`, `LPT1` to `LPT9`), is refused with a message. You can keep up to 32 workspaces.
- Saving under a name that exists replaces that workspace. Upper and lower case count as the same name.
- The files are plain text, one per workspace, in the folder `workspaces` of the data folder, for example `workspaces/Projector night.ini`. You can copy one to another PC. The first lines say which program and which window size it was saved at.
- A file that is damaged, too large or made by a newer version of NyrexVJ is listed as Damaged with the reason and cannot be loaded. The program never deletes or changes it.
- A workspace saved before version 0.104.0 has the five small windows Master level, Audio input, Network, MIDI and OSC instead of the Status window. When you load it, the Status window takes the place of the first of them (Master level, if it is there), so it does not float. The file itself is not changed.
- After an update that starts a new window arrangement, the arrangement you had before is kept as the workspace **Before the update** (from `layout_v8.ini`, `layout_v7.ini` or `layout_v6.ini`, the newest one found), and a message says so. Load it from View, Workspaces to get your old arrangement back. The old file stays where it is.
- Docked panels keep their proportions when you load a workspace into a window of another size. Floating windows keep the position they were saved at. If one ends up out of reach, Reset window layout brings the main panels back.

### Giving a workspace to a friend {#workspaces-share}

Export turns a saved workspace into one file that ends in `.nyxlayout`, for example `Projector night.nyxlayout`. It is written to the folder `layouts_out` of the data folder, and the folder opens so that you can send the file on. If you enter another folder in the field Export folder (optional) first, the file goes there, and Open export folder opens that folder. To share the layout you have right now, save it as a workspace first.

To use a file you received, drop it onto the NyrexVJ window, or enter its path in the field Path of a .nyxlayout file in Settings, Appearance, Workspaces and press Import layout. The layout is added to your list; you load it from there or from View, Workspaces. Nothing changes on screen until you load it, so your own arrangement is safe.

- An imported layout never replaces one of yours. If the name is taken, a number is added (`Projector night 2`). A file name that is empty or reserved becomes `Imported layout`.
- The file is checked like a saved workspace before it is added. A file that is not a layout, is damaged, is larger than 256 KB or comes from a newer version of NyrexVJ is refused with a message and nothing is added. You can keep up to 32 workspaces; at that limit an import asks you to delete one first.
- A layout holds only the arrangement and the window size it was saved at, no clips, no paths and no settings, so it is safe to send. If your friend's screen has another size, docked panels keep their proportions.

## Interface size and display scale {#interface-size}

Settings, Appearance, Scale has two controls.

- **Interface size** is a slider from 0.70 to 2.50 (70 to 250 percent). It scales the text, the space around it, the rounded corners, the scrollbars and the windows that open at a fixed size. A window never opens larger than the main window. Reset puts it back to the recommended size for the screen, which is shown below the slider. The View menu and `Ctrl+=`, `Ctrl+-` and `Ctrl+0` do the same in steps.
- **Match the display scale** is on by default. NyrexVJ then follows the scale that your operating system sets for the screen the window is on (125 percent is 1.25), on top of the slider, and it follows a change when you drag the window to another screen. The first window is made as much larger as the scale says, so that texts and buttons keep their room. The current display scale is shown next to the box. Untick the box to see the interface at the size of the slider alone.

Both settings are saved. At the first start the slider is set to the size that fits the screen. The height of the screen, divided by the display scale, is compared with 1080: up to 1080 the slider stays at 1.00, a screen of 1200 points gets 1.10, one of 1440 points gets 1.35, one of 1620 points gets 1.50, and 2.00 is the most. The display scale is followed on top of that, so a 4K screen with 200 percent in Windows (1080 points high) stays at 1.00 on top of the 200 percent. At 1.00 the text is 13 points high before the display scale is applied. Versions 0.118.0 to 0.119.1 started the text at 20 points by mistake; the first start of 0.119.2 sets a size that 0.119.0 or 0.119.1 saved to the recommended size once. A value that was saved before 0.119.0 stays unless it is below the recommended size, and so does a value that you choose afterwards.

The two settings work together, and together they have a limit: the Interface size times the display scale cannot go above 4.00. If you set the slider to 2.50 on a screen with a display scale of 200 percent, NyrexVJ uses 2.00 for the slider in that run, so that the windows stay usable. The value of the slider that you chose stays saved and is not changed. The display scale itself is taken from 0.75 to 4.00.

## Window size and position {#window-size}

NyrexVJ remembers the size of its main window and whether it was maximized, and opens the next time the same way. The default is 1600 by 900, made larger by the display scale and the recommended size and fitted to the screen, and not maximized; as long as the window has that size nothing is saved.

Settings, Appearance, Window has one option, **Remember the window position**. It is off by default. When it is on, the window also opens where you left it; when it is off, the system chooses the place and only the size is kept.

Whatever was saved, the window is brought back onto a screen that is connected. If it is larger than the usable part of that screen (the screen without the task bar), it is made smaller. If it would be partly or completely outside, it is moved inside. A position on a screen that you have unplugged is dropped, and the window opens where the system puts it. A saved size that is nonsense (below 640 by 360 or far too large) is ignored. A window that is minimized does not change what is saved.

`NyrexVJ --reset-interface` forgets the saved size, the position and the maximized state as well, and puts the interface size back to the recommended size.

## Look and colour {#look-themes}

Settings, Appearance, Theme shows one tile for each colour: Studio, Orange, Blue, Red, Green, Purple, Pink, Cyan, Gold, Mono and Arena. Arena is the colour of a new installation. A click on a tile changes the colour at once and saves it. Under the tiles, Preview shows a few sample controls (On, Off, Button, Checkbox, Slider and a bar) in the chosen colour.

The colour sets the accent and nothing else. The accent is the marker of a slider, the check marks, the highlight of the selected column, layer and deck and the shade of the effect rows. The greys, the flat corners and the shapes are the same in every theme, so no colour takes the look away. Mono has no hue and stays grey.

The standard look, which is what you see while High contrast is off, is modelled on the interface of Resolume Arena. It has these parts:

- **Bands.** The sections of a panel (Effects, Grade, Audio reactivity and others) are grey bands over the full width with a small triangle. A click on a band folds the section up or opens it again. Most bands do this, in Settings too, and most start open. The folded state is not saved. A few bands only name a block, for example in pop-up menus, dialogs and fixed table layouts, and do nothing when you click them.
- **Sliders.** The name is on the left, then the value, then two small cells, - and +, then the track with a marker in the accent colour. Each cell moves the value by one percent of the range (by 5 percent on a logarithmic slider, by 1 on a slider of whole numbers) and repeats while you hold it. A narrow row leaves the cells out. `Ctrl` and a click on a slider lets you type a value.
- **Tabs and decks.** Every tab is at least 72 points wide and its name is in the middle. The used decks are tabs with their names.
- **Drop-down lists** show a small triangle at the right edge, not a boxed arrow button.
- **Effect rows** are bands in a dark shade of the accent colour, with a triangle, the effect list and the buttons B and X, see [Effect slots](#effects/slots).
- **Font.** The text uses a sans-serif font of your system. On Windows NyrexVJ looks for Segoe UI, Tahoma and Arial, on Linux for DejaVu Sans, Liberation Sans and Noto Sans, in that order. If none is found, the built-in font is used.

High contrast switches these parts off and uses its own palette with outlines, numbered deck buttons and the built-in font, see [High contrast](#interface/high-contrast). The standard look was compared with screenshots of Resolume Arena 7.3.3 by measuring colours and sizes. It was not compared with the program itself. It was checked on a virtual screen with software OpenGL, not on a real screen and not on Windows.

## High contrast {#high-contrast}

High contrast is off by default. Settings, Appearance, Contrast (or View, High contrast) switches to a black background with white text, stronger borders and a yellow focus ring. Your theme colour is kept as the accent, lightened so that it stays readable. The text then uses the built-in font of the interface library instead of a font of your system.

The colours were checked by calculation with the contrast formula of the WCAG. In the high contrast look the normal text is at least 7 to 1 against the colour behind it on panels, fields, buttons and menus (4.5 to 1 on hovered and pressed items), and borders, the focus ring and check marks are at least 3 to 1. In the standard look the text is about 11.7 to 1 and the dimmer text about 5.7 to 1; the dim text is slightly lighter than in earlier versions, which was about 4.4 to 1 and below the 4.5 of the WCAG. The check goes through every theme in the list. It is a calculation on colour values: it says nothing about how a screen, a projector or a room changes what you see, and nothing about colour blindness.

## Keyboard navigation {#keyboard-nav}

Keyboard navigation is off by default. Settings, Appearance, Keyboard (or View, Keyboard navigation) turns it on.

- `Tab` and `Shift+Tab` move to the next and previous control, the arrow keys move between neighbours.
- `Enter` or `Space` presses a button or toggles a box.
- The control that has the keyboard focus gets a visible ring. The ring appears when you use the keyboard and disappears when you click with the mouse.
- `Esc` leaves the control.
- While a control has the focus, `Space` presses it. Without a focused control `Space` taps the tempo as before.
- `Page Up`, `Page Down`, `Home` and `End` scroll the window with the focus while the ring is visible. Then they do not switch the deck (Next deck and Previous deck are on `Page Down` and `Page Up`); click with the mouse or press `Esc` and they switch decks again.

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
| Next column, Previous column | `Ctrl+Right`, `Ctrl+Left` |
| Stop the selected layer, Stop all layers | `Ctrl+Delete`, `Ctrl+Shift+Delete` |
| Crossfader to A, to the middle, to B | `Ctrl+Shift+Left`, `Ctrl+Shift+Down`, `Ctrl+Shift+Right` |
| Resync the beat | `Ctrl+B` |
| Clip Creator, Shader editor, Timeline window, Media manager | `F2`, `F3`, `F4`, `F6` |

- A combination that another action already uses is refused and the message names that action. Nothing is taken away silently.
- These cannot be assigned: the number keys `1` to `8` (they trigger columns and, with `Ctrl`, switch decks), `Ctrl+Shift+Z` (always redo) and `Alt+F4`. Those keys keep working as written in [Keyboard shortcuts and mouse](#shortcuts).

The keys inside the editors work while that editor is in front. These are their defaults:

| Editor | Default keys |
| --- | --- |
| Timeline | `Ctrl+Z`, `Ctrl+Y` undo and redo, `Space` play or pause, `Home` stop and go to the start, `Delete` or `Backspace` delete the selected key or cue |
| Node effect editor | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` duplicate, `Ctrl+G` group, `Ctrl+A` select all, `Delete` or `Backspace`, `=`, `-` and `0` for zoom in, zoom out and reset |
| Event and geometry graph | like the node effect editor without group, and `F` fits the graph to the view |
| Clip Creator | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S`, `Q` select, `G` move, `R` rotate, `S` scale, `Shift+A` add, `Shift+D` duplicate, `X` delete, `Home` reset the view |
| Shader editor | `Ctrl+S` save, `F5` or `Ctrl+Enter` compile now. Fixed: `Ctrl+F` find, `Ctrl+H` replace, `Ctrl+G` go to a line, `Ctrl+D` duplicate lines, `Alt+Up` and `Alt+Down` move lines |
| Pixel mapping | the arrow keys move the picked points, `Delete` removes them, `Ctrl+A` picks all |

- Two editors can use the same key. Inside one editor a key belongs to one action. A key of an editor cannot also be a key of the main window, except Undo, Redo, Copy and Paste, which are off in the node editor, the timeline and the Clip Creator while that editor is in front, and Tap tempo in the timeline.
- `Delete` and `Backspace` are two actions (the second key of each pair), so you can move one and keep the other.
- The keys of an editor must match the modifiers exactly: with `Ctrl` held, `Delete` does not delete.
- In the shader editor a key needs `Ctrl` or a function key, because every other key types text. The keys that edit text (`Ctrl+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `D`, `F`, `G`, `H`, `/`, `Alt` with the up and down arrows, the arrow keys, `Home`, `End`, `Tab`) cannot be changed.
- If you turned on keyboard navigation, a bare `Space`, `Enter`, `Tab`, arrow key, `Page Up`, `Page Down`, `Home` or `End` goes to the navigation while its focus ring is visible and does not run a shortcut.
- A few keys are fixed and cannot be given to an action of the main window: the number keys 1 to 8 (with and without `Ctrl`), `Ctrl+Shift+Z` (redo), `Alt+F4` and `Ctrl+F`, which searches in the manual. A shortcuts file that gives one of them to an action is read with the default key for that action, and a message says which.
- A shortcuts file from an older version has no editor keys and uses the defaults. Where it already gave a key of the main window that is a default of an editor action (for example `F` for Fullscreen, which `Fit to view` in the graph uses), the main window keeps it and the editor action has no key until you set one.
- The help texts of the node editor and pixel mapping name the default keys and say so when you changed one.
- The modifier keys must match exactly. `B` does not fire while `Ctrl` is held, and `Ctrl+K` does not fire with `Shift` as well. Before version 0.51.0 some keys, for example `B` and `Space`, also fired with `Ctrl` held.
- The shortcuts are saved in `shortcuts.json` in the data folder. A shortcut does nothing while you type in a text field or while the program waits for a new key.
- The keys inside the editors (timeline, node editor, event and geometry graph, Clip Creator, shader editor, pixel mapping) are part of the table too, with their own group each. Fixed are only the number keys `1` to `8`, `Ctrl+Shift+Z` for redo, the text keys of the shader editor, the mouse gestures, and the keys inside text fields, dialogs and menus.
- Undo, Redo, Copy and Paste only work while the main window has the focus, see Undo and redo in [Presets and sessions](#presets). Tap tempo does nothing while the timeline has the focus, where `Space` plays and pauses.
- A shortcut file from an earlier version has no Copy and Paste. They get `Ctrl+C` and `Ctrl+V`, unless you gave one of those keys to another action. Then Copy or Paste stays without a key and you can assign one.

**Presets.** Under the table, Presets holds two ready made sets and your own. Default is the set of this page. Left hand puts every action within reach of the left hand while the right hand stays on the mouse or a controller: Redo `Ctrl+R`, Settings `Ctrl+E`, Fullscreen `F`, Next deck `E` and Previous deck `Q`. Fit in the timeline and the node editor moves to `G`. Choose a set and press Apply preset to replace all shortcuts at once. To keep your own set, type a name and press Save current shortcuts as preset. Each preset is a file in the folder `shortcut-presets` of the data folder (up to 64, a name of up to 40 characters without `/ \ : * ? " < > |`, no leading or trailing dot or space). Delete preset removes only that file after a second click and leaves the shortcuts in use as they are. A preset that is damaged or from a newer version is refused and your shortcuts stay.

## The keyboard picture {#keyboard-picture}

At the top of Settings, Shortcuts a picture of a keyboard shows which keys are taken. A key with a shortcut is coloured: bright when the key alone runs an action, darker when it only runs one together with `Ctrl`, `Shift` or `Alt`. Grey keys are free. Hover a key to see every action on it with the full combination.

- The first list picks the area: All areas, the main window, or one of the editors. The second list shows Any keys, Key alone, `Ctrl`, `Shift`, `Ctrl+Shift` or `Alt`, so you can see for example which `Ctrl` combinations are still free.
- Click a coloured key to change the shortcut of the action on it: the table below opens at that action and waits for the new combination, as if you had clicked the key in the table. With more than one action on the key, the first one in the tooltip is taken.
- The legend under the picture explains the colours, and Fixed shortcuts lists what cannot be changed, such as the number keys for columns and decks.

**Keyboard layout.** NyrexVJ looks at your keyboard layout and says it next to the picture, for example Detected keyboard layout: QWERTZ. The picture then shows the letters where they really are on your keyboard, so on a German keyboard Z and Y are swapped and there is an extra key next to the left Shift, and on a French one the top row starts with A Z E R T Y. A shortcut is stored by the letter it shows, so `Ctrl+Z` stays on the key with Z printed on it. When the layout cannot be found out, the page says not known, showing QWERTY.

## Zooming the node canvas {#canvas-zoom}

The canvas of the node effect editor can be zoomed. Hold `Ctrl` and turn the mouse wheel: the view zooms towards the mouse, so the spot under the mouse stays where it is. The wheel alone still moves the view. The keys `=` and `-` zoom in and out and `0` goes back to 100 percent while the canvas has the focus. The side panel has a Zoom block with the same three buttons and the current value. The zoom goes from 40 to 250 percent and is not saved with the effect. It has nothing to do with the Zoom node, which is an effect that zooms the picture.

## The Dashboard window {#dashboard-window}

Timeline, Dashboard... opens the Dashboard in a window of its own. The entry has a check mark, so choosing it again closes the window; the X in the title bar and `Esc` close it too. You can leave it floating or drag it into a block like the main windows.

The window shows the eight macros as named knobs. A knob can move up to 16 controls, each with its own range, direction and curve. How that works is described in [Dashboard: knobs with curves](#modulation/dashboard). The knobs are not part of Undo and Redo and are not shared in a collaboration session. Nothing was tried with a real MIDI controller.

## Typing numbers and formulas {#slider-formulas}

Double-click a slider, or click it with `Ctrl` held, to type a value instead of dragging. The field also takes a small formula, which is worked out when you press `Enter` or `Tab` or click somewhere else. That helps when you know the value as a fraction or an angle.

| You type | You get |
| --- | --- |
| `1920/4` | 480 |
| `0.5 + 0.25` | 0.75 |
| `2^3` | 8 |
| `10 % 3` | 1 (the rest of a division) |
| `sin(pi/4)` | 0.7071 |
| `max(2, 3)` | 3 |

The functions are `sin`, `cos`, `tan`, `abs`, `sqrt`, `pow`, `min`, `max`, `floor`, `ceil`, `round` and `clamp`, and the names `pi`, `tau` and `e` can be used. Angles in `sin`, `cos` and `tan` are in radians. A formula that cannot be read, divides by zero or gives no real number leaves the old value, and the value is limited to the range of the slider as usual. A plain number works as before.

## Tooltips {#tooltips}

Many controls have a tooltip. Rest the mouse on a control for a moment and a small box with a sentence or two appears. The deck tabs show the deck name and what a click does, the buttons of the transport bar say what they do, the options in Settings, Appearance explain themselves, and the tiles of the Library show details of the file.

There is no setting to switch tooltips off or to change how long you wait. The texts are translated with the rest of the interface. A text that a language file does not translate stays English, see [Languages](#languages).

## After a crash: Recover your work {#crash-recovery}

When NyrexVJ starts, it writes a small note, `recovery/session.lock`, in the data folder. It removes the note when the program closes properly. If the note is still there at the next start, because of a crash, a power cut or an ended process, the window **Recover your work** opens. If the welcome window is open, it waits until you have closed that one. In this case the program does not load your last session by itself, you choose.

The window names the version and the start time of the run that ended. It says either NyrexVJ crashed. A crash report was saved. or No crash report was written. The program was probably ended from outside, for example by a power cut or the task manager. Then it offers:

- **Autosaves** is a list. The first line, marked latest, is the session that NyrexVJ saves every 30 seconds. The lines under it are dated copies, the newest first, each with its time and its size in KiB. Click a line to select it, double-click to restore it at once. With no copy the window says There are no autosaves.
- **Restore selected** loads the selected autosave as the open composition and closes the window. It is off while the list is empty.
- **Open the unsaved Creator scene** appears only when the Clip Creator held a scene that you had not saved. It opens that scene in the Creator; save it there to keep it. The window stays open, so you can restore an autosave as well.
- **Start fresh** closes the window and keeps what is on screen. Nothing is deleted.
- **Details for bug reports** appears when there is a crash report or a log to show. It opens the report and the end of the previous log, and **Copy details** copies the text. Secrets such as passwords and tokens are hidden in it, the names of your files and folders are not, see [Log, crash report and what to send](#files/data-logs).

Whichever button you use, the line marked latest is kept as a dated copy, so the new session cannot overwrite it.

While you work, NyrexVJ checks every 30 seconds whether the composition changed and saves the session if it did, so a crash costs you about the last 30 seconds. About every two minutes, and only if something changed, it also keeps a dated copy in the folder `recovery` of the data folder. The newest ten dated copies are kept. A Clip Creator scene that you did not save is stored there as well. Nothing is saved while the window waits for your choice, while an offline render runs, and in a second NyrexVJ that you start while the first one is still running; that second program does not open the window either. See also [Autosave and recovery](#files/data-autosave).

`NyrexVJ --fresh` starts without the last session and without this window, see [The command line](#cli). The recovery was tried on Linux with test scripts that end the program with a signal and start it again, and with a crash that the program causes on purpose. Ending the program with the task manager of Windows in the middle of a show was not tried.

## If the layout or a setting file is damaged {#interface-recovery}

A power cut or a hand edit can leave a file unreadable. At the start NyrexVJ checks three files in the data folder and never lets one of them block the start.

| File | What happens when it is damaged |
| --- | --- |
| `layout_v9.ini` (the window layout) | It is renamed to `layout_v9.ini.bad` and the default layout is built. A layout whose window positions are far outside any screen counts as damaged. |
| `settings.json` | It is renamed to `settings.json.bad` and the defaults are used. A single value outside its range does not make the file damaged; that value is brought into its range. |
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
- All checks so far ran in a window on a virtual screen, among them 2560x1080 and 3440x1440. A real 4K screen, a display with a system scale above 100 percent, an ultrawide monitor, a small laptop screen and working with the keyboard alone have not been tried on real equipment. The same goes for pulling a window out onto a second screen and for the system fonts of Windows. The test plan lists the display checks as manual tests.

# Keyboard shortcuts and mouse {#shortcuts}

This chapter lists every key and every mouse action that NyrexVJ reacts to, by area: the main window, the other windows, the editors, and the mouse in the clip grid, the effect rack, the timeline and the node editor. The keys are the defaults as delivered. Most of them can be changed.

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
| `Ctrl+Right`, `Ctrl+Left` | Trigger the next or the previous column |
| `Ctrl+Delete` | Stop the clip of the selected layer |
| `Ctrl+Shift+Delete` | Stop the clips of all layers |
| `Ctrl+Shift+Left`, `Ctrl+Shift+Down`, `Ctrl+Shift+Right` | Crossfader to A, to the middle, to B, the way set for the A, - and B buttons. See [The A, - and B buttons](#layers/crossfader-buttons) |
| `Ctrl+B` | Resync the beat clock. See [Tap, Resync and the tempo limits](#modulation/tempo-details) |
| `F2` | Open the Clip Creator |
| `F3` | Open or close the shader editor |
| `F4` | Show or hide the timeline window |
| `F6` | Show or hide the Media manager |
| `Esc` | Close the tool window in front, such as Settings, when no field is active. In an output window it leaves fullscreen |

The keys do nothing while you type in a text field or while the Shortcuts page waits for a new key. In the timeline window `Space` plays and pauses, and `Home` jumps to the start.

## Other keys {#keys-other}

Some keys belong to a window and not to the main window.

- In an output window `F11` switches that window to fullscreen on the screen where it is, and back, and `Esc` leaves fullscreen. When the window is not fullscreen, `Esc` closes it. These two keys cannot be changed. The Fullscreen action of the main window, `F11` by default, does the same for the output windows from the main window.
- In this manual `F1` opens and closes it, and `Ctrl+F` jumps to the search field.
- Undo, Redo, Copy and Paste are off while the Clip Creator, the node editor or the timeline has the focus. Each of them has its own keys there. Tap tempo is off in the timeline, where `Space` plays and pauses.
- The number keys `1` to `8` trigger a column. With `Ctrl` they switch to deck 1 to 8 and with `Ctrl+Shift` to deck 9 to 16. These keys and `Ctrl+Shift+Z` for redo cannot be changed.
- With Keyboard navigation on (Settings, Appearance), a bare `Space`, `Enter`, `Tab`, arrow key, `Page Up`, `Page Down`, `Home` or `End` goes to the navigation while its focus ring is visible, and does not run a shortcut. See [Keyboard navigation](#interface/keyboard-nav).

## Keys in the editors {#keys-editors}

The editors have their own keys. They work while that editor has the focus.

| Editor | Keys |
| --- | --- |
| Timeline | `Ctrl+Z`, `Ctrl+Y` undo and redo, `Space` play or pause, `Home` stop and go to the start, `Delete` or `Backspace` delete the selected keyframe or cue |
| Node effect editor | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` duplicate, `Ctrl+G` group, `Ctrl+A` select all, `Delete` or `Backspace` remove, `=`, `-` and `0` for zoom in, zoom out and reset |
| Event and geometry graph | Like the node effect editor without group, and `F` fits the graph to the view |
| Clip Creator | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S`, `Q` select, `G` move, `R` rotate, `S` scale, `Shift+A` add, `Shift+D` duplicate, `X` delete, `Home` reset the view |
| Shader editor | `Ctrl+S` save, `F5` or `Ctrl+Enter` compile now. Fixed: `Ctrl+F` find, `Ctrl+H` replace, `Ctrl+G` go to a line, `Ctrl+D` duplicate lines, `Alt+Up` and `Alt+Down` move lines. The keys that edit text (`Ctrl+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `D`, `F`, `G`, `H`, `/`, `Alt` with the up and down arrows, the arrow keys, `Home`, `End`, `Tab`) cannot be changed |
| Pixel mapping | The arrow keys move the picked points, `Delete` removes them, `Ctrl+A` picks all |

## Changing keys {#keys-change}

Settings, Shortcuts lists every action by area. Click the key of an action, press the new key or combination, and `Esc` cancels. Clear removes the key and Default puts the original back. Reset all shortcuts restores all of them. If the combination is already used, the page names the other action and changes nothing. Presets switches between Default and Left hand and your own sets, which are saved in the folder `shortcut-presets`. The page ends with a list of the fixed shortcuts that cannot be changed. The keys are kept in `shortcuts.json`. All of it, including the rules for editors and presets, is in [Your own shortcuts](#interface/own-shortcuts).

## Mouse {#mouse}

| Action | Result |
| --- | --- |
| Click a cell | Play that clip on its layer |
| Ctrl+click a cell | Show it in the Preview without playing |
| Shift+click a cell | Select a range of cells |
| Ctrl+Shift+click a cell | Add one cell to the selection |
| Click a column header | Trigger the whole column |
| Drop a clip on a column header | Put it into the selected layer of that column |
| Right click a cell | Assign or clear a clip, copy or paste the cell, or preview |
| Drag a cell onto another cell | Copy the clip into that cell |
| Shift and drag a cell onto another cell | Move the cell with its settings |
| Right click the name of a layer | Copy or paste the layer |
| Right click an effect slot | Copy, paste, move up or down, or remove the effect |
| Drag the tick box of an effect slot onto another slot | Change the order of the effects |
| Right click a deck button | Rename, copy, fill, clear or remove the deck |
| Right click a slider | Reset it to its default |
| Click a clip in the Library | Put it into the selected cell and play it |
| Drag from the Library to a cell | Assign the clip |
| Click or drag an effect in the Library | Add it to the selected layer |
| Ctrl+click or Shift+click a clip in the Library | Select several clips |
| Right click a clip in the Library | Put it into the selected cell or the next free cell of a layer, and more |
| Right click an effect in the Library | Add it to layer 1 to 4 or to the master, or open it in the node editor if it is a node effect |
| Double click a fader in the layer strip | Reset it. Right click offers Enter a value..., Reset and MIDI learn |
| Drag in the picture of the transform controls | Move, scale or turn the clip or the layer, or set its anchor. Shift snaps the rotation and a double click resets |
| B, S and X on a layer | Bypass, solo and stop the layer |

## The timeline {#mouse-timeline}

These actions work in the timeline window, see [Show timeline](#timeline).

| Action | Result |
| --- | --- |
| Click or drag on the ruler | Move the playhead |
| Shift+drag on the ruler | Mark the loop region |
| Click a keyframe or a cue | Select it |
| Drag a keyframe | Move it in time and value. Hold Shift to keep its value, hold Ctrl to keep its time |
| Drag a cue | Move it in time |
| Double click empty space in a lane | Add a keyframe at that time and value |
| Double click empty space in the cue row | Add a cue and pick what it does |
| Right click | A menu for what is under the mouse: the shape of a keyframe, delete a keyframe or a cue, add a keyframe or a cue here, fire a cue now, set the loop start or end, clear the loop, move the playhead here |
| Mouse wheel | Scroll the lanes up and down |
| Shift+wheel | Scroll in time |
| Ctrl+wheel | Zoom in time |
| Drag with the middle mouse button | Move the view in time |

## The node editor {#mouse-nodes}

These actions work in the node effect editor and in the event and geometry graph, see [Node effects](#nodes).

| Action | Result |
| --- | --- |
| Right click empty space | Add a node or a comment, with a search field |
| Double click empty space | Add a node |
| Click a node | Select it |
| Ctrl+click or Shift+click a node | Add it to the selection or take it out |
| Drag a node | Move it, together with the rest of the selection |
| Drag from a pin | Connect it to another pin |
| Drag a connected input away | Remove the link |
| Double click or Ctrl+click a value | Type the value |
| Shift+drag on empty space | Select several nodes with a box |
| Drag on empty space or with the middle mouse button | Move the view |
| Mouse wheel | Move the view up and down |
| Shift+wheel | Move the view sideways |
| Ctrl+wheel | Zoom towards the mouse |
| Double click the title of a comment | Edit its text |
| Right click a node | Copy, duplicate or remove the node |

# Performance {#performance}

## Why it matters {#perf-why}

A live show needs a steady frame rate. NyrexVJ is light, but many layers, heavy effects, large videos and 3D models add up. Settings, Performance shows what takes the time, and the status bar can show the timings if you tick Show timings in the status bar.

![The Performance page of the settings](settings-performance.webp)

## Reading the Performance page {#perf-read}

The status bar at the bottom shows the frame rate. It is green while it is at least 92 percent of the target frame rate. With Show timings in the status bar (on by default) it also shows the processor time and the graphics time of a frame. A coloured count next to it means warnings, see [Graphics memory and warnings](#performance/perf-memory).

The Measured table on the Performance page has three rows and four columns. The rows are Frame interval (the time between two frames), CPU work (the time NyrexVJ needs to prepare a frame) and GPU (the time the graphics card needs). The columns are Average, Slowest 5%, Slowest 1% and Worst. A bar below, marked Frames within budget, shows how many frames stayed within the budget. Restart measurement starts the numbers again, which is useful after you changed something. If the graphics card cannot measure its own time, the page says GPU timing is not available on this graphics card, and Automatic layer resolution then stays at full quality.

Under Where the GPU time goes, Measure every render pass gives every clip, effect, preview, blend, the final stage and the transition its own timer. The table shows the average time and share of each pass and marks one that takes a quarter or more of the total. The switch is not saved, is off at every start and costs one timer query per pass, so leave it off in a show.

## Frame rate and budget {#perf-frame}

Frame rate limit caps how often the program draws a frame, with or without VSync. A lower limit leaves more graphics and processor time for VRChat on the same computer. The frame budget is the time one frame may take, derived from your target frame rate. Frames above it count as too slow, and the page shows how many frames stayed within the budget, the average, the slowest five percent, the slowest one percent and the worst frame.

Detect graphics driver resets (off by default) asks the graphics driver to report a reset, for example the timeout after which Windows restarts the driver. After a reported reset NyrexVJ saves the show, writes an autosave and starts itself again; without the option a reset can end the program without a message. The option changes how the driver creates its context, so it applies at the next start, and if the driver refuses it, NyrexVJ starts without it and writes a log line. The page says whether detection is active. A reset on a real graphics card was never provoked, so try Win+Ctrl+Shift+B on your computer before you rely on it.

## Frame pacing {#perf-pacing}

Frame rate limit is 30, 60, 90, 120, 144 or Unlimited, and 60 at the start. NyrexVJ waits for the rest of the frame time with a precise sleep, so a limit also lets the processor rest. Sync to display refresh (VSync) is on by default and makes the program wait for the display. Turn it off only to render as fast as possible, for a test or together with a limit.

The frame budget is a separate setting. Target frame rate in Frame budget (30, 45, 60, 90, 120 or 144) is what NyrexVJ measures against. It decides which frames count as too slow, when the frame rate in the status bar turns green and when Automatic layer resolution steps down. Keep it equal to your limit or to the rate of your display.

When the main window is minimised, NyrexVJ keeps the show running without drawing the interface, at the limit or, with Unlimited, at the refresh rate of the display.

Some feedback effects depend on the frame rate. Trails and Hue Feedback fade by a fixed amount per frame, so their trails are about four times shorter at 144 frames per second than at 60 (measured on a software renderer). Time Echo, Motion Smear, Feedback Transform, Accumulate and Slit Scan work by time and look the same at every rate. Trails and Hue Feedback fade by time (Settings, Performance, Feedback) removes the difference. It is off at the start so that older shows look as before, and a show built at another frame rate looks different with it on. Exact fade by time lets a trail fade to black at every rate. A frame longer than 0.1 seconds still leaves a trail brighter than the clock says, see docs/KNOWN_ISSUES.md.

## Render quality {#perf-quality}

Layer resolution draws the layers and their effects at a lower size and scales them up when they are mixed. Full quality changes nothing, Balanced draws at 75 percent, Performance at 50 percent. Automatic lowers the resolution in small steps only while a frame takes longer than the budget and raises it again when there is room. Master effects and every output stay at full resolution.

Balanced draws about 44 percent fewer pixels in clips and layer effects, and Performance draws 75 percent fewer. Sharp edges get softer, and effects that work with the pixel grid, such as Pixelate, Halftone, Scanlines, CRT, Dither, Film Grain and Hex Mosaic, get coarser, because they see a smaller picture. Feedback pictures start again when the resolution changes, so trails restart once. A lower setting also frees the full-size layer pictures, which saves video memory.

Automatic works in steps of 12.5 percent between 100 and 50 percent. It goes one step down when the graphics time stays above 92 percent of the frame budget for 20 frames, and one step up after 180 frames below 60 percent of the budget. It needs the graphics timer, which every OpenGL 3.3 card should have. Without it, Automatic stays at 100 percent. The page shows the size the layers are drawn at right now.

## Graphics memory and warnings {#perf-memory}

Under Graphics memory and traffic the Performance page shows two kinds of numbers and keeps them apart. Measured by the graphics driver is what the driver says about the whole card, for every program together: memory in use, memory free and how often the driver had to move video memory into system memory. Only drivers with the extension GL_NVX_gpu_memory_info or GL_ATI_meminfo can say that, and software renderers give meaningless values, so on many computers the page says that nothing usable is reported. Estimated by NyrexVJ is what NyrexVJ itself allocated: render targets, thumbnails, images, videos, 3D scenes, effect buffers, text and particles. It does not see VRChat or any other program.

Memory budget (0 = off) is the most graphics memory NyrexVJ should use. It is off at the start, and while it is 0 nothing changes. With a budget, clips that are not playing and were not used for five seconds are unloaded when the estimate is over it: prepared videos first, then images, then 3D scenes. A clip that plays is never unloaded, and a clip you launch after it was unloaded loads again, which can take a moment. If that is not enough, NyrexVJ steps up: first it stops preparing the next clips, then it unloads after one second, and with Also lower the layer resolution ticked it draws layers at 75 and then 50 percent. It steps back when there is room again.

The page also shows:

- Video and live source upload: the picture data NyrexVJ hands to the driver, per second, the highest second of the last ten and the total. Images and models load once and are not counted.
- The slowest one percent and, from a 60 second window, P95 and P99, late frames (more than 1.5 times the budget) and dropped frames, estimated from the time between frames.
- Warnings for slow frames, dropped frames, memory near or over the budget, little free memory on the card, driver moves and a very high upload. They appear after two seconds, go away after six and show as a coloured count in the status bar. Warning limits changes the three that depend on your show.

> Warning: The estimate counts what NyrexVJ allocated, not what the card has left, and a budget cannot see VRChat. If the budget is lower than what the playing clips need, nothing can be released and the page says so. Raise the budget or lower the layer resolution.

## Video memory {#perf-vram}

Video memory is the part of your graphics card that holds pictures. These are the sizes that matter, counted from what NyrexVJ allocates:

- The render targets at idle take 40,500 KiB at 1920 x 1080 and 162,000 KiB at 3840 x 2160, exactly four times as much. The Memory block of the Performance page shows the estimate for your setup.
- The two pictures of a deck transition (15.8 MiB at 1080p) are freed five seconds after the last transition and made again at the next one.
- Prepare the next clip of every layer keeps one extra decoder and one picture per layer, about 14.5 MB for each prepared 1080p clip. Turn it off if video memory is tight. Playing a video backwards buffers up to 16 pictures per clip, about 96 MiB at most at 1080p.
- A 3D scene, an image and a video are loaded when a clip starts and released by the memory budget when they are idle, see [Graphics memory and warnings](#performance/perf-memory).

## Feedback memory {#perf-feedback}

Each of the seven feedback effects (Trails, Hue Feedback, Time Echo, Motion Smear, Feedback Transform, Accumulate and Slit Scan) keeps one 8 bit picture of the size of its layer: 3.7 MB at 1280 x 720, 8.3 MB at 1920 x 1080 and 33.2 MB at 3840 x 2160. It copies its output into that picture once per frame. A show without feedback effects is not affected.

Feedback budget (0 = off) limits the memory of all feedback buffers together. You find it under Feedback on the Performance page. It is 256 MB at the start and can be 64 to 8192 MB, and 0 switches it off. Changing it clears the feedback pictures once. When a full size buffer does not fit, a new buffer is made at three quarters, half or a quarter of the size, and it is refused when even that does not fit. A smaller buffer makes trails softer and a little rougher. The page says how many buffers run smaller and how many were refused.

Reuse feedback buffers (on) keeps a released buffer for a few seconds and uses it again instead of asking the graphics card for a new one; the pool holds at most eight. Freeze feedback holds the feedback pictures where they are while the effects keep drawing the live picture over them. It saves almost no time, because a frozen effect still reads the old picture, and it is not saved with the show. Reset feedback clears all feedback pictures and restarts the buffers of shaders; MIDI, OSC and the web interface can trigger it too.

## Text and particles {#perf-generators}

Particle limit per layer is the most particles a particle clip may have alive at once, from 64 to 16,384, and 2048 at the start. When the limit is reached newer particles are dropped and the picture stays smooth. Each particle costs 24 bytes of graphics memory. Show text and particle clips in the library hides them all from the Library. Experimental GPU particles lets clips that ask for it run on the graphics card, and Graphics memory for GPU particles is the budget for all of them together, 8 to 512 MB. See [Text, particles and effect chains](#generators/gpu-particles).

## Passes that only copy {#perf-graph}

NyrexVJ builds the picture layer by layer and then copies the result into the output. When the master picture has no effect, no colour change and a full level, that last copy is a whole extra pass over the picture that changes nothing, so the last layer is drawn straight into the output instead. The same holds for each of the two decks while a transition runs. With a colour look (LUT) the extra picture it used to need and the copy back are gone too, which also gives that graphics memory back. The result is the same picture, bit for bit; the tests compare every pixel with the switch on and off.

The switch is **Skip passes that only copy** under Settings, Performance, Render graph. It is on at the start. The line below it counts the passes and copies that were skipped. Turn it off if you ever suspect a difference; nothing else changes.

A master effect, a master colour change, a level below full, Blackout and a standby that keeps its outputs black really change the picture, so for them the pass stays. Feedback effects keep their buffers and their copies as described in [Feedback effects](#effects/feedback-effects). Effects are not merged into one shader, because they would no longer be exactly the effects you chose.

## Output and memory watch {#perf-watch}

Two watches help during a live show. Both only report. They never change the show and never close anything. Both are off at the start, and you switch them on under Output and memory watch on the Performance page.

Watch the output picture looks at a small copy of the output picture ten times a second. The copy has 32 by 18 points. It tells you when the output stays black without a reason, and when it stops changing while moving clips play:

- OUTPUT BLACK appears in the menu bar when the picture stays black for three seconds and neither Blackout, the master fader nor an empty deck explains it. Black here means very dark: the average brightness is at most 2 and the brightest point at most 12 on a scale up to 255.
- OUTPUT FROZEN appears when the picture does not change for five seconds while a clip that should move is on air. Shader clips, live sources, particle clips and looping videos count as moving. Still images, a video that plays once, a layer with speed 0 and a paused show do not.

Warn when memory runs low looks at the free memory of the computer every two seconds. LOW MEMORY appears in the menu bar when the free memory falls below five percent of the memory of the computer, but at least 512 MiB and at most 4 GiB. It goes away again when 1.5 times that limit is free.

A black video, a shader that stands still or a source that dropped out can all raise the picture alarm. The watch tells you that something is wrong, so you can switch to another clip, and it cannot tell you why. The rules, the failure cases and the tests are in docs/LIVE_RELIABILITY.md. The watch was only tried on a software renderer, not on a graphics card or a real display, so check the thresholds in your own rehearsal. The same watch runs inside the long test described in [Long runs](#cli/cli-soak).

## What costs time {#perf-cost}

- A layer at an opacity of 0.1 percent or lower is not drawn, so hidden layers cost almost nothing. Only its small preview in the layer strip is still updated, one frame in eight. A layer with a feedback effect is the exception, because its picture builds on the previous frame.
- Every effect is one more pass over the picture. Replace a stack of effects with one node effect if you can.
- Effects that read the picture many times cost the most. Star Burst reads it up to 113 times for every pixel, Light Rays 29 times and Glow 25 times. Fewer pixels, with Layer resolution, is the one way to make them cheaper without changing the effect.
- Large videos cost decoding time. HAP videos cost almost nothing on the processor, see [Video and image clips](#video).
- Live sources are closed three seconds after the last use.
- 3D models and scenes cost graphics time by their triangle count.

The page also shows the memory: an estimate of the graphics memory, the video memory and the program memory, and which clip or effect takes the time. What the driver measures, the memory budget and the warnings are in [Graphics memory and warnings](#performance/perf-memory). How much each of these costs, as measured, is in [Measured numbers](#performance/perf-numbers). All measurements and limits are in docs/PERFORMANCE.md of the project.

> Tip: When a show runs on the same computer as VRChat, set a frame rate limit and Layer resolution to Balanced or Automatic. The headroom is worth more than a little sharper picture.

## Measured numbers {#perf-numbers}

Every number here was measured on a software renderer (Mesa llvmpipe), at 960 x 540 unless the table says otherwise. A processor draws every pixel there, so the milliseconds are much higher than on a graphics card and do not carry over. What carries over is how much work a setting removes. No real graphics card, no Windows and no VRChat next to NyrexVJ were measured.

| Setting or situation | What was measured | Result |
| --- | --- | --- |
| Hidden layers | Four layers with Glow and Blur, three of them at opacity 0 | Frame time falls by 68 percent (146.2 to 46.8 ms) |
| Balanced | Four visible layers, and a heavy effect chain | 38 and 40 percent shorter frames |
| Performance | The same two scenes | 66 and 67 percent shorter frames |
| Skip passes that only copy | One layer, 1280 x 720 | Frame time falls by 37.5 percent |
| Skip passes that only copy | Four layers, 1280 x 720 | Falls by 12.1 percent, and by 13.0 percent with a colour look |
| One feedback effect | One layer, 1280 x 720 | 14.4 ms without, 23.5 with Trails, 31.5 with Time Echo, 26.8 with Motion Smear, 26.3 with Feedback Transform, 25.8 with Accumulate |
| Feedback on every layer | Four layers, 1280 x 720 | 43.0 ms without and 110.4 ms with a Time Echo on each layer |

The most expensive clips alone on one layer were Mandelbox Fly (158 ms), Tesseract (79 ms) and Cube Field 3D (72 ms). The most expensive effects alone were Image Terrain (72 ms), Star Burst (70 ms), Pixel Smear (32 ms) and Shatter (31 ms). The order is a useful hint, because raymarched 3D clips and effects with many texture reads are the expensive kind on every graphics card, but the ratios on a graphics card will differ. For the real order on your computer run the shader benchmark in [Benchmarks](#cli/cli-bench).

On this renderer the times of small passes such as blends, the final stage and thumbnails are not told apart reliably, only their sum. The times of clips and effects are reliable. Automatic layer resolution was only tried under constant overload, where it stepped down to 50 percent; how it behaves in a real show with changing load is open.

## Tips by symptom {#perf-symptoms}

| Symptom | Likely cause | What to do |
| --- | --- | --- |
| The frame rate is below the target and the GPU time is high | A heavy clip or effect, or many passes | Tick Measure every render pass, play the slow moment and switch off the pass at the top of the list. Then lower Layer resolution. |
| The frame rate is low and the CPU work is high | Large videos or many things to prepare | Use HAP videos or smaller videos, see [Video and image clips](#video). Lower the Particle limit per layer. |
| The frame rate stays at 60 on a faster display | The Frame rate limit is 60 | Set the limit and the Target frame rate to the rate of your display. |
| The picture stutters when you launch a clip | The clip was unloaded by the memory budget, or Prepare the next clip of every layer is off | Raise the Memory budget and keep Prepare the next clip on. |
| Video memory is full | Large videos and images, or many transitions and feedback effects | Lower Layer resolution, turn off Prepare the next clip, lower the Feedback budget and close other programs that use the graphics card. |
| OUTPUT BLACK, OUTPUT FROZEN or LOW MEMORY in the menu bar | The output watch or the memory watch found a problem | See [Output and memory watch](#performance/perf-watch) and [Troubleshooting and FAQ](#troubleshooting). |

# Files and the data folder {#files}

NyrexVJ keeps everything it saves in one folder, the data folder. This chapter says where it is, what each file and folder holds, which files you can edit by hand, what to copy for a backup, and what to delete to start again from a clean state.

## Where it is {#data-where}

NyrexVJ stores everything in its data folder. On Windows that is `%APPDATA%\NyrexVJ`, on macOS `~/Library/Application Support/NyrexVJ`, on Linux `~/.config/NyrexVJ`, or `$XDG_CONFIG_HOME/NyrexVJ` if that is set. Set the environment variable `NYREXVJ_DATA_DIR` to use another folder. File, Open data folder and Settings, About open it.

The program makes the folder and the subfolders it needs when it starts, so a folder that does not exist yet is not a problem. A second data folder is a good way to try something without risk: start NyrexVJ once with `NYREXVJ_DATA_DIR` pointing to an empty folder, and your own settings stay as they are.

Two things live next to the program file and not in the data folder. FFmpeg is also searched in a folder `ffmpeg` beside the program and in the program folder itself, see [FFmpeg](#video/ffmpeg). During an update the new program is first written as `<program>.new` and the old one is moved aside as `<program>.old`, so you may see these names there, see [Updates](#install/updates-intro).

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
| `nyrexvj.log` | The log of this run, useful for bug reports |
| `nyrexvj.previous.log` | The log of the run before |
| `shortcuts.json` | Your keyboard shortcuts, see [Your own shortcuts](#interface/own-shortcuts) |
| `shortcut-presets` | Your own shortcut presets |
| `layout_v9.ini` | The window layout of the main window |
| `workspaces` | Your saved workspaces, one `.ini` file each |
| `midi_profiles` | Your controller profiles |
| `dmxinput.json` | The mappings of the DMX input |
| `events.json` | The rules of the event graph |
| `djshow.json` | The sets and cues of the DJ show automation |
| `pixelmap.json` | The setup of the LED pixel mapping |
| `fixtures.json` | Your fixture types for the pixel mapping |
| `stagesim.json` | The setup of the stage simulator |
| `stageprofiles.json` | The profiles of the VRChat stage toolkit |
| `slicelayouts.json` | Your saved slice layouts |
| `library_meta.json` | The tags and ratings of the Library |
| `api_token` | The access token of the web interface (keep it private) |
| `luts` | Colour look-up tables for the colour stage |
| `textures` | Pictures that 3D models and scenes use |
| `ffmpeg` | The FFmpeg libraries that NyrexVJ set up for you |
| `cache` | Files that can be made again. `cache/hap` holds the HAP copies of converted DXV videos |
| `offline` and `offline_queue.json` | The folder that offline renders suggest and the queue of render jobs |
| `packages_out` | The folder that the community package builder suggests |
| `models/person/u2netp.onnx` | The AI model of the person detection, only if you downloaded it |
| `models/depth/midas_v21_small.onnx` | The depth model of the depth effects, only if you downloaded it |
| `animation_presets` | The presets of effect animations |
| `ffgl` and `clap` | FFGL video plug-ins and CLAP audio plug-ins that you put there yourself |
| `plugins/<folder>/plugin.json` | The manifest of each plugin |
| `plugins/config.json` | Which plugins are on, which run in their own process, which source sits in which slot and the values of their controls |
| `plugins/disabled.json` | The plugins that are in safe mode after a crash |
| `recovery/crash-report.txt` | The crash report of the last crash |

## What you can edit by hand {#data-edit}

Most files are JSON, plain text that any text editor opens. Close NyrexVJ before you change one, because the program writes its files again. Keep a copy of the original first. If your change makes a file unreadable, NyrexVJ does not delete it. It sets it aside (see [Copies the program makes](#files/data-copies)) and starts with the defaults.

| Files | By hand |
| --- | --- |
| `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json`, `dmxinput.json`, `pixelmap.json` | Possible, with NyrexVJ closed. A wrong value is clamped or replaced by its default, a broken file is set aside |
| Presets, venues, controller profiles, shortcut presets, slice layouts, `texts`, `particles`, `chains`, `nodes` | Possible, with NyrexVJ closed. A file with a newer version number is refused |
| `shaders`, `languages` | Made to be edited. Shader files are reloaded while NyrexVJ runs, see [Shaders](#shaders) |
| `workspaces`, `layout_v9.ini` | Possible but pointless. Save a workspace in the program or use Reset window layout |
| `autosave.json`, `recovery`, `show_backups`, `package_backups`, `packages` | Not by hand. Use the recovery window and the import and package windows |
| `stream_secrets.json`, `api_token`, `netsync_key`, `collab_users.json` | Not by hand. They hold secrets and the program checks them. Use the buttons in Settings to make new ones |
| `plugins/config.json`, `plugins/disabled.json` | Not by hand. Use Settings, Plugins |
| `cache`, `ffmpeg`, `resoport-staging` | Not by hand. They can be made again |

> Note: NyrexVJ does not read a `shortcuts.json` that is bigger than 64 KiB.

## Copies the program makes {#data-copies}

NyrexVJ never overwrites a file with a half written one. It writes the new text to a temporary file next to it and renames that over the old file. If the program or the computer stops in the middle, the old file is still whole. A power cut during the rename is not covered, because the program does not force the data onto the disk.

When something is wrong with a file, the program keeps the original under a new name and writes a line to the log. These are the names:

| Ending | Meaning |
| --- | --- |
| `.bad`, `.damaged`, `.broken.json` | The file could not be read and was set aside, for example `settings.json.bad`, `cues.json.damaged` or `library_meta.broken.json`. The text is still there, so you can repair it and rename it back |
| `.newer` | A newer version of NyrexVJ wrote this file. It is kept before an older version saves over it, for example `my-look.json.newer` |
| `settings.json.from-<version>` | A copy of a `settings.json` that a newer version wrote, made once when an older version starts |
| `settings.json.bak` | The previous settings, copied when the usual replacing of the file did not work |
| `.old` | Windows only: the old file for a moment while a file that another program holds open is replaced |
| `.tmp`, `.part`, `.nyxshow-part` | A file that is being written or downloaded. If one stays behind after a crash you can delete it with NyrexVJ closed |

## Log, crash report and what to send {#data-logs}

`nyrexvj.log` starts new every time NyrexVJ starts. The log of the run before is renamed to `nyrexvj.previous.log`, and an older one is replaced, so after a crash copy `nyrexvj.previous.log` before you start again. Every line begins with the seconds since the start. The log says what was loaded, which files were set aside, which devices were found and what failed.

Secrets are hidden. One function covers the log, the crash report and the details text of the recovery window. It replaces invitations of the collaboration, the keys that the program holds, the token of the web interface, stream passwords, `Authorization` headers and values such as `password=`, `token=` or `passphrase=` in an address or a line with `[hidden]`. File and folder names of your computer are not hidden, so look through the text before you post it.

After a crash the crash report `recovery/crash-report.txt` is a short text with the version, the reason, a code and the time. If a plugin was running at that moment, it names the plugin. The recovery window shows this report together with the end of the previous log under Details for bug reports, and Copy details copies it.

NyrexVJ sends nothing by itself. Settings, Problem report writes one text file with the system details and the end of the logs for a bug report, see [Troubleshooting and FAQ](#troubleshooting/trouble-report).

## Autosave and recovery {#data-autosave}

NyrexVJ saves the session to `autosave.json` every 30 seconds when it changed. Not more often than every 2 minutes, and only when something changed, it also makes a dated copy in the folder `recovery` and keeps the last ten. A Clip Creator scene that you did not save is kept there too. When you close the program normally and Restore last session on start is on (Settings, General), the next start loads the session.

When NyrexVJ did not close properly, the next start does not load the old session by itself, because a faulty clip could crash it again. It shows the window Recover your work. The first line of the list is `autosave.json`, marked latest, and the other lines are the dated copies. You pick one and press Restore selected, or you open the unsaved Creator scene, or you press Start fresh. The window also says whether a crash report was saved or the program was probably ended from outside, for example by a power cut or the task manager.

## Starting from a clean state {#data-reset}

Rename instead of deleting, so you can go back. Do it with NyrexVJ closed. From small to large:

1. Window layout: Settings, Appearance, Reset window layout, or start once with `--reset-layout`. See [Interface, workspaces and accessibility](#interface/interface-recovery).
2. The saved session: start once with `--fresh`. Nothing is deleted.
3. Shortcuts: rename `shortcuts.json`. The default keys come back.
4. Control mappings: rename `controls.json`.
5. All settings: rename `settings.json`. NyrexVJ starts with the defaults of a new installation. Presets, media, shaders and everything else stay.
6. Everything: rename the whole data folder. NyrexVJ makes a new one at the next start. To go back, close it and rename the folder back.

Deleting `cache`, `ffmpeg` and `models/person` frees space and costs only time, because NyrexVJ makes the converted files again and you can download FFmpeg and the model again.

## Backing up and moving {#data-backup}

Copy the data folder to a safe place to back up everything. To move to another computer copy it into the same place there. Presets and sessions remember clips by name, so keep the file names of your shaders, models and media when you move them. To move one show with everything it uses, a show package is easier than copying the folder, see [Show packages](#presets/show-packages).

If the whole folder is too big, for example because of recordings and media, copy these and leave the rest:

- `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json` and the folders `shortcut-presets`, `workspaces`, `midi_profiles`, `venues`
- `presets`, `shows`, `clips`, `nodes`, `shaders`, `texts`, `particles`, `chains`, `fonts`, `models`, `textures`, `luts`, `masks`, `languages`, `plugins`
- `media`, if your clips are not kept somewhere else
- `stream_secrets.json`, only if you want the stream passwords on the new computer, and then keep the copy private

You do not need `cache`, `ffmpeg`, `recovery`, `resoport-staging`, the logs and `Recordings`. The keys `netsync_key`, `api_token` and `collab_users.json` belong to one computer. Leave them out and make new ones on the other computer.

Make the backup with NyrexVJ closed. Then every file is in its final state, and no temporary file is in the copy.

# Troubleshooting and FAQ {#troubleshooting}

Most problems leave a line in the log, and most have a short fix. This chapter goes by area. Each table names what you see, the likely cause and what to do, and quotes messages as the program shows them. Parts that were never tried on real hardware say so.

## The picture is black {#black-picture}

Check the simple things first. Is Blackout on, the key `B` toggles it? Is the Master level at zero? Is the layer opacity at zero or the layer on bypass? Is the cell really playing? If the output window is black but the Output panel is not, check the output settings, the test pattern and the display. If OUTPUT BLACK stands in the menu bar, the output watch found it, see [Output and memory watch](#performance/perf-watch).

## Start-up {#trouble-start}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| The window does not open and the program ends at once | The graphics driver gave no OpenGL 3.3 context. The log says Could not create a window with an OpenGL 3.3 core context | Update the graphics driver. A software OpenGL driver works too, but slowly. NyrexVJ shows no message window, so read the log. |
| The window is off screen or the panels are in a mess | A saved position or layout does not fit the screen | See [If the layout or a setting file is damaged](#interface/interface-recovery) and the reset options in [Start options](#cli/cli-common). |

## Picture, outputs and projectors {#trouble-picture}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Could not open the output window | The system refused the window. The log says Could not create the output window | Read the log and open the output again. |
| Output display missing in the status bar, Display missing on the output page | The screen or projector of an output is not connected or sits at another place | Connect it again. The output waits in a window and goes fullscreen again when the display is back. With two identical displays and only one connected, one output waits and Two outputs are on the same display can appear. Unplugging a real display or projector was never tried. |
| Tearing or repeated frames on some outputs | The outputs sit on screens with different refresh rates, and the software frame lock cannot keep them in step. NyrexVJ does not control a genlock | Use screens with the same refresh rate for outputs that must run together. |
| Surfaces of a 3D mapping hide each other in the wrong order | The output window got no depth buffer from the driver and draws the surfaces in list order. The 3D mapping block shows an orange line and the log says so | Put the surfaces in order from back to front. No driver was seen to give a window without a depth buffer. |
| The picture stays black or still after the graphics driver restarted | A driver reset, for example a Windows driver timeout | Restart NyrexVJ and continue from the autosave. Next time Detect graphics driver resets and Watch the output picture can restart or report it, see [Frame rate and budget](#performance/perf-frame). A reset on a real graphics card was never provoked. |

## The visuals do not react to the music {#no-reaction}

Choose an audio source in the Audio input section of the Status window. The meters must move. If they do not, the window says that no sound arrives on this device. Play something on the chosen output, or pick another source. Then check that a layer, the master or an effect has a band set with an amount above zero. Without a source the clips follow the BPM clock. If the window says The audio device is no longer available, the device was unplugged or taken by another program, so pick it again. The demo signal shows whether the clips react at all. See [Audio and music](#audio).

## OBS shows nothing {#obs-nothing}

Spout works on Windows only. Tick Send to OBS via Spout, install the obs-spout2-plugin, add a Spout2 Capture source in OBS and pick the sender. If it is black, check the sender name. As an alternative open the output window and capture it, or use NDI.

## Network streams, NDI and cameras {#trouble-streams}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| NDI runtime not found. See Settings, Output. | The NDI runtime is not installed or not found | Install the NDI runtime with Download NDI Tools. NDI was never run with the real runtime. |
| Network streams are not available | The FFmpeg libraries are missing | Set up FFmpeg, see [FFmpeg](#video/ffmpeg). |
| The four stream clips stay empty | Allow network stream inputs is off, as it is at the start | Tick it only if you want to receive RTSP, SRT or UDP video. |
| A listener address is refused | A udp:// or srt:// listener address without a host would open a port on every network card | Use an address such as 127.0.0.1, or tick Listen on all network addresses. |
| Network output could not be started, or Connection failed, trying again in 5 s | FFmpeg is missing (FFmpeg is needed for network output and was not found.) or the receiver cannot be reached | Set up FFmpeg, check address, port and firewall of the receiver. NyrexVJ tries again by itself. |

Network streams were only run on one computer against test senders and FFmpeg. SDI has no output. See [Live sources: Spout, NDI and cameras](#live-sources).

## A video does not play {#video-no-play}

Video needs the FFmpeg libraries. Look at the Clip window. If it says that FFmpeg is missing, use Set up FFmpeg. If the video plays slowly, look at the video monitor in Settings, Performance, and try a HAP version of the file.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| FFmpeg is missing or incomplete. | The FFmpeg libraries are not found | Use Set up FFmpeg, see [FFmpeg](#video/ffmpeg). |
| The file of this clip is missing. The clip stays in the project and plays again as soon as the file is back. | The file was moved or renamed, or its drive is not connected | Put the file back, or link it again with the [media manager](#video/media-manager). It finds missing and duplicate media and never deletes or moves anything. |
| A video ends too early | The file is cut short | Cut test files give a message. Damaged files from real sources were not tried, so copy or convert the file again. |
| A Dolby Vision or HDR10+ file looks wrong | The Video monitor only detects and names them. The base layer plays and the extra data is ignored | Convert the file to HDR10 (PQ, BT.2020) or to SDR before the show. |

## A video looks flat and grey {#hdr-flat}

The file is probably HDR, and the video monitor in Settings, Performance says so. Switch on Tone map HDR videos to SDR in Settings, Performance, Colour and keep Convert video colours on the graphics card on. If it still looks wrong, change Reference white and Video peak, or convert the file to SDR before the show. The option is on in a new installation, but a settings file from an older version keeps it off, so switch it on yourself. It only acts while the graphics card converts the colours, so HAP videos and videos that the processor converts stay flat.

## A shader does not compile {#shader-error}

The Clip window shows the message with the line number of your file. Fix the file and save it, NyrexVJ reloads it. The last working version keeps playing until then.

## MIDI or OSC does nothing {#control-nothing}

For MIDI, pick the device under Device and check that the controller is not used by another program. On Linux check that it appears in `aconnect -l`. For OSC tick Receive OSC messages, use port 9010 and allow the program in your firewall if the sender is another computer. The Settings page shows the last message that arrived. For DMX check that Receive DMX over Art-Net is ticked, that the port is right and that the desk sends to this computer and not to another one. The window shows how many packets arrived.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| NyrexVJ could not open this MIDI port | The port is gone, or another program has it open exclusively | Connect the controller again, close the other program or choose another port. |
| The web page does not load | The web interface is off until you turn it on, and every request needs the token | Tick Turn on the web interface and use the token shown there. |
| A guest shows could not sign in, is locked out for a minute or uses a version that does not fit | The invitation or key does not fit, too many wrong tries, or the other computer has another version | Send a new invitation. Both computers need the same version. See [Collaboration](#control/control-collab). |

## Recording {#trouble-recording}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| FFmpeg is needed for recording and was not found. | No FFmpeg | Set up FFmpeg, see [FFmpeg](#video/ffmpeg). |
| No video format works on this computer with this FFmpeg. | The FFmpeg build has no encoder that NyrexVJ can use | Use another FFmpeg build, for example the one NyrexVJ sets up. |
| This format cannot hold sound. | The chosen format has no sound track | Choose another format or switch the sound off. |
| Recording could not be started, or Recording failed | The page and the log name the reason: the log line starts with Recording failed | Read that line. See [Recording](#recording). |

## Updates {#trouble-updates}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Automatic updates are not available on this system | On Linux the updater needs `libcurl.so.4` | Install libcurl, or use Open download page and install by hand. |
| You want the old version back | A new version has a problem | Settings, Updates, Versions: Load version list, pick the version, Go back to version, Restart now. Your settings are copied first. Your data folder stays as it is, but an older version reads files of a newer one only as far as it knows them. |
| The version list is empty or says that GitHub refused the request | Too many requests in a short time, or no connection | Try again later. Without the list use Open download page and take the release by hand. |

The updater of Windows was not tried. See [Updates](#install/updates-intro).

## Plugins {#trouble-plugins}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Safe mode: the plugin was running when NyrexVJ crashed. | The crash report named the plugin, and it is listed in `plugins/disabled.json` | Deal with the cause, then press Enable again. |
| Failed, or A failed plugin stays switched off until NyrexVJ is restarted. | The plugin was too slow, hung or failed and was switched off for this session | Update or remove the plugin and restart NyrexVJ. With Run in its own process only that process is stopped. |
| This show needs the plugin, which is not available here | The plugin is not installed on this computer | Install it. The show opens, and the clip stays empty. |

Plugin video effects were never run on a graphics card. See [Plugins](#plugins).

## 3D models {#trouble-models}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| A model does not load | The file is damaged, too large or uses an unsupported feature | The tooltip of the clip and the log name the reason. See [Limits that protect the show](#models/model-limits). |
| The video below a transparent 3D layer disappears when you add an effect | a light effect (Glow, Light Rays and others) throws light into the empty area, or a smear or echo effect repeats the object there | Put the effect on a layer below or on the master chain, or use an effect that keeps the transparent area. |

## Sync and timeline {#trouble-sync}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| A follower cannot change the show | Followers only send greetings, time pings and requests to resend. The master sends beat, tempo, timecode and the show state | Change the show on the master. Media files are never sent, so every computer needs its own copy. |
| The timeline or the cue list is missing after you went back to an older version | A file with a newer format is refused like a damaged file and kept as `timeline.json.damaged` or `cues.json.damaged` | Look in the data folder, see [Copies the program makes](#files/data-copies). |

Two computers were not synchronised on real hardware, and NyrexVJ has no genlock. See [Show sync and timecode](#sync) and [The show timeline](#timeline).

## Stage, DMX and VRChat {#trouble-stage}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| A VRChat value seems to be ignored | VRChat only reports values that changed, so a missing name does not prove that it was rejected | Close any other program that listens on port 9001, because only one can. |

DMX fixtures, a real Denon device with StageLinq and the Unreal plugin were never tried. See [Stage: DMX, VRSL and VRChat](#stage).

## Settings and files {#trouble-files}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Settings or presets are missing after you went back to an older version | A newer version wrote them | NyrexVJ keeps a copy such as `settings.json.from-<release>` next to the file. See [Copies the program makes](#files/data-copies). |
| The shortcuts could not be saved, or The file cannot be written, maybe another program has it open | The file is read only or open in another program | Close the other program and check the rights of the data folder. |
| A preset, a profile or a library file could not be read | The file is damaged | The program keeps a copy next to it, for example `fixtures.json.damaged`, and goes on with the defaults. |

## The program crashed {#crash}

NyrexVJ saves the session every 30 seconds. After a crash the next start opens the window Recover your work, which says NyrexVJ crashed. A crash report was saved, or No crash report was written when the program was ended from outside, for example by a power cut. Pick an autosave with Restore selected, or choose Start fresh.

## Collecting a report {#trouble-report}

The bug report form on GitHub asks for the version of NyrexVJ, what happened, your system and graphics card, and the report file or the end of the log. Settings, Problem report puts it together for you.

- **This computer** lists the version, the system, the processor, the memory, the graphics card with its OpenGL version, whether FFmpeg is loaded, the audio source and the data folder.
- **Problems** counts the errors and warnings in the log of this session and shows the last of them in red and yellow. It also says when the last session ended with a crash. Open log file shows the log in the file manager.
- **Report for GitHub** has a box for what happened. Create report file writes a text file into the `reports` folder of the data folder with all of the above, the crash report of the last session, the end of the previous log and the end of this log. Your home folder becomes `~`, your user name becomes `[user]`, and secrets become `[hidden]`. Show file shows it, Copy text copies it, and Report on GitHub opens a new bug report with the version and the system filled in and shows the file, so that you can drag it into the issue.

Read the file before you upload it. Names of your files, clips and folders outside the home folder stay in it.

Without the program, or if it does not start, collect the same by hand:

1. Open the data folder with File, Open data folder.
2. Take the end of `nyrexvj.log`. After a crash take `nyrexvj.previous.log` too, because the next start renames the old log to it and replaces an older one.
3. After a crash the window Recover your work shows the crash report and the end of the previous log under Details for bug reports. Copy details copies them.
4. For a video problem press Copy video path report (Settings, Performance, Videos). For a Mixxx problem press Copy diagnostics (Settings, Sync, Mixxx).
5. Look through the text before you post it. Secrets are replaced by `[hidden]`, but the names of your files and folders are not, see [Log, crash report and what to send](#files/data-logs).

NyrexVJ sends nothing by itself. Post the text or the file at [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues).

## Questions that come up {#faq}

Is it free? Yes. NyrexVJ is open source under the MIT license.

Does it need the internet? Only to check for updates and, when you press the button, to download FFmpeg, the AI model of person detection or the depth model. Everything else works offline, and nothing from your computer is sent.

Does it run on macOS? Yes, since 0.130 on macOS 11 or newer, with Apple silicon and with Intel. There are builds for Windows, Linux and macOS. The build service compiles and tests all three and starts the Linux and macOS builds. Nobody has run the Windows or the macOS build on a real computer yet. [macOS](#install/macos) says what works how.

Can I use it with VRChat? Yes, send the picture to OBS or capture the output window, and use the VRChat parameters of the Stage page if you want. Spout is Windows only.

Why do the clip names stay in English? So they match what other VJ programs call them.

# The command line {#cli}

NyrexVJ can be started with options, from a terminal or from a shortcut that has them after the program name. A few are useful in daily work, for example to start a show in a fixed state. Most run self tests, measurements and screenshots. This chapter lists every option the program knows, in groups.

## How options work {#cli-how}

Write the options after the program name, separated by spaces. An option with a value takes the next word, so put a name with spaces in quotes. A few options have an optional value, for example `--manual` or `--creator`. They take the next word only when it does not start with a minus sign.

An option the program does not know is ignored, and so is an option that needs a value but stands last on the line. The one exception is `--library-kind`: a wrong value stops the start with a line in the log and exit code 2. A file name without an option is opened as a ResoPort archive, see [ResoPort](#presets/resoport).

Some options use environment variables. They are set before the program starts, not given as options:

| Variable | Effect |
| --- | --- |
| `NYREXVJ_DATA_DIR` | Use this folder as the data folder, see [Where it is](#files/data-where). Use it for every test run, so your own settings stay untouched |
| `NYREXVJ_FFMPEG_DIR` | Look for the FFmpeg libraries in this folder first |
| `NYREXVJ_NO_FFMPEG` | Set it to any value to run as if FFmpeg were not installed |
| `NYREXVJ_NDI_LIB` | Path of the NDI runtime library to load instead of the installed one |
| `NYREXVJ_PULSE_LIB`, `NYREXVJ_ALSA_LIB`, `NYREXVJ_CURL_LIB` | Linux: name or path of the PulseAudio, ALSA or libcurl library to load instead of the standard one |
| `NYREXVJ_UITEST_SHOTS` | With `--interface-uitest`: a folder where the screenshots of the run are kept |
| `NYREXVJ_REQUIRE_VIDEO` | With `--color-selftest` and `--flow-selftest`: fail instead of skipping the video checks when FFmpeg is missing |

## Start options {#cli-common}

These options change how the show starts. Most apply for this run only.

| Option | Effect |
| --- | --- |
| `--preset NAME` | Load a factory or user preset on start. A name that is not found is written to the log |
| `--fresh` | Ignore the saved session and start with the default show |
| `--decks A,B,C` | Fill decks 1, 2, 3 and so on (up to 16) with these factory looks. The first one also fills the layers and the master. A name that is not found is skipped and written to the log |
| `--clip NAME` | Start with an empty deck that plays only this clip |
| `--effect NAME` | Put this effect into the first master effect slot |
| `--column N` | Trigger column N (1 to 8) after the start |
| `--transition NAME` | Transition type for deck changes. A transition file of your own is given as `Transition: <file name without extension>` |
| `--transition-seconds S` | Length of that transition in seconds |
| `--resolution IDX` | Picture resolution by its place in the list of Settings, Output, Quality: 0 is 960 x 540, 1 is 1280 x 720, 2 is 1920 x 1080, 3 is 2560 x 1440, 4 is 3840 x 2160 |
| `--quality 0\|1\|2\|3` | Layer resolution for this run: 0 Full quality, 1 Balanced, 2 Performance, 3 Automatic |
| `--lang CODE` | Start in this language: en, de, es, fr, it, pt, nl, ja, pl, ru, tr, sv, cs, da, ko, zh or the code of a language file |
| `--audio-demo` | Use the demo audio signal |
| `--osc-port N` | Listen for OSC on port N even if OSC is switched off in the settings |
| `--ndi NAME` | Start the NDI sender with this name |
| `--venue NAME\|PATH` | Load a saved venue setup on start, by its name from the venues folder or by the path of a venue file |
| `--no-update-check` | Skip the update check. It also keeps Open the output window on start from taking effect, so use `--output` for that |
| `--no-plugins` | Switch plugins off for this run |
| `--welcome` and `--no-welcome` | Force or skip the welcome screen |
| `--gpu-particles [0\|1]` | Switch the experimental GPU particles on (no value or 1) or off (0). The setting is kept like any change in Settings |
| `--reset-layout` | Set the saved window layout aside as `layout_v9.ini.bad` and build the default layout, for a window that can no longer be used |
| `--reset-interface` | Like `--reset-layout`, and also set the shortcuts file aside and reset interface size, display scale, contrast, keyboard navigation and the remembered window size and position |
| `--check-shaders` | Compile every shader and exit with code 1 if one fails |
| `--crash-test` | Crash on purpose one second after the start, to try the crash recovery. Never use it in a show |
| `--after-crash` | Set by NyrexVJ itself when it starts again after a crash: it waits, loads the last autosave and says so |
| `--restart-delay S` | With `--after-crash`: wait S seconds (0 to 120) before the window opens |
| `--restart-count N` | With `--after-crash`: the number of restarts in a row; from 5 on there is no further automatic restart |

> Note: `--no-prewarm`, `--video-mode`, `--no-hap-direct` and `--no-gpu-convert` are not start options. The program reads them only in the benchmarks and self tests (see [Tests and measurements](#cli/cli-tests)), where they change the video path for the run. In a normal start they do nothing.

## Windows and views {#cli-windows}

These options open a window or a page on start. They are handy for screenshots and for finding a layout again.

| Option | Effect |
| --- | --- |
| `--output` | Open the output windows on start |
| `--output-pattern` | Show the test pattern on all outputs |
| `--select-output N` | Show the tab of output N (1 to 4) in the Output settings |
| `--settings IDX` | Open Settings on page IDX, counted from 0 in the order of the page list: 0 General, 1 Appearance, 2 Audio, 3 Output, 4 Recording, 5 Control, 6 Stage, 7 Sync, 8 Updates, 9 Shortcuts, 10 Performance, 11 Plugins, 12 About |
| `--tab IDX` | Bring a tab or window to the front: 0 Presets, 1 Library, 2 the Audio window, 3 the Master window, 4 the Status window |
| `--trigger-tab` | Bring the Trigger window to the front |
| `--select-layer N` | Select layer N (1 to 4) |
| `--library-mode N` | Start with the library on page N: 0 Clips, 1 Effects, 2 Assets |
| `--library-kind N` | Start with the clip list of the library on kind N, from 0 (All) to 11 (Routing). Another value, a text or no number is refused with a line in the log and exit code 2, and no window opens |
| `--manual [ID]` | Open this manual on start, at the chapter ID or at `ID/section-id` if you give one, for example `--manual outputs` |
| `--timeline` | Open the show timeline window on start |
| `--show-packages [0\|1]` | Open the Show package window on start, on the Export tab (0, the default) or the Import tab (1) |
| `--community-packages [0\|1\|2]` | Open the Community packages window on start, on the Installed tab (0, the default), the Install tab (1) or the Create tab (2) |
| `--generators [0\|1]` | Open the Text and particles window on start, on the Text tab (0, the default) or the Particles tab (1) |
| `--generator-select NAME` | With `--generators`, open that built-in particle clip or saved file |
| `--chains [0..4]` | Open the Effect chains window on start for layer 1 to 4 (0 to 3) or the master (4). `--chain-select NAME` selects a chain in it |
| `--creator [NAME]` | Open the Clip Creator on start, with the built-in scene of that name if you give one |
| `--node-editor [NAME]` | Open the node effect editor on start, with the effect NAME if you give one |
| `--shader-editor [FILE]` | Open the shader editor on start, with a file of the shaders folder if you give one, otherwise with a template |
| `--routing-demo` | Build a small example with route clips and open the Video routing window, for screenshots |
| `--demo-update STATE` | Show the update card as `available`, `downloading`, `ready` or `later`, without a real update |
| `--spout-test-pattern` | Offer a fake Spout sender called Test Pattern, to try the Spout input without Windows |

## Packages and ResoPort {#cli-packs}

These commands work on files, start no window and exit when they are done. Community packages are described in [Community packages](#presets/community-packages), ResoPort in [ResoPort](#presets/resoport).

| Option | Effect |
| --- | --- |
| `--pack-build FOLDER FILE` | Build a community package from a folder and exit. `--pack-overwrite` replaces an existing file |
| `--pack-info FILE` | Show what a community package holds and whether it could be installed, and exit |
| `--pack-install FILE` | Install a community package and exit. `--pack-accept-plugin`, `--pack-allow-downgrade`, `--pack-keep-mine` and `--pack-replace` give the consent or the choice they name where it is needed |
| `--pack-remove ID` | Remove an installed community package and exit |
| `--pack-file FILE` | Open the Community packages window on its Install tab with this file |
| `--resoport-inspect FILE` | List the entries of a ResoPort archive without importing anything and exit. Exit code 0: listed, 1: the file cannot be read, 2: read but not listed |
| `--resoport-check FILE` | Read a ResoPort file, build the same preview as the import window, write the report as JSON and text to the folder `resoport-reports` of the data folder and exit. It imports nothing. Exit code 0: report written, 1: file or report failed |
| `--resoport-media FOLDER` | With `--resoport-check`: another folder to search for the media. You can give it several times |
| `--resoport-out FOLDER` | With `--resoport-check`: write the report to this folder instead |

## Self tests {#cli-selftests}

A self test runs a part of the program in the real engine, writes what it found to the log and exits with code 0 when all went well and with code 1 when something failed. Most take `--bench-out FILE.json` for a written result. Several need a window system, so on a computer without a screen use a virtual display. Tests that write files use a temporary data folder, or ask you to set `NYREXVJ_DATA_DIR`. They were run on software OpenGL. They prove the logic of the program, not the speed or the drivers of a real graphics card.

| Option | Effect |
| --- | --- |
| `--record-selftest` | Send a test picture through the real recording and check what reaches the encoder |
| `--api-selftest` | Test the web interface and the REST API through the real engine |
| `--plugin-selftest FOLDER` | Load the plugin in FOLDER through the real engine and check a modulation source and an image source. `--plugin-isolated` runs the plugin in a process of its own and, on Linux, stops that process from outside during the test to check that the plugin comes back |
| `--live-selftest` | Play a test source through the live path |
| `--stream-selftest SPEC` | Receive a network stream through the real engine and check the first picture, a stop and return of the sender and the release afterwards. SPEC is an address, optionally after `low@`, `balanced@` or `smooth@`; `reject@ADDRESS` expects the stream to be refused. It needs a sender, see docs/STREAMS.md |
| `--stream-out-selftest SPEC` | Send the output as a network stream and check the picture at a receiver, for example `"balanced@srt://127.0.0.1:9000\|seconds=6"`. It needs a receiver, see docs/STREAM_OUTPUT.md |
| `--shader-selftest [FRAMES]` | Draw the Shader 2.0 and ISF test shaders through the real engine. With FRAMES it also times a few shaders |
| `--gpu-particle-selftest [FRAMES]` | Check the GPU particles against a processor reference. With FRAMES it adds a benchmark of 16,384 to 1,048,576 particles at 1080p and 4K |
| `--gpu-diag-selftest [FRAMES]` | Check the memory budget, the pressure steps and the upload counter with eight large images that it imports and removes again. With FRAMES it compares the frame time with the budget off and on |
| `--mix-selftest [FRAMES]` | Check the mixer: bus A and B, fader curves, half transparent layers, add and subtract and the layer transitions |
| `--transform-selftest [FRAMES]` | Check clip and layer transforms (position, scale, rotation, anchor) with pixel checks |
| `--transport-selftest` | Check the clip transport with a free beat clock: next clip, play head, scheduler and launch quantize |
| `--perf-selftest` | Check that feedback trails fade the same at different frame rates. A check that cannot run on your renderer is reported as not run |
| `--output-selftest` | Draw a test picture through the real output window (slices, masks, colour, black level, warp, NDI per output against a fake library when `NYREXVJ_NDI_LIB` points to it) and check the pixels |
| `--color-selftest [FOLDER]` | Check the colour paths: window depth, the colour stage with a LUT, HDR tone mapping against a computer model and the HDR test clips of FOLDER (default `tests/data`). The video checks are skipped without FFmpeg unless `NYREXVJ_REQUIRE_VIDEO` is set |
| `--flow-selftest [FOLDER]` | Check optical flow through the real player with the four `test_flow_*.mp4` clips of FOLDER (default `tests/data`). It needs FFmpeg |
| `--person-selftest` | Check person detection with computer-made camera pictures. It needs no camera and no files |
| `--video-selftest FOLDER` | Play every video of FOLDER through the graphics card path and through the processor path and compare the pictures. Use `--video-mode`, `--no-hap-direct`, `--no-gpu-convert` and `--no-prewarm` to change the path |
| `--scene-selftest FOLDER` | Draw the test models of FOLDER and the built-in scenes through the real renderer and check the pixels |
| `--generator-selftest`, `--shader-editor-selftest [FRAMES]`, `--routing-selftest [FRAMES]` | Check text and particle clips, the shader editor or video routing and exit, with a number of frames after it for a benchmark and `--bench-out FILE.json` for the result |
| `--shader-editor-uitest` | Drive the shader editor with real key and mouse events and exit with code 0 or 1 |
| `--interface-uitest` | Drive the interface with real key and mouse events (workspaces, shortcuts, sizes, high contrast, keyboard navigation, window sizes up to 3440x1440) and exit with code 0 or 1. Use `NYREXVJ_DATA_DIR`. It fails when two items of one window share an ID |
| `--id-audit` | Count interface items whose ID occurs twice in one window and frame, write the result to the log when the program ends and exit with code 1 if there is one. It needs a build with the interface library hooks on, which is the default |
| `--netsync-selftest` | Check the network sync in both roles with a lossy relay. It replaces the key file for the run and puts it back, so use `NYREXVJ_DATA_DIR` |
| `--netsync-report FILE`, `--failover-report FILE`, `--failover-takeover-at N` | Test helpers: write a JSON report of the network sync or of hot standby (the second one about twice a second and when the program ends), or ask for a takeover by hand N seconds after the start and confirm it 0.7 seconds later |
| `--failover-selftest` | Check hot standby with a simulated primary. It uses a temporary data folder |
| `--pixelmap-selftest` | Check the pixel mapper, including a live run against a UDP receiver (Art-Net header, universes, colours, colour order, blackout). It uses a temporary data folder |
| `--stagesim-selftest` | Check the stage simulator, including projectors that add up, edge blending, an LED wall fed by the pixel mapper and time and video memory at three sizes. It uses a temporary data folder |
| `--stagetool-selftest` | Check the VRChat stage toolkit with fake Art-Net nodes and a simulated VRChat over the loopback. It uses a temporary data folder |
| `--djshow-selftest` | Check the DJ show with a simulated MIDI clock. It keeps its show file in a temporary folder and leaves your own sets alone |
| `--offline-selftest` | Check the offline render (identical frames for the same show, a cancelled job, a write error, 1080p and 4K, memory over several jobs). It writes to a temporary folder and leaves your own queue alone |
| `--collab-selftest` | Check the live collaboration with a real TCP port (host, editor, viewer, a wrong invitation, an outage, timed round trips). It uses a temporary invitations file and leaves your own settings alone |
| `--modal-selftest` | Check that the engine and the interface keep running when the system takes the program's loop away, as Windows does while you drag the window or keep a menu open. It runs for six seconds unless `--run-seconds` says otherwise |

## Tests and measurements {#cli-tests}

These options make a run short and repeatable. The self tests and benchmarks are built on them, and you can use them for your own checks, for example a screenshot of a look. The tests and their numbers are described in docs/TESTING.md and docs/PERFORMANCE.md.

| Option | Effect |
| --- | --- |
| `--frames N` | Run N frames at a fixed step of 1/60 second, then exit. It also skips the update check and the welcome screen, unless you give `--welcome` |
| `--screenshot FILE.png` | With `--frames`, save the window as a PNG file |
| `--dump-output FILE.png` | With `--frames`, save the engine output as a PNG file |
| `--dump-outputs PREFIX` | With `--frames` and `--output`, save every open output window as `PREFIX1.png`, `PREFIX2.png` and so on |
| `--dump-at FRAME:FILE.png` | Save the engine output as a PNG file at that frame |
| `--switch-deck FRAME:DECK` | Switch to deck DECK (1 to 16) at that frame |
| `--midi-inject FRAME:STATUS:D1:D2` | Feed one MIDI message, given as four numbers, to the mappings at that frame |
| `--run-seconds N` | Close the program after N seconds of real time |
| `--frame-report SECONDS` | After SECONDS write the frame time statistics of the frame rate limiter to the log (frames, average, median, 95th and 99th percentile, longest frame, idle time of the limiter) and exit |
| `--bench-out FILE.json` | Write the result of a self test or benchmark to this file as JSON |

A screenshot of a look, without touching your own settings:

```
NYREXVJ_DATA_DIR=/tmp/shots NyrexVJ --fresh --preset "Starfield" --frames 120 --screenshot look.png
```

Exit codes:

- 0: all went well.
- 1: a check failed, a file could not be written, or `--check-shaders` found a shader that does not compile.
- 2: an option value was refused (`--library-kind`), `--bench-budget` was exceeded, `--soak-watch strict` raised an alarm, or `--resoport-inspect` read a file it could not list.

## Benchmarks {#cli-bench}

A benchmark measures, prints its numbers and exits. It does not judge them. On a computer without a graphics card these numbers come from a software renderer on the processor. They show how the program changes between builds and say little about a real card.

| Option | Effect |
| --- | --- |
| `--bench-scene LAYERS:FRAMES[:CLIP]` | Measure frame times and memory with LAYERS (1 to 4) layers playing CLIP |
| `--bench-comp FRAMES` | Measure the loaded show (processor submit time, graphics time and total frame time) over FRAMES frames |
| `--bench-budget MS` | With `--bench-comp`, exit with code 2 when the average frame time is above MS |
| `--bench-all` | With `--bench-comp`, measure every factory look one after another |
| `--profile` | With `--bench-comp`, time every render pass on its own and add the table to the JSON result |
| `--bench-shaders FRAMES` | Measure the graphics time of every clip alone and of every effect alone over FRAMES frames and print the most expensive ones |
| `--bench-nodes FRAMES` | Compare four node graphs with hand written effects (compile time, effect time, pixels, macro check) over FRAMES frames. It exits with code 1 on an error |
| `--bench-memory` | Report the size of the render targets while idle, during and after a deck transition and for each render quality |
| `--bench-video SECONDS:CLIP1,CLIP2` | Measure processor time, decode time, upload time and video memory of the listed video clips playing for SECONDS |
| `--bench-switch SECONDS:CLIP1,CLIP2,...` | Switch between the listed video clips (at least two) in layer 1 and count empty frames and the time to the first picture |
| `--bench-live SECONDS:camera:SOURCE` | Measure a camera (a device such as `/dev/video0`, or `lavfi:testsrc2=size=1280x720:rate=30` for a test source): source rate, upload time, latency, processor time and video memory. `SECONDS:ndi:NAME` measures an NDI source, `SECONDS:stream:[PROFILE@]ADDRESS` a network stream (`rtsp://`, `srt://` or `udp://`; PROFILE is `low`, `balanced` or `smooth`) |
| `--bench-convert RUNS:FILE1,FILE2` | Convert the listed DXV videos to HAP RUNS times without a window and print time, decode and encode time, frames per second and size. `--convert-format auto\|hap\|hap_alpha\|hap_q` picks the format, `--convert-keep DIR` keeps the last copy |
| `--bench-record [LIST[:FRAMES]]` | Record the output in every format of LIST (`all` or names such as `h264,prores,hap`) for FRAMES frames and print the capture time on the render thread, the encoder time, dropped frames and bit rate |
| `--bench-api [FRAMES]` | Measure the frame time with the web interface off, idle, with polling clients and under a flood of requests. 240 frames if you give none |

The video benchmarks and `--video-selftest` read four more options for the run: `--video-mode auto\|hardware\|software` picks the video decoder, `--no-hap-direct` switches off the compressed HAP upload, `--no-gpu-convert` switches off the colour conversion on the graphics card and `--no-prewarm` stops preparing the next clip of each layer. They are the same switches as on the Performance page, and they apply to the run only.

## Long runs {#cli-soak}

A soak run plays the program like a show for a given time and samples what happens. It is made to find slow leaks, a creeping frame time and a picture that goes black or freezes, and it is meant for a computer you test on, never for a show.

| Option | Effect |
| --- | --- |
| `--soak SECONDS[,FPS[,SCENARIO[,SIZE]]]` | Run in real time for 5 to 86,400 seconds at FPS frames per second (30, 60, 90, 120 or 144, 60 if you give none). It changes the look every 20 seconds, switches between two decks every 7 seconds and cycles the render quality every 11 seconds. It samples frame time, processor use, memory, the graphics estimate, threads and handles, and reports growth when the run lasts at least 60 seconds |
| `--soak-media FOLDER` | With `--soak`: instead of changing looks, copy the pictures, videos and 3D models of FOLDER into the data folder, launch and clear them on a timer, and count a clip that fails while it should play. It refuses to run unless `NYREXVJ_DATA_DIR` points to a scratch folder |
| `--soak-watch off\|strict\|KEY=VALUE,...` | With `--soak`: the picture watch is on by default. `off` switches it off, `strict` ends the run with code 2 on an alarm, and a list of keys sets the thresholds: `black-luma`, `black-peak`, `black-seconds`, `freeze-diff`, `freeze-seconds`, `freeze-clock`, `stall-seconds`, `grace-seconds` and `interval` |
| `--soak-fault KIND@START[:SECONDS],...` | With `--soak`: inject a fault to test the picture watch. Kinds: `stall` (the render loop sleeps), `black` (the output texture is cleared), `freeze` (the picture is no longer drawn), `blackout`, `fade` (master level down and up) and `still` (the engine is paused). The last three are no faults and must not raise an alarm |

With a SCENARIO the soak measures four layers instead of changing looks. The scenarios are `baseline` (four layers, no effect), `layer-transition` (all four layers change clip every 2 seconds with a fade of 1 second), `effects`, `effect-blend`, `feedback` and `feedback-time`. The SIZE is `540`, `720`, `1080`, `1440`, `2160` or `4k`, or a width and height. The report then gives the work time and the graphics time of a frame as P50, P95 and P99.

The result goes to `--bench-out`. The soak itself does not fail because frames were slow, since that depends on the machine. Whether a run passes is judged by scripts/release_gate.py. The picture watch and its numbers are explained in [Output and memory watch](#performance/perf-watch) and in docs/LIVE_RELIABILITY.md.

> Warning: `--soak-fault` and `--crash-test` break things on purpose. Use them only on a computer that is not running a show.

# Languages {#languages}

This chapter lists the languages NyrexVJ speaks, shows how to switch between them, says what always stays English and explains how to add a language of your own.

## Built-in languages {#lang-built-in}

NyrexVJ has 45 fully translated interface languages: the sixteen it started with and 29 more, see [More languages](#languages/lang-more). English is the default.

| Code | Language | How the texts were made |
| --- | --- | --- |
| `en` | English | The texts in the program itself |
| `de` | Deutsch | The reference table that the other languages follow key for key |
| `es` | Español | Machine assisted, not reviewed by a native speaker |
| `fr` | Français | Machine assisted, not reviewed by a native speaker |
| `it` | Italiano | Machine assisted, not reviewed by a native speaker |
| `pt` | Português | Machine assisted, not reviewed by a native speaker |
| `nl` | Nederlands | Machine assisted, not reviewed by a native speaker |
| `ja` | Japanese | Machine assisted, not reviewed by a native speaker, needs a system font |
| `pl` | Polski | Machine assisted, not reviewed by a native speaker, needs a system font with the letters |
| `ru` | Russian | Machine assisted, not reviewed by a native speaker, needs a system font with the letters |
| `tr` | Türkçe | Machine assisted, not reviewed by a native speaker, needs a system font with the letters |
| `sv` | Svenska | Machine assisted, not reviewed by a native speaker |
| `cs` | Czech | Machine assisted, not reviewed by a native speaker, needs a system font with the letters |
| `da` | Dansk | Machine assisted, not reviewed by a native speaker |
| `ko` | Korean | Machine assisted, not reviewed by a native speaker, needs a system font |
| `zh` | Chinese (simplified) | Machine assisted, not reviewed by a native speaker, needs a system font |

All languages except English and German were translated with machine help and have not been reviewed by native speakers yet. Wrong or awkward wording is a bug. Corrections are welcome on [NyrexVJ on GitHub](https://github.com/MarlonXDev/NyrexVJ), as a pull request or as an issue with the text and the better translation.

## More languages {#lang-more}

Besides the sixteen built-in languages, NyrexVJ has 29 more. Since 0.124.0 they are translated as fully as the others, every text of the program, and the website is available in the first 23 of them. Azerbaijani, Kazakh, Albanian, Armenian, Georgian and Belarusian came in 0.126.0; their website pages do not exist yet. Languages written from right to left or with joined letters (Arabic, Hebrew, Hindi, Thai) are not offered, because the interface cannot draw them correctly.

| Code | Language | Font |
| --- | --- | --- |
| `uk`, `bg`, `sr` | Українська, Български, Српски | Needs a system font with Cyrillic |
| `el` | Ελληνικά | Needs a system font with Greek |
| `hu`, `ro`, `sk`, `sl`, `hr` | Magyar, Română, Slovenčina, Slovenščina, Hrvatski | Needs a system font with the letters |
| `lt`, `lv`, `et` | Lietuvių, Latviešu, Eesti | Needs a system font with the letters |
| `vi` | Tiếng Việt | Needs a system font with the letters |
| `az`, `kk`, `be` | Azərbaycan, Қазақ, Беларуская | Needs a system font with the letters or Cyrillic |
| `hy`, `ka` | Հայերեն, ქართული | Needs a system font with Armenian or Georgian |
| `sq` | Shqip | Built-in font |
| `zh-tw` | 繁體中文 (Chinese, traditional) | Needs a system font, like Chinese |
| `fi`, `nb`, `is` | Suomi, Norsk bokmål, Íslenska | Built-in font |
| `ca`, `af` | Català, Afrikaans | Built-in font |
| `id`, `ms`, `fil`, `sw` | Bahasa Indonesia, Bahasa Melayu, Filipino, Kiswahili | Built-in font |

All of them were translated with AI and have not been checked by native speakers. When you pick a language other than English or German, Settings, General and the welcome window say so in that language. Corrections are welcome on GitHub, as for the other languages.

**Searching the list.** Every language list, in Settings, in the Help menu and in the welcome window, has a search field at the top. Type a part of the name in its own letters, the English name or the code, for example `German`, `ja`, `Suomi` or `中文`, and only the matching languages stay. `Enter` takes the first one.

Arabic, Hebrew, Persian, Hindi and Thai are not offered. The interface toolkit of NyrexVJ cannot draw text from right to left or join letters the way these scripts need, and a half working translation would be hard to read.

## Choosing the language {#lang-choose}

You can change the language in three places. The change applies at once and is saved for the next start.

1. Settings, General, the box under Language.
2. Help, Language.
3. The box at the top right of the welcome window.

To start in one language for a single run, add `--lang` and a code, for example `--lang de`. See [Start options](#cli/cli-common).

The manual follows the interface. With a German interface you see the German manual, with every other language the English one, and the manual window adds a line under the contents that says so. The web page of the web interface chooses its language by itself from the language of your browser, out of the same sixteen languages, see [The web interface](#control/web).

## What always stays English {#lang-english}

Every button, label, tooltip and message of the interface is translated, including the messages of the updater, the audio and MIDI code and the preset loader. These things stay English on purpose or because they come from somewhere else:

- Clip and effect names, so that they match what other VJ programs call them.
- The names of audio devices, MIDI ports and cameras. They come from your system.
- The changelog in the welcome window with every language except German, and the notes of an update in Settings, Updates with every language including German.
- The log file and the messages written to it.
- OSC addresses and control names such as `layer/1/opacity`.
- The warning in Settings, General that no system font was found for the language.
- This manual, which exists in English and German only.

## Japanese, Korean, Chinese and the extra letters {#japanese}

The built-in font has the letters up to U+00FF only. Russian, Polish, Czech and Turkish need more letters than that, and Japanese, Korean and Chinese need their own characters. All of them use a font that is already on the computer. Nothing is bundled and nothing is downloaded.

**Russian, Polish, Czech and Turkish.** NyrexVJ uses the system font of the interface (on Windows Segoe UI, Tahoma or Arial, on macOS Arial or Helvetica, on Linux DejaVu Sans, Liberation Sans or Noto Sans). With one of these languages it uses that font also when High contrast is on, which otherwise uses the built-in font. If none of these fonts is found, Settings, General says in English that no system font with the letters of the language was found.

**Japanese, Korean and Chinese.** NyrexVJ looks for a font at a short list of fixed places and adds it to its own font only for the characters that are missing, so Latin text keeps its look.

| Language | Windows | macOS | Linux |
| --- | --- | --- | --- |
| Japanese | Yu Gothic, Meiryo, MS Gothic | Hiragino | Noto Sans CJK (Japanese), IPAGothic, Takao Gothic |
| Korean | Malgun Gothic, Gulim, Batang | Apple SD Gothic Neo, Apple Gothic | Noto Sans CJK (Korean), NanumGothic, UnDotum |
| Chinese | Microsoft YaHei, SimSun, SimHei, DengXian | PingFang, Heiti, Hiragino Sans GB | Noto Sans CJK (Simplified Chinese), WenQuanYi |

The fonts are looked for in the Fonts folder of Windows and in the usual system font folders of Linux, so a font that you installed only into your home folder is not found. Without a font the text of the language cannot be shown, and Settings, General says in English that no system font was found.

The language list shows the name in its own letters once the font is available (Русский, Čeština, 日本語, 한국어, 简体中文) and the English name before that. A font is loaded the first time you choose a language that needs it. If you switch between Japanese, Korean and Chinese in one run, characters that the three share keep the shape of the language you chose first in that run. Restart to get the shapes of the language you chose last.

## Your own language {#own-language}

A language is a `.json` file in the `languages` folder of the data folder. You can start small: a text that you leave out stays English.

1. In Settings, General press Export translation template. It writes `template.json` into the `languages` folder. Open languages folder shows it.
2. Copy `template.json` to a new name, for example `suomi.json`, and change the code and the name. Translate the texts you want, as in the example.
3. Press Reload languages. It tells you how many languages it loaded and the first problem it found, if there was one.
4. Choose the new language in one of the language lists, or start with `--lang fi`.

```json
{
  "code": "fi",
  "name": "Suomi",
  "translations": {
    "Save": "Tallenna",
    "Layer ": "Taso ",
    "Update available: ": "Päivitys saatavilla: "
  }
}
```

- `code` has 2 to 12 characters out of `a-z`, `0-9` and `-` and must not be the code of a built-in language. `name` has 1 to 32 characters.
- The English text on the left must match exactly. Only the text on the right changes.
- A key that ends in a space, such as `"Layer "`, is the first part of a message that goes on with a name or a number. NyrexVJ puts the space back if you forget it. Keep placeholders such as `%d` and `%.2f` unchanged.
- Each text is plain text with at most 1000 characters. Empty values and values that are not text are ignored.
- The built-in font has the letters up to U+00FF only, which is enough for English, German, Spanish, French, Italian, Portuguese, Dutch and the Nordic languages. Texts and names with other characters, for example Cyrillic, Greek or Asian scripts, are skipped, and Reload languages says how many. The built-in languages with other letters (Russian, Polish, Czech, Turkish, Japanese, Korean and Chinese) are not affected by this limit, and the system fonts they use are not used for your own files.
- A file can be at most 1 MiB, there is room for 16 language files, and a file that is not valid JSON or lacks `code`, `name` or `translations` is skipped. NyrexVJ reads at most 4000 texts from one file.
- The template itself loads as a language called My language until you change its code and name or move it out of the folder.

> Note: The template holds about 5000 texts, and NyrexVJ reads at most 4000 from one file. A complete translation is therefore cut off, and the texts that are left out stay English. Translate the texts you see most.

> Tip: To make a language part of NyrexVJ itself, docs/LANGUAGES.md describes the files and the checks for contributors.
# Glossary {#glossary}

This glossary explains the technical words of the manual in a sentence or two, in alphabetical order. Each term links to the section that explains it.

## Terms {#terms}

| Term | Meaning |
| --- | --- |
| [Ableton Link](#sync/ableton-link) | Keeps tempo and beat in time between programs in one network. The official downloads do not contain the Link SDK, so it needs a special build or the Link bridge. |
| [Art-Net](#stage/artnet) | Sends DMX channels over the network to a lighting node or console. Not tried with a real node. |
| [Auto cycle](#decks/auto-cycle) | Steps through the used decks by itself every 4 to 128 beats. |
| [Band](#audio/how-it-hears) | One of the audio values from 0 to 1 that effects can follow: Bass, Mid, High, Level or Kick. |
| [Beat clock](#sync/sync-clock) | The one clock that everything following the beat reads. Settings, Sync chooses its source. |
| [Blackout](#master/level-blackout) | Turns the final picture black at once and back again, also with the key B. |
| [Blend mode](#layers/opacity-blend) | How a layer mixes with what lies below it. There are 14, such as Add, Screen and Multiply. |
| [Bus](#layers/crossfader-mixer) | Bus A or Bus B, the two sides that the crossfader blends. A layer on Neutral is left alone. |
| [Bypass](#layers/bypass-solo) | Skips a layer with all its effects as if it were not there. It keeps its clip. |
| [Clip](#library/library-modes) | Anything that draws a picture and sits in a cell: a video, an image, a model, a shader, a text, particles or a live source. |
| [Collaboration](#sync/sync-collab) | Several people edit one project from their own computers. Off by default, not encrypted. |
| [Column](#clip-grid/cells) | A set of cells, one per layer. A click on the column header or the key 1 to 8 plays them all at once. |
| [Community package](#presets/community-packages) | A .nyxpack file with presets, shaders, node effects, masks, venue setups or a plugin to install in one step. |
| [Composition](#presets/own-presets) | All 16 decks with their layers, clips, effects and colours. A preset saves it, and ResoPort builds one from a Resolume file. |
| [Control target](#modulation/control-targets) | One thing that can be moved from outside, such as `master/level`: a slider, a switch or a trigger. MIDI, OSC, the web page and the timeline use the same names. |
| [Crossfader](#layers/crossfader-mixer) | The fader in the Master window that blends Bus A and Bus B. It has four curves. |
| [Cue](#sync/cues) | An action that fires at a time of the timecode. |
| [Dashboard](#modulation/dashboard) | Turns the eight macros into named knobs. One knob moves up to 16 controls, each with its own range and curve. |
| [Deck](#decks/sixteen) | A complete grid of up to 16 layers by 32 columns. There are 16. |
| [DMX](#stage/stage-what) | A lighting control signal made of channels with values from 0 to 255. |
| [DMX strip](#stage/strip) | 120 by 13 grey blocks at the edge of the output picture. Each block shows one channel, from black (0) to white (255). |
| [DXV](#video/dxv) | A Resolume video format. The processor decodes it at a high cost, so NyrexVJ can make HAP copies. |
| [Edge blending](#outputs/blending) | A soft fade at the shared edges of overlapping projectors, so the two fades add up to the original brightness. |
| [Effect](#effects/slots) | A change applied to the picture of a layer or the master. Each has up to four sliders, and a layer has four effect slots. |
| [Feedback](#effects/feedback-effects) | An effect that mixes the picture it made a moment ago into the next one. That makes trails, echoes and tunnels. |
| [FFmpeg](#video/ffmpeg) | The libraries that decode video files. They also encode recordings. |
| [Frame lock](#outputs/frame-lock) | Draws all output windows, then swaps them right after each other, so several screens show the same frame. It is software, not a genlock. |
| [Gate](#effects/effect-react) | A mode of the audio reaction: the effect shows only while the band is loud. |
| [Genlock](#sync/genlock) | A hardware lock that keeps screens in step. It needs a professional graphics card with a sync board. NyrexVJ does not do it and never tried it. |
| [GPU particles](#generators/gpu-particles) | Particle clips that the graphics card runs, from 1,024 up to 1,048,576 particles. Experimental, off by default. |
| [Group](#layers/crossfader-mixer) | Layers that act as one. Group 1 and Group 2 each have their own bus, opacity, blend mode, bypass and four effect slots. |
| [HAP](#video/formats) | A video format that goes to the graphics card as it is. It needs the least processor time and is the safest choice for shows. |
| [HDR and tone mapping](#color/color-hdr) | HDR videos look flat on an ordinary screen. Tone mapping turns them into a normal picture. |
| [Hot standby](#sync/sync-failover) | A second PC that follows the show and keeps its picture black. It can take over when the first PC stops. |
| [ISF](#shaders/isf) | Interactive Shader Format, a shader file format with a header between `/*{` and `}*/`. |
| [Kick](#audio/how-it-hears) | A short pulse that jumps to 1 on a hit in the low bass (below 200 Hz) and falls back by itself. |
| [Layer](#layers/stack) | One of four levels of the picture in a deck. Layer 1 is drawn first, higher layers over it. |
| [LFO](#modulation/lfos) | Low frequency oscillator: a repeating movement that counts beats and so stays on the tempo. |
| [Linear light](#color/color-linear) | Blends the layers the way light adds up. Experimental, off by default. |
| [LTC](#sync/timecode) | Linear timecode: timecode that arrives as an audio signal on an input of its own. |
| [LUT](#color/color-lut) | A table that turns every colour into another one. NyrexVJ reads 3D tables in the .cube format. |
| [Macro](#modulation/macros) | A knob that can drive many values at once. There are eight. |
| [MIDI clock](#sync/midi-clock) | A tempo signal over MIDI. NyrexVJ follows clock, start, stop and song position. |
| [Mixxx](#sync/mixxx) | A free DJ program. A small script inside it sends tempo and beat to NyrexVJ. |
| [NDI](#live-sources/ndi-input) | Sends a picture over the network. It needs the NDI runtime, which is not shipped. The real runtime was never loaded in a test. |
| [Network sync](#sync/sync-network) | Two or more PCs follow one master: beat, tempo, play and pause, timecode and the clip on each layer. Off by default. |
| [Node](#nodes/nodes-what) | A block of the node editor. Connected nodes become one effect shader. There are 103. |
| [Offline render](#recording/record-offline) | A video of the show made frame by frame at its own pace, so the same show gives the same pictures twice. |
| [Optical flow](#video/video-flow) | Measures how a video moves between two frames, to draw in-between pictures. Experimental, off by default. |
| [OSC](#control/osc) | A message format for remote control over the network. Off by default, port 9010. |
| [Plugin](#plugins/plugin-what) | A library with a small C interface that adds modulation and image sources. It can run in its own process. |
| [Preset](#presets/own-presets) | A saved look. A preset that you save holds all 16 decks. |
| [Pro DJ Link](#sync/prodjlink) | A network signal of DJ players. NyrexVJ only listens to its beats and sends nothing. |
| [Quantize](#clip-grid/quantize) | Holds a launch back until the next beat, bar, two bars or four bars. |
| [ResoPort](#presets/resoport) | Reads a composition saved by Resolume (.avc) and builds a NyrexVJ composition. Only read from two real files so far. |
| [Shader](#shaders) | A small program on the graphics card that draws or changes a picture. Your own can become clips, effects and transitions. |
| [Show package](#presets/show-packages) | One .nyxshow file with your show and every file it uses, to take to another computer. |
| [Slice](#outputs/slices) | A part of an output that shows a part of the picture. An output has up to eight. |
| [Soak test](#cli/cli-soak) | A run that plays the program like a show for a set time and samples what happens, to find slow leaks and freezes. For a test computer, never a show. |
| [Spout](#live-sources/spout-input) | Shares a picture between programs on one Windows computer. No test has run it on a real Windows computer yet. |
| [SRT and RTSP](#live-sources/network-streams) | Ways to send a video stream over the network: RTSP from IP cameras, SRT from encoders and computers. NyrexVJ receives and sends both. |
| [StageLinq](#sync/stagelinq) | A network signal of Denon DJ devices. NyrexVJ only lists the devices it hears. Not tried with a real device. |
| [Timecode](#sync/timecode) | A time signal that says where you are in a show. It comes as LTC or MTC. |
| [Token](#control/web) | The key that every request to the web interface needs. It is shown on the Settings page. |
| [Transition](#decks/transitions) | The change from one deck to the next. There are 15 built-in types. |
| [Translucent objects](#models/translucent-objects) | 3D objects whose material has an alpha below 1 or is blended. They are drawn after the solid parts. |
| [Venue setup](#outputs/venues) | The saved settings of all outputs of a room: displays, slices, warp, masks, blending and colour. |
| [VRSL](#stage/strip) | VR Stage Lighting, a way to carry DMX inside a video. The channel order was not checked against a real VRSL world. |
| [Warp](#outputs/warp-masks) | Bends the picture of an output to fit a wall: drag the four corners or the points of a grid. |
| [Web interface](#control/web) | A small web server with a control page for a browser. Off by default, port 9020. |
| [WebSocket stream](#control/web-stream) | An open connection that lets tools follow the show live. Off by default, read-only until you allow changes. |
| [Zero copy](#video/video-path) | A hand-over of a hardware-decoded picture to OpenGL without a copy. It is not built. The Windows option Keep hardware pictures on the graphics card leaves one copy inside the card. |
