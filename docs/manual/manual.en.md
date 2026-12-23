<!-- NyrexVJ manual, English. Source for the manual window in the program and for the website. Rules: docs/MANUAL.md -->

<!-- part: Start here {#start} -->

# Welcome to NyrexVJ {#welcome}

NyrexVJ is a program for live visuals. You play clips, 3D scenes, videos and your own shaders, put effects on top, let everything move with the music and send the picture to VRChat, OBS, a projector or a screen. This chapter shows what you can do with it and how to find your way in this manual. Related: [Installing and first start](#install), [Quick start in 10 minutes](#first-show), [What do you want to do?](#recipes).

## Where to start {#where-to-start}

| You are | Read this |
| --- | --- |
| New to VJ programs | [Quick start in 10 minutes](#first-show), then [Your first evening as a VJ](#first-evening) |
| Used to Resolume | [Bring a Resolume show over](#resolume-import), then [The window at a glance](#tour) |
| About to stream into a VRChat world | [Stream into a VRChat world](#stream-to-vrchat), then [VRSL light through the picture](#vrsl-light) |
| Playing tonight | [Checklists: before and during the event](#event-checklists) and the [Cheat sheet: keys and gestures](#cheat-sheet) |
| Coming from an older version | [What came with which version](#versions), then [After an update something works differently](#troubleshooting/after-update) |
| Looking for one answer | [What do you want to do?](#recipes) or the search field at the top left |
| Stuck | [Troubleshooting and FAQ](#troubleshooting) or [When it stutters](#stutter) |

## What NyrexVJ is {#what-is}

It was made for VRChat events and parties. It is one file without an installer, and it starts in a few seconds. If you know Resolume Arena, you will feel at home: the grid with your clips is at the top, the pictures and settings are below it, and the browser is on the right. Every window is named in [The window at a glance](#tour).

## What you can do with it {#what-you-can-do}

| What | How much | Where |
| --- | --- | --- |
| Play clips live | Up to 32 columns, 16 layers and 16 decks, more than 200 transitions, 24 blend modes | [The clip grid](#clip-grid), [Decks and transitions](#decks) |
| Use what is built in | 162 clips, 9 scenes in 3D, 237 effects and 42 ready looks | [The Library](#library), [Presets and sessions](#presets) |
| Play your own files | Videos, images, GIFs, glTF models, shaders | [Your own clips and 3D scenes](#own-content) |
| Hear only the music | The sound of one program, for example the browser, without your voice chat | [Only the sound of one program](#one-program-sound) |
| Follow the music | Bass, Mid, High, Level, Kick, Snare, the drop and the tempo move any slider | [Audio and music](#audio) |
| Follow the DJ | Pro DJ Link, Ableton Link, MIDI clock, timecode, Mixxx, StageLinq | [Show sync and timecode](#sync) |
| Send the picture out | Straight into a VRChat world, to OBS, up to four outputs, NDI, recording | [Stream into a VRChat world](#stream-to-vrchat), [Outputs, mapping and OBS](#outputs) |
| Fit it to any screen | Any picture size, slices, warp, masks, edge blending, LED pixels, dome | [Projector or LED wall](#projector-led) |
| Play an evening with several DJs | A line-up with times, names and logos, a deck that you prepare unseen | [An evening with several DJs](#several-djs) |
| Control light | DMX over Art-Net and sACN, in both directions, the VRSL strip, laser | [Stage: DMX, VRSL and VRChat](#stage) |
| Control everything from outside | MIDI, OSC, gamepad, Stream Deck, phone, Twitch chat, body motion | [Control: MIDI, OSC and the web page](#control) |
| Let parts run by themselves | Autopilot, timeline, rules, DJ show automation | [The show timeline](#timeline) |
| Build your own | 3D scenes, node effects, shaders, text, particles, plugins | [The Clip Creator](#creator), [The node effect editor](#nodes) |
| Play safe | Emergency picture, backup PC, recovery after a crash, pre-show check | [Still picture and emergency picture](#master/cover), [Checklists: before and during the event](#event-checklists) |

The interface has 45 languages, see [Languages](#languages).

## How to use this manual {#how-to-use}

- **Open it** with `F1` or Help, User manual. The same text is on the website.
- **Search** with `Ctrl+F`. The search finds chapters and sections that contain every word you type.
- **Jump** with a click on a blue word. Back above the text brings you back.
- **The parts** in the list on the left go from the first steps to the details. Reference at the end is for looking things up.

![The user manual window with the contents on the left and a chapter on the right](manual-window.webp)

## Names used in this manual {#conventions}

- **Menu, Item** is a way through the menus. Settings, Audio is the page Audio of the Settings window.
- **Buttons and sliders** are written as they appear on the screen.
- `Ctrl+Shift+R` in this type is a key or something that you type.
- Clip and effect names are English in every language.

> Tip: A tip makes work easier.

> Note: A note adds a detail or a limit.

> Warning: A warning names something that can cost you a show.

## What has been tried {#what-tried}

NyrexVJ is young. Its author plays VRChat events with it on a Windows PC with an NVIDIA graphics card. Most automatic tests run on Linux without a graphics card.

Many things have been tested only with programs that stand in for the real device: projectors and LED walls, lamps, lasers, DJ equipment, many controllers, NDI and SDI cards, AMD and Intel graphics cards and Macs. The chapters say so where it matters, and docs/KNOWN_ISSUES.md lists the open limits.

> Note: "Not tried" in a chapter means that nobody has run this part with the real device yet. Try it at home before you rely on it for a show, and tell us when it works or fails.

# Installing and first start {#install}

This chapter brings NyrexVJ onto your computer: the download, the first start, FFmpeg for videos, and updates. On Windows it takes about five minutes. Related: [Quick start in 10 minutes](#first-show), [Files and the data folder](#files), [Troubleshooting and FAQ](#troubleshooting).

## Windows {#windows}

You need Windows 10 or newer (64 bit) and a graphics card with a current driver (OpenGL 3.3).

1. Open the [Releases page](https://github.com/MarlonXDev/NyrexVJ/releases) on GitHub and download `NyrexVJ.exe`.
2. Put the file into a folder of its own, for example `C:\NyrexVJ`. There is no installer.
3. Start it with a double click.
4. Windows SmartScreen may warn, because the program is not signed. Click More info, then Run anyway.
5. Set up [FFmpeg](#install/install-ffmpeg) when you want to play videos, use cameras or record. It is one click.

Texts too small or too large? NyrexVJ follows the scale that Windows sets for the display. Settings, Appearance, Interface has the slider Interface size on top of it, and `Ctrl+=`, `Ctrl+-` and `Ctrl+0` do the same.

> Note: The release also has `NyrexVJ-windows-x64.zip` with the program, the changelogs and the readmes. You need only one of the two.

## Linux {#linux}

You need glibc 2.35 or newer (Ubuntu 22.04, Debian 12, a current Fedora or Arch), an X11 or XWayland session and a driver with OpenGL 3.3.

1. Download `NyrexVJ-linux-x64` from the [Releases page](https://github.com/MarlonXDev/NyrexVJ/releases), or `NyrexVJ-linux-x64.tar.gz` with the licences and changelogs.
2. Make it runnable: `chmod +x NyrexVJ-linux-x64`.
3. Start it: `./NyrexVJ-linux-x64`.

The program itself needs nothing else. These libraries are loaded only when you use the feature, and if one is missing, NyrexVJ names it.

| Feature | What it needs |
| --- | --- |
| Sound of the computer, a microphone, LTC timecode | PulseAudio, or PipeWire with its PulseAudio server (`libpulse-simple.so.0`, `libpulse.so.0`) |
| MIDI input, MIDI clock and MTC | ALSA (`libasound.so.2`) |
| Videos, cameras and network streams | FFmpeg, see [Setting up FFmpeg for video](#install/install-ffmpeg) |
| Updates and the FFmpeg download | `libcurl.so.4` |
| Opening folders and web pages | `xdg-open` |
| NDI | The NDI runtime (`libndi.so.6`, `libndi.so.5` or `libndi.so`), which is not part of NyrexVJ |

> Note: Spout exists only on Windows. On Linux send the picture to OBS with a window capture of the output window or with NDI. Lights on a MIDI controller do not work on Linux in this version.

## macOS {#macos}

You need macOS 11 (Big Sur) or newer. One app runs on Apple silicon and on Intel. FFmpeg is already inside.

1. Download `NyrexVJ-macos.zip`, open it and drag NyrexVJ into Applications.
2. Start it. macOS says that it cannot check the app, because it is not signed by Apple.
3. Open System Settings, Privacy & Security, scroll to the message about NyrexVJ and choose Open Anyway. You do this once. On older versions a right click on the app and Open does the same.

Where this manual says `Ctrl`, press `Cmd`. The data folder is `~/Library/Application Support/NyrexVJ`.

| Feature | On macOS |
| --- | --- |
| Microphone or interface | Every Core Audio input. macOS asks once for permission |
| Sound of other programs | Needs a loopback device such as BlackHole. Send the sound there and choose it as the input |
| Clip sound and the cue output | Every Core Audio output |
| MIDI input, output, clock and MTC | Every port that macOS shows |
| Picture to and from other programs | Syphon instead of Spout. The switch Send to OBS via Spout sends over Syphon, and OBS receives it with the source Syphon Client |
| Hardware video decoding | VideoToolbox |
| Graphics | OpenGL 3.3 of the graphics chip. Without one NyrexVJ draws on the processor, which is much slower |
| NDI | The NDI runtime or the NDI SDK for Apple, which are not part of NyrexVJ |
| Encrypted collaboration | OpenSSL 3 from Homebrew (`brew install openssl@3`) |

> Note: The macOS app starts and passes its tests on the build machines of GitHub, which have no real graphics card, sound device or MIDI device. Try it at home before you rely on it.

## The first start {#first-start}

NyrexVJ loads a look called Neon Club, so something moves at once, and opens the window Welcome to NyrexVJ.

1. Pick your language at the top right. Help, Language changes it later.
2. Read the short Quick start.
3. Close the window with Let's go.
4. Go on with [Quick start in 10 minutes](#first-show).

After every update the window appears again as What's new in NyrexVJ. Changes of the new version are marked NEW, and Help, What's new opens the list any time.

| Kind | Colour | Meaning |
| --- | --- | --- |
| New | Green | Something added |
| Change | Yellow | Works differently now |
| Fix | Blue | An error that was corrected |
| Removed | Light red | Taken out |
| Note | Grey | Limits, tests, documents |

If the program was not closed properly the last time, the next start opens Recover your work instead of the old session. See [After a crash: Recover your work](#interface/crash-recovery).

> Tip: `--no-welcome` starts without the window, `--fresh` ignores the saved session once. See [Start options](#cli/cli-common).

## Setting up FFmpeg for video {#install-ffmpeg}

FFmpeg plays and records video files. On macOS it is inside the app. On Windows and Linux NyrexVJ fetches it when you ask for it, because it belongs to another project.

**Without FFmpeg** you have no video clips, no cameras, no network streams and no recording. Images, generators, shaders and 3D models work.

1. Open Settings, Video and go to the section FFmpeg. If the card FFmpeg is missing is on the screen, click Set up FFmpeg on it instead.
2. Press Download and set up FFmpeg.
3. Wait for the bar. Cancel stops it at any time.
4. The section now says Works. You do not have to restart.

NyrexVJ checks the file before it uses it, see [What the download checks](#video/ffmpeg-checks). An FFmpeg that is already on your computer is not changed.

| Button or card | What it does |
| --- | --- |
| Check again | Looks for the libraries once more |
| Open FFmpeg folder | Opens the folder where they belong |
| Set up by hand | Explains how to use a build that you chose yourself |
| Not now on the card | Hides the card for good |

To get rid of FFmpeg again, delete the folder `ffmpeg` in the data folder. More in [FFmpeg](#video/ffmpeg) and in docs/FFMPEG.md.

## Updates {#updates-intro}

NyrexVJ looks for a new version when it starts, downloads it in the background and shows a card at the top right.

1. The card says Update installed.
2. Click Restart now, or Later. Later turns the card into the small badge Update ready.
3. The new version runs after the next start.

> Warning: Do not restart for an update during a show. The card waits for you.

### Choose how updates work {#updates-options}

All options are in Settings, Updates.

| Option | What it does |
| --- | --- |
| Check for updates on start | On at first |
| Download updates automatically | On at first. Off: the card asks with Download and install |
| Channel | Latest build (every commit) is the default and gets every change at once. Stable releases gets only finished versions |
| Check now | Looks at once, the same as Help, Check for updates |
| Open download page | Appears when a download fails |

> Tip: Choose Stable releases when you play events, and update at home a day before, never at the venue.

A download is installed only when its SHA-256 sum matches the list of the release. On Linux the updater needs `libcurl.so.4`. On macOS the app has to be in a folder that you may write to, such as Applications.

### Go back to an older version {#updates-versions}

1. Open Settings, Updates, Versions and press Load version list.
2. Pick a version. The one that runs now is marked current.
3. Press the button below the list, for example Go back to version with the number.
4. Press Restart now.

NyrexVJ first copies your settings to `settings.before-<version>.json` in the data folder. When you go back, the automatic check for updates is switched off, or the old version would update itself again at once. Switch it on again when you want the newest version. Shows and presets stay, but an older version reads files of a newer one only as far as it knows them.

## Where your files go {#install-data}

Settings, presets, shaders, copies of your media, recordings and the log lie in the data folder. File, Open data folder opens it. Updates never replace anything in it.

| System | Data folder |
| --- | --- |
| Windows | `%APPDATA%\NyrexVJ` |
| macOS | `~/Library/Application Support/NyrexVJ` |
| Linux | `~/.config/NyrexVJ`, or `$XDG_CONFIG_HOME/NyrexVJ` |

[Files and the data folder](#files) lists everything in it and shows how to back it up.

## Check your download {#install-checksums}

You can check that your file arrived complete and unchanged. `SHA256SUMS.txt` on the release page has the right sum for each file.

| System | Command, in the folder of the file |
| --- | --- |
| Windows, PowerShell | `Get-FileHash .\NyrexVJ.exe -Algorithm SHA256` |
| Linux | `sha256sum NyrexVJ-linux-x64` |
| macOS, Terminal | `shasum -a 256 NyrexVJ-macos.zip` |

If the sums are different, delete the file and download it again. The updater makes this check by itself. Take the files only from the Releases page of the project.

## If the program does not start {#install-no-start}

| What you see | What to do |
| --- | --- |
| No window at all | Update the graphics driver. NyrexVJ needs OpenGL 3.3, and some remote desktops and virtual machines do not have it. The log then says "Could not create a window with an OpenGL 3.3 core context" |
| The antivirus program blocks the file | It distrusts files that are not signed. Check the sum as above. If it matches, allow the file |
| The window appears and closes | Start once with `--fresh`, which ignores the saved session, or with `--reset-interface`, which also resets the window layout. See [Start options](#cli/cli-common) |
| It crashed | Start again. NyrexVJ offers to recover your work, see [After a crash: Recover your work](#interface/crash-recovery) |
| It runs, but very slowly | The computer draws without its graphics card. See [When it stutters](#stutter) |

The log is `nyrexvj.log` in the data folder, and `nyrexvj.previous.log` is the one of the run before. On Linux the same lines appear in the terminal.

# Quick start in 10 minutes {#first-show}

This page takes you from the first start to a picture that moves with your music and leaves the computer. You need NyrexVJ, a music player and nothing else. If a word is new to you, look into the [Glossary](#glossary). After this page go on with [Your first evening as a VJ](#first-evening). Related: [Installing and first start](#install), [The window at a glance](#tour), [Cheat sheet: keys and gestures](#cheat-sheet).

## Before you start {#first-need}

- NyrexVJ is installed and starts, see [Installing and first start](#install).
- Music plays on the same computer, in a DJ program, a player or the browser.
- For the last step you need OBS, a second screen or a projector. You can skip it.

## Step by step {#first-steps}

1. **Start NyrexVJ.** A look called Neon Club is loaded, so you see a picture right away. Close the welcome window when you have read it.
2. **Play a clip.** Click a cell in the grid at the top. The clip plays on its layer. Press the keys `1` to `8` to start a whole column at once.
3. **Choose the sound.** Open the tab Audio in the block on the right and click the list Source at the top. On Windows and Linux choose your player or browser under One program, for example the browser. Then your visuals hear only the music and no voice chat. On a Mac, or when several programs play, take System audio or an input. No music at hand? Pick Demo signal.
4. **Check the sound.** In the same tab the meters Bass, Mid, High and Level must move.
5. **Tap the beat.** Press `Space` a few times in time with the music. The BPM field below the grid follows your taps.
6. **Add an effect.** Open the tab Browser, then Library, then Effects, and click Glow. It goes into the effect list of the selected layer. Move its sliders and watch the picture.
7. **Let it react.** Open the window Layer. Under Audio reactivity open the first list of a row and choose Kick, open the second list and choose Brightness, and pull the slider to the right. The layer now flashes with the kick.
8. **Change the look.** Open the tab Presets of the Browser and double click another factory look. It is loaded into the deck you are on. A single click only selects.
9. **Keep what you like.** Press `Ctrl+S`, type a name and press Save. From then on `Ctrl+S` saves the same show without asking.
10. **Send the picture out.** Windows and OBS: open the menu Output and tick Send to OBS via Spout. Second screen or projector: open Output, Outputs and mapping..., choose the screen in the list of Output 1, then press `F11`. Straight into a VRChat world without OBS: see [Stream into a VRChat world](#stream-to-vrchat/direct-way).

> Tip: Everything you change is saved with the session. The next start goes on where you stopped.

## What you should see now {#first-check}

- The window Output at the bottom left shows a moving picture that jumps with the kick.
- The status bar at the bottom shows a green frame rate and, next to Audio, the name of your device with a small level bar.
- With Spout on, the status bar shows Spout. With `F11` the picture fills the second screen.

## If something does not work {#first-trouble}

| What you see | What to do |
| --- | --- |
| The meters stand still | The list says Waiting for this program: start the music. Otherwise try System audio, see [No sound arrives](#troubleshooting/no-sound). |
| The picture is black | Press `B` once. It switches Blackout off and on. More in [The picture is black](#troubleshooting/black-picture). |
| The beat runs beside the music | Tap `Space` again, at least eight times, see [The beat is wrong](#troubleshooting/no-beat). |
| OBS shows nothing | OBS needs the Spout plugin once, see [Stream into a VRChat world](#stream-to-vrchat/obs-way). |

## Where to go next {#first-next}

- You play tonight: [Your first evening as a VJ](#first-evening) and the [checklists](#event-checklists).
- You look for one certain job: [What do you want to do?](#recipes)
- You want to know every window: [The window at a glance](#tour)

# Your first evening as a VJ {#first-evening}

This page is for the person who has to play visuals for a few hours tonight and has not done it before. It shows a simple way to set up the grid, what your hands do during a track, and how to end the set. You do not need to know every window for it. Do the [Quick start in 10 minutes](#first-show) first. Related: [Build a show and save it](#build-a-show), [Checklists: before and during the event](#event-checklists), [Cheat sheet: keys and gestures](#cheat-sheet).

## The idea behind the grid {#evening-idea}

Think of the clip grid as a mixing desk for pictures.

- A **layer** is a row. Layers lie on top of each other, layer 1 at the bottom.
- A **column** is one look. Its button on top, or a key from `1` to `8`, starts all clips of the column at once.
- A **deck** is a whole grid. You have 16 of them, and changing the deck is a soft transition.

So you build a few columns that look good as they are. During the evening you change columns, and in between you move single things.

## Prepare in the afternoon {#evening-prepare}

Plan about an hour. You can start from the factory looks, nobody will notice.

1. Open File, New empty composition, or keep Neon Club and change it.
2. Fill layer 1 with calm backgrounds, for example Plasma, Tunnel and Noise Flow. Drag them from the Library into the first row from below, or click a cell and double click the clip. It goes into this cell and plays at once.
3. Fill layer 2 with things that move to the beat, for example Bars, Equalizer and Grid Pulse, and set its blend mode to Add. Black then counts as nothing.
4. Keep the top layer for the logo or the name of the DJ. A text clip is made in a minute, see [Text clips](#generators/text-clips).
5. Try every column with `1` to `8`. Each one must work alone, with music.
6. Put a second style into deck 2 and a very calm one into deck 3. Click the + next to the deck tabs for a new deck.
7. Choose the program with the music as the source, see [Only the sound of one program](#one-program-sound), and set the reactions, see [Making visuals react](#audio/making-react).
8. Store two or three [Looks](#show-tools/looks), for example Calm and Red. With one click the colours and effects go there softly, whatever clips play.
9. Choose an [emergency picture](#master/emergency-picture), for example the logo of the club. One key puts it over everything.
10. Save with `Ctrl+S`. Then go through [Before the event](#event-checklists/before-event).

> Tip: Three good columns that you know are better than eight that you have never tried.

## While you play {#evening-play}

| Moment in the music | What to do | How |
| --- | --- | --- |
| Quiet start, people arrive | A calm column, few effects | Key `1`, layer 2 down with its fader V |
| The track builds up | More layers, faster | Pull the fader V of layer 2 up, add an effect |
| Break | Take almost everything away | Stop layer 2 with X in the layer strip, or change to the calm column |
| Drop | Change on the one | Set Quantize in the Trigger window to Bar, press the key of the strong column a little early |
| The mood changes, the clips stay | A look | Click it in Window, Looks |
| The next DJ takes over | Another deck | `Page Down`, or click the deck tab. With a [line-up](#line-up) press `Ctrl+Page Down` |
| Something looks wrong | Back to a column you know | Its number key |
| You must rebuild something | Hold the picture | `Ctrl+Shift+F`, rebuild, `Ctrl+Shift+F` again |
| Panic | The emergency picture, then a clean column | `Ctrl+Shift+E`, start a column, `Ctrl+Shift+E` again |

A look can stay for two or three minutes. Change it when the track changes, not every ten seconds. Leave the strobe for the moments that need it, some guests cannot take flashing light. A new Strobe flashes at most 3 times a second, see [Flashing light](#effects/strobe), and the effect Flash Guard in the master chain limits red flashes.

## Three things that save your evening {#evening-safe}

- **Tempo.** If the picture is beside the beat, tap `Space` eight times. If only the bar is wrong, press Bar start here in the Trigger window on the one.
- **Undo.** `Ctrl+Z` takes back a change of a clip or a slider. What plays goes on, unless you take back exactly this clip.
- **Frame rate.** Look at the status bar from time to time. When the number turns orange, read [When it stutters](#stutter).

## At the end {#evening-end}

1. Pull the master level down slowly instead of cutting. It is the fader V in the block Comp above the layers.
2. Stop the recording if you made one, and wait until the status bar no longer says that it is being saved.
3. Stop the stream in OBS before you close NyrexVJ.
4. Save your grid as a preset with the date in its name: tab Presets, Save current look.

## If something goes wrong {#evening-trouble}

Go to [During the event](#event-checklists/during-event). That page is short on purpose. For everything else there is [Troubleshooting](#troubleshooting), sorted by what you see.

# What do you want to do? {#recipes}

Look for your job here and click the link. The first part is a list of tasks with the page that explains each one from preparation to troubleshooting. The second part has short recipes for small things that take less than a minute.

## Send the picture somewhere {#tasks-picture}

| I want to | Go to |
| --- | --- |
| Stream into a VRChat world, with or without OBS | [Stream into a VRChat world](#stream-to-vrchat) |
| Fill several screens of a world with different pictures | [Several world screens in one picture](#world-screens) |
| Show the picture on a projector or an LED wall | [Projector or LED wall](#projector-led) |
| Get the picture into OBS | [Sending the picture to OBS](#outputs/obs) |
| Record the set, or render a video without dropped frames | [Record a set or render a video](#record-render) |
| Send the picture to another computer | [Network output: RTMP, SRT and RTSP](#live-sources/network-output), [NDI and Spout per output](#outputs/ndi-output) |
| Draw for an upright screen or a wide LED wall | [Resolution](#master/resolution) |

## Music and beat {#tasks-music}

| I want to | Go to |
| --- | --- |
| Make the visuals follow the music | [Making visuals react](#audio/making-react) |
| Hear only one program and not my voice chat | [Only the sound of one program](#one-program-sound) |
| Get the beat right | [The beat is wrong](#troubleshooting/no-beat), [Tempo and the beat clock](#modulation/tempo) |
| React to the drop, the snare or a breakdown | [Snare, hi-hat, build-up, breakdown and drop](#audio/music-events) |
| Let quiet and loud DJs move the visuals the same | [Automatic gain](#audio/analysis-gain) |
| Fit the visuals to music that reaches the world later | [Delay for a stream that arrives later](#audio/audio-delay) |
| Start clips exactly on the bar | [Starting on the beat](#clip-grid/quantize) |
| Follow the DJ gear | [Show sync and timecode](#sync) |

## Light and control {#tasks-control}

| I want to | Go to |
| --- | --- |
| Drive VRSL light in a world | [VRSL light through the picture](#vrsl-light) |
| Work with HNode | [Light with HNode](#hnode) |
| Let a light program or a lighting desk play the lamps, and the visuals with them | [Input from a light program](#stage/light-input) |
| Use a MIDI controller | [Set up a MIDI controller](#midi-controller) |
| Move the visuals with body tracking or a phone | [OSC and body motion as sources](#control/remote-sources) |
| Control the show from my phone | [Control NyrexVJ from a phone](#recipes/recipe-phone) |
| Use a Stream Deck | [Stream Deck](#control/stream-deck) |

## The evening {#tasks-evening}

| I want to | Go to |
| --- | --- |
| Play for the first time | [Your first evening as a VJ](#first-evening) |
| Check everything before the doors open | [Checklists](#event-checklists) |
| Play an evening with several DJs | [An evening with several DJs](#several-djs) |
| Change deck, name, logo and colours with one press | [The line-up](#line-up) |
| Change the next deck while the audience sees the current one | [Prepare a deck](#line-up/prepare-deck) |
| Put a safe picture over everything | [Emergency picture](#master/emergency-picture) |
| Let the show react by itself, for example when a stream dies | [Event automation](#timeline/timeline-events) |
| Show a DJ who plays from home | [Remote DJs over a stream](#remote-djs) |
| Keep a second PC ready | [A backup PC for the evening](#backup-pc) |
| Stop the stutter | [When it stutters](#stutter) |

## My own things {#tasks-own}

| I want to | Go to |
| --- | --- |
| Build a show and save it | [Build a show and save it](#build-a-show) |
| Take the show to another PC | [Move a show to another PC](#move-show) |
| Use my own videos, texts, logos and 3D models | [Your own clips and 3D scenes](#own-content) |
| Bring a Resolume composition over | [Bring a Resolume show over](#resolume-import) |
| Write a shader or build an effect | [Your own shaders](#shaders), [The node effect editor](#nodes) |
| Let a logo fly over the change of the deck | [A video as a transition](#decks/video-transitions) |
| Show lyrics on the beat | [Lyrics on the beat](#generators/text-lyrics) |
| Build a club stage with an LED wall in 3D | [The ready-made stage](#creator/creator-club-stage) |

The sections below are the short recipes. Each one has a goal, a few steps and a line for the case that it does not work.

## Play your own video {#recipe-own-video}

Goal: get a video or an image of yours into a cell and play it.

1. Drag the file from your file manager onto the NyrexVJ window. It is copied into the media folder of your data folder, a bar shows the progress, and a message says Added and the name of the file.
2. Open the Library tab of the Browser and stay on Clips. Click the filter Media. Type part of the file name into Search if the list is long.
3. Drag the clip onto a cell of the grid. Or Ctrl+click a cell, which selects it without playing anything, and double click the clip in the Library.
4. Click the cell to play it.

If it does not work: videos need the FFmpeg libraries, and without them the Clip window says Load failed. Pictures and 3D models of more than 256 MiB are skipped, and a message says so. Videos may be up to 512 GiB. More in [Adding files](#video/add-media) and [Setting up FFmpeg for video](#install/install-ffmpeg).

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
3. Type a name into the field under Save and press Save as clip. A line says Saved. In the Library the clip is called `Text: name`, with your name.
4. Find the clip in the Library tab (type its name into Search) and drag it onto a cell of the top layer.

If it does not work: a question mark in the picture means that the font does not have this character. Take another font then. Your own fonts go into the fonts folder, which the button Open fonts folder opens. More in [Text clips](#generators/text-clips) and [Fonts and characters](#generators/text-fonts).

## Save your look and bring it back {#recipe-preset}

Goal: keep what you built and load it again later.

1. Build the picture you like.
2. Press `Ctrl+S`, or choose File, Save the show. The first time type a name and press Save. Later `Ctrl+S` saves the same show again at once.
3. Your show is now listed in the Presets tab of the Browser under My presets. Double click it any time to load it. It loads the whole composition with all its decks, while a factory look only loads into the current deck.
4. For a second version type a new name under Save current look and press Save.
5. Right click a preset for Overwrite with current or Delete. Both ask first, and a deleted preset waits in the [trash](#presets/preset-trash).

If it does not work: when a preset says that things in it could not be loaded, the log file says which. More in [Your own presets](#presets/own-presets).

## Black out the picture at once {#recipe-blackout}

Goal: take the whole picture to black in one move and bring it back.

1. Press `B`. The picture goes black, and the program keeps running behind it.
2. Press `B` again. The picture is back where you left it.
3. With the mouse, use the button Blackout in the Master level section of the Status window or in the Master window.
4. For a pad on a controller, map Blackout as shown in [Set up a MIDI controller](#midi-controller).

Black is not always the best answer. The [emergency picture](#master/emergency-picture) (`Ctrl+Shift+E`) puts your logo over everything, and the [still picture](#master/still-picture) (`Ctrl+Shift+F`) holds what the audience sees while you rebuild.

If it does not work: a master Level of 0 is black too, so look at Level in the Master level section of the Status window. More in [Level and blackout](#master/level-blackout).

## Control NyrexVJ from a phone {#recipe-phone}

Goal: play the show from the browser of a phone or tablet on the same network.

1. Open Settings, Control. In the section Web interface tick Turn on the web interface. A green line says Listening on port 9020.
2. Tick Allow other devices on the network. Read the orange warning: anyone on your network who has the token can control NyrexVJ, and the connection is not encrypted. Do this only in a network you trust.
3. On the phone open the IP address of this computer with the port in the browser, for example `http://192.168.1.20:9020`. On Windows you find it in the Windows settings under Network & internet, in the properties of your connection, behind IPv4 address.
4. The page asks for the Access token. In NyrexVJ press Show or Copy token, type or paste the token into the page and press Connect. Then leave the page open. When you close it, it asks again the next time.
5. The page has Master level, Blackout, Tap tempo, the decks, columns, layers and presets. On the same computer the button Open web interface opens the page already signed in.

If it does not work: when the green line is missing, a red message under the options says why, and Try again starts the interface again. When only the phone does not load the page, the [firewall](#control/web-access) is the usual reason, or the phone is in another Wi-Fi, for example a guest network. A real phone was never used in a test. More in [The web interface](#control/web).

# Cheat sheet: keys and gestures {#cheat-sheet}

One page to print or to keep open on a second screen. It has only what you need while you play, with the keys as delivered. The full lists are in [Keyboard shortcuts and mouse](#shortcuts), and most keys can be changed under Settings, Shortcuts. Related: [Checklists: before and during the event](#event-checklists), [Set up a MIDI controller](#midi-controller).

## Keys while you play {#cheat-keys}

| Key | What happens |
| --- | --- |
| `B` | Blackout on and off |
| `Ctrl+Shift+B` | Blackout in every window, also while you type |
| `Ctrl+Shift+E` | Emergency picture on and off, in every window |
| `Ctrl+Shift+F` | Still picture: the audience sees the last picture while you rebuild |
| `Space` | Tap the tempo |
| `1` to `8` | Start column 1 to 8 |
| `Ctrl+Right`, `Ctrl+Left` | Start the next or the previous column |
| `Page Down`, `Page Up` | Next deck, previous deck |
| `Ctrl+1` to `Ctrl+8` | Deck 1 to 8, with `Shift` as well deck 9 to 16 |
| `Ctrl+Page Down`, `Ctrl+Page Up` | Next DJ, previous DJ of the [line-up](#line-up) |
| `Ctrl+E`, `Ctrl+Shift+T` | Prepare the next deck, take it on air |
| `Ctrl+Delete` | Stop the clip of the selected layer |
| `Ctrl+Shift+Delete` | Stop all clips |
| `Ctrl+Shift` with the left, down, right arrow | Crossfader to A, to the middle, to B |
| `Ctrl+B` | Start the count of the bar again |
| `Ctrl+Z`, `Ctrl+Y` | Undo, redo |
| `Ctrl+S` | Save the show |

## Keys for windows and outputs {#cheat-windows}

| Key | What happens |
| --- | --- |
| `F1` | This manual |
| `F2`, `F3`, `F7` | Clip Creator, shader editor, node effect editor |
| `F4`, `F6` | Show timeline, media manager |
| `F8` | Open or close the output windows |
| `F9` | Multiview: program, preview and every layer |
| `F11` | Output windows fullscreen and back |
| `Ctrl+Shift+I` | Show a number on every output for five seconds |
| `Ctrl+Shift+D` | Close all output windows |
| `Ctrl+Shift+R` | Start or stop the recording |
| `Ctrl+Shift+M` | Mute the sound of the clips |
| `Ctrl+Shift+P` | Find an action: type what you look for |
| `Ctrl+Shift+L` | Line-up |
| `Ctrl+,` | Settings |
| `Esc` | Close the window in front, leave fullscreen in an output window |

## The mouse in the grid {#cheat-mouse}

| Gesture | What happens |
| --- | --- |
| Click a cell | Plays the clip |
| `Ctrl` and click a cell | Shows it in the Preview only |
| `Shift` and click | Selects a range of cells |
| `Ctrl+Shift` and click | Adds one cell to the selection |
| Click a column header | Starts the whole column |
| Drag a cell onto an empty one | Copies the clip |
| Drag a cell onto a filled one | Swaps the two, with `Ctrl` it copies over the other one |
| `Shift` and drag a cell | Moves the cell with its settings |
| Drag a cell onto the left edge of a filled one | Pushes the others to the right and puts it in between |
| Double click a clip in the Library | Puts it into the selected cell and plays it. A single click only selects |
| Drag a file onto the window | Adds it to the Library |
| Right click | A menu, on cells, column headers, layer names, deck tabs and effects |
| `Ctrl` and the mouse wheel | Makes the cells larger or smaller |

## Sliders {#cheat-sliders}

| Gesture | What happens |
| --- | --- |
| Drag | Moves the value |
| Right click | Back to the default. In the layer strip a menu opens with Reset and MIDI learn |
| Double click, or `Ctrl` and click | Type a number or a formula such as `1920/3` |
| The small - and + | One percent less or more |

## The buttons in the layer strip {#cheat-strip}

| Button | What it does |
| --- | --- |
| X | Stops the clip of the layer |
| B next to X | Bypass: hides the layer, the clip runs on |
| S | Solo: only the soloed layers are visible |
| < and > | Previous and next clip of the layer |
| M, A, V | Faders: picture and sound together, sound, opacity |
| A and B under the faders | Side A or side B of the crossfader |
| Comp | The faders for the whole picture. The small square, or Stop in a wide strip, stops all clips. BO, or Black in a wide strip, is the Blackout |

## When something goes wrong {#cheat-emergency}

1. Bad picture: press the number of a column you trust.
2. Still bad: `Ctrl+Shift+E` for the emergency picture, start a clean column, `Ctrl+Shift+E` again. If you have not set an emergency picture, it is simply black.
3. Beat gone: tap `Space` eight times.
4. More in [During the event](#event-checklists/during-event).

# The window at a glance {#tour}

This chapter shows where everything is. Read it once from the top, then come back to the tables when you look for a window or a menu item. Related: [Your first evening as a VJ](#first-evening), [Interface, workspaces and accessibility](#interface), [Keyboard shortcuts and mouse](#shortcuts).

## The menu bar {#menu-bar}

| Menu | What you find there |
| --- | --- |
| File | Start empty, save the show, presets, show packages, import from Resolume, community packages, the data folder, Quit |
| Edit | Undo, Redo, Copy, Paste, Find an action |
| View | Workspaces, reset the layout, size of the interface, High contrast, Keyboard navigation, status bar, lock |
| Output | Output windows, mapping, routing, backup PC, pixel mapping, stage tools, recording, network output, Spout and NDI |
| Audio | Which sound NyrexVJ listens to, also a single program |
| Timeline | Run, place, play and stop the show timeline, the show schedule and the automations |
| Creator | 3D scenes, shader editor, text and particles, effect chains, node effect editor |
| Window | Every window of the program, sorted by topic |
| Settings | No menu, a click opens the Settings window |
| Help | This manual, Help under the mouse, What's new, language, updates |

Every single item is explained in [Every menu item](#tour/menu-reference). If you know the name of something but not its place, press `Ctrl+Shift+P` and type it. That also finds single settings.

![The main window of NyrexVJ with the clip grid, the deck buttons and the transport bar on top, and Output, Preview, Master and Layer, Clip and Trigger and the Browser below](main-window.webp)

### Messages in the menu bar {#menu-messages}

On the right of the menus NyrexVJ writes what it has to tell you. Good news disappears after four seconds. A warning is orange and stays until you press x or a new one comes.

A click on the message opens **Messages** with the last 20 of them and the time of each. A click on a line copies it, for example for a question to the project. The window is also in the menu Window. Older messages are in the log file, see [Settings, Problem report](#settings/settings-report).

## Every window and where it starts {#all-windows}

This is the layout of the first start. View, Reset window layout brings it back.

| Window | Where it is | What it holds |
| --- | --- | --- |
| Deck | Top, across the full width | The clip grid, the deck tabs and the transport bar |
| Output | Lower left, above Preview | The final picture with its size, frame rate and BPM |
| Preview | Lower left, below Output | The selected cell, before you play it |
| Master | Lower middle, tab next to Layer | The whole picture: level, blackout, picture size, grade, effects |
| Layer | Lower middle, tab next to Master | Everything about the selected layer |
| Clip | Lower middle, tab next to Trigger | Everything about the clip in the selected cell |
| Trigger | Lower middle, tab next to Clip | When clips start, deck transitions, beat grid and tempo |
| Browser | Right | Factory looks, your presets, clips, effects and files |
| Audio | Right, tab next to Browser | The audio source, spectrum, meters, detected tempo and analysis |
| Status | Right, tab next to Audio | Level, audio input, network, MIDI and OSC at a glance |

> Tip: A window is gone? Window, Panels of the main window switches single ones back on, and View, Reset window layout puts everything back.

All other windows, for example the timeline, the media manager or the settings, open from the menu [Window](#tour/menu-window). They float at first and can be docked like the ones above.

## The deck window {#deck-window}

The big window at the top is where you play. From top to bottom it holds:

- **The column buttons**, Column 1 to Column 8. A click plays the whole column.
- **The Composition row** with the buttons and faders for the whole picture. Stop stops all clips. Black is the blackout: the output turns black, and the clips keep running. In a narrow strip the two are a small square and BO.
- **The layers.** Layer 4 is the top row and layer 1 the bottom row, just as they lie in the picture.
- **The deck tabs and the transport bar.**

In front of each layer is its strip:

| Part | What it does |
| --- | --- |
| Layer tag | Selects the layer. It turns mint while the layer is selected |
| Blend mode | How the layer mixes with the ones below |
| X, B, S | Stop the clip, bypass the layer, solo the layer |
| < and > | Previous and next clip of the layer |
| M, A, V | Faders: picture and sound together, sound, opacity |
| A and B | The crossfader bus. A click on the lit one sets Neutral again |

Read on in [The layer strip next to the grid](#clip-grid/layer-row), [The clip grid](#clip-grid) and [Bigger grids](#clip-grid/grid-size), which goes up to 32 columns and 16 layers.

## The transport bar {#transport-bar}

Two rows right under the grid. The first row has the **deck tabs**: one tab for each used deck, a plus button for the next free one and < and > for the previous and the next. A right click on a tab opens its menu. When the tabs do not fit, they first get narrower, then turn into numbers and at last into one button that opens the list of all 16 decks. In High contrast mode they are the numbers 1 to 16.

The second row is the **tempo**:

| Control | What it does |
| --- | --- |
| BPM field | The tempo, from 40 to 240 |
| - and + | One BPM slower or faster |
| /2 and x2 | Half and double tempo |
| Tap | Click it on the beat, or tap `Space` |
| Resync | The beat count starts again at 1 |
| Play, Pause, Stop | Run the clock and all clips, freeze them, or stop and go back to beat 1 |
| Beat display | The beat in the bar, for example Beat 3/4, and the position inside the beat |
| Transition, Beat sync, Auto cycle | The same switches as in the Trigger window |

In a narrow window the row drops parts from the right, the switches first. The thin line at the lower edge of the window shows how far a deck transition has come. More in [The transport bar](#decks/transport-bar) and [Working with decks](#decks/deck-menu).

![The transport bar with the deck buttons, the tempo controls, Play, Pause and Stop and the beat display](transport-bar.webp)

## Preview and output {#preview-output}

**Output** shows the final picture exactly as it leaves NyrexVJ. **Preview** shows the selected cell, so you can look at a clip before the audience does.

1. `Ctrl+click` a cell. Preview shows it, and nothing starts.
2. Press Play now to start it. A cell that already plays is marked Live.

The list next to the button switches the gizmo: Gizmo off, Clip gizmo or Layer gizmo. With a gizmo you drag the picture itself, its corners and the round handle to move, size and turn it.

## Layer, Clip and Master {#layer-clip-master}

These three belong together. They work on one layer, on one clip and on the whole picture.

| Window | Chapter |
| --- | --- |
| Layer | [Layers and blending](#layers) |
| Clip | [The Clip window](#clip-window) |
| Master | [The Master window](#master) |

The grey bands in the windows, for example Audio reactivity, Effects or Grade, fold up and down with a click.

## The Trigger window {#trigger-window}

| Section | What you set |
| --- | --- |
| Clip start | Quantize: whether a clip starts at once or on the next beat or bar. See [Starting on the beat](#clip-grid/quantize) |
| Transition | How one deck changes to the next: type, Beat sync, length, Auto cycle. See [Transitions](#decks/transitions) |
| Beat grid | Beats per bar, Nudge, Snap to beat, Bar start here. See [The beat grid](#modulation/beat-grid) |
| Tempo | Sync BPM to audio, only while an audio source runs |

## The Audio window {#audio-window}

It shows what NyrexVJ hears: the spectrum, the meters for Bass, Mid, High and Level, a dot that flashes with the kick, and the detected tempo with the button Use. Below them are Analysis with the gain, Beat tracking, Music events and More inputs and mix.

At the top you choose the source: a single program, the whole computer or an input. The same list is in the menu Audio, in the Status window and in Settings, Audio. See [Audio and music](#audio).

## The Browser {#browser-window}

The tab Presets has the factory looks and your own looks, see [Presets and sessions](#presets). The tab Library has all clips, effects and files, see [The Library](#library).

## The Status window {#status-window}

One look tells you whether everything is connected.

| Section | What it shows |
| --- | --- |
| Master level | The level slider, the level in dB and Blackout |
| Audio input | The source, Refresh devices and a level meter |
| Network | Switches for NDI and Spout, and the state of the network sync |
| MIDI | The device, its state and the last message |
| OSC | The switch for receiving, its state and the last message |

> Tip: Pull the tab out and put it below the pictures when you want to see it all evening.

![The Status window with the sections Master level, Audio input, Network, MIDI and OSC](status-window.webp)

## The status bar {#status-bar}

From left to right at the lower edge:

| Part | Meaning |
| --- | --- |
| Frame rate | Green while it holds the target, orange when it falls short |
| Warning badge | The program has something to tell you. Needs Show warnings in the status bar |
| CPU and GPU in ms | How long one frame takes on the processor and on the graphics card |
| CPU in percent and RAM | Only when switched on in Settings, Performance |
| Picture size, tempo, deck | What runs now, and how far a deck transition is |
| Audio | Off, No signal, or a small level bar with the name of the source |
| REC, network output | Only while they run |
| Spout, output | Whether Spout sends, how many outputs are open, and Output display missing when a display was unplugged |
| Emergency picture, Still picture | One of them is on, see [Still picture and emergency picture](#master/cover) |
| A name and Not ready | Something is missing for the next DJ, ten minutes before the time. A click opens the [line-up](#line-up/lineup-ready) |
| On the right | Your version, and Update available or Update ready |

View, Show status bar hides it.

## Moving windows around {#layout}

- **Move:** drag a window by its title. Marks appear. Drop it on one of them to dock it, or on the mark in the middle to make a tab.
- **Float:** pull a tab out and let go outside of the marks.
- **Keep:** NyrexVJ remembers the layout. Named layouts are workspaces, see [Workspaces](#interface/workspaces).
- **Timeline:** Timeline, Place the timeline docks it at the bottom or on the right.

## Every menu item {#menu-reference}

Menu by menu, in the order of the program. A tick in front of an item means that its window is open or its switch is on. A grey item cannot be used right now.

### File {#menu-file}

| Item | What it does |
| --- | --- |
| New empty composition | Starts with an empty composition. Undo brings the old one back |
| Save the show | Saves the show that is loaded, without a question, `Ctrl+S`. If it has no name yet, it asks for one. See [Your own presets](#presets/own-presets) |
| Save as preset... | Opens Presets in the Browser, where you type a new name |
| Export a show overview | Writes decks, clips and notes as an HTML and a CSV file, see [Exporting a show overview](#show-tools/show-overview) |
| Export show package... | Your show with all its files in one file. See [Show packages](#presets/show-packages) |
| Import show package... | Opens such a file |
| Import Resolume composition (ResoPort)... | See [Importing from Resolume (ResoPort)](#presets/resoport) |
| Install community package... | Installs looks, shaders or plugins of others. See [Community packages](#presets/community-packages) |
| Community packages... | Shows what is installed |
| Open data folder | The folder with your presets, media and settings. See [Where it is](#files/data-where) |
| Quit | Closes NyrexVJ. It asks first, unless you tick Do not ask again |

### Edit {#menu-edit}

| Item | What it does |
| --- | --- |
| Undo | Takes back the last change to the composition. See [Undo and redo](#presets/undo) |
| Redo | Brings it back |
| Copy | Copies the selected cells, the layer or the effect. See [Copy, paste and change the order](#presets/clipboard) |
| Paste | Pastes it. Grey when there is nothing to paste |
| Find an action... | Searches windows, settings pages, single settings and actions, `Ctrl+Shift+P`. See [Find an action](#show-tools/find-action) |

### View {#menu-view}

| Item | What it does |
| --- | --- |
| Workspaces | Your saved layouts, Save current layout as... and Manage workspaces.... See [Workspaces](#interface/workspaces) |
| Reset window layout | Puts every window back to its place and switches all on |
| Larger interface, Smaller interface, Normal interface size | Size of texts and buttons, `Ctrl+=`, `Ctrl+-` and `Ctrl+0` |
| High contrast | Stronger colours and borders |
| Keyboard navigation | Move through the controls with the keyboard. See [Keyboard navigation](#interface/keyboard-nav) |
| Show status bar | Shows or hides the bar at the lower edge |
| Lock the interface... | Locks mouse and keyboard with a PIN. See [Locking the interface](#show-tools/lock-interface) |

### Output {#menu-output}

| Item | What it does |
| --- | --- |
| Open output windows / Close output windows | One item that changes its name, `F8`. Closing asks first. See [Output windows](#outputs/output-windows) |
| Fullscreen | Makes the open output windows fullscreen and back, `F11` |
| Show the number of each output | Shows a big number on every output for five seconds, so you know which display is which |
| Frame rate in the output windows | Shows the frame rate in the output. Switch it off before the show |
| Outputs and mapping... | Opens Settings, Output. See [Outputs, mapping and OBS](#outputs) |
| Video routing... | See [Video routing](#outputs/video-routing) |
| New preview monitor | Another small preview window, up to four. See [Monitors](#show-tools/monitors) |
| MIDI, OSC and DMX monitor... | Shows every message that arrives. The first place to look when a controller does nothing |
| Hot standby... | See [Hot standby: a backup PC that takes over](#sync/sync-failover) |
| Pixel mapping... | See [LED pixel mapping](#stage/pixelmap) |
| Stage simulator... | See [Stage simulator](#stage/stagesim) |
| VRChat stage toolkit... | See [VRChat stage toolkit](#stage/vrchat-toolkit) |
| Start recording / Stop recording | Records the final picture, `Ctrl+Shift+R`. See [Start and stop](#recording/record-start) |
| Recording settings... | Opens Settings, Recording |
| Start network output / Stop network output | Streams picture and sound to a server, for example into a VRChat world. Grey until an address is set. See [Network output](#live-sources/network-output) |
| Network output settings... | Opens Settings, Stream |
| Snapshot into a clip | Puts the current picture as an image clip on the selected layer. See [Snapshot into a clip](#recording/snapshot) |
| Copy the output picture | Puts the current picture on the clipboard, to paste it into a chat or a picture program |
| Offline render... | See [Offline render](#recording/record-offline) |
| Collaboration... | See [Collaboration: working on a project together](#sync/sync-collab) |
| Send to OBS via Spout | Starts or stops Spout. Grey where Spout does not exist. See [Sending the picture to OBS](#outputs/obs) |
| Send via NDI | Starts or stops NDI. Needs the NDI runtime. See [NDI per output](#outputs/ndi-output) |

### Audio {#menu-audio}

| Item | What it does |
| --- | --- |
| Off | No analysis. Clips and effects follow the BPM tempo |
| Demo signal | A built-in signal that moves with the beat, good for building without music |
| One program, for example the browser | Hears only the program you pick, on Windows and Linux. See [Only the sound of one program](#one-program-sound) |
| System audio (what your PC plays) | Hears everything your computer plays |
| Live source | Hears the sound of a network stream, see [The sound of a stream](#live-sources/stream-sound) |
| Inputs (microphone, line-in) | A microphone, a line-in or an audio interface |

The list looks for programs and devices by itself. More in [Choosing a source](#audio/sources).

### Timeline {#menu-timeline}

| Item | What it does |
| --- | --- |
| Run the timeline | The main switch, off at first. See [Turning it on](#timeline/timeline-on) |
| Show timeline window | Shows or hides the window, `F4` |
| Place the timeline | Dock at the bottom, Dock on the right or Float as a window |
| Line-up | The DJs of the evening, with the button Next DJ, `Ctrl+Shift+L`. See [The line-up: next DJ with one press](#line-up) |
| Show schedule... | Columns with planned times. See [Show schedule: columns with a planned time](#show-tools/show-schedule) |
| Event automation... | Rules that react to events. See [Event automation](#timeline/timeline-events) |
| DJ show automation... | A look for every track. See [DJ show automation](#timeline/timeline-dj-show) |
| Play the timeline / Pause the timeline | Grey while Run the timeline is off |
| Stop the timeline | Grey while Run the timeline is off |
| Release hand moves | The timeline takes back what you moved by hand. See [Position, loop and hand moves](#timeline/timeline-position) |

### Creator {#menu-creator}

| Item | What it does |
| --- | --- |
| Open Clip Creator | See [The Clip Creator](#creator) |
| New 3D scene | Opens it with an empty scene |
| Start from a template | Opens it with the template you pick |
| Shader editor... | See [The shader editor](#shaders/shader-editor) |
| Text and particles... | See [The window](#generators/generators-window) |
| Effect chains... | See [Effect chains](#generators/effect-chains) |
| Open scenes folder | The folder with your 3D scenes |
| Node effect editor | See [The node effect editor](#nodes) |
| Open node effects folder | The folder with your node effects |

### Window {#menu-window}

Every window of the program in one place. A tick shows that it is open, a second click closes it.

| Group | Item | What it is for |
| --- | --- | --- |
| Top | Panels of the main window | One tick for each main window from [the table above](#tour/all-windows), Show all windows and Reset window layout |
| Top | Monitors, New preview monitor | Up to four small extra pictures. See [Monitors](#show-tools/monitors) |
| Live | Timeline | The [show timeline](#timeline), `F4` |
| Live | Line-up | The DJs of the evening, `Ctrl+Shift+L`. See [The line-up: next DJ with one press](#line-up) |
| Live | Event automation | Rules that react to events. See [Event automation](#timeline/timeline-events) |
| Live | Looks | Stored values that the show fades to. See [Looks](#show-tools/looks) |
| Live | Transitions | All transitions with small pictures. See [The window Transitions](#decks/transition-window) |
| Live | DJ show automation | A look for every track. See [DJ show automation](#timeline/timeline-dj-show) |
| Live | Show schedule | Columns with planned times. See [Show schedule: columns with a planned time](#show-tools/show-schedule) |
| Live | Show notes | Notes that are saved with the composition. See [Show notes](#timeline/show-notes) |
| Live | Pre-show check | Checks media, outputs, audio input, timecode, disk space and frame rate. See [Pre-show check](#show-tools/preshow-check) |
| Live | Clip clock | A large clock with the time of a clip. See [Clip clock](#timeline/clip-clock) |
| Live | Timecode | A large timecode display |
| Live | Dashboard | Your own knobs. See [Dashboard: knobs with curves](#modulation/dashboard) |
| Live | Find a clip in all decks | Searches the clips of every deck. See [Find a clip in all decks](#show-tools/find-clip) |
| Live | Media manager | Missing and moved files, `F6`. See [Media manager](#video/media-manager) |
| Sound and beat | Level meter | Level, bass, mid and high with a peak hold |
| Sound and beat | Clip sound | The sound of your videos. See [Clip sound](#video/clip-sound) |
| Picture and output | Multiview | Program, preview, every layer and the finished outputs side by side, `F9` |
| Picture and output | Scopes | Histogram, vectorscope and waveform |
| Picture and output | Shared playhead | One clip leads the others. See [Shared playhead: one clip leads the others](#show-tools/shared-playhead) |
| Picture and output | Draw on the output | Draw over the picture with the mouse |
| Picture and output | Make a QR code | Turns a link or a text into a picture |
| Picture and output | Video routing | Which picture goes where. See [Video routing](#outputs/video-routing) |
| Picture and output | Offline render | A film without a dropped frame. See [Offline render](#recording/record-offline) |
| Picture and output | Batch converter | Converts many videos in one go. See [Converting many videos at once](#video/batch-converter) |
| Picture and output | Hot standby | See [Hot standby: a backup PC that takes over](#sync/sync-failover) |
| Light and control | Pixel mapping | See [LED pixel mapping](#stage/pixelmap) |
| Light and control | Stage simulator | See [Stage simulator](#stage/stagesim) |
| Light and control | VRChat stage toolkit | See [VRChat stage toolkit](#stage/vrchat-toolkit) |
| Light and control | Laser output | See [Laser output](#stage/laser) |
| Light and control | MIDI, OSC and DMX monitor | Shows every message that arrives. The first place to look when a controller does nothing |
| Program | Messages | The last 20 messages. See [Messages in the menu bar](#tour/menu-messages) |
| Program | Undo steps | Goes several undo steps back or forward at once |
| Program | Animations | Your curves for controls. See [Animations](#show-tools/animations) |
| Program | Collaboration | See [Collaboration: working on a project together](#sync/sync-collab) |
| Program | Help under the mouse | Explains whatever the mouse points at |

The small windows for the show are explained one by one in [Windows for the show](#show-tools/show-windows).

### Settings {#menu-settings}

A single item without a list. It opens the Settings window, `Ctrl+,` does the same. All pages are in the [Settings reference](#settings).

### Help {#menu-help}

| Item | What it does |
| --- | --- |
| Help under the mouse | A small window that explains whatever the mouse points at. Good for the first days |
| User manual | Opens or closes this manual, `F1` |
| What's new | The list of all changes |
| NyrexVJ on GitHub | The project page in your browser |
| Releases | All versions in your browser |
| Language | The language of the interface. See [Languages](#languages) |
| Check for updates | Looks for a new version now. See [Updates](#install/updates-intro) |

<!-- part: Play live {#live} -->

# The clip grid {#clip-grid}

The clip grid is where you play. Every cell holds a clip, every row is a layer and every column is a look. At the left is a strip with the controls of every layer, below the grid is the transport bar. This chapter covers the cells, how to fill and select them, the layer strip, and starting on the beat.

Related: [The Clip window](#clip-window) for a single clip, [Decks and transitions](#decks), [Layers and blending](#layers) and [The Library](#library).

## Cells, rows and columns {#cells}

A deck starts with 4 layers and 8 columns and can grow to 16 layers and 32 columns, see [Bigger grids](#clip-grid/grid-size).

- **Cell.** Holds one clip. A click plays it on its layer, and the layer keeps playing it until you play another cell of the same layer or stop the layer. A click on an empty cell stops the clip of that layer too.
- **Row.** A layer. Layer 1 is at the bottom, and higher layers are drawn over lower ones. The grid shows them like a stack.
- **Column.** One cell per layer. A click on the column header, or the key `1` to `8`, plays every cell of that column at once. That is how you switch a whole look with one key: build looks as columns.

A cell with Ignore column trigger set in the Clip window stays out of a column start, see [Follow actions and transport](#clip-window/clip-transport).

The cell you click is the selected cell. A small triangle in its top left corner shows it, and the Clip window works on it. The column headers and the layer strip stay in view when you scroll a grid that is larger than its window.

![The clip grid with four layers and eight columns](clip-grid.webp)

## Filling the grid {#filling}

| You want to | Do this |
| --- | --- |
| Put a clip into a cell | Drag it from the Library onto the cell, or select the cell with `Ctrl+click` and double click the clip in the Library. With the double click it also plays |
| Search a clip quickly | Double click an empty cell, type a part of the name and press `Enter`. A clip that plays on this layer stops |
| Fill a cell of the selected layer in another column | Drag the clip onto the column header. It also plays at once |
| Pick from a list | Right click the cell, Assign clip |
| Replace the clip and keep the settings of the cell | Right click, Replace the clip..., type a part of the name and press `Enter`. Or drag a clip from the Library onto the cell and hold `Alt` |
| Copy, swap or move a clip | Drag the cell, see [Dragging cells](#clip-grid/drag-cells) |
| Copy a clip with its settings | Right click, Copy cell, then Paste cell in another cell. The keys are `Ctrl+C` and `Ctrl+V`, also into another deck |
| Empty a cell | Right click, Clear cell, or select it with `Ctrl+click` and press `Delete` |
| Make an effect clip | Drop an effect from the Library on an empty cell. It works on all layers below while it plays. Hold Alt to add it with opacity 0 |
| Play a sound file with a video | Drop the sound file on the video cell. The video is stretched to the length of the sound. The cell menu removes the sound again |

Put a different clip into a cell and its settings go back to their defaults, because they belong to the cell. [Copy, paste and change the order](#presets/clipboard) explains what a copied cell carries, and [Undo and redo](#presets/undo) how to take a change back.

A folder with numbered pictures (for example shot_0001.png, shot_0002.png) is one clip. Animated GIFs play.

### Dragging cells {#drag-cells}

A small text next to the mouse says what will happen before you let go.

| You drag | What happens |
| --- | --- |
| Onto an empty cell | Copies the clip |
| Onto a filled cell | Swaps the two cells, with everything that belongs to them |
| With `Ctrl` onto a filled cell | Copies the clip over the other one |
| With `Shift` | Moves the cell with its settings |
| Onto the left edge of a filled cell, a coloured line shows it | Pushes the clips of this layer one column to the right and puts the clip in between |

Locked cells are never changed. When something is in the way, for example a locked cell or a full last column, nothing changes and a message says why.

### A whole folder as a deck {#drop-folder}

Drag a folder from your computer onto the window. NyrexVJ makes a deck with the name of the folder and fills it with its pictures and videos, up to three folders deep, at most 256 clips and 32 in each layer. It takes the current deck when that is empty, otherwise the next free one. The new deck does not go live by itself. Sounds in the folder are not used.

> Tip: Make one folder for each DJ or mood on your disk and drag them in one after the other. Your decks are ready in a minute.

## What a cell shows {#cell-look}

A cell shows a small picture of its clip and the name at the bottom. If the cell has its own label, that label is shown instead.

| Mark | Meaning |
| --- | --- |
| Frame in the accent colour, moving picture | The cell plays and shows the live picture of its layer |
| Light frame | The mouse is over the cell |
| Small triangle top left | The selected cell |
| Blue frame and tint | The cell is part of a selection of several cells |
| Ring | The time left of a playing video |
| Dot | The clip stays on every deck |
| Coloured stripe | The colour you gave the cell |
| Red band File missing | The clip has no file at the moment, see [Missing files and the media manager](#library/library-media) |
| Dark box | An empty cell |

Hover a cell for a moment to see a tooltip with the mouse actions. The menu of the layer strip switches the ring and the speed sliders on and off.

## Playing and previewing {#playing}

A normal click plays the cell. Ctrl+click only shows it in the Preview window, and Preview without playing in the cell menu does the same. Use this to look at the next clip before the audience does, then press Play now. Both select the cell, so the Clip window shows it.

How the click behaves depends on the Trigger mode of the clip. With Normal the clip starts at every click, with Toggle the next click stops it, and with Piano it plays only while you hold the mouse button. The Start mode decides whether it restarts or goes on. These are set in the Clip window, see [Follow actions and transport](#clip-window/clip-transport). If the launch grid is on, a click waits for the beat, see [Starting on the beat](#clip-grid/quantize).

## Selecting and changing many cells {#cell-selection}

- **Shift+click** selects the rectangle from the cell you clicked before to this one.
- **Ctrl+Shift+click** adds or removes a single cell.
- A normal click goes back to one cell.

Selected cells have a blue frame. A bar below the grid shows how many there are and has the buttons Copy, Cut, Paste, Clear, Move or copy..., Shared settings... and Clear selection.

### Copy cells to another deck {#cell-copy}

1. Select the cells and press `Ctrl+C`, or `Ctrl+X` to cut them.
2. Switch to the other deck.
3. `Ctrl+click` the cell that should become the top left corner. That selects it without playing it.
4. Press `Ctrl+V`.

Everything goes along: the clip, loop, speed, In and Out, the trigger settings, effects, position, opacity, colour, name, note and an attached sound. Empty cells in the copied block change nothing. Locked cells, and cells that do not fit into the grid, are left out, and a message says how many. The grid grows up to its limit when it has to. Each action is one undo step.

`Ctrl+C`, `Ctrl+X`, `Ctrl+V` and `Delete` work while the clip grid has the focus. You can change them in Settings, Shortcuts.

### Move or copy {#cell-move}

1. Press Move or copy...
2. Choose where the top left cell of the selection goes, with the sliders Top left cell: layer and Top left cell: column.
3. Choose Move cells or Copy and press Apply.

The clips take their loop, speed, transport settings and clip transform with them. If the cells do not fit into the grid, nothing changes and the window says why. It also says how many clips are replaced and whether a playing clip stops. Everything is one undo step.

### What moves along {#cell-follow}

When you move a cell, a column, a layer or a deck, everything that points at it moves along: locks, notes and names, the targets of follow actions, the leading layer of the column autopilot, knobs, animations, lanes and tracks of the timeline, cues, events, the cue lists of DJs, the line-up, planned starts, the deck you are preparing, and a clip or a deck that waits for the next bar. Undo puts them back.

MIDI, OSC, DMX and keyboard assignments stay with the place, on purpose. The third button of your controller starts the third column, whatever is in it.

### Settings for all selected clips {#cell-shared}

Shared settings... opens a window with Loop mode, Clip speed, Clip length in beats, Trigger mode, Start mode, Quantize and Ignore column trigger. Tick a setting, set the value and press Apply. Only the ticked settings change, and empty cells are skipped. If the cells have different values, the window says Different values.

## What the menus of cells, columns and layers can do {#grid-menus}

Right click a cell, a column header, the name of a layer or a deck tab. These are all entries.

### Cell menu {#menu-cell}

| Entry | What it does |
| --- | --- |
| Preview without playing | Shows the clip in the Preview window only, like `Ctrl+click` |
| Rename... | A name for this cell only. Empty means the name of the clip |
| Replace the clip... | Search a clip in a list, `Enter` takes the first one. Effects, trim, position and trigger settings of the cell stay |
| Color | A coloured stripe on the cell, see [Colours for cells](#clip-grid/cell-colors) |
| Remove attached sound | Appears when a sound file was dropped on the video. The video then plays its own sound and its own length again |
| Fit | How the picture fits into the output: Original size, Fit, Fill or Stretch. With several cells selected it goes to all of them |
| Your note | A text that shows when the mouse rests on the cell |
| Save this cell, Load a saved cell | The clip with its effects and settings as a file in the folder saved_cells. You can load it into any show |
| Lock this cell | The cell cannot be cleared, replaced, moved or pasted over. It still plays |
| Clear cell | Empties the cell |
| Insert an empty cell here | Pushes the other clips of the row one cell to the right. Dropping a clip on the left edge of a filled cell does the same |
| Cut, Copy cell, Paste cell | The clip with all its settings, `Ctrl+X`, `Ctrl+C` and `Ctrl+V` |
| Clear the selected cells | Only with several cells selected, `Delete` |
| Paste a picture from the clipboard | Only on an empty cell. Turns a copied picture, for example a screenshot, into an image clip |
| Render this clip to a video file... | Puts the clip into the queue of the [offline render](#recording/record-offline) |
| Thumbnail | Another small picture for the clip: Use the current output picture, Use the picture of this layer or Use an image from the library. Back to the original thumbnail takes it away |
| Show the file in its folder | Opens the folder of the file |
| Assign clip | Picks a clip from a list |

### Column menu {#menu-column}

| Entry | What it does |
| --- | --- |
| Name of the column, colour, Any colour | Shown on the column button |
| The large text field | Your note for this column. It shows when the mouse rests on the header, and in the show schedule |
| Planned time | The time when you want to play the column, for example 21:30, see [Show schedule](#show-tools/show-schedule) |
| Quantize | A launch grid only for this column |
| Save this column, Load a saved column | The clips with effects and settings as a file in the folder saved_columns. Loading puts them into this column of any show |
| Build a column from the selected cells | Copies the marked cells, one per layer, into a new column at the end |
| Stop this column | Stops its clips. The small stop button on the header does the same |
| Insert a column before, Insert a column after, Duplicate this column | Up to 32 columns |
| Move left, Move right, Remove this column | Moves the column with everything in it, or takes it away. This changes every deck |

`Shift+click` on several headers picks them. The menu then has Duplicate the picked columns, Move the picked columns left, Move the picked columns right and Remove the picked columns.

### Layer menu {#menu-layer}

A right click on the name of a layer or on its strip opens it.

| Entry | What it does |
| --- | --- |
| Name | A # in the name becomes the number of the layer. Empty means L and the number |
| Playing clip: Clip speed, Play backwards, Loop mode | Only while a clip plays on the layer. They belong to this clip |
| Colour, Any colour | Colours the block of the layer |
| Fold this layer | The row gets very low. A double click on the layer name folds and unfolds it too |
| Insert a layer above, Insert a layer below, Duplicate this layer | Up to 16 layers |
| Move up, Move down, Remove this layer | Changes the layer in every deck. Controllers and keys follow the position: layer 2 is always the second from the bottom |
| Stop clip, Previous clip, Next clip | The same as the buttons of the strip |
| Lock content, Fader start, Start the first clip on load | See [Lock, fader start and the first clip](#clip-grid/layer-lock) |
| Keep when switching decks | The layer stays live with its clips and effects when the deck changes, for a logo or a camera. The other deck keeps its own layer at this place and gets it back when you switch the entry off. Below it, Belongs to names the deck the live layer comes from |
| Fader stop | The clip pauses while the fader of the layer is at zero and plays on from the same spot when it comes up |
| Resolution | 100, 75, 50 or 25 percent or an own size. A smaller size saves graphics power, for example for a soft background. With an own size you choose Stretch, Fit or Fill |
| Ignore column triggers | A column start does not touch this layer. A click on a cell still starts it |
| Mask the layers below, Mask only the layer below | The layer is not shown. Its brightness cuts out what lies below, see [Masking the layers below](#layers/layer-mask) |
| Crossfader bus | Neutral, A or B |
| Auto Pilot | Off, Next, Previous, Random or Shuffle, every clip once, see [Let the layer run by itself](#clip-window/clip-autopilot) |
| Transition | A type and a length from 0 to 60 seconds, see [The layer transition](#layers/layer-transition). Random transition picks another one for each change. Auto Pilot starts the next clip early begins the change before the clip ends |
| MIDI learn | Pick a control of the strip, then move a knob or press a key |
| Reset fader and transition | Puts M, A and V and the transition back |
| Copy layer, Paste layer | The whole layer with clips and effects, see [Copy, paste and change the order](#presets/clipboard) |
| Effects to other layers | Copies only the effects, see [Effects to other layers](#layers/effects-to-layers) |

### Deck tabs and more {#menu-more}

The menu of a deck tab:

| Entry | What it does |
| --- | --- |
| Prepare | Opens this deck for editing while another one plays, `Ctrl+E`, see [Prepare a deck](#line-up/prepare-deck) |
| Rename..., Colour | Name and colour stripe of the tab |
| Copy the current deck here | Replaces this deck with a copy of the one that plays |
| Fill with factory look | Puts a ready look into this deck |
| Take a deck from a saved show | Copies one deck out of another show file. It starts with the columns that were playing when that show was saved, or with its first filled column. The deck that plays cannot be replaced, so switch to another one first |
| Insert an empty deck here, Move left, Move right | Changes the order. Controllers and keys follow the position: deck 2 is always the second tab |
| Clear deck | Empties the deck |
| Close deck | Hides the deck with everything in it. The button Closed next to the tabs brings it back |
| Remove deck | Deletes it |

- Drag a layer or a deck tab by its name to move it.
- A right click on Stop in the transport bar has Stop and eject all clips.
- `Ctrl` and the mouse wheel zoom the grid.
- Window, Find a clip in all decks searches every deck, see [Find a clip in all decks](#show-tools/find-clip).

## Colours for cells {#cell-colors}

A colour helps you to sort your clips by mood, song part or DJ. It does not change the picture.

1. Right click a cell and open Color. With several cells selected, the colour goes to all of them.
2. Pick one of the colours, or No color to take it away. The cell then shows a coloured stripe.

Same color for the whole layer and Same color for the whole column colour a whole row or column in one go. Layers and columns can also have Any colour from a colour picker. The colours are saved with the deck and are copied and pasted with the cell. Putting another clip into a cell or clearing it takes the colour away.

## The layer strip next to the grid {#layer-row}

Left of the clip grid there is a narrow strip with one block for every layer, in the same row as the layer in the grid. There is no picture in it, because the grid already shows what plays.

| Part of the block | What it does |
| --- | --- |
| **L1**, **L2** and so on | The name tag with the blend mode next to it. A click selects the layer, and the tag lights up in the accent colour |
| **X** | Stops the clip of the layer |
| **B** | Bypass, hides the layer and keeps its clip |
| **S** | Solo, shows only the soloed layers |
| **M** (grey fader) | Opacity and sound level together, 1.0 changes nothing |
| **A** (pink fader) | The level of the sound of the layer, from silent to +12 dB, the same as in the Audio window |
| **V** (green fader) | The opacity of the layer |
| **A** and **B** under the faders | Put the layer on crossfader bus A or bus B. Click the lit one again for Neutral |
| **<** and **>** | The previous and the next clip in the row. Empty cells are skipped. The buttons light up while the Auto Pilot of the layer runs |
| Thin bar at the very bottom | Only for a video: how far it is. A click on it jumps there, live |

The coloured letter of a fader is its handle. A double click resets a fader. A thin coloured edge at the left of the block shows whether the layer plays, is bypassed or is soloed.

### The menu of a layer {#layer-strip-menu}

A right click on the block, on the tag or on a button opens the [layer menu](#clip-grid/menu-layer). A right click on a fader has Enter a value..., Reset and MIDI learn for this fader.

### The composition block {#composition-strip}

The block above the layers is tagged **Comp** and holds the controls of the whole composition:

| Control | What it does |
| --- | --- |
| **M** | Scales the opacity of every layer and the level of all sound |
| **A** | The master level of the sound |
| **V** | The master level of the picture |
| Crossfader | Fades between bus A and bus B. **A**, **-** and **B** move it to A, to the middle and to B |
| **Stop** | Stops all clips. In a narrow strip it is a small square |
| **Black** | The blackout: the output turns black and every clip keeps running. In a narrow strip it says **BO** |
| **T** | The transition between decks: type, beat sync, beats or seconds |

A right click on the tag or a button opens a menu with Stop all clips, Blackout, Crossfader, Transition, [Speed of all clips](#clip-window/all-clips-speed), MIDI learn and Reset faders.

### Size, width and saving {#layer-strip-settings}

The head of the strip shows the name of the working deck, a small button that makes the strip narrow and a button with three dots. Narrow, only the tag, X, B, S and a thin opacity bar remain. The menu of the three dots has:

- Narrow strip and Show composition row
- Show speed sliders and Time left on playing cells
- the width (100 to 240 pixels) and the size (80 to 125 percent)
- Reset layer strip

These settings belong to the workspace and are saved with the layout. The faders, the bus, the Auto Pilot and the transition are part of the composition and are saved in presets, decks and shows.

### Reach the strip from outside {#layer-strip-ids}

Every control has an id, so MIDI, OSC, the web interface, the REST API, the timeline and the event graph reach it:

- For layer N: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random` and `layer/N/transition-time`.
- For the composition: `master/mix`, `master/level`, `sound/master/level` and `master/stop`.

> Tip: Right click a slider to put it back to its default value. This works for most sliders in the program. To type a value, double click the number or hold `Ctrl` and click the bar. `Enter` confirms and `Esc` cancels.

## Lock, fader start and the first clip {#layer-lock}

Three switches in the right click menu of a layer change how the layer starts and stops clips. Each one shows a small mark at the layer in the strip. They are off at first and are saved with the composition.

- **Lock content.** The layer keeps the clip that plays. No other clip starts on it, not from a click, a column, a key, MIDI, OSC, the web interface or a follow action, and the clip cannot be stopped, replaced, swapped, pasted over, cleared or moved to another layer. Opacity, effects and everything else still work. Use it for a logo or a background that must stay during the whole show.
- **Fader start.** Each time the fader of the layer comes up from zero, the clip starts again from the beginning. Pull the fader down, pick the moment, push it up.
- **Start the first clip on load.** When a composition or a deck is loaded, the layer starts the clip in its first filled cell by itself. Without it, a loaded composition starts with every layer empty.

## Bigger grids {#grid-size}

A show starts with 4 layers and 8 columns and can grow to 16 layers and 32 columns.

- The + after the last column button adds a column, + Layer above the top layer adds a layer.
- The right click menu of a column button inserts, duplicates, moves or removes columns. The menu of a layer name does the same with layers.
- Every deck of the show changes with it, and so do the sound strips, the knobs and the animations that point at a layer. Layer 2 is always the second layer from the bottom.

A Resolume composition with up to 16 layers and 32 columns comes in whole.

The deck tabs have a menu too, see [Deck tabs and more](#clip-grid/menu-more).

## Layer groups {#groups-four}

There are eight layer groups. You put a layer into one in the Layer window with the list Group. In the Master window, section Groups, each group has:

| Control | What it does |
| --- | --- |
| Bus, Opacity, Blend | Work on the whole group, see [Several layers as one](#layers/layer-group-use) |
| **B** and **S** | Bypass, and solo: only soloed groups are shown |
| Eject | Stops the clips of every layer in the group |
| Speed | Multiplies the speed of every layer in the group, 0.1 to 4 times |
| Ignore column triggers | A column button of the deck does not start clips in this group |
| Play column | Starts one column only on the layers of this group |
| Effects and Transform | Act on the picture of the group |
| Column autopilot | Lets the group run through its columns by itself, see [The column autopilot](#show-tools/column-pilot) |

## Starting on the beat {#quantize}

With a launch grid you press a little early, and the clip comes in exactly on the beat.

1. Open the Trigger window and find Quantize in the section Clip start.
2. Choose Beat, Bar, 2 bars, 4 bars, 8 bars, 16 bars or 32 bars. Off starts everything at once.
3. Click a clip, a column or a deck. It waits for the next step of the grid. The small counter next to the menu shows how many launches are waiting.

The grid applies to every way of starting something: a click, the keys `1` to `8`, a deck button, MIDI, OSC, the web interface, cues, the timeline, follow actions and the layer autopilot. Play now in the Preview window and a double click on a clip in the Library stay immediate, because there you asked for the clip right now.

### A grid for one clip {#quantize-clip}

Quantize in the Clip window gives a single clip its own grid. Deck setting takes the grid of the Trigger window. With another choice this clip waits for its own grid, so one clip can start on the beat while the rest starts at once, or the other way round. A column can have its own grid too, in the menu of its header.

### Good to know {#quantize-notes}

- If you start the same layer, column or deck twice before the beat, only the last one counts. Starting a layer by hand or clearing it cancels a start that is waiting.
- If the beat clock is lost or the show is paused, launches start at once. Nothing waits for a beat that will not come.
- At most 32 launches can wait. The next one starts at once.

> Tip: Use Bar while you play and Off while you rehearse. You can switch it at any time.

# Decks and transitions {#decks}

A deck is a complete set of clips, layers and effects, and you have 16 of them. This chapter shows how to switch between them, how the transition between two decks works, and the transport bar and the Trigger window where you set it up.

Related: [The clip grid](#clip-grid), [Presets and sessions](#presets), [Build a show and save it](#build-a-show) and [An evening with several DJs](#several-djs).

## Sixteen decks {#sixteen}

The deck bar switches decks. It is the first row of the transport bar, right below the clip grid. Each deck is a complete set: all layers and columns of the show, effects, colours. A new deck takes over with a transition instead of a cut.

- **Tabs.** In the standard look every deck that is in use is a tab with its name. The deck you are on is lit in the accent colour, and a deck that is fading out stays in a dim accent colour until the transition ends. Empty decks have no tab. The button **+** at the end of the tabs goes to the next free deck. It is empty, so on air the picture turns black. During the show press Prepare first, see [Prepare a deck](#line-up/prepare-deck).
- **Picker.** When there is little room, the tabs shrink, and then they show only their number. When even that does not fit, they fold into one button, Deck and the number. It opens a picker with all 16 decks in two rows of eight. Empty decks are dim there and start blank when you click them.
- **High contrast.** With the high contrast look the bar shows 16 numbered buttons and the label Decks instead of the tabs, and folds into the picker when the window is narrow.
- **Previous and next.** The buttons **<** and **>** go to the previous and next used deck. A hover over a deck shows its name and tells you that a click switches with a smooth transition.

| Belongs to a deck | The same in every deck |
| --- | --- |
| The layers with their clips and all their settings | Tempo and beat grid |
| The eight layer groups | Transition settings and crossfader |
| The master: level, grade, audio reactions, effects, transform | Macros, LFOs, resolution and the sound mixer |

## Switching decks {#deck-switch}

| Way | What it does |
| --- | --- |
| Click on a tab | Switches with the transition |
| `Page Up`, `Page Down` | The previous and the next used deck |
| `Ctrl+1` to `Ctrl+8` | Decks 1 to 8 |
| `Ctrl+Shift+1` to `Ctrl+Shift+8` | Decks 9 to 16 |
| MIDI, OSC, web page and the other controls | Any deck |

A deck switch is a launch like any other. With a Quantize grid on in the Trigger window, a click on a deck waits for the next beat or bar. Decks and columns always use that one grid. See [Starting on the beat](#clip-grid/quantize).

During the transition the old deck goes on playing and the new one fades in over it. The layers of the new deck start their clocks at zero, the layer autopilot starts over, and feedback effects start with a clean picture. A video that you see in the old deck and that lies in the new one with the same loop and the same In and Out point runs on without a jump. A transition shorter than 0.05 seconds is a cut.

NyrexVJ prepares the first videos of the next deck before you switch, up to six, as long as the memory allows. The deck under the mouse comes first, then a deck that waits for the beat, then the next one in the row. Effects and transitions of all decks are built in the background after a show was loaded.

When every DJ has a deck, let the [line-up](#line-up) switch them: one press changes deck, name, logo and colours together.

> Tip: Fill your decks before the event, one per mood or DJ, and switch on the drop. Rest the mouse on the tab for a second before you click, then the videos start at once. How to fill decks is in [Build a show and save it](#build-a-show).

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
| Cube | Both pictures sit on two sides of a cube that turns to the new one |
| Twitch | Nervous jumps and small zooms between the two pictures |
| MultiTask | Both pictures slide past like the cards of a task switcher |

These 20 are built in. More than 200 others come with the program too, see [the window for them](#decks/transition-window).

1. Open the Trigger window, section Transition, or use the Transition list in the transport bar.
2. Choose the type. At first it is Fade. The list also holds your favorites and your own transitions, and its last line Transitions... opens the big window.
3. Set the length in seconds (0 to 10, 1.5 at first), or tick Beat sync and count in beats (1 to 32, 4 at first), so the change follows the tempo. At 128 BPM, 4 beats are 1.875 seconds.

If you switch again in the middle of a transition, NyrexVJ freezes the picture you see and fades from there, so there is never a jump.

The transition settings are saved with the project and are the same for every deck. A single layer can also fade from one clip to the next on its own, see [The layer transition](#layers/layer-transition).

### The window Transitions {#transition-window}

Window, Transitions shows every transition as a small picture, half way through the change. The entry Transitions... at the end of every transition list opens it too, for the place of that list. Besides the built-in ones you find more than 200 from the free project GL Transitions (gl-transitions.com), each with the name of its author.

1. Move the mouse over a picture and leave it there for a moment. The transition runs in the preview on the right.
2. Narrow the list with the search field (name, author or a word such as wave) or with the buttons All, Favorites, Built-in, GL Transitions, Your transitions and Video.
3. Double click the one you like. It is used for the place that you opened the window from, otherwise for the decks.
4. The buttons under the preview set it for a certain place: Use for decks, the selected layer, or the clip in the selected cell. A button in the accent colour is the place that uses it now.

A right click on a picture, Add to favorites, puts it into the short lists as well. Some transitions have settings of their own, under Shader controls below the preview. They are saved with the show, and a right click on one resets it. A layer needs a transition time above 0; when you choose a transition for a layer, it gets one second if it had none. A clip takes the time of its layer, and if that has none, the clip gets one second of its own.

> Tip: Pick your transitions before the show and mark them as favorites. NyrexVJ prepares every transition that the show uses in the background. A change in the first seconds after loading, or right after you chose another one, can still use Fade, because the other one is not ready yet.

### A video as a transition {#video-transitions}

A logo that flies over the picture while the deck changes behind it is called a stinger. A grey video can also decide where the new picture appears first, that is a luma matte.

1. Bring the video into the Library. A logo needs transparency, for example ProRes 4444, HAP Alpha, WebM with alpha or a folder of PNG pictures.
2. In the window Transitions press New video transition... and choose the clip.
3. Under Type choose Runs over the change (stinger) or Its brightness reveals the new picture (luma matte). The closed list shows the short name, Stinger or Luma matte.
4. Stinger: set Change at to the moment when the video covers the whole picture, in percent of its length (50 at first). Soft change mixes both pictures around it. Black is transparent helps with a video on a black background.
5. Luma matte: with Bright parts first the new picture comes first where the video is bright, and Soft edge makes the border soft. Without the tick the video itself is the mask, white shows the new picture. Invert turns it round.
6. As long as the video is on at first: the transition lasts as long as the video, at most 60 seconds. Without the tick the transition time counts, and the video runs faster or slower. Sound plays its sound with a level of its own.
7. Press Use for decks, or one of the other buttons under the preview. Nothing changes in the show before that.

A still picture works as well and stays for the whole time. Up to 8 video transitions are kept ready at the same time. Their sound goes to the main output of the [clip sound](#video/clip-sound), which has to be on. An [offline render](#recording/record-offline) with Clip sound switched on holds it as well. Delete asks first and takes away only the transition, the video stays in the Library.

## Your own transitions {#custom-transitions}

You can add transitions that somebody else made or that you write yourself:

| Kind | Where from |
| --- | --- |
| A file in the format of GL Transitions, `.glsl` | From gl-transitions.com or from other programs that use this format |
| A shader file with the line `#pragma nyrexvj transition`, or an ISF file with the inputs `startImage` and `endImage` | Your own, see [Transitions as shader files](#shaders/shader-transitions) |
| Built from nodes, without code | [Transitions from nodes](#nodes/nodes-transitions) |

1. Drop the file onto the window of NyrexVJ. Or press Open folder in the window Transitions and copy it into the folder `transitions`.
2. It appears in the window Transitions under Your transitions, and in all short lists. There is room for 512.
3. Use it like every other one, for decks, for layers and for single clips. Between the clips of a layer transparent parts stay transparent.

![The Trigger window with a transition of your own, its sliders and the preview](trigger-window.webp)

Create example transition, with the button Your transitions switched on, writes a small working file into the folder, and Edit in shader editor opens a file from the shaders folder. In a file, `colFrom(vUv)` is the old picture, `colTo(vUv)` the new one, and `uProgress` runs from 0 to 1.

A file with a mistake has a red name in the window. Click it, and the reason is on the right. A transition that needs a third picture is refused. When a file is deleted or does not compile, the change uses Fade or the built-in transition next to it, and the show goes on. You repair the file, and the next change uses it.

## Auto cycle {#auto-cycle}

Tick Auto cycle and choose a number of beats from 4 to 128 with the slider every (16 at first). NyrexVJ then steps through the used decks by itself and changes at that interval. It is good for the quiet hour of a party when you want to hand the controls to somebody else.

Auto cycle counts on the beat clock, so it changes at multiples of that many beats, and a paused show does not change. It needs at least two decks in use and goes to the next used deck, then round again. If a transition is still running when the time comes, that change is skipped.

## Working with decks {#deck-menu}

Right click a deck button or tab. The menu shows the name of the deck. These are its most important entries, the whole list is in [Deck tabs and more](#clip-grid/menu-more):

- **Prepare** opens the deck for editing while the audience still sees the other one, see [Prepare a deck while another one plays](#line-up/prepare-deck). The button Prepare at the right of the tabs does the same.
- **Rename...** opens a small field for a short name (up to 47 characters, letters with an accent count twice). Press Enter to keep it. An empty name goes back to Deck and the number.
- **Copy the current deck here** copies everything of the deck you are on, with its name, into this deck. It is greyed out on the deck you are on.
- **Fill with factory look** lists the factory looks. A click puts that look into this deck. A look that came with the current version is marked new in the list.
- **Clear deck** empties the deck but keeps it. When it is the deck you are on, it is emptied at once, without a transition.
- **Remove deck** takes the deck out of use, so its tab goes away. It is greyed out for the last deck in use. When you remove the deck you are on, NyrexVJ first switches to the next used deck. A cue, a rule, a key or a controller that names a removed deck does nothing, and a message says The deck is missing. That way an empty deck never comes on the screen.

In the Presets tab a double click on a factory look loads it into the current deck, and you can drag a look onto the tab of any deck. The button Fill the decks with factory looks puts 16 looks into the 16 decks in one go. It asks first.

Decks are saved with a preset and with the session. [Presets and sessions](#presets) explains what exactly is stored. Copying and pasting a single cell, a layer or an effect, and undo, are described in [Copy, paste and change the order](#presets/clipboard) and [Undo and redo](#presets/undo).

## The transport bar {#transport-bar}

Below the clip grid, and below the bar for selected cells, sits the transport bar. Its first row is the deck bar, described above. The second row has, from the left:

- **BPM**: a field you drag or type into (40 to 240, 128 at first), **-** and **+** for one BPM, and, when there is room, **/2** and **x2**. The buttons keep the value between 40 and 240.
- **Tap** sets the tempo from your taps, also with the Space key. **Resync** restarts the beat count at 1.
- **Play** runs the tempo clock and all clip motion. **Pause** freezes both. **Stop** pauses and restarts the beat count at 1.
- **Beat 2/4**, the beat in the bar, with small ticks that fill as the beat goes, and **Phase**, the position inside the beat from 0 to 1.
- **Transition**, **Beat sync** and **Auto cycle**, as in the Trigger window.

The bar fits itself to the width of the window. When it is narrow, controls at the right drop out, beginning with Beat sync and Auto cycle. Everything is always in the Trigger window. While a transition runs, a thin line along the bottom edge of the window shows its progress. More about tempo and the beat clock is in [Tempo and the beat clock](#modulation/tempo).

## The Trigger window {#trigger-window}

The Trigger window holds the settings of how things start and change. From top to bottom:

- **Clip start**: Quantize with Off, Beat, Bar and 2, 4, 8, 16 or 32 bars. A number next to the list says how many launches are waiting. The choice is saved with your settings.
- **Transition**: Type, the tick Beat sync, Length (seconds, or beats with Beat sync), the tick Auto cycle and its slider every. Under them come the controls of the chosen transition and the button Transitions... for the [big window](#decks/transition-window).
- **Beat grid**: Beats per bar (2 to 8, 4 at first). **<<** and **>>** move the grid a sixteenth of a beat earlier or later. **-** and **+** slow the beat clock down or speed it up while you hold them, like pushing a record. How much is Tempo nudge in Settings, General, Defaults, 8 percent at first. **Snap to beat** aligns the grid to the nearest beat without changing the count, and **Bar start here** makes the nearest beat the first beat of the bar. See [The beat grid](#modulation/beat-grid).
- **Tempo**: the tick Sync BPM to audio, with the detected BPM next to it. This part only shows while an audio input is active.

# Layers and blending {#layers}

A layer is one row of the clip grid: one clip, drawn over or under the other rows. This chapter is about what a layer can do: opacity and blend mode, bypass and solo, masks, the buses and groups with the crossfader, the layer transition, moving and turning the picture, and reacting to the music.

Related: [Cells, rows and columns](#clip-grid/cells), [Effects](#effects), [The Master window](#master) and [Macros, LFOs and the beat grid](#modulation).

## The layer stack {#stack}

A deck starts with four layers and can have up to sixteen. The + Layer button above the top layer of the grid adds one. NyrexVJ draws Layer 1 first and every higher layer over it.

Each layer has its own clip, opacity, blend mode, speed, scale, colours, colour grade, audio reactions and a chain of effects. The effects of a layer only change that layer. The master effects change everything.

Click the tag L1, L2 and so on in the layer strip, or one of the numbers at the top of the Layer window, to select a layer. The Layer and Clip windows then show its settings. The Master window does not change with the layer, it is always about the whole picture.

## The Layer window {#layer-window}

The Layer window works on the selected layer. From top to bottom it has:

- One numbered button for every layer of the deck, and next to them the name of the clip that plays on the selected one, or no clip.
- The section **Video** with **Opacity** (0 to 1, 1 at first), the **Blend** list (Normal at first), the list **Group** (No group or Group 1 to Group 8) and the list **Bus** (Neutral, Bus A or Bus B). While the layer is in a group, Bus is greyed out and shows the bus of the group.
- The buttons **B** for bypass, **S** for solo and **Cue**, which plays the sound of the layer on the cue output, see [The cue output](#video/sound-outputs).
- **Audio reactivity**, see [Reacting to music](#layers/layer-mods).
- **Effects**, the effect slots of the layer, see [The effect rack of a layer](#layers/layer-effects).
- **Transform**, see [Moving, scaling and turning pictures](#layers/transform).

Audio reactivity and Effects are open when you first see the window, Transform is folded. Speed, Scale, the colours and the colour grade of a layer are not here, they are in the [Clip window](#clip-window/look). The fader M, the transition and the other controls of the strip are in [The layer strip next to the grid](#clip-grid/layer-row).

## Opacity and blend mode {#opacity-blend}

Opacity fades the layer from invisible to fully visible. You set it with the slider Opacity in the Layer window or with the fader V in the layer strip, it is the same value. The fader M of the strip multiplies it. A layer at zero is not drawn at all, so a hidden layer costs nothing.

The blend mode decides how the layer mixes with what is below it. You choose it in the Layer window and in the layer strip. The menus show the common modes first and the rest under More blend modes. These are all 24:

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
| Video Bumper | Shades the picture below with the brightness of the layer as if it were a relief |

> Tip: Black counts as nothing in Add and Screen. A bright clip on a black background layered with Add shows only its bright parts, which is what you want for most neon looks.

- Each group, the master and every effect in a slot has a blend list and an opacity slider too.
- A clip can bring its own blend mode, see [Clip mixing](#clip-window/clip-mixing).
- A blend mode acts inside the bus or the group of the layer, see [Buses, groups and the crossfader](#layers/crossfader-mixer).

## Masking the layers below {#layer-mask}

Mask the layers below in the right click menu of a layer turns the layer into a mask. The layer itself is not shown. Its brightness cuts out the picture of everything under it: where the mask is white, the layers below stay, where it is black, they turn black, and grey darkens them. A text clip, a shape from the Clip Creator or a black and white video makes a good mask.

- The layers above the mask are not touched, so you can put a frame or a logo over the cut out picture.
- The opacity of the mask layer sets how strongly it cuts: at zero nothing is cut.
- The effects of the mask layer change the mask, for example a blur gives it soft edges.
- While the switch is on, the blend mode of the layer is not used. Switch it off and the layer is drawn with its blend mode again.

Mask only the layer below, in the same menu, cuts out only the layer directly under the mask layer. That layer becomes see-through where the mask is dark and keeps its own opacity and blend mode, and the layers further down stay as they are and show through. So you can cut a video into the shape of a text and keep the background under it. On Layer 1, the bottom layer, the item is greyed out, because there is nothing below it to cut.

The switch is saved with the composition. A composition without a mask is saved as before. A NyrexVJ older than 0.123 does not know Mask only the layer below and draws such a layer as an ordinary layer.

## Bypass, solo and stop {#bypass-solo}

Bypass skips a layer as if it were not there, with all its effects, and keeps its clip. Solo shows only the soloed layers, and you can solo more than one. Stop removes the playing clip from the layer. Bypass and Solo are the buttons **B** and **S** in the Layer window and in the layer strip, and Stop is the button **X** in the strip. All three are also reachable by OSC and MIDI.

## Buses, groups and the crossfader {#crossfader-mixer}

By default every layer lies in one stack and you see all of them. If you want to play two sides against each other, put layers on a bus. If you want to treat several layers as one, put them in a group. Nothing changes until you use one of these.

### Two sides with the crossfader {#crossfader-two-sides}

1. Select a layer and choose Bus A in the Layer window, or press A in its layer strip.
2. Put another layer on Bus B.
3. Move the crossfader in the block Comp of the layer strip or in the Master window, section Mixer. At the left only A is visible, at the right only B.

Layers on Neutral are not touched by the crossfader and lie over the mix, for example a logo. With Neutral layers under A and B, a tick in the Mixer section, they lie under the mix instead. The tick Monitor in the same section shows small pictures of A, B and the mix. They are drawn only while the tick is on.

The list Curve in the Mixer section decides how strong A and B are on the way. With x as the position of the crossfader from 0 (A) to 1 (B):

| Curve | Gain of A | Gain of B | Good for |
| --- | --- | --- | --- |
| Linear | 1 - x | x | The sum stays 1 |
| Constant power | cos(x pi/2) | sin(x pi/2) | No dip in the middle when A and B are different pictures |
| Both in the middle | min(1, 2 (1 - x)) | min(1, 2 x) | Both full in the middle, one fades out as the fader moves away |
| Hard cut | 1 below 0.5, else 0 | 0 below 0.5, else 1 | A switch at the middle |

The menu of the block Comp, Crossfader, has the choice How A and B are mixed. Crossfade is the normal way. With one of the blend modes B is laid over A, and the crossfader sets how strong.

### Several layers as one {#layer-group-use}

Choose Group 1 to Group 8 for a layer in the Layer window. In the Master window, section Groups, each group has a bus, an opacity, a blend mode, a bypass switch and effect slots of its own. These effects act on the layers of the group together, not on the layers outside. A layer in a group takes the bus of the group, and the group is drawn where its first layer is. More about solo, speed and columns of a group is in [Layer groups](#clip-grid/groups-four).

### Good to know {#crossfader-notes}

- A blend mode works inside the bus or the group of the layer. Put a layer with Multiply in the same bus as the layers it should act on.
- The crossfader does not change the deck transition. A deck still fades into the next deck as before, and the buses and groups of both decks are used while it runs.
- The position and the curve are the same in every deck, the groups belong to the deck.
- The picture of a bus is transparent where no layer was drawn, so a layer alone on its own bus looks the same as in the plain mix.
- Crossfader, Crossfader to A and Crossfader to B are in the list of Settings, Control like every other target, so you can put them on a controller.

## The A, - and B buttons {#crossfader-buttons}

The buttons A, - and B at the crossfader move it to A, to the middle or to B. How they do that is set in the right click menu of the composition, Crossfader, under The A, - and B buttons. The same menu has To A, Center and To B.

| Choice | What a press does |
| --- | --- |
| Jump | The crossfader jumps to the button at once. |
| Jump and return | The crossfader stays at the button while you hold it and goes back to where it was when you let go. Good for a short flash of the other side. |
| Jump, second click goes back | The first click jumps to the button. A second click on the same button goes back to where the crossfader was. |
| Fade | The crossfader slides to the button over the Fade time, from 0.05 to 30 seconds, 1 second at first. Moving the crossfader by hand stops the slide. |

The keys `Ctrl+Shift+Left`, `Ctrl+Shift+Down` and `Ctrl+Shift+Right` press A, - and B from the keyboard and follow the same choice. The choice and the fade time are saved with the composition.

## The layer transition {#layer-transition}

A layer can fade from its old clip to its new one when the clip changes. This is the layer transition, and it is not the deck transition.

1. Right click the block of the layer in the layer strip and open Transition.
2. Choose Off, one of the transitions of the decks, or Random transition, which picks one of the 20 built-in ones by chance at every clip change. Transitions... at the end of the list opens the [window with all of them](#decks/transition-window).
3. Set the length, from 0 to 60 seconds. At 0 the clip changes at once.

Above 0, the last picture of the layer, taken after its effects, fades into the new clip with the chosen type, the same way a deck fades into the next deck. Auto Pilot starts the next clip early, in the same menu, lets the Auto Pilot of the layer start the next clip one transition length before the end of the running one. A clip that is shorter than the transition is played once in full first, so the Auto Pilot never rushes through short clips.

While a layer with a length above 0 plays a clip, it keeps two extra pictures of its own size for the fade. When no layer needs them any more, they are free again after 300 frames. A layer with length 0 costs nothing. The transition is saved with the layer, so presets, decks and shows carry it. Its length can be played by MIDI, OSC and the other controls as `layer/N/transition-time`. The types are explained in [Decks and transitions](#decks/transitions).

## The effect rack of a layer {#layer-effects}

Every layer has its own chain of effects. It starts with four slots and grows with the button + Effect slot up to 32. The slots run from top to bottom on the picture of the layer, after its clip transform and its layer transform.

- In every slot you choose an effect. It has its own sliders, an Opacity, a Blend list and a row for the reaction to the music.
- **B** bypasses an effect and **X** empties the slot. Drag a slot onto another to change the order.
- A right click on the effect list gives Copy effect, Paste effect, Move up, Move down and Remove this effect.
- When one of the effects keeps its last picture (a feedback effect), the rack shows the tick Freeze feedback and the button Reset feedback. They work for all feedback effects, not only for this layer.

The master and the groups have the same rack. The sliders, the music reaction and the single effects are explained in [Effects](#effects), the clipboard in [Copy, paste and change the order](#presets/clipboard).

## Effects to other layers {#effects-to-layers}

The right click menu of a layer has Effects to other layers. It moves effect racks between layers without touching the clips.

- **Copy these effects to all layers.** Every layer gets the same effects with the same values as this layer. The effects the other layers had before are replaced.
- **Paste only the effects here.** After Copy layer on another layer, this takes only the effects of that layer. The clips of this layer stay.
- **Paste only the effects into all layers.** The same for every layer at once.

Each of them is one step for Undo. When the clipboard holds a cell or an effect instead of a layer, the two paste items are greyed out.

## Moving, scaling and turning pictures {#transform}

Every clip, layer, group and the master can be moved, scaled and turned. Nothing changes until you use it.

| What you move | Where you find it |
| --- | --- |
| One clip | Clip window, Clip transform. It belongs to the selected cell |
| A whole layer, after its clip | Layer window, Transform |
| A group | Master window, Groups, the Transform section of the group |
| The whole picture | Master window, Transform |

The values are the same everywhere:

| Value | Range |
| --- | --- |
| Position X and Y | Minus 200 to 200 percent of the picture. Positive Y moves up |
| Scale | 0.05 to 8, with Link scale to keep the proportions |
| Rotation | Minus 360 to 360 degrees |
| Anchor | 0 to 1, the point the picture turns and scales around. 0.5 is the middle |

A right click on a slider resets it, and Reset transform resets all of them. The clip transform comes first, then the layer transform, then the effects of the layer. A group and the master do it the same way before their own effects.

### With the mouse {#transform-mouse}

In the Preview window, the box next to the label switches on a gizmo for the clip or the layer. Drag inside the frame to move, drag a corner to scale and drag the round handle to turn (Shift snaps to 15 degrees). Drag the green circle to move the anchor. A double click resets everything.

### Fit mode {#transform-fit}

Only the Clip transform has a Fit mode. It decides how a picture, a video or an input fits into the output:

- **Fit** keeps the whole picture.
- **Fill** covers everything and crops.
- **Stretch** ignores the proportions.
- **Original size** shows the pixels one to one.

A shader clip is drawn at the size of the output, so all four look the same with it.

### Transform as an effect {#transform-effects}

Three effects move the picture at their place in the chain:

- **Transform** moves it there, for example before a feedback effect or after a colour effect.
- **Slice Transform** puts the picture into a slice of an output, with the fit mode of the effect and cut by the mask of the slice. The effect finds the slice by a number that never changes, so it still works when you move, rename or reorder slices. If the slice is deleted, the effect shows a warning and the picture passes through unchanged.
- **Smooth Transform** works like Transform, but the picture glides to new values instead of jumping. Glide is the time it needs for half of the way: 0 follows at once, 1 is four seconds. It counts real seconds, so it looks the same at 30 or 144 frames per second, and it holds still while the show is paused. Anchor and Fit mode are not smoothed.

Every transform that is not neutral costs one more picture pass, about as much as a simple effect. Strong reductions can look rough.

### Moving it with a controller {#transform-live}

Position X, Position Y, Scale, Scale X, Scale Y, Rotation, Rotation X and Rotation Y can be moved from outside: for the clip that plays, every layer, every group and the master.

1. Open the transform section in the Clip, Layer or Master window.
2. Press MIDI learn at its end and choose the value.
3. Move the knob on your controller.

The same values are in every list of controls: for OSC and DMX, for knobs of the Dashboard, for rules, for a lane of the [timeline](#timeline/timeline-lanes) and for [animations](#show-tools/animations). Their names are in [Control ids and kinds](#control/control-targets).

- The middle of a knob is the normal position. Position goes one picture size in each direction, scale from 1/8 to 8, rotation half a turn in each direction.
- Scale changes width and height together and keeps the proportions. Scale X and Scale Y change one side.
- There is only one value for each control. Slider, gizmo, MIDI, OSC, timeline and animation all write the same one, and the last one wins.

> Tip: Put the scale of your logo layer on one knob and its rotation on another. A small turn on the drop is enough.

## Reacting to music {#layer-mods}

The Layer window has two modulation slots under Audio reactivity. A slot takes a source (a band of the music, a macro, an LFO, the beat), a target (opacity, scale, speed, hue, brightness or saturation) and an amount. [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation) explain the sources.

The source starts at Off, and then the slot does nothing. The amount goes from 0 to 1 and starts at 0.5. The two slots work on the layer they belong to, so every layer can react in its own way. The master has two slots of the same kind with the targets Level, Hue, Brightness and Saturation, see [Reactions, macros and LFOs](#master/master-react). Each effect in a slot has its own music reaction too, see [Reacting to the music](#effects/effect-react).

## Limits and cost {#layer-limits}

- A deck has up to 16 layers and 8 groups. A layer is in one group at most, and a group cannot hold another group.
- The crossfader is global and the groups belong to the deck. Decks have no A and B of their own.
- The network sync sends the position of the crossfader, but not the bus or group of a layer. A follower needs to load the same show to have the same buses, see [Show sync and timecode](#sync).
- A bus, a group and a layer transition each need extra pictures of the size of the composition. They are created when you first use them and released after 300 frames without use.
- Measured with software drawing on the processor at 960 x 540 with four layers: 23.4 ms plain, 29.7 ms with two layers on A and two on B, 37.9 ms with two groups of two layers. The numbers show the relation, not how long your graphics card takes.

# The Clip window {#clip-window}

The Clip window is where you set up one clip in one cell: how it is placed, how and when it starts, what follows it, and the colours and the look of its layer. Some clips add controls of their own.

Related: [The clip grid](#clip-grid), [Video and image clips](#video), [Text, particles and effect chains](#generators) and [Effects](#effects).

## The selected clip {#selected-clip}

The Clip window shows the clip in the selected cell. If that cell is empty but the layer is playing something, it shows what the layer plays. If no clip is selected, the window asks you to select one in the deck or to click a clip in the Library.

At the top you see a picture of the clip and its name. Under it stands the place of the cell, for example Layer 2, Column 5, and the kind of the clip in the accent colour, for example Video file, Image file, Shader file, 3D scene, Text clip, NDI input or Camera or capture card. A shader with several passes also shows the number of its Buffers, and a shader that writes alpha shows Alpha output.

![The Clip window with speed, scale, colours and the colour grade](clip-window.webp)

## What the window shows {#clip-order}

The window is one column of sections. Which of them you see depends on the kind of clip. From top to bottom:

| Part | Shown for |
| --- | --- |
| Video or Image, with the details of the file | video and image files |
| Playback | video files |
| Clip transform | every clip |
| Clip effects | every clip, see [Effects of one clip](#clip-window/clip-effects) |
| Transport and Clip mixing | every clip |
| Beat loop | the clip that plays now |
| Follow action, Layer autopilot and Column autopilot | every clip |
| Edit... and Open folder | text and particle clips |
| A note that the file is missing | a clip whose file is gone |
| Shader messages and Shader controls, with MIDI learn | shader files, sources from the node editor, and the clip Strobe |
| Spout input, NDI input, Camera or capture card, Network stream input, Plugin source | the matching live sources |
| Camera, Glass, Light, glow and fog and Shared 3D world | 3D models and 3D scenes |
| Look, Color and Grade | every clip |

Some of these belong to the cell and some to the layer. This matters when you copy or replace things.

- **The cell** keeps Playback (with the values of the shader controls), Clip transform, Clip effects, Transport, Clip mixing and Follow action. The same clip in two cells can have different values. Another clip in the cell sets them back to their defaults. To take the settings along, see [Filling the grid](#clip-grid/filling).
- **The layer** keeps the Layer autopilot, Camera, Glass, Light, glow and fog, Shared 3D world, Look, Color and Grade. They stay when you change the clip on that layer. Random seed belongs to the whole composition.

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
- **Quantize.** Deck setting uses the grid chosen in the Trigger window. With Beat, Bar or 2 to 32 bars this clip waits for that grid alone. Off starts it at once even when the deck waits for the bar. See [Starting on the beat](#clip-grid/quantize).
- **Ignore column trigger.** The clip stays out of a column trigger. Clicking the clip itself still starts it.
- **Plays on.** Own layer plays the clip where it is. Selected layer and First free layer put a copy into an empty cell of that layer for as long as it plays, see [Where a clip plays](#show-tools/clip-target).
- **Persistent on every deck.** The clip stays in its cell on every deck where that cell is empty and plays on when the deck changes. Good for a logo.
- **Follow the opacity and bypass of the source.** Only for the route clips of the Library. Off shows the picture of a layer or group even when that layer is faded out or bypassed. On lets it fade with it.

### What comes next {#clip-follow}

Under Follow action you choose what the layer plays next and when.

| Setting | Choices |
| --- | --- |
| Then play | Layer setting, Do nothing, Next clip, Previous clip, Random clip, Shuffle, every clip once, First clip, Last clip or Clip number (a column) |
| After | End of clip, Beats (1 to 128) or Clip frames (1 to 512) |
| Repeats | 1 to 64. The time runs that many times before the action fires |

- Empty cells are skipped.
- End of clip exists for video clips only, because other clips never finish. It means one full run between the In and the Out point. In ping-pong each direction counts as one run.
- Clip frames count at the frame rate of a video and at 30 a second for other clips.

### Let the layer run by itself {#clip-autopilot}

The Layer autopilot offers the same list for the whole layer. It works for every clip that has Layer setting as its follow action. A start by hand, clearing the layer or switching the deck starts the time again.

Random seed is a number field below the autopilot. It is saved in the preset, so the same seed gives the same order after the same start. Reset transport appears when something differs from the defaults and puts the transport settings and the follow action of this clip back.

## Clip mixing {#clip-mixing}

The section Clip mixing changes how the layer mixes while this clip plays.

| Setting | What it does |
| --- | --- |
| Clip blend mode | Replaces the blend mode of the layer. Layer setting keeps it |
| Clip transition | The transition into this clip. Transitions... at the end of the list opens the [window with all of them](#decks/transition-window) |
| Own transition time | The length of that transition. So a single clip can cut hard while the others fade |
| Mute the sound of this clip | Keeps the picture, stops the sound |
| Hide the picture of this clip | Keeps the clip and its sound running, but the picture is not mixed into the layer |
| Skip the effects of the layer | While this clip plays, the effects of its layer are left out. The effects of the clip itself, of the group and of the master still run |
| Channels R, G, B, A | Each button takes red, green, blue or the transparency out of the clip. With A off the clip has no transparent areas any more |
| Alpha type | Premultiplied or Straight. Try Straight when soft edges of a clip show a dark or bright seam |

## Effects of one clip {#clip-effects}

A clip can have effects of its own. They travel with the clip and run before its transform and before the effects of the layer.

1. Select the cell and open the section Clip effects in the Clip window.
2. Drop an effect from the Library there, or right on the cell in the grid.
3. Set the sliders, as in every [effect slot](#effects/slots).

**Clip opacity** in the same section fades this clip alone, on top of the opacity of the layer. A right click on the slider puts it back to 1.

## Beat loop {#beat-loop}

Beat loop appears while the selected clip plays. It is good for a build-up before a drop.

1. Press 1/4, 1/2, 1, 2, 4 or 8. The clip repeats that many beats from this moment, in time with the beat clock, as long as the button is lit.
2. Press the lit button again or End the loop to let go.

With Catch up the clip then goes on where it would be without the loop, so it stays in step with the music. Without it the clip goes on from the loop. A new clip on the layer, a deck change or loading a show ends the loop.

## Shuffle, every clip once {#follow-bag}

Random can pick the same clip twice in a row and can leave a clip out for a long time. Shuffle, every clip once plays every filled cell of the layer once in a mixed order, and only when all have played does it mix them again. The clip that just played is never the first of the new round, so nothing repeats at the joint.

You find the choice in the layer autopilot and in the follow actions. The round is kept per layer while the program runs.

## Speed and direction of all clips {#all-clips-speed}

Right click the block **Comp** of the layer strip and open Speed of all clips. The setting works on top of the speed of each layer and clip, so the clips keep their speeds relative to each other.

- **<<** plays all clips backwards, **||** pauses them all and **>>** plays them forwards again.
- **Speed** goes from 0 to 4 times. Normal puts it back to 1.
- While the speed is not normal, the block says so in its tooltip and shows a small mark.

It reaches videos, image sequences and every clip that runs on the clock of the layer, such as shaders, text and 3D scenes. Live sources such as cameras and NDI are not slowed down. The setting is saved with the composition, and one with normal speed is saved as before.

## Look and colour {#look}

These settings belong to the layer. They stay when you play another clip on it.

| Section | Control | What it does |
| --- | --- | --- |
| Look | Speed | How fast the clip moves, 0.1 to 4 times |
| Look | Scale | Zooms the clip, 0.25 to 4 times |
| Color | A, B and Swap | The two colours in which generative clips are drawn, orange and cyan at first |
| Color | Rainbow | Colours of the rainbow instead of the two |
| Color | Palette | A ready pair of colours. One click recolours a whole look and switches Rainbow off |
| Color | Run through your colours | Lets A and B step through your saved colours with the beat. Beats per colour sets how long each one stays, Blend between colours makes the change soft |
| Grade | Hue, Saturation, Brightness, Contrast | Colour correction of the layer. Reset grade appears once something is changed |

The palettes are Orange / Cyan, Neon Pink / Blue, Synthwave, Toxic, Ice, Sunset, Acid, Gold, Violet and Mono. The four Grade controls exist for the whole picture too, see [The Master window](#master).

### Eyedropper and your own colours {#own-colours}

Next to every colour field in NyrexVJ sit two small buttons:

- **Eyedropper** takes a colour from the window. Press it, then click anywhere, for example on the output preview. Esc or a right click cancels.
- **Palette** opens your own colours, up to 32, and five ready rows: Neon, Fire, Ice, Pastel and Grey. A click takes a colour.

In the palette, Add this colour keeps the current colour and Add a set takes over a whole row. A right click on one of your colours replaces it with the current one, removes it, sorts all of them by brightness or hue, or turns the order around. Your sets keeps your colours under a name, up to 16 sets.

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

Shared 3D world puts several layers into one space:

1. Choose World 1 to World 4 in the list 3D world, on every layer that belongs together. Own scene is the normal way.
2. Place the layer with World position X, Y and Z (minus 4 to 4, in units of the size of the lowest layer), World turn (minus 180 to 180 degrees) and World size (0.1 to 4).

The objects of these layers then hide each other where they overlap. The lowest visible layer decides camera, lights and sky, and the others are placed relative to it. All layers of one world must have the same resolution. Camera and world values belong to the layer and are saved with it. More is in [Shared 3D worlds](#creator/shared-worlds).

### Light, glow and fog {#scene-look}

These controls work on top of the look of the scene while it plays, so you can play with a stage live. All of them can be moved by MIDI, OSC, DMX and the timeline.

| Control | Range | The scene as it is |
| --- | --- | --- |
| Light | 0 to 2 | 1 |
| Sky brightness | 0 to 2 | 1 |
| Sky as background | 0 to 1, fades the sky in | 0 |
| Glow | -1 to 1 | 0 |
| Light beam | 0 to 2 | 1 |
| Fog | -1 to 1 | 0 |
| Fog: Start | -3 to 3 | 0 |
| Fog: Height | 0 to 2 | 1 |
| Fog: Color A | 0 to 1, mixes in colour A of the layer | 0 |

Glow, Fog and Sky as background also work on models and on built-in scenes that have none of their own. Sky as background needs a scene without a transparent background.

> Tip: Put Light on a fader and Fog on a knob. On a break you pull the light down and let the fog in, on the drop you open both again.

## What is not in this window {#clip-elsewhere}

Some things that sound like clip settings are somewhere else:

- The sound of a video or an audio clip is mixed in the window Window, Clip sound, see [Clip sound](#video/clip-sound).
- Optical flow, the smoother motion between video frames, is a switch in Settings, Video, see [Smoother motion with optical flow](#video/video-flow).
- Opacity, blend mode, bus, group, bypass, solo and the effects of the layer are in the Layer window and in the layer strip, see [Layers and blending](#layers).
- Person Key and Person Cutout are effects that you put into an effect slot, see [Finding people in the camera picture](#live-sources/person-detection).
- The audio reaction of the layer is under Audio reactivity in the Layer window, see [Reacting to music](#layers/layer-mods).

# The Library {#library}

The Library is the tab of the Browser where you find everything you can play: clips for the cells, effects for the effect slots and the files your own scenes use. You search it, filter it, mark favorites, tag clips and replace a clip in all cells at once.

Related: [The clip grid](#clip-grid), [Video and image clips](#video), [Your own clips and 3D scenes](#own-content) and [Move a show to another PC](#move-show).

## Clips, effects and assets {#library-modes}

The three buttons at the top of the Library tab switch the view:

- **Clips** lists everything you can put into a cell.
- **Effects** lists everything you can put into an effect slot.
- **Assets** shows the files your own scenes can use.

The search field next to them finds items by name, in the Clips view also by tag. Hover the field to see a hint for the search words. A line at the bottom says how many items are shown, for example 12 / 162 clips.

![The Library tab in the Clips view](library.webp)

## Filtering clips {#filters}

In the Clips view a row of 13 filter buttons narrows the list: All, 2D, 3D, Models, Scenes, Spout, Media, Shaders, Live, Generators, Favorites, Routing and Recent. The row wraps when the tab is narrow. The search field works on top of the filter, so a filter and a search word together show only clips that fit both.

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
| Favorites | The clips you added to the favorites, from all of the above |
| Routing | The clips that take a picture from inside the program, see [Video routing](#outputs/video-routing), and the logos and the camera that follow the [line-up](#line-up/dj-clips) |
| Recent | The clips you played last, the newest first |

Audio files from the media folder show up in All and 2D, and in Favorites when you marked them. Media shows images and videos only.

## What a tile shows {#library-tiles}

Every clip is a tile with its picture and its name. The tiles are as many per row as fit into the tab. On the tile you may see:

- A small mark **new** next to the name, or in a corner when the name is long, for clips that came with the current version. It goes away with the next minor version.
- A **badge** in the top right corner that tells the kind: Camera, Plugin, Audio, Video, Image, Text, Particles, Sequence or Stack, or 3D for 3D clips. Sequence and Stack are [clip lists](#library/clip-lists).
- A **coloured card** instead of a picture for Spout, NDI, streams, routing, feedback and the pictures of the line-up. It says what comes in.
- A small **diamond** at the top left for a favorite.
- A red band **File missing** when the clip has a path but the file is gone.
- A blue frame when the tile is part of a selection, see [Selecting several clips](#library/library-select).

Hold the pointer over a tile for a moment to see a tooltip with the name, the tags, the details of the file or scene (size, frame rate, duration, codec) and four reminders: a double click puts the clip into the selected cell and plays it, Ctrl+click or Shift+click selects several clips, you can drag it onto any cell or column, and a right click offers more.

## Using a clip {#using-clips}

- **One click** selects a clip. Nothing changes in the picture.
- **A double click** puts it into the selected cell and plays it. This start is always immediate: the launch grid of the Trigger window does not hold it back, because you asked for the clip right now.
- **Dragging** puts it onto any cell, or with a column header into the selected layer of that column. Hold `Alt` over a filled cell to change only the clip and keep the settings of the cell. Without `Alt` a cell that gets a different clip starts with the default playback, transport and transform settings.

**One click is enough**, the box behind the filter buttons, brings back the way of older versions, where a single click plays at once. Leave it off for events: a wrong click then never reaches the audience. The same box is at the top of the Presets tab.

A right click on a tile opens a menu:

- **Put into the selected cell** names the cell, for example Layer 2, Column 5.
- **Put into the next free cell of** lists the layers from the top one down and uses the first empty cell of that layer from the left. When the layer has no free cell you get a message.
- **Add to favorites** or **Remove from favorites**, **Edit tags** and **Replace this clip everywhere**, described below.
- **Edit in the Clip Creator** for scenes you made yourself.

## Favorites and tags {#favorites-tags}

Right click a clip and choose Add to favorites. Favorites show a small diamond in the list and are all in the Favorites filter. For words of your own choose Edit tags:

1. Type a word in the field New tag, for example `intro` or `red`, and press Enter or Add tag.
2. Or click a word under Tags in your library. It lists up to 16 tags that other clips already use.
3. Click a tag of the clip to remove it.

A clip has up to 8 tags of up to 24 characters. They are stored in small letters, spaces become dashes, and a `#` at the start, quotation marks and backslashes fall away. So `Red Glow` becomes `red-glow`.

The search field knows the tags:

| You type | It finds |
| --- | --- |
| `red glow` | Clips where every word is part of the name or of a tag. Capital letters do not matter |
| `tag:red` | Clips with a tag that starts with `red` |
| `is:fav` or `is:favorite` | Only favorites |
| `is:fav tag:intro glow` | All of that together |

Favorites and tags are saved in `library_meta.json` in the data folder and not inside presets, for at most 4,096 clips. They belong to the name of the clip, so a file that you rename starts without them. A file that cannot be read is kept as `library_meta.json.damaged`, and you start with an empty list.

## Selecting several clips {#library-select}

Ctrl+click adds or removes a clip in the Library, Shift+click selects the range from the last clip you clicked, in the order of the list as it is filtered now. Selected tiles get a blue frame. A bar under the list says how many clips are selected, for example 3 clips selected, and offers these buttons:

- **Mark as favorite** and **Remove favorite** for all selected clips.
- **Put in a row** and **As a slideshow**, see [below](#library/library-more).
- **Clear selection**.
- A field **Name of the list** with two buttons that make one single clip of the selection, see [Clip lists](#library/clip-lists).
- A field **Tag** with the button **Add tag to all**. A message says how many clips were tagged.

A normal click clears the selection and selects only this clip. A clip that the project names but that has no path and no file is not listed here, you find it in the [media manager](#video/media-manager).

## Replacing a clip everywhere {#replace-clip}

If you swap a video for a better version, you do not have to touch every cell. Right click the clip in the Library and choose Replace this clip everywhere, then pick the new clip. Every cell of every deck that plays the old clip then plays the new one. Layer, effect and mixing settings stay.

The menu item opens a small window with a short explanation, the tick Keep the playback settings of the cells, a search field and a list of the other clips. The search field understands the same words, `tag:` and `is:fav` as the Library, and the list shows all clips, whatever filter button is on. A click on a clip makes the replacement and closes the window.

Tick Keep the playback settings of the cells if you want the speed, loop and start of each cell to stay as they are. Without the tick the cells that change start with default playback, transport and transform settings. The message afterwards says how many cells now play the new clip. Undo (`Ctrl+Z`) takes the whole replacement back in one step.

Replacing is for a clip you still have. If a file is gone, the media manager can link a new file to the clip, see [Missing files and the media manager](#library/library-media).

## Recent clips, slideshows and watched folders {#library-more}

| Function | What it does |
| --- | --- |
| Recent | The last filter button of the Clips view. Shows the clips you played last |
| Play on hover | At the bottom of the Clips view. Shows a clip running in its tooltip |
| Put in a row | In the bar for several selected clips. Puts them into the empty cells of the selected layer, from the selected cell on |
| As a slideshow | In the same bar. Puts pictures in a row that go on after a number of beats and fade into each other. The beats and the fade are next to it |
| Watch the folders | At the bottom of the Clips view. Brings new files in by themselves |
| Newest first | In the Presets tab. Sorts your presets by date, one more click by name |

## Clip lists: several clips as one {#clip-lists}

A clip list is one clip in the Library that contains up to 16 others.

1. Select the clips in the Library with `Ctrl` or `Shift`. A bar appears under the list. Type a name into the field Name of the list, only then the two buttons next to it work.
2. Press As one clip that plays them in turn. Every clip plays for its number of beats, and 0 plays a video once to its end.
3. Or press As one clip with all of them on top of each other. Every clip then has its own opacity and blend mode.

The new list goes into the Library and into the selected cell as well.

To change the list later, right click it and pick Edit the clip list.... The window shows its clips from the first to the last. Beats, or Opacity and the blend mode, belong to each clip, Up moves it forward and Remove takes it out. Add the selected library clips puts more of them at the end. Press Save when you are done.

## The Effects view {#library-effects}

The Effects view lists every effect that can go into an effect slot, in one column. What the effects do is in [Effects](#effects).

| You do | What happens |
| --- | --- |
| Click | The effect goes into the first free slot of the selected layer |
| `Shift+click` | The Preview window shows the effect over the output picture. The audience sees nothing. A second `Shift+click` or Stop the effect preview ends it |
| Drag | Drop it on a slot of any layer, group, clip or the master, or on a cell. Hold `Alt` while you drop it to add it with opacity 0, and fade it in when you want |
| Right click | Show in the preview, **Add to layer** with the number of the layer, **Add to master**, and **Edit in the node editor** for an effect made from nodes |
| Click the star | Marks a favourite. Favourites only shows just these |
| Click the arrow in front of a name | Shows the presets of this effect. Click one or drag it onto a slot |

- The search field filters by name.
- An effect that does not compile is red, and its tooltip says why.
- Effects of the current version carry the small mark **new**, and 3D effects a **3D** at the right.
- The line at the bottom says how many effects are shown, for example 40 / 120 effects.

## The Assets view {#library-assets}

Assets shows your favourite folders and the files your own scenes and clips can use:

- **Favourite folders**: up to 8 folders that you use often. Enter the path or press ..., then the button next to it. A click on a folder shows its pictures, videos and sounds, at most 500, and a double click on a file puts it into the selected cell. A file that is not in the Library yet is added first, double click it once more then. The x takes a folder out of the list, the folder itself stays.
- **Models**: the model files. Files that are not .glb are greyed out, because only .glb files can be used in your own scenes.
- **Textures**: the files of the textures folder.
- **Images and videos**: your media files. A double click puts the clip of that file into the selected cell. If the program has not seen the file yet, a message asks you to scan again first.
- **Your scenes**: scenes you saved in the Clip Creator. A click opens the scene in the Clip Creator.

At the top are the buttons **Models folder**, **Textures folder**, **Scenes folder** and **Media folder**, which open these folders, then **Scan again** and **Open Clip Creator**. An empty list says Nothing found.

## Files and folders {#library-files}

The Library lists up to 512 pictures and videos and 128 sounds. The bottom of the Clips view explains where your own files go and shows the path of each folder: 3D models (`.glb` or `.gltf`), images and videos (drag them onto the window or put them into the folder) and your own shaders (`.glsl`, `.frag` or `.fs`, changes are picked up when you save). The buttons are:

- **Open models folder**, **Open media folder** and **Open shaders folder**.
- **Create example shader**, which writes a small shader that you can open in any text editor.
- **Scan again**, which looks for new model files without a restart. Removed files stay in the list until the next start.
- **Open Clip Creator**, which builds your own 3D scenes from shapes, models, lights and audio reactions.

### Dropping files onto the window {#library-drop}

Files that you drag onto the window are copied into the right folder in the background. A bar below the grid shows the progress and has Cancel. The show goes on meanwhile. NyrexVJ looks at the free space first and always leaves 512 MiB free. A picture can have up to 256 MiB, a video or a sound up to 512 GiB.

- **A folder** becomes a deck of its own, see [A whole folder as a deck](#clip-grid/drop-folder).
- **A folder of numbered pictures** (frame_0001.png and so on) is one clip. Linking, collecting and show packages work with it.
- **A file that you export again** under the same name is loaded again as soon as it is complete. That can take up to 10 seconds. The clip on the screen changes while it plays.

[Files and the data folder](#files) shows where those folders are on your computer.

## Missing files and the media manager {#library-media}

A clip keeps its place in the project when its file is gone. In the Library its tile shows File missing, and in the Clip window an orange note says so. The cell keeps its settings and plays again as soon as a file with that name is back in the media folder. A clip that the project names but that never had a path is not listed in the Library at all.

The media manager is under Window, Media manager. It has four tabs:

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

Related: [Build a show and save it](#build-a-show), [Move a show to another PC](#move-show), [Bring a Resolume show over](#resolume-import) and [Files and the data folder](#files).

## Factory looks {#factory-looks}

The Presets tab starts with 42 finished looks. Each one is a complete deck with clips, effects and reactions to the music, so you can play at once and learn from them.

| You want to | Do this |
| --- | --- |
| Try a look | Double click it. It loads into the current deck, is on air at once and sets the tempo to the tempo of the look |
| Look at a look before the audience sees it | Open a deck with [Prepare](#line-up/prepare-deck) first. The double click then loads into that deck, and the picture and the tempo stay |
| Put it into another deck | Drag it onto the tab of the deck, or right click, Load into deck. The tempo stays as it is |
| Fill all decks at once | Press Fill the decks with factory looks. It asks first and then puts 16 looks into the 16 decks, from Hyperdrive in deck 1 to Cyber Rain in deck 16 |
| Load with a single click, as in older versions | Tick One click is enough at the top of the tab. Leave it off for events |
| Take it back | `Ctrl+Z`. The tempo stays as it is |

These looks are there: Neon Club, Reactor Room, Riot Glitch, Brick Voxel, Neon Signal, Primal Worlds, Hangar Flight, Hyperdrive, Neon Cathedral, Chrome Meltdown, Shatter Storm, Mandala Machine, Terrain Flight, Tesseract Club, Feedback Galaxy, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube, Pop Art, Fractal Overdrive, Reactor Control, Neon Underground, Orbit Station, Glitch Riot Club, Mirror Ball Party, Hologram Lab, Voxel Dreams, Infinite Mirrors and Storm Chaser.

> Warning: Fill the decks with factory looks replaces all 16 decks of the open composition. Save your own work with `Ctrl+S` before you say yes.

![The Presets tab with the factory looks](presets.webp)

## Your own presets {#own-presets}

1. Press `Ctrl+S`, or choose File, Save the show. The first time NyrexVJ asks for a name.
2. From then on `Ctrl+S` saves the same show again, without a question. A message says that it is saved. Do it whenever something works.
3. To save under another name, open the Presets tab of the Browser, type the name under Save current look and press Save.
4. A double click on a preset in the list My presets opens that show.

A right click on a preset has Load, Overwrite with current and Delete. Overwriting and deleting ask first, and so does saving under a name that belongs to another preset.

> Note: While the Clip Creator, the shader editor or the node effect editor is in front, `Ctrl+S` saves what is open there and not the show.

### The trash {#preset-trash}

A deleted preset is not gone. **Trash** below My presets lists what you deleted. A click brings a preset back. When its name is taken in the meantime, it gets a number. The files are in `presets/trash` in the data folder, and the newest 200 are kept.

| A preset holds | It does not hold |
| --- | --- |
| Every deck in use with its layers, cells, effects, colours, groups and master | The media files. It knows a clip only by its name |
| Macros, LFOs, crossfader, the clip sound mixer and the [line-up](#line-up) | The library, the timeline and the cue list |
| Tempo, beats per bar and picture size | The output setup. That is a [venue setup](#outputs/venues) |

A preset is a small file in the `presets` folder, so you can copy it to another computer. If a media file is not in the library there, its cell shows a missing clip that plays again once you link the file. The message after loading says how many things could not be loaded, and the log names them. To take the files along as well, use a [show package](#presets/show-packages).

Loading a preset replaces the open composition. The audience sees no cut: the last picture stays until the first clips of the new show are ready, at most four seconds, then the transition of the old show runs. Load a show with its transition in Settings, Output switches this off. A beat loop, the autopilots and starts that wait for the beat begin fresh. When the tempo comes from outside, for example from Ableton Link, a MIDI clock or DJ players, NyrexVJ keeps that tempo. Undo brings back the decks and layers, but not the name, the tempo or the picture size. A preset from a newer version of NyrexVJ is refused.

## The session {#session}

The session is the state of the program as you left it. The next start opens exactly like that, unless you turn off Restore last session on start in Settings, General, or start with `--fresh`.

- It is written to `autosave.json` when you close the program and every 30 seconds while something changed. An offline render and a second NyrexVJ that runs at the same time do not write it.
- The last ten autosaves are kept in the folder `recovery`, a new one at most every two minutes. A Clip Creator scene that you did not save is kept there too.
- After a crash the old session is not loaded by itself. The window Recover your work opens instead, see [Autosave and recovery](#files/data-autosave). With [Start again by itself after a crash](#interface/crash-recovery) switched on, NyrexVJ starts by itself and loads the newest autosave without asking.

## Show packages {#show-packages}

A show package is one file that holds your current show and every file it uses. It ends in `.nyxshow`. Presets and sessions only remember clips by name, a package brings the clips themselves. The guide with all steps for a move is [Move a show to another PC](#move-show).

![The Show package window](show-packages.webp)

### Make a package {#show-package-make}

1. Open File, Export show package... The window opens on the Export tab.
2. Give the show a name and, if you like, notes for whoever opens it.
3. Choose where to save. Suggest a place fills in a file in the shows folder of the data folder.
4. Open Presets to pack too and Venue setups to pack too and tick what should travel with the show. Pack the cue list, Pack the timeline and Pack my controls (MIDI, OSC and DMX mappings and keyboard shortcuts) add those.
5. Press Check what goes in. NyrexVJ lists every file the show uses, with its kind and size.
6. Press Create the package. Cancel stops it and leaves no half written file.

Files that are missing, too large or have a name that cannot be used are listed and left out, and you see why. Built-in clips and effects are not packed, because every NyrexVJ has them. Plugins are never packed, only their names are listed. Live sources such as Spout, NDI and cameras come from the other computer. The whole list is under [What travels and what does not](#move-show/move-what).

NyrexVJ cannot know whether you may pass a file on. Write in the last column where a file comes from or its licence. Whoever imports the package sees it.

### Open a package {#show-package-open}

1. Drop the `.nyxshow` file on the window, or open File, Import show package..., type the path and press Check package.
2. Read the list. It says for every file what would happen: will be added, already here and the same, you have a different file, not in the package, or the name cannot be used. Nothing is changed yet.
3. Choose what happens when you have a different file with the same name, see the table.
4. Press Import. If something goes wrong halfway, everything is put back as it was.
5. Press Open the show.

| Choice | What it does |
| --- | --- |
| Keep mine | Leaves your file alone. This is the default |
| Keep both | Copies the new file under a name such as `loop (2).mp4` and changes the show to use it |
| Replace mine, save it first | Copies your file to the `show_backups` folder, then replaces it |

Also replace my cue list, Also replace my timeline and Also replace my controls are off at first. A replaced cue list or timeline is used after the next start.

### Clips that are missing {#show-package-missing}

If a clip or effect is neither in the package nor on your computer, its cell stays empty and the window lists it. NyrexVJ never puts a different clip there. If the files are on a drive you have, use Find missing files and point to a folder. Files that are exactly the same as the ones the package knew are ticked. A file that only has the same name is shown but not ticked, so you decide. Press Copy the ticked files to bring them in.

### Is it safe? {#show-package-safe}

A package is only data. Every file has a checksum, the folder is chosen by the kind of file, and only the usual file endings are accepted. Opening a package can never start a program or write outside the data folder. A package holds at most 4,096 files and 16 GiB. One that is damaged, cut off or from a newer version of NyrexVJ is refused, and nothing on your computer is changed.

## Community packages {#community-packages}

A community package is one file that ends in `.nyxpack`. Somebody put presets, shaders, node effects, masks, venue setups or a plugin into it, so you can install them in one step, update them later and remove them again. For your own show use a [show package](#presets/show-packages) instead.

![The Community packages window](community-packages.webp)

### Install a package {#community-install}

1. Drop the `.nyxpack` file on the window, or open File, Install community package..., type the path and press Check package.
2. Read the top of the page: name, version, picture, author, licence, the NyrexVJ versions it was made for and the fingerprint of the file. If the author published a fingerprint, compare it. A different value means that it is not the file the author made.
3. Look at What will happen. It names every file and what would be done with it. Nothing is changed yet.
4. Read the hints above the table. Red hints stop the installation and say what to do. Yellow hints need your consent or are good to know.
5. Press Install package.

If you already have a file with the same name but other content, choose Keep my files, install the rest or Replace my files, mine are saved first. The second one moves yours to the `package_backups` folder.

### What can stop an installation {#community-blocked}

- The package was made for other versions of NyrexVJ.
- It needs another package, or a newer version of one, or it would break a package you have.
- A file belongs to another package.
- A plugin in it has the same name as one of yours, is still switched on, or the plugins folder is full (16 at most).
- A newer version of the package is already installed. Tick Install the older version anyway if you really want it.

The window explains each of these in plain words, and nothing is installed until it is solved. When you install a newer version, files you changed yourself stay where they are.

### Plugins in a package {#community-plugins}

A plugin is a program that runs with the same rights as NyrexVJ. So the window asks you to tick I trust the author and want to install this plugin. Even then the plugin is only copied. It stays off until you switch it on in Settings, Plugins. A package can never do that by itself.

### Remove a package {#community-remove}

File, Community packages... opens the Installed tab with every package, its version, author, licence and files. Remove... moves the files to the `package_backups` folder instead of deleting them. A file you changed after installing it stays. Open backup folder shows what was moved.

### Make a package {#community-make}

1. Make a folder with the subfolders `presets`, `shaders`, `nodes`, `masks`, `venues` and `plugin`, as far as you need them. A `preview.png` and a `LICENSE.txt` can go next to them.
2. Put a `pack.json` into it, see the example.
3. Open the Create tab, type the folder and where the package should be saved, and press Create package. Problems are listed, and nothing is written until they are fixed.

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

The id uses lower case letters, digits and `-`, `_` or `.`. The version has up to four numbers. A package holds at most 256 files and 256 MiB. Videos and models do not go into it, use a show package for them.

> Note: Packages are not signed. The fingerprint shows that a file is the one somebody published, not that its content is good. There is no online catalogue.

## Importing from Resolume (ResoPort) {#resoport}

ResoPort reads a composition that Resolume saved (a file that ends in `.avc`) and builds a NyrexVJ composition from it. The file and the media are only read, never written. The guide with all steps and the work after it is [Bring a Resolume show over](#resolume-import). This section says exactly what is read.

### The window {#resoport-window}

1. Open File, Import Resolume composition (ResoPort)..., or drop an `.avc` file onto the window. If the media lie in another place, enter that folder in the second field and press Check file. Nothing changes yet.
2. Read the report. It says how many clips will be imported and what will not be. The list Conflicts, cells that are not placed and values taken over by name only names everything that does not come over exactly.
3. Untick decks under Decks to import that you do not need.
4. Choose the mode, see the table, and press Import. Cancel stops the copy and removes only the files that this import made.

| Mode | What it does |
| --- | --- |
| Replace the open composition | The default. A backup of the open composition is saved as the preset `ResoPort backup <date time>` first, as long as the tick is on. The newest five are kept |
| Add the decks to the open composition | Puts the chosen decks into free deck slots and keeps your tempo and picture size. When there are not enough free decks, nothing is added |
| Save as a new preset, keep the open composition | Leaves the open composition alone |

One Undo takes the import back. Restore the composition from before the import does the same later, until the next import. Media that were copied into the library stay.

### What is taken over {#resoport-what}

| Kind | What happens |
| --- | --- |
| Video and picture clips | At the same layer and column, with their names as labels. Up to 16 layers, 32 columns and 16 decks |
| Opacity and blend mode of the layers | Taken over. Only Alpha and Add are known from real files, the other modes are matched by their name and marked approximate |
| Layer groups | Up to eight, with opacity and blend mode |
| Names of decks and of the composition | Taken over, deck names are cut to 40 characters. Letters with an accent count twice |
| Tempo | When the file has one between 40 and 240 BPM |
| Picture size | Every size, as long as your graphics card can make it |
| Position X, Scale and text clips | Only when you tick Also take over values that are only approximate (position, scale, text clips). Of a text only the words come over |

### What is not taken over {#resoport-not}

- Effects. They are listed in the report with their values. An effect from an FFGL plugin is named, and you can add it again through the [FFGL plugins](#shaders/ffgl-plugins).
- Generators other than text and clips from other sources.
- Position Y, rotation and anchors, parameter envelopes.
- Clip settings such as transport, loop, speed, reverse, quantize, trigger and fit.
- Outputs, slices, MIDI, OSC and DMX.

Nothing is guessed. Everything that is left out is counted in the report.

### Media files {#resoport-media}

ResoPort looks for each file next to the `.avc` file, at the path that Resolume recorded and in the extra folder. A file that is not found leaves a missing clip in its cell. If several files have the same name, the window shows up to 16 candidates and you choose. A file outside those folders is only copied when you tick Also copy media from outside the composition folder.

DXV movies are copied and then converted, see [DXV videos](#video/dxv). The library converts them in the background, so a clip can be in the library before it is ready to play.

### The report {#resoport-report}

A report is saved after every import and by Save report, as `.txt` and `.json` in the folder `resoport-reports` of the data folder. The newest 20 are kept. It names every kind of object, every cell and every effect with its values. It also holds the paths of your media, which may contain your user name, so read a report before you send it. What each field becomes is listed in docs/RESOPORT.md, docs/RESOPORT_MAPPING.md and docs/RESOPORT_EFFECTS.md.

`NyrexVJ --resoport-check "show.avc"` writes the same report without a window and imports nothing. Add `--resoport-media "folder"` for every other folder and `--resoport-out "folder"` for the place of the report.

### Archives, .pack and .avc2 {#resoport-archives}

ResoPort also takes a `.zip`, `.tar`, `.tar.xz` or `.txz` that holds exactly one `.avc`. It is unpacked into a temporary folder that is removed afterwards, and the media inside are found. An archive larger than 1 GiB unpacked, with more than 20,000 entries or with unsafe paths is refused.

A `.pack` or `.avc2` file is never unpacked, because its format is not documented. Open it in Resolume and save the composition as `.avc`. List the contents (nothing is imported) shows the files inside of an archive.

> Note: ResoPort was written from two real Resolume files and a few sample files of Arena 7.22. Check the result before you rely on it, and tell the maintainers what it got wrong.

## Undo and redo {#undo}

`Ctrl+Z` takes a change back, `Ctrl+Y` or `Ctrl+Shift+Z` brings it again. The same commands are in the Edit menu. The message says what was changed.

| Undo takes back | Undo does not touch |
| --- | --- |
| Sliders, clips in cells, effects, groups, LFOs, deck settings, decks and the line-up | Playing a clip, triggering a column, clearing a layer |
| Actions on many cells, as one step | Crossfader, macro knobs, sound mixer and tempo |
| Loading a preset, a look or a show, except its name, tempo and picture size | Settings, mappings and saved presets |

- **A step** is the set of changes you made between two pauses of 0.35 seconds.
- **Only what you changed.** Undo puts back a part only where it still has the value of that step. A part that was changed again later, by you or by someone else in a shared session, stays as it is, and the message says so.
- **What moves by itself is no step.** Animations, the timeline, cues, events, knobs and other computers write values all the time. Undo leaves these alone and takes back only what a hand changed. A fader that you move over MIDI counts as your hand.
- **The picture comes back too.** When you take back a loaded look, a loaded show or a cleared clip, what played before plays again. What you started or stopped since then stays. Starting a clip is no step by itself.
- **While you prepare a deck,** Undo takes back steps in the prepared deck and in the line-up. What you changed before in the deck on air stays.
- **Files are never touched.** Undo does not delete, move or rename a file.
- **How far back.** Up to 64 steps and about 16 MB of memory. Closing the program forgets the history.
- **Where it works.** In the deck, layer, master and library windows. The timeline, the node editor and the Clip Creator have a history of their own while they have the focus. MIDI, OSC and DMX have no target for Undo, so a controller can never take your work back by accident.

## Copy, paste and change the order {#clipboard}

| What | Copy | Paste |
| --- | --- | --- |
| One or many cells with clip, loop, speed, In and Out, trigger settings, effects, clip transform, colour, name and note | Right click the cell, Copy cell, or `Ctrl+C`. `Ctrl+X` cuts | Right click another cell, Paste cell, or `Ctrl+V`, also in another deck, see [Copy cells to another deck](#clip-grid/cell-copy) |
| A whole layer with clips, settings and effects | Right click the name of the layer, Copy layer | Paste layer. It replaces the layer you chose |
| One effect | Right click the effect list of a slot, Copy effect | Paste effect replaces that slot. `Ctrl+V` uses the first empty slot of the selected layer |

- **Order of the effects.** Drag the tick box of a slot onto another slot, or use Move up and Move down in the right click menu.
- **Moving a cell.** Drag it with `Shift` held to take its settings along. Dragging without a key onto a filled cell swaps the two, see [Dragging cells](#clip-grid/drag-cells).
- **Between projects.** The clipboard holds plain text with the names of the clips, not files. A cell stays empty when its clip is not in the library of the other project.

# The Master window {#master}

The Master window holds the controls that work on the whole picture of a deck: its level and Blackout, the size of the picture, the crossfader and the layer groups, a colour grade, audio reactions, macros and LFOs, the master effects and a transform.

Related: [Layers and blending](#layers), [Effects](#effects), [Macros, LFOs and the beat grid](#modulation) and [Outputs, mapping and OBS](#outputs).

## Level and blackout {#level-blackout}

Level at the top is the brightness of the final picture from 0 to 1, a master fader. Blackout turns the whole picture black at once and back again, also with the key `B`. It is the emergency stop of your show and it is available by MIDI and OSC as well.

Next to Blackout are Still picture and Emergency picture, see [below](#master/cover).

Level, the colour grade and Blackout are applied last, after the master effects. The program keeps drawing while Blackout is on, so clips and feedback trails go on running and the picture is where you left it when you switch Blackout off again.

The same two controls are at other places, and they are the same values:

- The fader **V** and the button **BO** in the **Comp** block of the layer strip, called **Black** when the strip is wide, see [The composition block](#clip-grid/composition-strip).
- The section **Master level** of the Status window: a Level slider, the value in dB (the word -inf when the level is 0) and a Blackout button.
- The control ids `master/level` and `master/blackout`, for MIDI, OSC, the web interface, the timeline and the event graph.

The fader **M** in the Comp block is stored with the master as well. It multiplies the opacity of every layer and the level of all sound, and 1.0 changes nothing.

![The Master window with level, blackout, resolution and the colour grade](master-window.webp)

## Still picture and emergency picture {#cover}

Three buttons in the Master window take the show off the screen, each in its own way. They work on every way out at once: output windows, stream, Spout, NDI, OMT, webcam and SDI.

| Button | The audience sees | Use it for |
| --- | --- | --- |
| Blackout, `B` | Black | A dark moment that belongs to the show |
| Still picture, `Ctrl+Shift+F` | The last picture, frozen | Loading or rebuilding something unseen, without a hole |
| Emergency picture, `Ctrl+Shift+E` | A picture that you chose beforehand | Something is broken, or a stream has died |

### Still picture {#still-picture}

Press Still picture once. The audience goes on seeing the picture of this moment. You can load, delete and rebuild whatever you want. The window Output now shows the real picture with the words Not visible yet, and in a corner a small picture with The audience sees. Press it again, and the show goes on with a short fade.

The sound goes on, and so does the strip of the [VRSL light](#vrsl-light), so the lamps keep moving. To freeze a single output only, use Freeze in Settings, Output, Output windows.

### Emergency picture {#emergency-picture}

Set it up once, best at home:

1. Open Settings, Output, Still picture and emergency picture. A right click on the button Emergency picture, Choose..., goes there too.
2. Choose a clip under Emergency picture, for example the logo of the club or a calm loop. You can also drag a clip from the Library onto the field. With Only the color the screen shows one colour. The clip is loaded from then on and is there without waiting.
3. Set Fade, the time for the way back to the show.
4. Press `Ctrl+Shift+E` to try it, and once more to go back.

It comes at once, over everything, also over Blackout and over an output with Freeze. The key works in every window, also in an output window and while you type. While it is on and a clip or an effect is much too slow, NyrexVJ draws the show only now and then. So the program stays usable, and you can switch the culprit off in peace.

**By itself:** tick Switch it on by itself when a live source on air has no picture and set After, 5 seconds at first. When the stream of a DJ or a camera drops out, the emergency picture comes, and it goes when the picture is back. A source that was only just opened and has not shown a picture yet gets 20 seconds to connect first. If you take it away by hand, it stays away until the source was back once. Only a source that can be seen counts, not one on a layer that is switched off or faded out. During a blackout and behind the still picture it waits.

With The recording shows them too off, a recording goes on with the real picture of the show behind the still or the emergency picture. That goes for the main picture. A recording of an output or a crossfader bus always shows them.

> Tip: Put Emergency picture on a button of your controller that you can find in the dark, but do not hit by accident. The name of the control is `output/emergency`.

## Resolution {#resolution}

The Resolution list in the Master window sets the size of the picture that NyrexVJ draws. The same list is in Settings, Output. The output windows scale the picture to their own size.

| Size | Good for |
| --- | --- |
| 960 x 540 or 1280 x 720 | A weak graphics card, or VRChat running next to it |
| 1920 x 1080 | The default. The right size for a stream into VRChat |
| 2560 x 1440 | A projector or a screen with that size, on a strong card |
| 3840 x 2160 | Four times the pixels of 1920 x 1080, and about four times the graphics memory and work. Try it before the show |
| 1080 x 1920 and other portrait sizes | Upright screens, columns and the vertical video of phones |
| 1920 x 480 up to 5120 x 1440 | Wide LED walls |
| 1080 x 1080, 2048 x 2048, 4096 x 4096 | Square screens and a [dome](#outputs/dome) |

Own size... at the end of the list takes any width and height from 16 pixels up to the limit of your graphics card, often 16384. The small window says how much graphics memory that needs, above 1 GB in orange. Apply sets the size. It is saved with the show. A big picture costs frame rate, because every effect counts for every pixel.

> Tip: For an LED wall take exactly the pixels of the wall, for example 1536 x 384. Then every pixel of your picture is one lamp, and small letters stay sharp.

## Grade, reactions and effects {#master-sections}

Below Level, Blackout and Resolution the window has seven sections. Click a header to open or close it. Audio reactivity and Effects are open when you first see the window.

| Section | Open at first | What it holds |
| --- | --- | --- |
| Mixer | no | The crossfader between bus A and bus B, its curve and the monitor |
| Groups | no | Group 1 to Group 8 with a bus, opacity, blend mode, bypass, solo and effects of their own |
| Grade | no | Hue, Saturation, Brightness and Contrast for the whole picture, and Reset grade |
| Audio reactivity | yes | Two slots that move the master level or the grade with the music |
| Macros and LFOs | no | The macro sliders and the four LFOs |
| Effects | yes | The master effects |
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

Group 1 to Group 8 are folded headers. Everything in them works on the layers of the group together. A layer joins a group in the Layer window. The groups belong to the deck, unlike the crossfader.

What each control does is in [Layer groups](#clip-grid/groups-four), and how a group fits into the mix is in [Several layers as one](#layers/layer-group-use).

## Reactions, macros and LFOs {#master-react}

**Audio reactivity** has two slots. Each slot takes a source, a target and an amount from 0 to 1. On the master the targets are Level, Hue, Brightness and Saturation. The sources are the bands of the music, the LFOs, the macros, Beat, Bar and more, see [Audio and music](#audio) and [Macros, LFOs and the beat grid](#modulation).

**Macros and LFOs** has two parts:

- **Macros** are sliders from 0 to 1. A macro does nothing until you choose it as the source of a reaction slot, on the master, on a layer or in an effect. Then one knob moves everything that uses it. Reset macros puts them to 0.
- **LFOs** move by themselves. Each of the four has a shape (Sine, Triangle, Saw, Square, Random, Smooth random, Ramp down, Short pulse, Bounce, Exponential rise, Ease in and out or Steps), a rate from 1/4 beat to 32 beats and a Phase. The small bar shows the value right now.

Macros and LFOs are the same in every deck.

## Master effects and transform {#master-fx-transform}

The master effects work on the finished mix of the deck, after the layers and before Level and Grade. They are the same rack as the layer effects, see [Effect slots](#effects/slots).

Transform moves, scales and turns the whole picture before the master effects. The values are explained in [Moving, scaling and turning pictures](#layers/transform).

> Tip: Use the master effects for things that should always be on, like a slight bloom or a vignette, and the layer effects for the looks you change during the show.

# Build a show and save it {#build-a-show}

A show is a set of decks, columns and settings that you prepare at home and play later. This page goes from the empty grid to a saved show with a backup. Related: [The clip grid](#clip-grid), [Decks and transitions](#decks), [Presets and sessions](#presets), [Your own clips and 3D scenes](#own-content).

## Plan first {#build-plan}

Take five minutes and a sheet of paper.

- Which styles are played, and how many DJs are there? One deck for each style or DJ is a good start.
- Which logos and names must appear, and when?
- Where does the picture go? The size and the free edges depend on that, see [Several world screens in one picture](#world-screens).

## Build the first deck {#build-deck}

1. File, New empty composition. Set the Resolution in the Master window first, 1920 x 1080 fits nearly always. For an LED wall take its real pixels with Own size....
2. Right click the deck tab, Rename..., and give it the name of the style.
3. Put backgrounds on layer 1, moving things on layers 2 and 3, logo and text on the top layer. A name for each layer helps: right click the layer name.
4. Set the blend modes. Add and Screen for things on black, Normal for full pictures.
5. Build columns that work alone. Right click a column header to give it a name and a colour.
6. Add effects to layers and only one or two to the master, for example Neon Bloom at the end.
7. Set the reactions. Two or three clear ones look better than ten.
8. Give the layers a short transition of about one second, so that changes do not cut: right click the layer strip, Transition. More than 200 are in Window, Transitions.
9. For the logo switch on Lock content or Keep when switching decks in the menu of its layer.

> Tip: Put your most used values on macros. One knob can then make the whole look calmer or wilder, see [Macros](#modulation/macros).

## More decks {#build-more}

1. Right click the deck tab, Insert an empty deck here. Then right click the new, empty tab, Copy the current deck here. Click it and change the copy. That is faster than starting new. A folder of videos that you drag onto the window becomes a deck too.
2. A deck from another show comes in with Take a deck from a saved show in the menu of the deck tab.
3. Set the deck transition in the Trigger window. Fade with 4 beats fits most music.
4. Leave one calm deck for speeches, breaks and trouble.
5. Several DJs? Write the [line-up](#line-up) and give everyone a deck, a logo and colours.

## Save it, three times {#build-save}

| Copy | How | What it is for |
| --- | --- | --- |
| Preset | `Ctrl+S`, or tab Presets, Save current look for a new name, for example Club 2027-01 | Load it with a double click on this PC |
| Show package | File, Export show package..., see [Move a show to another PC](#move-show) | Contains the media files too. Put it on a USB stick |
| Backup of the data folder | Copy the folder that File, Open data folder shows | Everything, also settings and MIDI profiles |

Save again under a new name when you change something big. NyrexVJ itself writes an autosave every 30 seconds and keeps the last ten.

## Rehearse {#build-rehearse}

1. Play the show for half an hour with real music, with the stream or the output running, and with VRChat if it runs on the same PC later.
2. Watch the frame rate in the status bar. Every column must hold it.
3. Open Window, Pre-show check and work through what it finds.
4. Write what you must not forget into Window, Show notes. The notes are saved with the show.

## If it does not work {#build-trouble}

| What you see | What to do |
| --- | --- |
| After loading, cells say File missing | The file was moved. Link it in the [media manager](#video/media-manager) |
| A preset looks different from what you saved | It loads into all decks and replaces the open show. Undo brings the old one back |
| A clip starts with other settings than you gave it | Settings belong to the cell. Another clip in the cell starts with the defaults |
| The frame rate drops in one column only | Look for the heavy clip or effect, see [When it stutters](#stutter/stutter-find) |

<!-- part: Sound and beat {#sound} -->

# Audio and music {#audio}

NyrexVJ listens to the music and lets the picture move with it. This chapter shows how to choose the sound it listens to, how to set the analysis, and what to do when the meters stay still.

Related: [Only the sound of one program](#one-program-sound), [Macros, LFOs and the beat grid](#modulation), [Show sync and timecode](#sync) for a tempo from a DJ program, and [Clip sound](#video/clip-sound) for the sound that your own clips make.

## Choosing a source {#sources}

The list Source is at the top of the Audio window. The same list is in the menu Audio, in the section Audio input of the Status window and in Settings, Audio.

| Source | What it listens to |
| --- | --- |
| One program, for example the browser | Only the sound of the program you pick, or everything except that program. Windows and Linux, see [Only the sound of one program](#one-program-sound) |
| System audio (what your PC plays) | Whatever your computer plays, for example Rekordbox, Serato, Spotify, a browser and every notification |
| Inputs (microphone, line-in) | A microphone, a line-in or an audio interface |
| Live source | The sound of a stream from the network, for example of a DJ who plays at home. It is in the list as soon as a stream input has an address, see [The sound of a stream](#live-sources/stream-sound) |
| Demo signal | A built-in beat, so you can build looks without music |
| Off | Nothing. Clips and effects follow the BPM clock instead |

Below the list you see at once whether it works. In Settings, Audio the line Level says Sound arrives or No signal. If the chosen source delivers no sound for a few seconds, the Audio window, the Status window and the status bar say so.

![The Audio window with the spectrum and the Bass, Mid, High and Level meters](audio-tab.webp)

Choosing a source never stops the picture. While a device opens, the word Connecting stands under the list. Even when the driver of a device hangs, you can choose another source in the meantime.

## Devices on each system {#devices}

The list is up to date whenever you open it. Refresh devices below it scans again at once, for example after you plugged in an interface. The source you choose comes back at the next start.

| System | What you can choose |
| --- | --- |
| Windows | Single programs (Windows 10 version 2004 or newer, Windows 11), every playback device as System audio, without a cable, and every recording device as an input |
| Linux | Single programs and everything else that PulseAudio or PipeWire offers. A source whose name ends in `.monitor` counts as System audio. These names stay in English in a German interface |
| macOS | Inputs such as a microphone, an audio interface or a virtual audio cable. Single programs do not work there |

The demo signal is a built-in beat that follows the BPM field. It makes no sound and is not remembered. Start with `--audio-demo` to get it every time, see [The command line](#cli/cli-common).

If the message on Linux says that PulseAudio is not available, install PulseAudio or PipeWire with its PulseAudio server. The environment variable `NYREXVJ_PULSE_LIB` can name the library file to use instead. ASIO is not built in, because its licence does not fit, and the sample rate is 48 kHz.

## Analysis settings {#analysis}

The settings are in the Audio window and in Settings, Audio. They only change what the analysis hears. The audience hears nothing of it.

| Setting | What it does | When to change it |
| --- | --- | --- |
| Automatic gain | Brings quiet and loud music to the same level | Leave it on. Switch it on once if your settings come from an older version |
| Gain | Raises or lowers the level by hand, on top of the automatic gain | Lower it when the meters hit the top all the time |
| Smoothing | Makes the bands calmer | Raise it when the picture is too nervous |
| Beat sensitivity | How easily a beat is found | Lower it when a beat is found in every sound |

### Automatic gain {#analysis-gain}

A DJ turns up during the evening, the next one plays quieter tracks, and your visuals should look the same. Automatic gain takes care of that for the bands, the level, the waveform and the beat. The number behind the switch is the factor it uses right now, for example x 1.80. Quiet parts of a track stay quieter than loud ones.

New installations have it on. Settings from a version before 0.137 load with it off, so that your existing shows look as before.

On Windows, sound devices with more than two channels, for example Voicemeeter or a 7.1 headset, arrive louder than in the versions before 0.137. If you turned Gain up for one of them, turn it down again.

### The tempo from the music {#analysis-tempo}

Detected tempo shows the estimate, and Use takes it over once. Sync BPM to audio keeps the tempo locked to the detected beat all the time. It works best with music that has a clear kick. For a steady show with a DJ it is often better to tap the tempo yourself or to follow a clock, see [Where the tempo comes from](#audio/beat-sources).

Two lists in the section Beat tracking help when the number is wrong:

| Setting | Choices | Use it for |
| --- | --- | --- |
| Tempo range | Automatic (80 to 200 BPM), 60-120 BPM, 100-200 BPM | 100-200 BPM for drum and bass and hardcore, when only half the tempo is found. 60-120 BPM for slow music |
| Tempo | Normal, Half time, Double time | Changes the result. With Half time a track at 174 BPM moves your visuals at 87 |

While Sync BPM to audio is on, or Audio is the clock source, a start with [Quantize](#clip-grid/quantize) waits for the beat of the music. In a breakdown the clock runs on by itself and catches up softly after the drop, so a melody without a kick no longer pulls it away.

### A steadier beat with Improved {#analysis-improved}

The list Mode in the section Beat tracking chooses the method. Classic is the default. Improved finds the tempo from every hit of the last ten seconds, so one missing kick does not break it. It goes on through a short break and gives the steadiest beat for quantised starts. The line below the list says Locked or Searching.

- **Audio latency** (minus 250 to plus 250 ms, only with Improved) moves the beats earlier with a positive value and later with a negative one. Look at the picture next to the sound until they agree.
- **Bass and mid split** and **Mid and high split** move the borders of the three bands, 150 Hz and 2000 Hz at first.
- **Channel** chooses Mix, Left or Right for the analysis. This helps when a DJ sends the music on one side and the cue on the other. A recording always gets both sides.

> Note: The tracker was tested with made up tracks, not with many real DJ mixes. Music without a steady beat gets a low confidence, and then the beats come from the classic detection again.

![The Audio page of the settings](settings-audio.webp)

## Snare, hi-hat, build-up, breakdown and drop {#music-events}

The section Music events shows five live bars. They tell your visuals more about the music than bass and kick alone.

| Name | What it does |
| --- | --- |
| Snare, Hi-hat | A short pulse on each hit |
| Build-up | Grows from 0 to 1 while the tension rises |
| Breakdown | On while the bass is gone |
| Drop | A pulse when the bass comes back after a breakdown |

### Using them {#music-events-use}

1. As a source: pick them in an [Audio reactivity](#audio/making-react) row, in an animation or for a knob of the Dashboard. They are at the end of the list of sources. Try Build-up on a zoom or on the rate of a strobe, and Drop on the brightness.
2. As an event: in the [event automation](#timeline/timeline-events) a rule can start with The drop in the music, A build-up in the music, A breakdown in the music, A snare from the audio or A hi-hat from the audio. Then the drop can start a column by itself.

Sensitivity moves all five at once. Higher finds more hits, breakdowns and drops, but also more wrong ones.

### How they are found {#music-events-how}

- A breakdown is seen when the bass has been gone for about two seconds while other sound goes on.
- A drop is seen when the bass returns after at least three seconds. After a build-up it is seen at the first kick, without one at the second kick.

> Warning: These are estimates. They fit club music with a clear bass. A build-up that keeps the kick running, a long mix of two tracks, a live band or music without bass give wrong events or none. Try the sensitivity with your music before the show, and do not hang a blackout on it.

## Delay for a stream that arrives later {#audio-delay}

Sometimes NyrexVJ hears the music earlier than the audience. A typical case: the DJ plays on your computer or sends you the sound directly, and the VRChat world gets the same music over a stream some seconds later. The picture then runs ahead of the music.

1. Open Settings, Audio, Beat tracking.
2. Stand in the world, or let a friend do it, and wait for a clear drop.
3. Move Delay, 0 to 30 seconds, until the visuals fit the music there.
4. Leave Delay beat and title from DJ software too on. The beat of Pro DJ Link, Mixxx and sync plugins and the track titles then wait for the same time.

A recording gets the delayed sound as well, so picture and sound fit in the file. The sound of your clips is not delayed, and neither are MIDI clock, timecode and Ableton Link.

> Note: Delay is not the same as Audio latency. Delay holds the whole sound back by seconds. Audio latency only moves the beat by a few milliseconds.

## What the analysis measures {#how-it-hears}

NyrexVJ works through the sound in small steps of about 5 ms and looks at the spectrum of a longer window each time, so the values are the same at every frame rate. These are the values that come out. All of them lie between 0 and 1, and they are what every audio row and every audio source in the program uses.

| Value | What it is |
| --- | --- |
| Spectrum | 128 bars from about 30 Hz to 16 kHz, drawn in the Audio window |
| Bass, Mid, High | The loudest bar of the spectrum inside each of the three bands, looked at up to 10 kHz. The bands meet at 150 Hz and 2000 Hz at the start |
| Level | The loudness of the last moments (RMS) after Automatic gain and Gain. 0 is about minus 60 dB, 1 is about minus 5 dB |
| Kick | A pulse that jumps to 1 when a hit is found in the low bass (below 200 Hz) and falls back by itself, to about a third after 0.2 seconds |
| Tempo | The detected tempo in BPM with its confidence in percent, and a beat flag for the beat clock |

The spectrum and the three bands adapt to the loudness of the music, so they fill the same range for a quiet and for a loud track. Gain matters less for them than for Level, which follows Gain directly. A band rises within about 12 ms and falls back more slowly, depending on Smoothing.

With Classic, two kicks closer than about a quarter of a second count as one. With Improved, as long as the tracker is locked, Kick fires on its steady grid and not on single hits, so it keeps its time through a short break.

With the tempo range Automatic both methods look for a tempo between 80 and 200 BPM. Slower or faster music shows up at half or double that tempo. The list Tempo corrects it for good, /2 and x2 next to the BPM field correct it once. Classic needs at least seven kicks and shows a tempo only when it is at least 50 percent sure. Improved locks at 40 percent, and the beat clock takes its tempo only above 55 percent.

## All audio settings at a glance {#audio-reference}

These settings belong to the program, not to a project, so they stay the same when you open another project.

| Setting | Choices | At the start |
| --- | --- | --- |
| Source | Off, Demo signal, one program, everything except one program or one device | Off, or the source of the last session |
| Automatic gain | on or off | on, or off with settings from before 0.137 |
| Gain | 0.1 to 8, logarithmic slider | 1.00 |
| Smoothing | 0 to 1 | 0.50 |
| Beat sensitivity | 0 to 1 | 0.50 |
| Sync BPM to audio | on or off | off |
| Mode (Beat tracking) | Classic, Improved | Classic |
| Audio latency | minus 250 to plus 250 ms, only with Improved | 0 ms |
| Tempo range | Automatic, 60-120 BPM, 100-200 BPM | Automatic |
| Tempo | Normal, Half time, Double time | Normal |
| Delay | 0 to 30 s | 0 s |
| Delay beat and title from DJ software too | on or off, only with a delay | on |
| Sensitivity (Music events) | 0 to 1 | 0.50 |
| Channel | Mix, Left, Right | Mix |
| Bass and mid split | 60 to 400 Hz | 150 Hz |
| Mid and high split | 800 to 6000 Hz, kept at least 200 Hz above the other split | 2000 Hz |
| Gain of an extra input | 0.1 to 8, logarithmic slider | 1.00 |
| In mix | on or off, for every input | on |
| Drives the show | Input 1 to 8, Mix of all inputs or Sound of the clips | Input 1 |
| Recorder source | Input 1 to 8, Mix of all inputs or Sound of the clips | Input 1 |
| Connect lost devices again | on or off | on |

## More inputs and a mix {#multi-input}

Up to eight audio inputs can run at the same time, for example the browser with the music, the mixer of the DJ and a microphone.

1. Open More inputs and mix in the Audio window or in Settings, Audio.
2. Pick a source for Input 2 and set its Gain. The list is the same as for the main source, so single programs work here too. Off switches an input off. Input 1 is the one you already use.
3. Choose under Drives the show which input the picture follows, or the mix of all inputs. The tempo of the show comes from there too.
4. Choose under Recorder source which input goes into a recording. It cannot be changed while a recording runs.

Every input also has five sources of its own, for example Audio 2 Bass or Audio 3 Kick. They are in every list of sources and always follow their own input. So a microphone can move one effect while the music moves another. An input that is off or lost gives 0.

### The mix {#multi-input-mix}

In mix decides whether an input goes into the mix. The mix is in stereo at 48 kHz. Two devices never run on exactly the same clock, so the program speeds one of them up or slows it down a tiny bit. You cannot hear that, and the mix is fine for a recording as well.

### When a device disappears {#multi-input-lost}

With Connect lost devices again on (the default), the program looks for a lost device while the show goes on and connects it when it is back, at first after one second and later every 15 seconds. The picture never waits for it. While the input that drives the show is gone, the show follows the BPM clock. A device from the last session that is not plugged in is kept and connects when it appears. The same holds for a program that is not running yet.

The outputs of the [clip sound](#video/clip-sound) come back by themselves as well, for example after you switched your headset off and on.

> Note: Several inputs were tested with simulated devices, not with several real interfaces. Try your setup before the show.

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

Video clips and audio files can play their own sound through your sound card. That is a different thing from the audio input: it is an output, it is off at first, and the analysis does not hear it by itself. Open the mixer with Window, Clip sound. Everything about it is in [Clip sound](#video/clip-sound).

To let the picture react to the sound of your clips, choose Sound of the clips under Drives the show, see [More inputs and a mix](#audio/multi-input).

## Making visuals react {#making-react}

Reactivity is set in three places:

- The Layer window has two slots that move opacity, scale, speed, hue, brightness or saturation with a band.
- The Master window has the same slots for the final picture.
- Every effect slot has a band and a mode, see [Effects](#effects/effect-react).

Bass, Mid, High and Level are the strength of those parts of the spectrum from 0 to 1, Kick is a short pulse on the bass beats. Choose Bass for slow breathing, Kick for hits, High for sparkle.

Some clips draw the real sound: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp and the Oscilloscope effect show the real spectrum or waveform. Without an audio source they run on a virtual beat that follows the BPM.

> Warning: System audio listens to everything your computer plays, including notifications and the voices in VRChat. Pick [Only the sound of one program](#one-program-sound), or close chat programs and mute system sounds before a show.

## When something does not work {#audio-problems}

- **The meters do not move.** After about three seconds of silence on a device the Audio input section of the Status window says "No sound is arriving on this device. Play something on this output or pick another source." and the status bar shows Audio: No signal in orange. For System audio, play something on that very output, not on another one. For an Input, check the level of the input in the system and whether it is muted. Then choose Demo signal: if the meters move there, the program is fine and the device is the cause.
- **The device is gone.** With Connect lost devices again on, the line below the source says "Waiting for the device. It connects again by itself." You do not have to do anything, see [When a device disappears](#audio/multi-input-lost). With the switch off it says "The audio device is no longer available."
- **It says Waiting for this program.** The program you picked is not running, or on Linux plays nothing yet. Start the music, the sound connects by itself.
- **The tempo reads Listening for the beat....** Classic needs at least seven kicks before it names a tempo, and only when it is at least half sure. Music without a clear kick in the low bass, or with only a soft pad, may never get one. Try Improved, raise Beat sensitivity or tap the tempo.
- **The tempo is half or double.** Set Tempo range to 100-200 BPM for fast music, or choose Half time or Double time under Tempo. Both are in the section Beat tracking.
- **A beat is found in every sound.** Lower Beat sensitivity.
- **The beat comes too early or too late.** With Improved, change Audio latency. To move the whole beat clock, whatever its source, use Latency in Settings, Sync.
- **The Left or Right choice changes nothing.** Both sides carry the same sound, for example with a mono microphone.
- **Everything reacts to a notification sound or to voices.** System audio hears all of it. Choose only the program with the music, see [Only the sound of one program](#one-program-sound).
- **The picture runs ahead of the music in the VRChat world.** The stream arrives later there. Set the [Delay](#audio/audio-delay).

> Tip: if a look does not react, first check a source in the slot, then the amount, then the audio, see [What a slot does](#modulation/slots). A slot with an amount of 0 or the source Off does nothing.

# Only the sound of one program {#one-program-sound}

System audio hears everything that your computer plays: the music, but also the voice chat, VRChat and every notification. Your visuals then jump when somebody speaks. This page shows how NyrexVJ hears only the music, for example only the browser with YouTube Music or only the DJ program. Related: [Audio and music](#audio), [Making visuals react](#audio/making-react).

## Choose the program {#oneprog-choose}

This works on Windows 10 version 2004 or newer, on Windows 11, and on Linux with PulseAudio or PipeWire. You install nothing, and you go on hearing everything in your headphones as before.

1. Start the music in the program first, for example YouTube Music in the browser.
2. Open the Audio window, the tab next to Browser, and click the list Source. The menu Audio has the same list.
3. Under One program, for example the browser you see every program that has sound. Those that play right now are at the top and are marked playing, the others say Silent.
4. Click the program, for example Google Chrome.
5. Below the list, Only this program is chosen. That is what you want for music.
6. Look at the meters: they move with the music. Then let somebody speak in the voice chat. The meters must not react to it.

NyrexVJ remembers the name of the program. After a restart of the computer it is still chosen.

### Everything except one program {#oneprog-except}

Sometimes it is easier to say what NyrexVJ should not hear. Click the program and choose **Everything except this program** below the list. It then takes the whole sound of the computer and leaves this one out.

The typical case is a VRChat club night: choose VRChat there. The voices and the music of the world no longer move your visuals, and every music program works without another click.

### When the program is not running {#oneprog-waiting}

The line below the list says Waiting for this program. The sound connects by itself when it starts. You do not have to do anything, also when you close the browser in the middle of the evening and open it again. While NyrexVJ waits, your visuals follow the BPM clock.

### One browser for the music only {#oneprog-browser}

A browser is always heard as a whole, never a single tab. A video in another tab or a sound in a chat page moves your visuals too.

Take a second browser that does nothing but play the music, for example Edge for YouTube Music and Chrome for everything else. YouTube Music as an app only helps when you install it from that second browser, because such an app belongs to the browser it was installed with. A music program with a file of its own, such as Spotify, has its own line in the list.

### Two programs at once {#oneprog-second}

The same list is there for the inputs 2 to 8, see [More inputs and a mix](#audio/multi-input). So the browser can be input 1 and your microphone or the DJ program input 2.

## When it cannot be done directly {#oneprog-which}

On macOS, and on a Windows older than version 2004, the list says why there are no programs. These ways lead to the same result:

| Way | Good when |
| --- | --- |
| Move the other programs away | The music plays on your speakers and only the voice chat disturbs. Done in a minute, nothing to install |
| Virtual cable | You want exactly one program, and you want to hear it as well. The usual way on macOS |
| Input of an audio interface | The DJ signal comes in as a cable. It is the cleanest way |

## Move the other programs away {#oneprog-move}

1. In Windows open Settings, System, Sound, Volume mixer.
2. Give the voice chat and VRChat another output device, for example your headset. Leave the music on the main device.
3. In NyrexVJ open the Audio window and pick, under System audio, the device on which the music plays.
4. Speak in the voice chat. The meters must stand still. Then play music, now they must move.

## With a virtual cable {#oneprog-cable}

A virtual cable is a sound card that exists only in software. What a program plays into it comes out at the other end. BlackHole is a free one for macOS, VB-CABLE one for Windows. On Linux you make one with PipeWire or PulseAudio.

1. Install the virtual cable and start the computer again.
2. Set the output device of the browser or of the DJ program to the cable. In Windows you do that in Settings, System, Sound, Volume mixer.
3. In NyrexVJ press Refresh devices below the list Source and pick the cable, on Windows under System audio, on macOS under Inputs.
4. To hear the music yourself, open in Windows the sound settings, More sound settings, tab Recording, the cable, Properties, Listen, and tick Listen to this device with your headphones as the device. On macOS you make a device with several outputs in the program Audio MIDI Setup.
5. Play music and look at the meters.

> Tip: Many DJ programs can play on two devices at once, the master on your speakers and a copy on the cable. Then you do not need step 4 and lose no sound quality.

## With an audio interface {#oneprog-interface}

1. Connect the record output or a free master output of the DJ mixer with a line input of your interface.
2. In NyrexVJ pick the interface under Inputs.
3. If only one side carries the music, choose Left or Right under Channel in Settings, Audio, Beat tracking.
4. Leave Automatic gain on, or set Gain so that Level reaches about three quarters on loud parts.

## What you should see {#oneprog-check}

- The meters move with the music and stand still when somebody speaks or a message comes in.
- The status bar shows the source, for example Program: Google Chrome.
- After a restart NyrexVJ takes the same source again.

## If it does not work {#oneprog-trouble}

| What you see | What to do |
| --- | --- |
| No program plays sound right now | Start the music first. A program appears in the list when it plays something |
| The program is there, but no meter moves | Is the program or the tab muted? Its own volume counts too. Turning it down in the volume mixer of Windows may also turn it down for NyrexVJ |
| The visuals react to voices as well | The voices come out of the same browser, for example a web page with voice chat. Take a second browser for the music |
| Two copies of a program run | NyrexVJ takes the one that plays |
| No meter moves after a change in the volume mixer | The program still plays on the old device. Many browsers need a new start after such a change |
| The cable is not in the list | Press Refresh devices. Start the computer again if it was installed a moment ago |
| You hear nothing any more | The music now runs into the cable. Do step 4 of the cable way |
| The music crackles | Set the cable and your sound card to the same rate, 48000 Hz |
| The picture reacts late | In Settings, Audio, Beat tracking set Mode to Improved and move Audio latency until it fits |

> Note: Single programs were tested on Linux with a real PulseAudio and a real PipeWire. On Windows it follows the documentation of Microsoft but was not tried with every program and every driver. Test it with your music program before the evening.

# Macros, LFOs and the beat grid {#modulation}
The picture does not have to follow only the music. A knob, a slow wave, the beat or an event can move a value too. This chapter explains macros, LFOs, the Dashboard, the names that every control has, and the beat clock that keeps everything in time.

Related: [Audio and music](#audio), [Control: MIDI, OSC and the web page](#control) for MIDI and OSC, [Set up a MIDI controller](#midi-controller) and [Show sync and timecode](#sync).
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
| Music events | Snare, Hi-hat, Build-up, Breakdown, Drop | What happens in the music right now, see [Snare, hi-hat, build-up, breakdown and drop](#audio/music-events). They stand at the end of the list | Always |
| OSC | OSC 1 to OSC 8 | Any OSC address or a part of your body, for example the height of your hand, see [OSC and body motion as sources](#control/remote-sources) | For a source that is set up |
| Audio inputs | Audio 1 Bass to Audio 8 Kick | The same five values for every input, see [More inputs and a mix](#audio/multi-input) | For an input that is switched on |
| Pitch | Pitch, Note | The pitch of the music | Always |
| Movement | LFO 1 to 4, Macro 1 to 8 | The LFOs and the macros further down | Always |
| Clip sound | Group 1 sound to Group 8 sound | The level of a group in the mixer of the clip sound | While clip sound is on |
| Crossfader | Crossfader | The position of the crossfader | Always |
| Beat | Beat, Bar | A ramp from 0 to 1 over one beat and over one bar. The bar is as long as Beats per bar in the Trigger window | Always |
| Timecode | TC second, TC minute | A ramp from 0 to 1 over every second and over every minute of the timecode. 0 while no timecode runs | Always |
| Plugins | Plugin 1 to 8 | A number from 0 to 1 that a plugin gives, see [Plugins](#plugins) | For a slot that has a source chosen in Settings, Plugins |
| People | Person present, Person X, Person Y, Person size, Person motion, Person count | The six numbers of the person detection, see [Finding people in the camera picture](#live-sources/person-detection) | While person detection is on |
| Mixxx | Mixxx crossfader, Mixxx playing, Mixxx cue | Values from a Mixxx deck, see [Mixxx](#sync/mixxx) | While Follow Mixxx is on |

Spectrum scale in Settings, Audio chooses how the spectrum is divided: Logarithmic, Linear or Mel. The animation of a value has more sources, for example the mouse and a transition that runs, see [What drives the value](#effects/animation-sources).

## What a slot does {#slots}

Every layer has two audio reactivity slots in its window, and the Master window has two for the final picture. A slot has a source, a target and an amount from 0 to 1.

The slider that you set by hand is the base. The slot multiplies the source by the amount and adds the result. So it only pushes the value up, never down. With the source on Off or the amount at 0 the slot does nothing.

| Target | What is added | The result stays between |
| --- | --- | --- |
| Opacity (called Level on the master) | the value | 0 and 1 |
| Scale | 1.5 times the value | 0.25 and 4 |
| Speed | 3 times the value | 0.1 and 6 |
| Hue | 0.5 times the value | minus 0.5 and plus 0.5 |
| Brightness | 0.4 times the value | minus 0.5 and plus 0.5 |
| Saturation | the value | 0 and 2 |

An example: the opacity slider of a layer is at 0.6, the slot says Kick, Opacity and an amount of 0.4. On every kick the opacity jumps to 1.0 and falls back to 0.6. The master has no Scale and no Speed.

Delay moves the slot to a later part of the LFO cycle. Spread over the layers gives every layer an even delay, so a wave runs across them. Effects have their own band and mode, see [Effects](#effects/effect-react).

## Macros {#macros}

A macro is one knob that drives many values at once.

1. Open the Master window, section Macros and LFOs.
2. Choose Macro 1 as the source of a slot, on a layer, on the master or in an effect. Repeat this in as many places as you like.
3. Move the slider Macro 1. Everything that uses it moves along.

Each macro can be mapped to a MIDI controller in Settings, Control, or set over OSC at `/nyrex/macro/1` and so on. The first eight macros can be sources of a slot. The knobs of the Dashboard can have 64. Reset macros sets them back.

## Dashboard: knobs with curves {#dashboard}

The Dashboard turns the macros into named knobs. One knob moves up to 16 controls at once, and each control has its own range, direction and curve. There are 64 knobs in pages of eight. They are the same macros as in the Master window.

### Set up a knob {#dashboard-knob}

1. Open Window, Dashboard
2. Give the knob a Name of up to 24 characters.
3. Press Add a control... and choose what it moves. The list has a search field.
4. Set Output from and Output to for each control. That is the range it is moved through. Invert turns it around.
5. Move the Value slider and look at the picture.

+ Knob in the Layer, Group and Clip window makes a knob that belongs there and shows up in that window.

### Settings of a knob {#dashboard-settings}

| Setting | What it does |
| --- | --- |
| Source | Hand, MIDI, OSC or timeline leaves the knob where you or a controller put it. A band of the music or an LFO lets the knob follow it |
| Input from, Input to | The part of the knob that counts. Below the first value the controls stay at their start, above the second at their end |
| Scope | Project works all the time. Deck works only while that deck is shown. Layer moves only that layer, Master only the master and the mixer |
| Curve | Starts as a straight line. Drag a point to bend it, double click to add a point, right click to remove it. Hold, Linear or Smooth is the way to the next point. At most 8 points |
| Dial range | Lets one knob move several controls one after another |

### Who wins {#dashboard-wins}

1. Your hand. A control that you move is shown as Moved by hand and stays with you until you press Give back or Give back all.
2. The Show timeline. A control that a lane holds is shown as The timeline moves it.
3. The knobs.

Changing the deck or editing a knob gives all controls back.

### What a knob refuses {#dashboard-refuse}

- Another macro or a knob that would move it back, because that would be a loop.
- A control that another knob already moves, or the same control twice.
- Triggers and the tempo.

A control of a deck that is not shown waits for its deck. A PC that follows another PC over the network does not move controls with knobs. The knobs are saved in presets and in the project and are the same for every deck. Undo does not touch them.

## Control targets {#control-targets}

A control target is one thing that can be moved from outside: a slider, a switch or a trigger. Each has a name made of parts with slashes, such as `master/level` or `layer/2/opacity`. MIDI, OSC, the web page, the Show timeline, the cue list, event automation, DJ show automation and the Dashboard all move the same targets.

The OSC address of a target is its name with `/nyrex/` in front, for example `/nyrex/layer/2/opacity`. Settings, Control lists them all, see [Control: MIDI, OSC and the web page](#control).

There are three kinds. A **slider** takes a value from 0 to 1. A **switch** is on from one half up. A **trigger** fires once and has no value.

| Family | Names | Kind |
| --- | --- | --- |
| Master | `master/level`, `master/mix`, `master/bpm`, `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Slider |
| Master switches | `master/blackout`, `master/feedback-freeze` | Switch |
| Master triggers | `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Trigger |
| Macros | `macro/1` to `macro/64` | Slider |
| Decks and columns | `deck/1` to `deck/16`, `deck/next`, `deck/previous`, `column/1` to `column/32`, `column/next`, `column/previous`, `column/N/stop` | Trigger |
| Layer sliders | `layer/L/opacity`, and the same for `speed`, `scale`, `mix`, `transition-time`, `hue`, `saturation`, `brightness`, `contrast`, `camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z` and `world-yaw` | Slider |
| Layer switches | `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | Switch |
| Layer triggers | `layer/L/clear`, `layer/L/previous`, `layer/L/next`, `layer/L/clip/1` to `layer/L/clip/32` | Trigger |
| Effects | `layer/L/fx/S/enable` (switch), `layer/L/fx/S/opacity` and `layer/L/fx/S/param/P` (sliders), the same under `master/fx/S/` | Switch and slider |
| Mixer | `mixer/crossfader` (slider), `mixer/to-a` and `mixer/to-b` (triggers) | Slider and trigger |
| Clip sound | `sound/layer/L`, `sound/group/G` and `sound/master`, each with `level`, `mute` and (not on the master) `solo`, plus the effect settings, see [Clip sound](#video/clip-sound) | Slider and switch |

L is the layer from 1 to 16, G the group from 1 to 8, S the effect slot from 1 to 32 and P the parameter from 1 to 16. A knob of the Dashboard and a lane of the Show timeline cannot move a trigger, and no lane and no rule can move `master/bpm`.

## LFOs {#lfos}

An LFO is a movement that repeats, like a slow wave. NyrexVJ has four. They count beats, so Tap, Resync, Pause and the tempo move them along, and a sweep never drifts off the beat. Choose LFO 1 to 4 as the source of a slot to use one.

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
| Ramp down | Starts at 1 and falls straight to 0 |
| Short pulse | 1 for the first eighth of the cycle, then 0. A short flash |
| Bounce | Rises to 1 and bounces like a ball until it rests there |
| Exponential rise | Slow at first, then faster and faster up to 1 |
| Ease in and out | Up and down with soft ends |
| Steps | Your own pattern of 4, 8 or 16 steps, set in the small editor below |

The rate is the length of one cycle in beats: 1/4, 1/2, 1, 2, 4 (the start value), 8, 16 or 32 beats. Phase from 0 to 1 moves the start inside the cycle, so 0.25 starts a quarter of the way in.

Every LFO has its own random sequence, so two LFOs never copy each other. After Resync the sequence starts again from its first value.

## Tempo and the beat clock {#tempo}

The beat clock drives everything that follows the tempo. You find its controls in the transport bar:

| Control | What it does |
| --- | --- |
| BPM, **-**, **+**, **/2**, **x2** | Set the tempo by hand |
| **Tap** or `Space` | Sets the tempo from your taps |
| **Resync** | Restarts the beat count at 1. Useful when the picture is off by a beat |
| **Play** | Lets the clock run again |
| **Pause** | Freezes the clock and all clip motion |
| **Stop** | Pauses and restarts the beat count at 1 |

The tempo can also come from the audio, from MIDI clock, from timecode, from Pro DJ Link or from Ableton Link, see [Show sync and timecode](#sync).

## Tap, Resync and the tempo limits {#tempo-details}

The tempo is always between 40 and 240 BPM. That holds for the BPM field, for the minus and plus buttons (one BPM per click), for /2 and x2 (they stop at the limits) and for every sync source. A source that reports a tempo outside that range is not followed for its tempo.

Tap uses your last taps, at most five, and takes the average gap between them. Two taps give a first tempo, more taps make it steadier. A pause of more than 2 seconds starts a new series. Every tap also moves the beat count to the nearest whole beat.

Next to the buttons the bar shows for example Beat 3/4 (the beat inside the bar and the beats per bar) and Phase, the position inside the beat from 0 to 1. In a narrow window parts of the bar hide.

## The beat grid {#beat-grid}

The beat grid is in the Trigger window, under Beat grid.

- Beats per bar, from 2 to 8, sets how long a bar is.
- Nudge with the buttons for earlier and later moves the grid by a sixteenth of a beat. Use them when your beat is slightly off the music.
- Snap to beat aligns the grid to the nearest beat without changing the count.
- Bar start here makes the nearest beat the first beat of a bar.

> Tip: When the visuals hit in the wrong place of the bar, press Bar start here exactly on the downbeat of your music.

## More in the Trigger window {#trigger-more}

Beats per bar belongs to the project and is shared in a collaboration session. Quantize under Clip start holds a clip, a column or a deck back until the beat, see [Starting on the beat](#clip-grid/quantize). While an audio source is on, a section Tempo shows Sync BPM to audio and the detected tempo. All sources of the tempo are listed in [Where the tempo comes from](#audio/beat-sources).

## Rules that react to events {#event-rules}

A source follows a value all the time. A rule waits for an event first and then moves a control.

- Use a source in a slot when a value should follow a signal, like a layer that breathes with the bass.
- Use a rule when something should happen at a moment, like the next deck on every fourth bar.

Event automation (Timeline, Event automation...) watches events such as every beat, every bar, a control that changes, a beat from the audio or a timecode that is lost. It then moves a control after a delay, a condition, a gate or a counter. The rules are off until you set the mode to Dry run or Live. More is in [Event automation](#timeline/timeline-events).

<!-- part: Picture and effects {#picture} -->

# Effects {#effects}

Effects change the picture. Every clip, layer and group and the master has its own chain of effects. NyrexVJ has 237 of them, and you can add your own. This chapter shows how the slots work, how an effect reacts to the music and what happens to transparent areas, and then lists the effects with their sliders, group by group.

Related: [Layers and blending](#layers), [Making visuals react](#audio/making-react), [Effect chains](#generators/effect-chains) and [When it stutters](#stutter).

## Effect slots {#slots}

A chain starts with four empty slots. The button + Effect slot adds more, up to 32. Effects run from the first slot to the last, so the order matters: a blur before a colour change looks different from a colour change before a blur. The effects of a layer change only that layer, the effects of the master change the final picture.

| Part of a slot | What it does |
| --- | --- |
| Small triangle | Folds the slot. Drag it onto another slot to change the order |
| List | Chooses the effect. Type in it to search. Effects that draw in three dimensions carry a [3D] mark |
| **B** | Bypasses the effect. The button lights up and the sliders turn grey |
| **X** | Empties the slot |
| Sliders | The values of the effect, up to 16 |
| **Opacity** | How much of the effect shows over the picture before it. At 0 it changes nothing |
| **Blend** | How the effect is laid over that picture, with the blend modes of a layer. Normal shows the effect alone |
| Audio reaction | Lets the effect move with the music, see [Reacting to the music](#effects/effect-react) |
| Random values, Default values | Rolls new values or puts them back |

A right click on the effect list opens the menu of the slot:

| Entry | What it does |
| --- | --- |
| Copy effect, Paste effect | The effect with values, reactions and animations, also into another chain |
| Rename..., Colour | A name of your own and a coloured mark, so you find the effect in a long chain |
| Make a rack from here | See [Effect racks](#effects/effect-racks) |
| Presets of this effect | See [Presets of one effect](#effects/effect-presets) |
| Move up, Move down | Changes the order |
| Insert an empty slot above, Remove this slot | Makes room in the middle of the chain or takes a slot away |
| Remove this effect | Empties the slot |

Copy effects, Paste effects and Add effects above the chain work on the whole chain, see [Copying effect chains](#show-tools/copy-chains). With high contrast switched on a tick box takes the place of B, X and the triangle.

Opacity can be played like a slider through MIDI, OSC and the API as `fx/N/opacity`, where N is the slot. The three [transform effects](#effects/transform-effects) have no Opacity and no Blend.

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

## Effect racks: a group of effects in one row {#effect-racks}

A rack is a group of effects with one header row, so you fade or switch the whole group with one control.

1. Right click the first effect of the group and pick Make a rack from here, then how many effects go into it.
2. Type a name into the header row.
3. Set how much of the rack shows with the slider in the row, and how it is mixed with the list next to it.

The tick in front of the row turns the whole rack on or off. The button ... has Save as a chain, which keeps the rack for other layers and shows, and Undo the rack, keep the effects. A saved chain comes in as a rack with Add as a rack in the window [Effect chains](#generators/effect-chains).

## Reacting to the music {#effect-react}

Under the sliders of a slot you find a band list, a mode and a target. Pick Bass, Mid, High, Level or Kick (or a macro, an LFO, Beat or Bar) as the band. [Every source in the lists](#modulation/all-sources) names all the choices. While the band is Off, the row only shows the words Audio reaction. Then choose how it acts:

- **Parameter** moves one value of the effect, the one you pick as target. The slider Amount says how much: the level of the band times Amount is added to the slider, and the result stays between 0 and 1. A slider that already sits at 1 cannot move up, so set it a little lower to leave room.
- **Gate** shows the effect only while the band is loud and fades it out in silence. The slider Sensitivity decides how sensitive the gate is. It is a fade and not a hard switch: at Sensitivity 0 even a full level shows only 40 % of the effect, and from about 0.23 a full level shows all of it.

> Tip: Put one slow LFO on a parameter and Kick on a second effect. The picture then has a calm movement and a pulse at the same time.

## Animating a value {#effect-animation}

Every value of an effect can also move by itself.

1. Open Animation under the sliders of a slot. It lists the values of the effect, each with a list that starts at Off.
2. Choose what drives the value. The slider turns grey and shows ~, because the animation sets it now.
3. Set the Range, the two numbers the value moves between.
4. Off stops the animation. The slider then has the value it had before.

### What drives the value {#animation-sources}

| Source | What moves the value |
| --- | --- |
| Time | A clock. Seconds per cycle sets how long one run takes, from 0.05 to 60 seconds |
| Beats | The beat grid. Beats per cycle sets the length, from 0.25 to 64 beats |
| Clip position | The play head of the video on the layer, from its In point to its Out point. A clip without a play head keeps the value where the curve starts |
| Music | The level of a band such as Bass or Kick, from the same list as the music reaction |
| Music sets the speed | A clock that runs faster when the band is loud and slower when it is quiet |
| Crossfader | The crossfader, from A to B |
| Mouse X, Mouse Y | The place of the mouse in the window |
| Clip transition | The change from one deck to the next, while it runs |

### How it runs {#animation-run}

| Setting | What it does |
| --- | --- |
| Loop, Back and forth, Once, Random | Start again, run back, stop at the end, or jump to a new value at every cycle. Every control gets random values of its own, so two of them never move the same way |
| Runs all the time | Follows the clock of the program. It goes on while the clip is paused, slowed down or stands still |
| Starts with the clip | Begins at 0 with every start of the clip and follows its speed and its pause |
| Starts when the show is loaded, Starts when a column is triggered | Counts from that moment |
| Phase lock | Beats only, and not with Runs all the time. On, the animation stays on the beat grid. Off, it starts exactly at the moment of the start and keeps only the tempo |
| Reverse | Runs the other way round |
| Own range | Music only. Takes the level of a part of the spectrum that you choose, instead of a band |
| Gain | Lets a quiet band move the value further |
| Fall | Music only. How slowly the value sinks after a peak, up to 4 seconds. Off follows the music at once |

### The curve and presets {#animation-curve}

- The curve below the settings shapes the run from left to right. Without points it is a straight line.
- Click into the curve to add a point (up to 16), drag a point to move it. A right click on a point deletes it or sets how the curve comes to it: Linear, Smooth, Sine, Elastic, Bounce, Hold, and In, Out and In/Out versions of these and of Quadratic, Circular, Exponential and Overshoot.
- Straight line removes all points.
- Presets keeps an animation under a name and puts it on any other value, also of another effect. The files are in the folder `animation_presets` of the data folder, up to 200.

An animated value does not react to the music as well. The animation is saved with the effect, its presets and the composition.

## Flashing light: the Strobe {#strobe}

The effect Strobe flashes on a clip, on a layer or on the whole picture.

| Control | What it does |
| --- | --- |
| Rate, Duty, Mode | How often per beat, how long each flash is, and whether it is light or a black gap |
| Hue, Colour | The colour of the flash. At Colour 0 it is white |
| Invert | Shows the negative of the picture instead of a flash |
| Random | Leaves out flashes and moves them, so it does not feel like a machine |
| Triplets | Flashes three times where it would flash twice |
| Fade out | Lets each flash die away instead of cutting it off |
| Flashes in a row | So many flashes, then a rest of the same length |
| Kick, Snare | Flashes on the hits of the music instead of the beat clock. Flashes in a row then says how many come after each hit. Needs an [audio source](#audio/sources) |
| Most flashes per second (0 = no limit) | 3 at first, shared by all Strobes with a limit. When the rate is faster, every second flash is left out until it fits |

The Library also has a clip Strobe. Under Shader controls in the Clip window it has Rate, Fade out, Flashes in a row, Random, Trigger (Beat, Kick, Snare or both), Colour, Invert and the same limit. It uses the first colour of the layer, and Colour says how strong it is.

> Warning: Flashing light can trigger seizures in some people. The limit of 3 flashes per second follows the usual recommendation for television. It lowers the danger, but it does not rule it out. When you raise the limit, put a clear warning at the entrance of your world or your club, and use it for seconds, not for minutes.

All Strobes that have a limit share it, effects and clips, on every layer and on the master. Together they flash at most 3 times in any second. When their limits differ, the highest one counts for the sum.

The limit does not know anything else that flashes. It does not cover:

- a Strobe with the limit 0, also the effect in a show made before 0.137
- videos, cameras, streams, your own shaders and effects from the node editor
- other effects and clips with Beat Flash, Flicker or Kick Pulse, for example Hyperspace, Mirror Ball 3D or Flicker Strobe Bars 3D
- the Gate of an audio reaction, animations, LFOs and knobs on the opacity or the brightness
- transitions such as Flash or To White, quick changes of clips and decks, and Blackout pressed again and again
- the lights on Art-Net and sACN, the laser, and what other programs add to the picture

The effect Flash Guard at the end of the master chain calms down the whole picture, whatever flashes in it. Use both when your guests did not expect flashing light.

Shows from versions before 0.137 keep their old speed: the effect Strobe is loaded without a limit there. Set the control to 3 if you want the limit there too. The clip Strobe has it in old shows as well. It flashes once per beat, so the limit slows it down only above 180 BPM.

## Transparent areas {#effect-alpha}

A layer can have transparent areas, for example a 3D scene with Transparent background or a picture with an alpha channel. An effect on such a layer does one of three things there.

| What the effect does with a transparent area | Examples |
| --- | --- |
| Keeps it | Warps, mirrors and blurs move the object together with its transparency. Colour effects such as Posterize or Vibrance change only the object |
| Puts light or copies into it | Glow, Light Rays, Anamorphic Streak, Star Burst and Line Art add light there on purpose. Time Echo, Radial Blur, Prism and Shatter repeat or smear the object there |
| Cuts by itself | Channel Mask, Chroma Key, Edge Mask, Mask Blend, Depth Mask, Auto Mask and Person Cutout make parts of the picture transparent |

The rule behind it: where the layer is empty, the brightest colour that the effect draws becomes its opacity. Colour makes the place visible, black leaves it transparent.

> Tip: If an effect fills the empty area and you do not want that, put it on a layer below or into the master chain. The live outputs show transparent areas as black in any case.

## Effect reference {#effect-ref}

The next sections list every built-in effect in groups. Effect names stay English in every language.

- Every slider runs from 0 to 1, and the tables say what the real range is, for example "from 2 to 16".
- Beat Pulse and Beat Flash add a short movement on every beat of the [beat clock](#modulation/tempo).
- Opacity, Blend and the music reaction are the same for every effect and are not repeated in the tables.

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
| Strobe | Flashes the picture in time with the beat, see [Flashing light](#effects/strobe). | **Rate:** Flashes per beat. The slider has five steps: every second beat, once, 2, 4 or 8 times per beat. **Duty:** How long each flash lasts, from 5 % to 50 % of its cycle. **Mode:** Below 0.5 the flash is white, from 0.5 up it is black. **More:** Hue, Colour, Invert, Random, Triplets, Fade out, Flashes in a row, Kick, Snare, Most flashes per second. |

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

A feedback effect remembers the picture it made a moment ago and mixes it into the next one. That is how trails, echoes and tunnels are made.

### Freeze and reset {#feedback-freeze}

When a layer or the master has a feedback effect, the effect rack shows two controls. They work for all feedback effects at once and can be put on MIDI and OSC as `master/feedback-freeze` and `master/feedback-reset`.

- **Freeze feedback** holds every feedback picture where it is, while the live picture is still drawn over it. It is not saved with the show.
- **Reset feedback** clears them at once.

### How long a trail lasts {#feedback-time}

A trail lasts as long at 30, 60 or 144 frames per second and holds still while the show is paused. The two oldest effects, Trails and Hue Feedback, count frames instead, unless you switch on Trails and Hue Feedback fade by time in Settings, Performance. A slow Trails can leave a faint grey instead of black. Exact fade by time in the same place removes that, but the picture then differs a little from older shows.

### Memory {#feedback-memory}

Each feedback effect keeps one picture of the size of its layer. Feedback budget in Settings, Performance is the most they may use together: 256 MB at the start, at least 64 MB, 0 turns it off. When it is used up, a new picture is kept smaller and the effect still works. If even that does not fit, the effect shows the live picture without trails.

> Warning: With the default budget a show with four layers at 4K can have trails that are smaller than the picture. Raise the budget if you have the memory, or lower the layer resolution.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Trails | Keeps the brightest parts of the earlier pictures, so moving things leave a trail. | **Feedback:** How much of the old picture stays. 0 means no trail. **Zoom:** 0.5 is neutral. Above, the trail grows outwards at every frame, below it shrinks to the middle. At most 6 % per frame. **Rotate:** 0.5 is neutral. Turns the trail at every frame, up to about 3 degrees. |
| Hue Feedback | A feedback effect: it keeps the earlier pictures and turns their colours a little at every frame, so trails change colour. | **Feedback:** How much of the old picture stays. 0 means no trail. **Zoom:** 0.5 is neutral. Above, the trail grows outwards, below it shrinks to the middle. **Twist:** 0.5 is neutral. Turns the trail and bends it with a slow wobble. **Hue Drift:** 0.5 is neutral. Turns the colour of the trail at every frame, up to about 10 degrees of hue. |
| Time Echo | A feedback effect: it leaves a fading copy of everything that moved. | **Half-life:** Time the copy needs to fade to half, from 0.04 to 3 seconds. **Distance:** How far the copy is pushed away, up to 10 % of the picture. **Angle:** Direction of the push, one full turn over the slider. **Softness:** Blurs the copy a little. |
| Motion Smear | A feedback effect: it blends the picture slowly towards the new one, so fast motion smears. | **Smear:** Half-life of the smear, from 0.01 to 1.2 seconds. **Slide:** How far the old picture slides, up to 3 % of the picture per frame at 60 frames per second. **Angle:** Direction of the slide, one full turn over the slider. **Detail:** Lets more of the sharp live picture through. |
| Feedback Transform | A feedback effect that makes a tunnel: the old picture is zoomed, turned and slid at every frame. | **Half-life:** Time the trails need to fade to half, from 0.05 to 4 seconds. **Zoom:** 0.5 is neutral. Above, the trails grow outwards, below they shrink to the middle. A kick adds a small zoom. **Rotate:** 0.5 is neutral. Turns the trails. **Drift:** 0.5 is neutral. Slides the trails along a direction that turns slowly. |
| Accumulate | A feedback effect that collects light over time, like a long photograph. | **Exposure:** Length of the window, from 0.1 to 10 seconds. **Mode:** Three equal parts: average, keep the brightest, and expose (builds up and can reach white). **Gain:** Makes the picture up to three times brighter before it is collected. **Kick Flush:** How strongly a kick wipes what was collected. 0 means never. |

## Vibrance, Channel Mask and Slit Scan {#vibrance-mask-slit}

Vibrance adds colour where there is little and leaves strong colours alone, so a picture gets livelier without turning garish.

Channel Mask cuts the picture by its own values. What is cut becomes transparent, so the layers below show through. On the lowest layer or in the master chain it shows as black.

Slit Scan scrolls one column of the picture across the screen. It starts black, fills in the first seconds and holds still while the show is paused. Like the feedback effects it keeps one picture per slot and follows the Feedback budget. If the streaks blur quickly, raise that budget or lower the layer resolution.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Vibrance | Adds colour where there is little and leaves strong colours alone. | **Vibrance:** 0.5 changes nothing, higher adds colour, lower takes it away. **Protect Skin:** 0 treats skin tones like every other colour, 1 leaves them as they are. **Mix:** Blends the result with the picture before it. |
| Channel Mask | Cuts the picture by one of its own values. What is cut becomes transparent. | **Channel:** Five equal parts: Brightness, Red, Green, Blue and Alpha. **Threshold:** Where the cut is. **Softness:** How soft the edge of the cut is. **Invert:** From 0.5 up the kept and the cut part swap. |
| Slit Scan | Reads one column of the picture and scrolls it across the screen, so movement is drawn as a streak. | **Slit:** Where the column (or the row) is read. **Speed:** Scroll speed, from 0.02 to 2 picture widths per second. **Direction:** Four equal parts: left, right, up and down. |

## Chroma Key and Edge Mask {#chroma-key-edge-mask}

Both effects cut the picture they sit on and make what is cut transparent, so the layers below show through.

Chroma Key takes out a colour, for example the green of a green screen. It judges the colour without its brightness, so a dark and a bright green are cut alike. It does not clean the edge, so a person can keep a green fringe. Raise Softness and Tolerance a little then.

Edge Mask keeps only the lines of a picture.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Chroma Key | Cuts one colour out of the picture. What is cut becomes transparent. | **Hue:** The colour to cut, round the colour wheel. 0.33 is green, 0.66 is blue, 0 is red. **Tolerance:** How far from that colour a part may be before it stays. **Softness:** How soft the edge between cut and kept is. **Invert:** Keeps only that colour and cuts the rest. |
| Edge Mask | Keeps the picture only where it has edges. Flat areas become transparent. | **Threshold:** How strong an edge must be to stay. **Softness:** How soft the limit is. **Width:** How far apart the compared points are, from 1 to 6 pixels at 1080p. The width looks the same at other sizes. **Invert:** Keeps everything except the edges. |

## Person Key and Person Cutout {#person-effects}

Two effects use the mask of the person detection, see [Finding people in the camera picture](#live-sources/person-detection). Without person detection both let the picture pass unchanged.

- **Person Key** puts the person on a backdrop or the backdrop on the person. The area outside is not transparent, it is the backdrop.
- **Person Cutout** makes real transparency. The layer is visible only where the person is, and the layers below show through everywhere else.

Use them on an unscaled camera layer, because the mask follows the camera picture. It can be up to about a fifth of a second late.

| Effect | What it does | Sliders |
| --- | --- | --- |
| Person Key | Uses the person mask of the person detection to keep, replace or outline the person. It needs person detection to be on; otherwise the picture passes unchanged. | **Mode:** Four equal parts: the picture only where the person is, the picture only where the person is not, the person as a flat colour, and the outline of the person. **Softness:** Softness of the mask edge. In the outline mode it also sets the width of the line. **Backdrop:** From black (0) to a dark tint of the colour (1) for the area that is not shown. The area is not transparent. **Color:** The tint, chosen round the colour wheel. It colours the backdrop, the flat person and the outline. |
| Person Cutout | Keeps the layer only where the person is. Everywhere else it becomes transparent, so the layers below show through. It needs person detection to be on. | **Softness:** Softness of the edge of the cut. **Invert:** Shows the layer everywhere except where the person is. |

> Note: Both effects were tried with computer-made pictures and software rendering only, not with a real camera, real stage lights or a graphics card.

## Transform effects {#transform-effects}

Transform, Slice Transform and Smooth Transform move the picture instead of recolouring it. They are the same transform that a clip, a layer, a group and the master have, put into an effect slot, so you can place it anywhere in the chain, for example before a feedback effect. [Moving, scaling and turning pictures](#layers/transform) describes the values, the fit modes and the gizmo, and the file docs/TRANSFORM.md of the project has the details.

They show fields with real values in place of sliders from 0 to 1. Opacity, Blend, the animation and the music reaction work as in every other effect. A transform that sits at its neutral values draws nothing and costs nothing. Every value that is not neutral costs one more picture pass.

Three ideas: Rotation with an animation in beats, Scale with a reaction to the bass, and Opacity below 100 percent for a doubled picture.

> Note: Before 0.137 the values of these effects did nothing. A slot from an older show keeps the look it had, so nothing changes by surprise.

| Effect | What it does | Values |
| --- | --- | --- |
| Transform | Moves, scales and turns the picture at this place in the chain. | **Position X** and **Position Y** run from -200 % to 200 % of the picture, and positive Y moves up. **Scale** runs from 0.05 to 8 (with Link scale off there are Scale X and Scale Y). **Rotation** runs from -360 to 360 degrees. **Anchor X** and **Anchor Y** (0 to 1) set the point it turns and scales round. These are fields with real values, not sliders from 0 to 1. |
| Slice Transform | Puts the picture at this place in the chain into the rectangle of one slice of an output. | **Slice** chooses the slice, listed as Output 1 / Slice name. **Fit mode** is Fit, Fill, Stretch or Original size. Below them are the same fields as in Transform. |
| Smooth Transform | The Transform effect with a delay: the picture glides to the values instead of jumping. | **Glide:** **Glide** is the half-life of the glide, from 0 to 4 seconds (4 seconds times the square of the slider): 0 follows at once, 0.25 is 0.25 seconds, 0.5 is 1 second and 1 is 4 seconds. Below it are the same fields as in Transform. |

- Slice Transform works on one slice, on several slices of an output (with B and S per slice) or on the whole output, and has four mirror modes and the modes Mask and Inverted mask.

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

## The Text effect {#text-effect}

The effect Text writes a few words over the picture of a clip, a layer or the master. It has one fixed font and does not move by itself. For an animation, another font, an outline or the time of day take a [text clip](#generators/text-clips).

1. Choose Text in an effect slot.
2. Type the words into the field Text to show. A `|` starts a new line. There is room for 240 characters, letters with an accent count twice.
3. Set Size, Position X, Position Y and Color. Color 0 is white, 1 is black, and the colour circle lies in between.

The words can also come from another program, see [Changing a text from outside](#generators/text-remote).

## Motion Mask and Beat Stutter {#motion-mask}

- Motion Mask learns the still background and keeps only what moves. Learn sets how fast it follows changes, Show mask shows the mask in black and white.
- Beat Stutter repeats single frames; it does not repeat a stretch of the video.

## Depth effects {#depth-effects}

The effects whose name begins with Depth use how far away each part of the picture is.

**On a layer with a 3D scene or a model you need nothing.** Depth Blur, Depth Fog, Depth Displace, Depth Mask and Depth View take the real depth of the scene there. Only when you move, scale or turn the clip or the layer, the estimated depth below is used.

**For videos, pictures and cameras** NyrexVJ works the depth out from the flat picture with a small AI model, MiDaS v2.1 small. It is experimental and off by default. While it is off, these effects let such a picture through unchanged.

1. Open Settings, Video, Depth for effects and tick Work out depth for the depth effects (experimental).
2. The model is not part of NyrexVJ, it has 64 MB and the MIT licence. Tick I agree that NyrexVJ connects to github.com once to download this file.
3. Press Download the model. NyrexVJ checks the size and a fixed checksum and refuses a file that does not match. Nothing from your computer is sent.
4. Put one of the effects on a layer.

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
- Depth pictures per second (1 to 30, 5 at first) sets how often a new one is made. Until then the last one stays, so something fast trails behind.
- The model runs on the processor in its own thread with low priority, on a copy of 256 x 256 pixels. It leaves the memory when you do not use it for a minute. The page shows how long the last depth picture took. On a test computer with 2 cores it was about 0.46 seconds.
- There is one depth picture for all. With depth effects on several layers the first one that is drawn decides, so put them on one layer or on the master.

> Note: The depth effects were tried only with computer-made pictures and a software renderer on one Linux computer. They were not tried on a graphics card, on Windows, with a camera or in an offline render, and how good the depth looks in a show is not known.

## The other effects {#effects-more}

The tables above explain the older effects slider by slider. The effects here came later, most of them with 0.128, 0.129 and 0.131. Each row says what the effect does and names its sliders. All sliders run from 0 to 1, and a slider with Beat or Kick in its name adds movement on the beat.

### Neon, light and glow {#fx-neon}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Neon Bloom | The soft, wide glow of neon footage. Best as the last effect of the master or on one layer. | Threshold, Radius, Intensity, Tint, Saturation, Streaks, Beat Pulse |
| Audio Bloom | A glow that grows with the music. | Amount, Radius, Threshold, Tint |
| Neon Contour | Draws the outlines as neon lines whose colour can run. | Threshold, Thickness, Glow, Hue, Hue Speed, Beat Flash, Keep Image, Saturation |
| Reactor Glow | A warm, flickering glow that pumps with the kick. | Threshold, Intensity, Radius, Warmth, Kick Pulse, Flicker |
| Laser Grid | Lays a grid of laser lines that runs to a horizon over the picture. | Density, Speed, Hue, Width, Horizon, Glow, Beat Flash |
| Light Sweep | A band of light that wanders over the picture, in time with the beat if you like. | Angle, Speed, Width, Intensity, Hue, Beat Sync |
| Eclipse Ring | A dark disc with a glowing ring in front of the picture. | Size, Glow, Darkness, Color |
| SearchLight | Dark picture with search lights that wander over it. | Count, Size, Speed, Darkness, Softness, Tint |
| Lens Flare | Lens reflections that start at the bright parts. | Intensity, Threshold, Ghosts, Tint, Streak |
| Bokeh | Blur with round light spots, like a wide open lens. | Size, Highlights, Threshold, Mix |
| Sparkle | Small stars twinkle on the bright parts. | Amount, Threshold, Size, Speed, Hue |
| Haze | Glowing haze that lies in the lower part of the picture. | Amount, Height, Colour, Glow |
| Hologram | Turns the picture into a flickering blue hologram. | Hue, Scan Lines, Flicker, Jitter, Edge Glow, See-through, Noise |
| Sci-Fi HUD | Rings, scales and crosshair of a control display over the picture. | Size, Hue, Rings, Ticks, Data Bars, Crosshair, Spin, Opacity |

### Glitch, slices and blocks {#fx-break}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Glitch Riot | Strong glitch from blocks, colour flips and lines, with a burst on the beat. | Amount, Block Size, Rate, RGB Split, Colour Flip, Scan Lines, Beat Burst, Noise |
| Meltdown | Blocks slip and burn out, more with every beat. | Chaos, Blocks, Color Burn, Beat |
| Bit Crush | Few pixels and few colours, like an old computer. | Resolution, Colors, Jitter, Beat |
| Block Blur | Blurs the picture block by block. | Block Size, Blur, Edges, Beat |
| Datamosh | Smears moving parts like a broken video file. | Hold, Block Size, Drift, Beat Reset |
| Pixel Sort | Sorts bright pixels into streaks. | Threshold, Length, Direction, Reverse |
| Beat Drops | Drops hit the picture on the beat and make rings. | Amount, Drops, Size, Speed |
| Snake Slices | Strips crawl through the picture like a snake. | Slices, Length, Speed, Gap |
| Frame Slices | Nested frames that turn against each other. | Frames, Shrink, Spin, Beat Push |
| Melt | The picture runs down like wax. | Amount, Drip, Speed, Shine |
| Prism Shards | Shards that shift the picture and split its colours. | Shards, Offset, Rotation, Rainbow, Beat Shuffle, Mix |
| Shattered Pane | A broken pane of glass whose pieces shift with the kick. | Cells, Offset, Edge Glow, Shift, Beat Kick |
| Static | Noise and rolling lines of a television without signal. | Amount, Size, Roll, Mono |
| Interlace | Lines and offset of an old interlaced picture. | Lines, Offset, Darkness, Speed |
| Rolling Shutter | Bends the picture like a shaking phone camera. | Amount, Speed, Shake, Beat Push |
| Delay RGB | Red, green and blue each leave a trail of their own length. | Red, Green, Blue, Mix |
| UV Offset | Moves the whole picture or one colour channel. | Position X, Position Y, Channel, Amount |

### Tiles, mosaics and kaleidoscopes {#fx-tiles}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Fractal Kaleido | A kaleidoscope that folds into itself again and again. | Folds, Zoom, Rotation, Speed, Offset, Beat Push |
| Bendoscope | A round kaleidoscope with bent wedges. | Segments, Twist, Rotation, Zoom, Spin |
| Circles | Cuts the picture into rings that turn against each other. | Rings, Gap, Center X, Center Y, Spin |
| Grid Cloner | A grid of copies that can swap places on the beat. | Count, Gap, Zoom, Rotation, Offset, Beat Shuffle |
| Linear Cloner | Copies in a row. | Count, Spacing, Size, Angle, Scroll |
| Radial Cloner | Copies in a ring. | Count, Radius, Size, Spin, Face Centre |
| Triangle Mosaic | Mosaic of triangles. | Size, Edges, Beat Pulse |
| Image Mosaic | Mosaic of small pictures from the masks folder. | Tiles, Tint, Gap, Variation |
| Split Flap | Flaps turn like on an old departure board. | Columns, Rows, Flip Every, Shading |
| LED Screen | Shows the picture as a wall of LED dots. | Pitch, Dot Size, Gap Darkness, Glow |
| Hex Bevel Pixels | Hexagon tiles with a lit edge. | Size, Bevel, Light Angle, Gap, Beat Flash |
| ASCII | Draws the picture with letters and signs. | Size, Colour, Contrast, Background |
| Droste Spiral | The picture winds into itself in an endless spiral. | Zoom, Speed, Twist, Repeat, Rotation |
| Tiny Planet | Bends the picture into a small planet. | Zoom, Spin, Center, Twist, Beat Push |
| Echo Zoom Burst | Copies shoot towards you with the kick. | Echoes, Zoom, Decay, Spin, Hue Shift, Beat Kick |

### Bending and pushing {#fx-warp}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Suckr | Pulls the picture into a point. | Strength, Radius, Center X, Center Y, Twist, Beat Pulse |
| Bulge Pinch | A bump or a dent in the picture. | Amount, Radius, Position X, Position Y, Beat Push |
| Blow | Keeps the middle and smears it outwards to the edges. | Amount, Direction, Beat Push |
| Goo | The picture flows like slime. | Strength, Speed, Size, Detail |
| Twist | Twists the picture round its long axis. | Amount, Axis, Speed, Beat Push |
| Kick Shockwave | A pressure wave with every kick. | Strength, Width, Speed, Colour Split, Center X, Center Y |
| Flag Wave | The picture hangs on a pole and waves in the wind. | Amount, Waves, Speed, Shading, Pole |
| Reeded Glass | Behind ribbed glass. | Ribs, Refraction, Blur, Highlight, Angle |
| Rain Glass | Behind a pane with running raindrops. | Drops, Size, Speed, Refraction, Fog, Shine |
| Displace Map | Shifts the picture by a picture from the masks folder. | Amount, Direction, Scale, Scroll |
| Keystone | Moves the four corners by themselves. | Top Left X, Top Left Y, Top Right X, Top Right Y, Bottom Left X, Bottom Left Y, Bottom Right X, Bottom Right Y |
| Bounce | The picture bounces off the edges like an old screen saver. | Size, Speed, Colour Change, Trail |

### More 3D shapes and rooms {#fx-3dmore}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Cube Screen 3D | The picture on a turning cube with a backdrop. | Size, Speed, Tilt, Distance, Glow, Beat Kick, Backdrop |
| Sphere Screen 3D | The picture on a ball. | Size, Speed, Tilt, Glow, Backdrop, Beat Push |
| Torus Screen 3D | The picture on a ring. | Size, Speed, Tilt, Repeat, Glow, Backdrop |
| Twisted Pillar 3D | The picture round a twisted pillar. | Twist, Speed, Width, Glow, Backdrop |
| Video Wall 3D | A wall of many small screens. | Cells, Tilt, Gap, Flicker, Hue Shift, Beat Flash |
| Screen Tunnel 3D | You fly through frames that show the picture. | Speed, Size, Gap, Glow, Fog, Twist |
| Square Tunnel Map | A tunnel with edges, the picture on its walls. | Depth, Speed, Rotation, Sides, Fog, Beat Jump |
| Vortex Funnel 3D | The picture swirls down a funnel. | Twist, Speed, Depth, Repeat, Glow, Beat Push |
| Hologram Stage 3D | A tilted hologram over a stage. | Hue, Scan Lines, Flicker, Tilt, Glow, Jitter |
| Mirror Ball 3D | A mirror ball that throws the picture around. | Size, Facets, Spin, Spots, Shine, Beat Flash |
| Mirror Floor 3D | The picture stands on a shiny floor. | Size, Tilt, Reflection, Horizon, Glow, Spin |
| Water Mirror 3D | The picture stands over water. | Horizon, Ripple, Speed, Reflection, Tint |
| Voxel City 3D | Bright parts become towers of a city. | Height, Size, Tilt, Rotation, Glow, Beat Push |
| Voxelize | The picture made of cubes with light from the side. | Size, Depth, Light Angle, Edges, Beat Push, Colour Steps |
| Luma Mesh 3D | A net whose height follows the brightness. | Height, Density, Tilt, Spin, Glow, Keep Image |
| Luma Waves | Lines whose height follows the brightness. | Height, Lines, Tilt, Thickness, Keep Image, Speed |
| Point Cloud 3D | The picture as a cloud of points in space. | Density, Depth, Spin, Tilt, Size, Beat Push, Glow |
| Point Grid | A grid of points with depth. | Density, Size, Depth, Tilt, Spin, Keep Image |
| Pixels In Space | Blocks float in space, higher where it is bright. | Size, Height, Tilt, Spin, Light Angle, Gap |
| Pixel Explode 3D | Blocks fly apart with the kick. | Blocks, Explode, Depth, Spin, Beat Kick, Gap |
| Shard Burst 3D | Shards fly towards you with the kick. | Shards, Explode, Spin, Depth, Beat Kick, Edge Glow |
| Flip Tiles 3D | Tiles turn round in a wave. | Cells, Rotation, Speed, Spread, Beat Flash, Depth |
| Cube Tiles | Many small turning cubes. | Count, Zoom, Tilt X, Tilt Y, Spin, Beat Shuffle |
| Fragment | Turning copies of the picture in space. | Copies, Radius, Size, Tilt, Spin |
| Iterate | Copies one behind the other, each a bit smaller and turned. | Copies, Zoom, Rotate, Position X, Position Y, Fade |
| Layer Dive 3D | You dive through copies of the picture. | Layers, Speed, Spread, Fade, Spin, Beat Push |
| Slice Depth 3D | Strips stand at different depths. | Slices, Depth, Speed, Tilt, Beat Kick, Colour Split |
| Accordion Fold 3D | The picture folds like an accordion. | Folds, Angle, Speed, Shadows, Beat Push |
| Ribbon Twist 3D | The picture on a twisting ribbon. | Twist, Speed, Width, Shine, Backdrop, Beat Push |
| Cloth Wave 3D | The picture on moving cloth. | Amount, Frequency, Speed, Light, Tilt, Beat Push |
| Crystal Prism 3D | A turning prism that splits the picture into colours. | Size, Refraction, Dispersion, Spin, Shine, Beat Push |
| Glass Orbs 3D | Several glass balls float in front of the picture. | Count, Size, Refraction, Speed, Shine, Beat Push |
| Spike Sphere | A ball with spikes made of the picture. | Size, Spikes, Length, Spin |
| Sphere Dots 3D | Every dot of the picture is a small lit ball. | Size, Light Angle, Shine, Gap, Beat Pulse |
| Anaglyph Depth 3D | Red and cyan picture for paper 3D glasses. | Depth, Offset, Mono, Beat Push, Contrast |

### Colour and drawing styles {#fx-colourmore}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Colorize | Paints the picture in one colour. | Hue, Saturation, Mix |
| Colour Pass | Keeps one colour and makes the rest grey. | Hue, Tolerance, Softness, Invert |
| Recolour | Maps the picture to one of eight palettes and can run through them. | Palette, Cycle, Speed, Contrast, Mix |
| Add Subtract | Adds or takes away red, green and blue. | Red, Green, Blue, Mix |
| Temperature | Warmer or colder light. | Warmth, Tint, Strength |
| Colour Match | Takes over the colours of a picture from the masks folder. | Strength, Contrast Match, Keep Brightness |
| Heat | False colours like a thermal camera. | Contrast, Offset, Mix |
| Night Vision | Green picture of a night vision device. | Gain, Noise, Scanlines, Vignette |
| X-Ray | Inverted, bluish picture like an X-ray. | Contrast, Hue, Edges, Mix |
| Old Film | Scratches, dust and sepia. | Scratches, Dust, Flicker, Sepia, Jitter, Vignette |
| Cartoon | Few colours with dark outlines. | Levels, Edges, Edge Width, Saturation |
| Watercolour | Runs like watercolour on paper. | Flow, Edges, Paper, Bleed |
| Crosshatch | Drawn with a pen in crossed lines. | Spacing, Line Width, Colour, Paper |
| Kuwahara | Smooth areas like an oil painting. | Size, Mix |
| Emboss | Raised picture as if pressed into metal. | Strength, Angle, Colour, Mix |
| Dilate | Bright or dark parts grow. | Size, Mode, Mix |
| Pixel High Pass | Keeps only fine detail. | Red, Green, Blue, Gain, Mix |
| Snow | Snow falls over the picture. | Density, Size, Speed, Keep Image, Sway |
| Warp Stars | Stars fly past, faster with the kick. | Speed, Density, Zoom, Mix, Kick Pulse |

### Masks, frames and transparency {#fx-masks}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Soft Crop | Cuts the edges off, with a soft border if you like. | Left, Right, Top, Bottom, Softness, Roundness |
| Shape Mask | Keeps only a circle, star or another shape. | Shape, Size, Softness, Position X, Position Y, Width, Angle, Invert |
| Wipe Mask | Uncovers the picture bit by bit. | Progress, Shape, Softness, Angle, Beat Sync, Invert |
| Letterbox | Black bars for another picture format. | Aspect, Position, Softness, Vertical |
| Frame | A glowing frame with a light that runs round. | Thickness, Margin, Roundness, Hue, Brightness, Light Run, Light Speed |
| Edge Blur | Sharp in the middle, blurred at the edge. | Amount, Focus Size, Shape, Darken |
| Drop Shadow | A shadow behind a cut out picture. | Distance, Angle, Softness, Darkness |
| Long Shadow | A long hard shadow, good for logos. | Length, Angle, Darkness, Fade |
| Alpha Outline | An outline round a cut out picture. | Width, Hue, Brightness, Only Outline |
| Alpha Glow | A glow round a cut out picture. | Size, Intensity, Hue, Saturation |
| Alpha Feather | Makes the edge of a cut out picture soft. | Softness, Shrink |
| Depth Field | Keeps the parts at one distance and makes the rest grey or lets them glow. Needs [Depth for effects](#effects/depth-effects). | Mode, Distance, Thickness, Darkness, Glow, Hue, Invert |

### Time and safety {#fx-time}

| Effect | What it does | Sliders |
| --- | --- | --- |
| Freeze | Holds the whole picture or blocks of it. | Amount, Block Size, Rate |
| Stop Motion | Fewer pictures per second, on the beat if you like. | Rate, Beat Sync, Jitter |
| Slice Delay | Strips of the picture arrive later and later. | Slices, Decay, Direction |
| Beat Stutter | Repeats single pictures in a grid on the beat. | Grid, Hold, Every Bar |
| Flash Guard | Limits fast changes, brightness and red flashes. Put it last in the master chain. | Max Change, Max Brightness, Red Flash Limit |
| Guide Grid | Grid, safe area and centre to set things up. | Grid, Safe Area, Centre, Circle, Brightness, Hue |

## Optical flow and flow effects {#effect-flow}

Two things have flow in their name, and they do different jobs:

| Name | What it is |
| --- | --- |
| Flow Displace | An effect. It pushes the picture round with a noise field that moves by itself. It does not follow the motion in the picture |
| Optical flow | A setting for videos. It measures how a video moves between two frames, and it can draw the pictures in between, add motion blur or show the motion. It is experimental and off by default, see [Smoother motion with optical flow](#video/video-flow) |

No effect in the list measures the motion of a video.

## Your own effects {#own-effects}

Besides the built-in effects there are effects that you make or install yourself: node effects from the node editor (shown as Node: name) and ISF filters from your shader folder (shown as ISF: name). See [The node effect editor](#nodes) and [Your own shaders](#shaders). A plugin can add video effects too, see [Video effects](#plugins/plugin-effects). To keep a set of effects together, save it as a chain, see [Effect chains](#generators/effect-chains).

# Video and image clips {#video}

Images and videos are clips like any other: they go into any cell, take effects and blend modes and react to the music. This chapter says which files work, what FFmpeg has to do with it, what the playback controls do, how a video reaches the screen, how much video memory it needs and what to check when a file does not play.

Related: [Your own clips and 3D scenes](#own-content) for the short way, [The Library](#library), [When it stutters](#stutter) and [HDR videos](#color/color-hdr).

## Adding files {#add-media}

Drag images, videos and sounds onto the NyrexVJ window. They are copied into the media folder in the background, a bar below the grid shows the progress, and they appear in the Library under Media. The show goes on meanwhile. A picture can have up to 256 MiB, a video or a sound up to 512 GiB. You can also copy files into the media folder yourself: Open media folder in the Library opens it, and Scan again looks at it once more.

A whole folder that you drag onto the window becomes a deck, see [A whole folder as a deck](#clip-grid/drop-folder). When you export a video again under the same name, NyrexVJ takes the new version within about 10 seconds, also while the clip plays.

A second file with the same name but other content gets a number, as in `name (2).png`. The same file twice is added once.

| Kind | File types | Clip name |
| --- | --- | --- |
| Image | PNG, JPG, JPEG, BMP, TGA, TIF, TIFF, GIF (animated ones play) | `Image: ` and the file name without its ending |
| Video | MP4, MOV, M4V, MKV, AVI, WEBM | `Video: ` and the file name without its ending |
| Audio | WAV, MP3, FLAC, OGG, Opus, M4A, AAC | `Audio: ` and the file name without its ending |

The ending of the file name decides the kind, and capital letters do not matter. At most 512 pictures and videos are listed, and separately 128 sounds. A preset keeps the name of the clip, so it works again as long as a file with that name is in the media folder. Audio clips have a sound and no picture, see [Clip sound](#video/clip-sound).

Images with transparency keep it, so a logo with soft edges lies over the layers below without a halo. The picture is fitted into the layer with its own proportions and nothing is stretched. The Scale slider zooms it. The sound of videos plays only when you turn on [Clip sound](#video/clip-sound).

## Formats and codecs {#formats}

The ending of a file name only says that a file is a video. Whether it plays depends on the codec inside and on the [FFmpeg](#video/ffmpeg) libraries on your computer.

| Codec | How it plays | Good to know |
| --- | --- | --- |
| HAP, HAP Alpha, HAP Q | The compressed pictures go to the graphics card as they are | The cheapest route: almost no processor time and little video memory. It needs a graphics card with S3TC textures, which NyrexVJ checks at the start. HAP Q with transparency is not supported |
| H.264, HEVC (also 10 bit), AV1 | The graphics card or the processor decodes, see [Choosing the video decoder](#video/decoder) | Tried with test clips, 8 to 16 bit and the chroma formats 4:2:0, 4:2:2 and 4:4:4 are handled |
| VP9 | Like H.264 | Plays when your FFmpeg build decodes it. No VP9 clip was among the test clips |
| ProRes (also 4444 with alpha) | The processor decodes | The graphics card is never asked. Tried with a clip that has alpha |
| DXV (Resolume) | The processor decodes | Costs much processor time, so make a HAP copy, see [DXV videos](#video/dxv) |
| DNxHD, DNxHR, CineForm | The processor decodes | The graphics card is never asked. Whether they play depends on your FFmpeg build |

- **Size.** The picture that goes into the effects is at most 1920 pixels on its longer side. A larger video is decoded in full and scaled down. Over 16384 pixels on a side it is refused.
- **Colour.** The colour matrix (601, 709 or 2020), the range (limited or full) and the bit depth come from the file. Without a tag a picture of 720 lines or more counts as 709 and a smaller one as 601. What happens to HDR files is in [HDR videos](#color/color-hdr).
- **Frame rate.** It can be constant or variable. A video with 30 frames per second on a 60 Hz output shows every picture twice, see [Smoother motion with optical flow](#video/video-flow).

> Tip: For shows, HAP is the safest choice. It needs the least processor time and plays backwards cheaply. If you use H.264 or HEVC, export at the size of your output. For backwards playback and scrubbing set a key frame at least every 12 pictures, for example `ffmpeg -i in.mp4 -c:v libx264 -g 12 out.mp4`.

## FFmpeg {#ffmpeg}

Video clips, the conversion of DXV videos, recording and cameras need the FFmpeg libraries. NyrexVJ does not contain them, and everything else works without them. If they are missing, the Clip window of a video says "Video clips need the FFmpeg libraries" and offers Set up FFmpeg, Open FFmpeg folder and Check again.

### Let NyrexVJ download it {#ffmpeg-download}

1. Open Settings, Video and go to FFmpeg.
2. Press Download and set up FFmpeg. A progress bar shows every step, and you can cancel it.
3. Play a video. You do not need to restart.

The section then shows Works for the FFmpeg libraries, the DXV decoder, the HAP encoder and the QuickTime (MOV) writer, with the version, the licence and the place each was loaded from.

Nothing is downloaded unless you press the button, not after an update and not when NyrexVJ finds a DXV video. An FFmpeg that is already installed is never touched. To remove the libraries, delete the `ffmpeg` folder in the data folder.

### What the download checks {#ffmpeg-checks}

| Check | What it means |
| --- | --- |
| Source | A ready-made LGPL build from the release of the [BtbN FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) project on GitHub, over HTTPS, at most 400 MB. No other address is accepted |
| Checksum | The SHA-256 has to match the published value. Otherwise nothing is installed |
| Unpacking | Only the five libraries and the licence file are taken out. Unsafe paths, links and encrypted entries are refused |
| Licence | The licence file has to be the LGPL text, and the build must not contain GPL or non-free parts |
| Place | The folder `ffmpeg` in the data folder. One that was there before is kept as `ffmpeg.previous` |

> Note: The checksum shows that the file is the one that the release lists. It does not prove that the publisher is honest, and the builds are not signed. If that matters to you, set it up by hand with a build that you checked yourself. The details are in docs/FFMPEG.md.

### Set it up by hand {#ffmpeg-by-hand}

1. Get a shared LGPL build of FFmpeg 8.1.
2. Press Set up by hand in Settings, Video, FFmpeg, then Open FFmpeg folder. Copy the libraries into that folder. Next to the program works too.
3. Press Check again.

On Windows these five files are needed. The numbers in the names have to match what NyrexVJ was built with, so the Clip window of a video always lists the exact names.

```
avutil-60.dll  swscale-9.dll  avcodec-62.dll  avformat-62.dll  swresample-6.dll
```

On Linux NyrexVJ looks in the folder that `NYREXVJ_FFMPEG_DIR` names, then in `ffmpeg` in the data folder, in `ffmpeg` next to the program, in the folder of the program and last in the library path of the system. The packages of your distribution work when their numbers match the list in the Clip window.

> Note: The ready-made download exists for FFmpeg 8.1, for Windows and Linux on x64 and ARM64. A NyrexVJ that was built against an older FFmpeg says that no build matches, then set it up by hand. The download was tried on Linux x64 only.

## Playback controls {#playback}

Every video cell has its own play head. The settings belong to the cell, so the same video can run forwards in one column and backwards in another, and they are saved in the preset. In the Clip window you find them in the section Playback:

| Control | What it does |
| --- | --- |
| Play and Pause | Starts and stops the video. Pause sets the clip speed to 0 and keeps the picture, Play sets it to 1 |
| Step back one frame and Step forward one frame | Moves one picture |
| The position slider | Shows time and frame number. Dragging jumps to exactly that picture, not to the nearest key frame |
| In point and Out point | Limit the part of the video that plays. Drag the values, or press Set here to take the current position |
| Loop mode | Loop, Ping-pong (forwards, then backwards), Once, hold last frame, Once, then disappear, or Random jumps |
| Jump every, Jump distance | Only with Random jumps: how often it jumps, from a quarter beat to 64 beats, and how far, as a share of the range from In to Out |
| Loop crossfade | Blends up to 10 seconds of the end into the start, so the loop does not jump. Only for videos that play forward |
| Clip speed and Reverse | From minus 4 to plus 4 times. Negative values play backwards, Reverse flips the sign |
| Clip length in beats | Off, or 0.25 to 128 beats. The range from In to Out then plays in exactly this many beats and follows the tempo |
| Duration | While Clip length in beats is Off: how long one run takes. Type a time and the clip speed is set to match |
| Reset playback | Back to the defaults for this cell. It shows only when something was changed |

- A clip starts again at its In point when you trigger it. The Speed of the layer, Tap and Pause still move it, and the clip speed is multiplied with the layer speed.
- With Clip length in beats the video stays on the beat when you change the BPM, tap or nudge.
- Only video clips have these controls. Images, shader clips and 3D scenes have no play head.

### Playing backwards {#playback-backwards}

- HAP and other formats with a full picture in every frame go backwards easily.
- H.264, HEVC, AV1 and VP9 store a full picture only at their key frames. The decoder has to jump there, decode forwards and show the pictures in the opposite order. With a key frame every 10 seconds a slower computer cannot keep up.
- If it cannot keep up, the nearest picture stays on screen and the show goes on. At the turning point of Ping-pong you may see a short stutter.
- For clips that you play backwards or scrub, use HAP or export with many key frames, see the tip under [Formats and codecs](#video/formats).

### The same video twice {#playback-twice}

A clip that plays in several layers at once shares one decoder. All of these layers therefore show the same spot, the one of the layer where it was started last. For two positions at once put two copies of the file with different names into the media folder.

## Clip sound {#clip-sound}

Video clips and audio files can play their sound through NyrexVJ. It is off at first and changes neither the picture nor the analysis of your music.

### Turn it on {#clip-sound-on}

1. Open Window, Clip sound and tick Play sound from clips.
2. Choose the Sound output. Default output follows the choice of your system. A device that you have just plugged in shows up after Refresh.
3. Play a video. You hear its sound as long as it plays on a visible layer.

An audio file in the media folder (WAV, MP3, FLAC, OGG, Opus, M4A or AAC) shows up in the Library as `Audio: name`. Put it into a cell like any other clip. It plays its sound and shows no picture. Without the FFmpeg libraries only WAV files play. Simulated output (no sound device) lets you try everything without a sound card.

### The sound follows the clip {#clip-sound-follow}

Position, speed, loop, In and Out point and pause of the clip decide where the sound is. A clip at double speed sounds an octave higher. A clip that plays backwards, is paused, has ended or sits on a hidden layer is silent.

If the sound comes too late, for example over Bluetooth speakers, raise Output delay to make up until sound and picture meet. Lower it if the sound comes too early.

### The mixer {#clip-sound-mixer}

The window has a strip for each of the 16 layers, the eight groups and the master.

| Control | What it does |
| --- | --- |
| Level | From silent at -60 dB to +12 dB. 0 dB leaves the sound as it is |
| Pan | Moves the sound to the left or the right. A double click puts it back in the middle |
| Mute, Solo | Solo on a layer silences the other layers, Solo on a group the layers outside it. The master has no Solo |
| Low, Mid, High | The equalizer, plus or minus 12 dB |
| Filter | Low-pass or High-pass with a Cutoff |
| Effects | Compressor, delay and reverb, each off at first. Order sets the order in which they run, Dry/Wet how much you hear, Bypass switches the whole chain off without a click |
| Heard on | Only on layers. Chooses the sound output that the layer plays on, see [More sound outputs](#video/sound-outputs) |
| Limiter | Only on the master. Holds the sum under its Ceiling, so a loud mix does not clip. It adds 2 ms of delay |
| Metronome | A click on every beat, higher on the first beat of a bar, with its own volume. It is not recorded |

Under Details you see for every layer how far the sound is off the picture, how many gaps there were and the load of the mixer. Reset statistics starts the counting again.

### The three effects {#clip-sound-effects}

| Effect | Its controls |
| --- | --- |
| Compressor | Makes loud parts quieter. Threshold is the level where it starts, Ratio how strongly it holds back. Attack time and Release time say how quickly it reacts and lets go. Knee makes the start softer, Makeup raises the level again. Reduction shows how much it takes away right now |
| Delay | Repeats the sound. Time is the distance between the echoes, up to 2 seconds, Feedback how many come back. Tone makes them duller. Ping-pong throws them from left to right |
| Reverb | Adds a room. Size sets how large it is, Damping how quickly the high tones fade, Pre-delay how long the room waits before it answers |

### MIDI, OSC and the timeline {#clip-sound-control}

Every level, mute and solo and every effect setting has a control id, for example `sound/layer/1/level` or `sound/master/fx/compressor/threshold`. Right click a slider or a switch to learn a MIDI control and to see the OSC address. The Show timeline and the Dashboard can move them too.

### Audio plugins {#clip-sound-plugins}

Each layer, each group and the master can run one CLAP or VST3 audio effect of another maker. This is experimental and off at first.

1. Turn on Load CLAP audio plugins on the Plugins page of the settings.
2. Put `.clap` files into the folder `clap` (Open CLAP folder) or `.vst3` files and bundles into the folder `vst3` (Open VST3 folder) of the data folder.
3. Press Rescan and choose the plugin under Audio plugin in a strip. Its first 24 controls show up as sliders below it.

Only 64 bit effects with stereo or mono sound work. Instruments are listed but cannot be chosen, and the own window of a plugin is not opened.

> Warning: A plugin runs inside NyrexVJ, so a faulty one can crash the program. Try it at home, not at the event.

### Good to know {#clip-sound-notes}

- To let the picture react to the sound of the clips, choose Sound of the clips under Drives the show, see [More inputs and a mix](#audio/multi-input).
- The window warns you when an audio input listens to the output that the clip sound plays on, because that can feed back.
- The mixer is saved in the project. Undo takes back changes of the effect settings, not of the mixer.
- When the device of a sound output is gone, for example a headset that was switched off, the output opens again by itself once it is back. This also counts for the extra outputs and the cue output.
- An offline render writes the sound with the levels and the effects of the show, but without audio plugins. A recording gets it when Recorder source is Sound of the clips, exactly as you hear it.

## More sound outputs and the cue output {#sound-outputs}

| You want to | Do this |
| --- | --- |
| Hear a layer in your headphones first | Window, Clip sound: choose a second device as Cue output. Then press the Cue button of the layer. The cue output plays it at full level |
| Send layers to different sound devices | Clip sound, More sound outputs: up to four more outputs, each with a device, a pair of channels, a level and Mute. Heard on chooses the output of a layer |
| Use other channels of a large sound card | Main output channels puts the main output on any pair of channels |
| Match the sound card | Clip sound, Sample rate: 48 kHz, or 44.1 kHz when your audio interface or DJ setup runs at that rate |
| Get rid of dropouts | Raise Sound buffer. Automatic fits most devices, a smaller value is quicker, a larger one safer |

Sample rate and Sound buffer apply when the output starts again, so switch Play sound from clips off and on after a change.

A layer on an output without a device plays on the main output. Audio plugins on a layer only run on the main output. The cue output runs on its own clock, so over a long time it can drift a little against the main output. Sound cards with many channels and Dante were not tried.

## Media manager {#media-manager}

The media manager (Window, Media manager) keeps the images, videos and audio files of your project in order. It never deletes and never moves a file. Copies go to a temporary file and are renamed when they are complete, an existing file is never overwritten, and every job has a Cancel button. The files are handled in the background, so the picture does not wait for a slow drive.

**A clip without a file.** A project remembers a clip by its name. If the file is not in the media folder when you load the project, the clip is kept. Its cells keep their settings and show File missing, and playing such a cell does nothing. As soon as a file with that name is in the media folder, the clip works again, also while the program runs. NyrexVJ looks every 10 seconds, and Check now looks at once.

A folder of numbered pictures counts as one clip here too: you can link it, collect it and put it into a show package.

**Missing** lists every clip without a file and says where it is used.

1. For one clip, pick it, press ... next to the field, choose the file and press Link.
2. For many, choose a folder the same way and press Search. NyrexVJ looks in the folder and its subfolders for files with the names of the missing clips and ticks the matches.
3. Press Link selected. The files are copied into the media folder. Nothing is overwritten, and the originals stay where they are.

**Duplicates.** Find duplicates compares files by size, then by their first and last part, then by a SHA-256 hash of the whole file. Choose the clip to keep in a group and press Use the marked clip everywhere: every cell in every deck that used one of the others uses the marked clip. Undo takes it back, and no file is deleted.

**Collect.** Type a folder and press Check. The list shows what will be copied, what is already there, what is missing or blocked, the size and the free space. Copy files copies the media of the project into that folder, for example for a USB stick. Models, scene packs and shaders are not part of it, use a [show package](#presets/show-packages) for them.

**Folders.** Up to 8 extra folders, for example on another drive, are searched for images, videos and audio files. Enter one and press Add folder. Their files appear as clips and are only read, never changed. If the same name is in the media folder, that file is used. If a drive is not connected when the program starts, press Search the folders again once it is.

Selecting many cells and clips is described in [Selecting and changing many cells](#clip-grid/cell-selection) and [Selecting several clips](#library/library-select). The details and limits are in docs/MEDIA_MANAGER.md.

## Smooth clip changes {#prewarm}

The next clip of each layer is prepared in the background, so a clip change shows no empty picture. While nothing is changing, NyrexVJ opens the next filled column of every layer and decodes its first picture. When you trigger the clip, that picture is already there.

It costs one more decoder and about 14.5 MB of video memory for each prepared 1080p clip, and there is at most one prepared clip per layer. It is on by default. Settings, Video, Video playback, Prepare the next clip of every layer turns it off. With a memory budget set, prepared videos are the first clips that NyrexVJ unloads when the estimate is over the budget, see [Graphics memory and warnings](#performance/perf-memory).

Before a deck switch NyrexVJ also opens the first videos of the next deck, see [Switching decks](#decks/deck-switch).

A video that is not on a layer for 6 seconds is released and loaded again when it is needed. A picture stays for two minutes as long as a deck uses it, otherwise it goes after 6 seconds too. When a deck holds more pictures than fit into the graphics memory, the playing and the next ones stay and the others load again when they are needed.

## Image clips and image sequences {#image-clips}

An image clip is a still picture. It takes effects, blend modes and the Scale slider like any other clip and has no play head. It is fitted into the layer with its own proportions, and the empty areas are transparent. In the Library, transparent areas of the thumbnail show as a chequerboard.

| Format | Good to know |
| --- | --- |
| PNG, TGA | Keep their transparency |
| JPEG, BMP | Play as they are |
| GIF | Animated ones play with their own timing, over and over. A very long one keeps as many pictures as fit into 192 MiB |
| TIFF | Uncompressed or packed with LZW, Deflate or PackBits, in grey, RGB, RGBA or with a palette, 1 to 16 bits. CMYK, YCbCr and floating point are refused |
| WebP, SVG and others | Not listed as clips. Convert them to PNG first |

A file can be at most 256 MiB and a picture at most 8192 pixels on a side. A picture with more than 4096 pixels on its longer side is scaled down to that while it loads, the file stays as it is. When one does not load, the Clip window and the tooltip in the Library say Load failed and the reason, for example "image dimensions exceed the limit" or "image could not be decoded". Try again loads the file once more.

### A folder of numbered pictures {#image-sequences}

A folder inside the media folder with numbered pictures, for example `shot_0001.png`, `shot_0002.png` and so on, becomes one video clip with the name of the folder. It plays with 30 pictures per second and has all controls of a video, so you can change its speed.

- The names have to be the same up to the number, with the same count of digits and the same ending. With several series in one folder the longest one plays.
- It needs the FFmpeg libraries, and every picture is read from the disk while it plays. For a long series or large pictures make a HAP video of the folder with the [Batch converter](#video/batch-converter). There you also set the frame rate.

> Tip: Never drop hundreds of single frames onto the window. Each would become a clip of its own, and the Library lists at most 512. Put them into a folder and copy the folder into the media folder.

## Videos with transparency {#video-alpha}

A video can carry an alpha channel, which says how see-through each pixel is. NyrexVJ keeps it: HAP Alpha, ProRes 4444 and other formats whose pictures have an alpha plane work. Every layer is composited with premultiplied alpha, so a clip with soft edges lies over the layers below without a halo. The Clip window says "Has transparency" for such a video.

- H.264 and HEVC files carry no alpha channel. For transparency use HAP Alpha, which is also the cheapest to play, or ProRes 4444.
- HAP Q has no transparency, and HAP Q with transparency is not supported, neither for playing nor for the conversion of DXV videos. A DXV video with alpha becomes HAP Alpha.
- A video with an alpha plane is always decoded by the processor, also with Prefer hardware. The pictures of a hardware decoder have no alpha plane. The video path report names this reason as `alpha-plane`, see [The video path report](#video/video-path).
- Whether the transparency reaches a recording depends on the recording format, see [Offline render](#recording/record-offline).

> Note: Transparency was tried with test clips (HAP Alpha, ProRes 4444 and an FFV1 clip with alpha) on software rendering, not on a real graphics card. Try each new file with its real background before the show.

## DXV videos {#dxv}

DXV videos from Resolume cost a lot of processor time, because only the processor can decode them. NyrexVJ makes HAP copies of them in the background and plays the copies. A HAP copy needs almost no processor time and much less video memory.

1. Open Settings, Video, Convert DXV videos to HAP.
2. Choose the Import mode. Ask is the start setting: a card shows the DXV videos in your library, and Convert or Not now decides.
3. Go on working. The original plays until the copy is ready, then the clip switches over without a gap.

> Warning: Convert before the show, not during it. Every video costs processor time once, and on a weak computer you can see that in the picture.

| Setting | What it does |
| --- | --- |
| Import mode | Off never converts, Ask waits for your answer, Automatic converts every DXV video it finds. Only `.mov` files are looked at |
| Convert library now | Looks at the whole library again, whatever the mode is |
| HAP format | Automatic picks HAP for videos without transparency, HAP Q for High Quality and HAP Alpha for videos with transparency. A choice of yours is only used when it keeps the picture as it is |
| Cache size limit | 4 GB at first. When it is full, the copies used longest ago are deleted first. A copy that plays is never deleted |
| Open cache folder, Clear cache | Shows the copies (`cache/hap` in the data folder) or deletes them all. The originals play again then |

### Good to know {#dxv-notes}

- Originals are only read and never changed. A moved or renamed file finds its copy again, a changed file does not.
- The copy keeps size, every frame with its time, the transparency and the colours. NyrexVJ checks it against the original before it uses it.
- When a conversion fails or a copy cannot be played, the original plays on.
- It needs an FFmpeg with a DXV decoder, a HAP encoder and the MOV writer. Settings, Video, FFmpeg shows whether yours has them, see [FFmpeg](#video/ffmpeg).
- Only one small DXV file without transparency was available for tests. If a video shows wrong colours or loses its transparency, convert it to HAP in your editing program.

## Batch converter: many videos to HAP {#batch-converter}

The batch converter turns many videos into HAP at once, all with the same settings. The originals are never changed.

1. Choose Window, Batch converter, or press Batch converter... in Settings, Video, Convert DXV videos to HAP.
2. Set where the copies go and how they look, see the table. New videos in the list take these settings.
3. Type or pick a Video file or folder and press Add to list. A folder adds all its videos. A folder with numbered pictures becomes one video.
4. Press Start. Stop ends it, Clear the list empties the list.

| Setting | What it does |
| --- | --- |
| Save to | Next to each video, In this folder or In a subfolder named after the preset |
| File name | {name} is the name of the video, {preset} the preset and {size} the size, for example {name}_{size}. The file ends in .mov |
| Size | Keep the size, 3840 x 2160, 1920 x 1080, 1280 x 720 or Own size |
| Stretch, Fit, Fill | Fit keeps the whole picture and adds transparent bars, Fill covers the size and cuts the edges |
| Format | Automatic, HAP, HAP Alpha or HAP Q |
| Start at, End at | Takes only a part of each video |
| Frame rate of picture sequences | How fast numbered pictures play |
| Save preset, Load a preset... | Keeps all of this under a name |

A right click on a video in the list converts it once more with another preset. The copies keep the sound when a MOV file can hold its format, otherwise the log says why a file is silent.

## Choosing the video decoder {#decoder}

A video can be decoded by the processor or by the graphics card. The start values suit most computers. You find them in Settings, Video, Video playback:

| Setting | What it does | Start |
| --- | --- | --- |
| Video decoder | Automatic lets the graphics card decode H.264, HEVC, AV1 and VP9 from 1280 x 720 up and keeps small videos and light codecs on the processor, where they cost less. Prefer hardware always tries the graphics card first. Force software never uses it, good for comparing or when a driver misbehaves | Automatic |
| Graphics card for decoding | Automatic tries every card, the one with the most memory first. If you choose one card, only this one is used, and the processor takes over what it cannot decode. It does not change which card draws the picture | Automatic |
| Convert video colours on the graphics card | Saves a lot of processor time. Turn it off only if a video shows wrong colours | On |
| Upload HAP videos compressed | HAP goes to the graphics card as it is, the cheapest way to play video. If the card cannot take compressed textures, the processor does the work | On |

Test hardware decoding plays a tiny test video of H.264, HEVC and AV1 on every interface of every graphics card. The table says Works, Not supported or Failed for each, and hovering over an entry shows why. Card and driver decide what works, so this table is the list for your computer.

### Videos that stay on the processor {#decoder-never}

- DXV, ProRes, DNxHD, DNxHR and CineForm, because no graphics card decodes them.
- Videos with transparency, because the pictures of a hardware decoder have none.
- Every video for which the hardware decoder fails. The Clip window then lists each interface and card that was tried, with the reason.

The test uses tiny 8 bit videos. So a 10 bit or a very large video can still fail where the table says Works. VP9 has no test video and is only tried when one plays.

### The order of the interfaces {#decoder-order}

| System | Order |
| --- | --- |
| Windows | Direct3D 11 (D3D11VA), DXVA2, NVIDIA CUDA, Intel QSV |
| Linux | NVIDIA CUDA (NVDEC), VA-API, Intel QSV, VDPAU |

With one chosen card only the interfaces that run on it are used: Direct3D 11 and VA-API on any card, CUDA and VDPAU on NVIDIA, QSV on Intel. DXVA2 cannot name a card and is skipped then.

> Warning: Hardware decoding was not measured on a real graphics card by the tests. When something fails, the processor takes over. Try your own files before a show, with Test hardware decoding and in the video monitor.

## The video path report {#video-path}

Every video says which path it takes to the screen and why. Look there when a video costs more than you expect or when you report a problem.

| Where | What you see |
| --- | --- |
| Clip window | Path and Why |
| Settings, Video, Videos, tooltip of a video | The same, with the times, the graphics cards and the copies |
| Copy video path report below that table | Puts everything on the clipboard, in English, for a bug report |

There are three paths:

| Path | What happens to a picture | Copies of one picture |
| --- | --- | --- |
| Processor decodes, the picture is uploaded from memory | The processor decodes. The colour planes go to the graphics card, which converts them. A video that the shaders do not know, or with the colour conversion turned off, is converted to RGBA by the processor | 2 |
| Graphics card decodes, the picture is copied to memory and uploaded again | The graphics card decodes, the picture is copied to memory as NV12 or P010, uploaded again and converted on the graphics card | 3 |
| Compressed HAP pictures are uploaded as they are | The compressed blocks go to the graphics card without being unpacked | 2, of compressed data |

The line Why gives the reason, for example:

- Force software is selected, the graphics card is not used for decoding.
- Automatic keeps pictures under 1280 x 720 or a light codec on the processor, because the copy back would cost more than the decoder saves.
- No graphics card decodes this codec, for example DXV or ProRes, or the video has an alpha channel.
- A HAP video goes through the processor because Upload HAP videos compressed is off, the graphics card cannot show compressed textures, or the file uses a variant that the direct path does not take.
- No hardware decoder worked on this computer, or it stopped during playback.

### The numbers in the tooltip {#video-path-numbers}

| Number | What it means |
| --- | --- |
| Latency along the path | The time the computer needs per picture for decoding, copying and uploading. It is not the time until the picture is on the screen |
| Decoding card and drawing card | Whether the same card does both, different cards, or cannot be told |
| Copies | How often the pictures were copied |
| Change of the video memory | What opening the video took. Only with NVIDIA and AMD drivers |
| Upload times | Median, 95th and 99th percentile and worst of the last 120 pictures |

### Keeping the picture on the graphics card {#video-on-card}

Normally a picture from a hardware decoder is copied through memory, about 3 MB for 1080p and 12 MB for 4K at 8 bit. On Windows, Settings, Video, Video playback has the option **Keep hardware pictures on the graphics card (experimental)**, off at first, that avoids this copy.

- It works for 8 bit videos that an NVIDIA card decodes, and only when the same card also draws.
- 10 bit videos, AMD and Intel cards, Linux, videos with transparency and videos with optical flow keep the normal way.
- If something goes wrong, the video goes back to the normal way by itself, and the tooltip says why.
- Changing the option opens the playing videos again, so do not do it during a show.

> Note: This option was built without a Windows computer or an NVIDIA card, and no figure of a hardware decoder was ever taken from a real graphics card. Before a show, play your videos once with it and once without it and compare the pictures.

## Video memory and the budget {#video-memory}

Every video needs memory on the graphics card, and a show with many layers can run out of it. The video monitor in Settings, Video, Videos shows an estimate for each one, for example:

| Video | Estimated video memory |
| --- | --- |
| H.264, 1080p | 13.8 MB |
| 4 videos H.264, 1080p | 55.4 MB |
| H.264, 4K | 31.6 MB |
| HAP, 1080p | 2.0 MB |
| HAP Alpha or HAP Q, 1080p | 4.0 MB |
| HAP, 4K | 7.9 MB |

The monitor splits it into Pictures, Colour planes, Compressed (HAP) and Upload buffers. What the driver adds on its own and the pictures inside a hardware decoder are not in it.

If memory is tight, these help, the strongest first:

1. Use HAP. Four HAP videos in 1080p need less than one H.264 video.
2. Set Memory budget (0 = off) in Settings, Performance. When the estimate is over it, clips that do not play are unloaded: prepared videos first, then images, then 3D scenes. A clip that plays is never unloaded. The budget does not see other programs. For VRChat or OBS on the same card use [Keep free for other programs](#performance/perf-free) next to it.
3. Turn off Prepare the next clip of every layer. It holds about 14.5 MB for each prepared 1080p clip.
4. Lower the Layer resolution, see [Render quality](#performance/perf-quality).
5. Turn off Convert video colours on the graphics card. This saves memory and costs processor time.

> Note: The figures come from a test computer with software rendering. On a real card the driver decides. Only NVIDIA and AMD drivers report their own numbers, and the page Performance shows them when they exist.

## Proxy copies for a slow laptop {#proxy-copies}

Small copies of your videos let you prepare a show on a weak laptop. The show computer plays the originals.

1. Open Settings, Video, Proxy copies.
2. Set the Width of the copies and press Make proxy copies of all videos.
3. Tick Play the proxy copies. Now the small copies play instead of the originals.
4. On the show computer take the tick away. Delete the proxy copies frees the disk space.

## When a file does not load or is damaged {#video-failures}

A bad file never stops the show. A clip that cannot play shows nothing, and the program says why. The Clip window shows "Load failed" with a text, and the tooltip of the Library entry shows the same. Try again loads the file once more. Technical details about 3D files and shaders stay in English in every language.

| What you see | What it means | What to do |
| --- | --- | --- |
| The cell shows File missing | The file of the clip is not in the media folder. The clip and the settings of its cells are kept, and playing the cell does nothing | Put a file with the same name back. NyrexVJ looks every 10 seconds. Or link a file in the media manager, see [Media manager](#video/media-manager) |
| "FFmpeg is not available" | The FFmpeg libraries are missing | Set up FFmpeg, see [FFmpeg](#video/ffmpeg) |
| "The video cannot be opened" | The file is empty, has lost its index or is not a file that FFmpeg can open | Copy or export the file again |
| "The video contains no pictures" | The file has no video stream that can be read, for example it has sound only | Use an audio clip, or export the video again |
| "No decoder for the video codec:" and a codec name | Your FFmpeg build cannot decode that codec | Export the video as HAP or H.264, or use an FFmpeg build that has the decoder |
| "The picture size is not usable" | The video is larger than 16384 pixels on a side | Export it at a smaller size |
| "the file is cut short or damaged, no picture could be read" | The file ends before its first picture, for example a copy that stopped half way or a download that did not finish. With hardware decoding, the processor decoder is asked first and says the same | Copy the file again completely |
| The video monitor says "the file is cut short or damaged, only part of it can be read" | The file gives some pictures and then ends too early. The clip plays what is there and loops over it | Copy the file again completely |

This is how NyrexVJ judges a file:

- A file that gives no picture at all stops the clip. The layer shows nothing, and the log names the file and the error.
- A file whose last picture comes much earlier than the length it declares counts as cut short.
- When a file cannot be read any more, for example because a drive went away, the notice is shown and NyrexVJ keeps looking. The clip goes on as soon as the file is back. Until then a video keeps its last picture, and changing the clip or closing the program does not hang.
- A file that does not fit into the memory shows an error on its clip, the program goes on.

If a video plays but stutters, look at the video monitor in Settings, Video, Videos. Dropped counts pictures that were skipped to keep up, and Late counts pictures that were not ready in time. The usual fixes are a HAP version of the file, a graphics card that decodes, see [Choosing the video decoder](#video/decoder), or a smaller video.

> Tip: Before a show, play every video once in full on the computer that runs the show. A file on a USB stick or a network drive can fail only when the drive is slow or disconnected. Copy the files to the computer, or use Collect in the media manager.

## Smoother motion with optical flow {#video-flow}

A video with 30 frames per second on a 60 Hz output shows every picture twice, and slow motion shows every picture for many frames. Optical flow measures how the picture moves between two frames and draws the pictures in between. It is experimental and off at first.

Open Settings, Video, Optical flow mode (experimental) and choose a mode:

| Mode | What it does |
| --- | --- |
| Interpolate frames | Makes a new picture for the time between two real ones. A clip with 30 frames per second moves smoothly at 60 Hz, and slow motion no longer stutters |
| Motion blur | Smears the picture along its motion. Shutter (%) sets how much, 0 is none, 100 the whole time between two frames, 50 the start value |
| Show motion vectors | Draws the measured motion as colour, only for checking |

| Setting | What it does |
| --- | --- |
| Quality | Fast, Balanced (at first) or Fine. Finer finds small and quick movement better and needs more processor time. If the computer cannot keep up, NyrexVJ goes down a level by itself and at last switches it off for that video |
| Graphics memory limit (MB) | For all videos together, 32 to 2048, 256 at first. A video that needs more is shown without optical flow |
| Do not take a fast fade or a change of exposure for a scene cut | Off at first. Keeps the motion through a fade, a flash or a step of exposure |

The list under the settings shows every playing video with its state, its level, the time and the memory it takes. The line Why says why a video is shown normally.

### What to expect {#video-flow-expect}

- A picture that falls exactly on a real frame stays unchanged. Only the pictures in between are new.
- A hard cut stays a cut. A quick fade to black can be read as a cut and then holds the picture.
- Where the motion cannot be measured well, for example at the edge of a moving object, the nearer real picture is shown, and a soft halo can appear.
- Videos that play backwards, HAP videos that are uploaded directly and gaps in the frame times are shown as before.

> Note: Optical flow was tested on generated clips with software rendering only. Try it with your own clips and your own graphics card before you use it in a show.

## Cutting out a person {#person-cutout}

NyrexVJ can find people in a live camera picture and cut them out of it. The picture must come from a camera, an NDI source or a network stream, not from a video file.

1. Switch it on in Settings, Video, Person detection (experimental).
2. Choose the method. Background difference (no model) learns the empty scene in the first moments and needs a camera that does not move. AI model (needs a one time download) works in front of a changing background, but it marks the most prominent objects, so a chair can be marked too.
3. Put the effect Person Cutout on the layer of the camera. The layers below show through everywhere except where the person is. Person Key puts a backdrop there instead.

> Warning: The mask follows the camera picture as it comes in. Leave the camera layer at its normal size and place. The mask can be up to a fifth of a second late, so a fast mover trails behind.

All settings, the download and the limits are in [Finding people in the camera picture](#live-sources/person-detection).

## Cameras, capture cards and streams {#capture-clips}

Cameras, capture cards, NDI, Spout and network streams are clips too, but not files. They have their own chapter: [Cameras and capture cards](#live-sources/cameras), [Network streams](#live-sources/network-streams), [NDI input](#live-sources/ndi-input) and [Spout input](#live-sources/spout-input).

# Colour: LUTs, HDR videos and the display {#color}

For most shows you never open this chapter. The normal picture of NyrexVJ is 8 bit sRGB, and that is right for VRChat, monitors and most projectors. Here you find the tools around it: a look from a LUT file, tone mapping for HDR videos, a display setting for each output, 10 bit and HDR signals, and a composition of the layers in linear light.

Related: [Outputs, mapping and OBS](#outputs), [Video and image clips](#video) and [The Master window](#master) for the normal colour grade.

## How NyrexVJ treats colour {#color-model}

Every picture inside NyrexVJ is stored in one way. It is 8 bit RGBA with the sRGB curve and the Rec. 709 colours (the same as sRGB), and white is 1.0. Layers, the composition and the main picture are made like this, and layers are blended in these stored values. A video is converted into this picture with its own colour matrix and range. The page docs/COLOR.md lists, path by path, what keeps which bit depth.

None of the tools below is needed, and with all of them off a show looks exactly as it did before. The table says what each tool is for and what it is set to at first.

| You want | Use | Where | At first |
| --- | --- | --- | --- |
| A look from a grading program | Colour stage with LUT (experimental) | Settings, Video, Colour | Off |
| Smoother gradients after a LUT | Dither the LUT output | Settings, Video, Colour, below LUT strength | Off |
| Flat, grey HDR videos to look normal | Tone map HDR videos to SDR | Settings, Video, Colour | On after a new installation, off for a settings file that was written before |
| The peak and the colours of an HDR video taken from its file | Take peak and primaries from the video file | Settings, Video, Colour, below Video peak (nits) | Off |
| Fades and Add that behave like light | Linear light composition (experimental) | Settings, Video, Colour | Off |
| A screen or projector that is set to Display P3, Rec. 2020 or gamma 2.4 | Display of this output | Settings, Output, in the colour of the output | Rec. 709 and sRGB, which changes nothing |

The colour stage, the HDR options and linear light are settings of the program. A preset or a show package does not carry them, so a show that you move to another computer looks as that computer's settings say. The display of an output belongs to the venue setup, see [Venue setups](#outputs/venues).

> Note: To make two projectors match each other, use the colour controls of the output and of the slice, see [Edge blending and colour](#outputs/blending). The tools in this chapter do not do that.

## A look from a .cube file {#color-lut}

A LUT is a table that turns every colour into another one. Grading programs use it to hand a look to other programs. NyrexVJ reads 3D tables in the `.cube` format that DaVinci Resolve, Adobe programs and many others export.

1. In Settings, Video, Colour tick Colour stage with LUT (experimental). The LUT controls appear below it.
2. Press Open LUT folder, copy your `.cube` file into the folder and press Refresh list.
3. Choose the file in LUT file. The first entry, No LUT, leaves the stage on without a look.
4. Set LUT strength from 0 to 1. 0 is the original picture, 1 the full look.

- **Where it works:** once on the finished main picture, after the deck transition and before the outputs, NDI, Spout and the recording. So everything that leaves the program has it. Transparency stays as it is. There is one LUT for the whole program.
- **A new version of the file:** when it has the same name, switch the stage off and on again, or choose another file and then the first one again.
- **What it costs:** Extra graphics memory shows it, one more picture plus the table. LUT loaded names the size of the table, for example 33 x 33 x 33. With the stage off nothing is held.
- **Dither the LUT output** adds a fixed fine pattern, so smooth gradients show less banding in 8 bit. The pattern does not move, so a recording has no noise. It is off at first.

> Tip: The table works on the picture as it stands, in 8 bit sRGB values. Use a table that was made for a normal sRGB or Rec. 709 picture.

### What a file may contain {#color-lut-file}

- Only 3D tables are read, with `LUT_3D_SIZE` from 2 to 65 points per side. Fewer points give a coarser result, 33 is usual.
- `DOMAIN_MIN`, `DOMAIN_MAX` and `LUT_3D_INPUT_RANGE` are read and `TITLE` is kept. Comment lines that start with `#` and a byte order mark are accepted.
- The first line of the table is red 0, green 0, blue 0, and red changes fastest, as in the files of Adobe and Resolve. Every value must be between -16 and 16.
- A file can be up to 64 MB, and the list shows at most 256 files. A name that contains `/`, `\`, `:` or `..`, is longer than 120 bytes or does not end in `.cube` is left out.

## When a LUT is refused {#color-lut-errors}

When a LUT cannot be used, the controls show a coloured line and the picture is not changed. The reason comes from the file reader. Reasons about the table itself stay in English in every language. When the reader knows the line, it stands in front, for example Error on line 12.

| You see | What it means | What to do |
| --- | --- | --- |
| The LUT could not be loaded: 1D LUTs are not supported, use a 3D LUT | The file is a 1D table | Export a 3D table as `.cube` from your grading program |
| The LUT could not be loaded: LUT_3D_SIZE must be between 2 and 65 | The table has fewer or more points per side than are allowed | Export it again with a size from 2 to 65, for example 33 |
| The LUT could not be loaded: the table has ... lines but LUT_3D_SIZE ... needs ... | Lines are missing or too many, the file may be cut off | Copy the file again or export it again |
| The LUT could not be loaded: a table value is outside the range of -16 to 16 | A number in the table is too large or too small | Export the table again |
| The LUT could not be loaded: the file is larger than allowed | The file is larger than 64 MB | Export it with fewer points per side |
| The LUT could not be loaded: unknown line: ... | The file has a line that the reader does not know | Open the file in a text editor and look at the line it names, or export again |
| Colour stage unavailable: the graphics card could not create the colour stage target | The graphics card has no room for the extra picture | Free graphics memory, for example by closing other programs that use the graphics card |

## The LUT effect {#lut-effect}

The effect LUT puts a `.cube` look on one layer, one clip or the master, instead of on a whole output. Add it like any other effect. Under its controls a list shows the `.cube` files of the LUT folder; pick one with Choose a .cube file. Amount blends between the picture without the look (0) and the full look (1).

- LUT folder opens the folder `luts` in the data folder. Put the `.cube` files from your grading program there, and they show up in the list right away.
- The file is read with the same rules and limits as a LUT of an output, see [When a LUT is refused](#color/color-lut-errors). A file that cannot be read leaves the picture as it is.
- The slot keeps only the name of the file. If you open the composition on a computer where the file is missing, the effect shows This .cube file is not in the LUT folder and lets the picture through unchanged. Copy the file into the LUT folder there.
- Several LUT effects can use the same file. It is loaded once.

## HDR videos {#color-hdr}

Some videos are made for HDR screens. On an ordinary screen they look flat and grey. NyrexVJ can turn them into a normal picture while the graphics card converts the colours of the video.

1. Open Settings, Video, Colour and tick Tone map HDR videos to SDR. After a new installation it is on. A settings file from before this option, or a damaged one, keeps it off.
2. Compare a file that you know with another player.
3. If white looks too dark or too bright, change Reference white and Video peak.

| Control | What it does | Range and start |
| --- | --- | --- |
| Reference white (nits) | How bright normal white is inside the video. Lower values make the picture brighter | 80 to 400, starts at 203 |
| Video peak (nits) | The brightest value the video was made for. There the picture reaches white | 400 to 4000, starts at 1000 |
| Take peak and primaries from the video file | Reads the brightest value (MaxCLL, else the mastering display) and the colour primaries from the file and uses them for this video instead of the slider. A peak below 400 nits counts as 400, values that make no sense are ignored | Off |
| Tone mapping | Soft shoulder leaves everything up to 80 percent of normal white alone and rounds off the brightest parts. Filmic has more contrast | Soft shoulder |

### Which videos it works on {#color-hdr-which}

It works on videos whose file says PQ (SMPTE ST 2084) or HLG (ARIB STD-B67), while Convert video colours on the graphics card is on, as it is at first. HAP videos and videos that the processor converts stay as they are, so convert such a file to SDR before the show. An ordinary video looks the same with the option on.

The video monitor in Settings, Video, Videos and the tooltip of a clip in the Library say what happens to a video:

| Text | Meaning |
| --- | --- |
| Shown without tone mapping, so colours look flat | The option is off |
| Tone mapped to SDR on the graphics card | It works. The peak in nits stands behind it, and whether it comes from the file or from the setting |
| Tone mapping is on, but the processor converts this video | It is shown without tone mapping |

If an HDR clip still looks flat, see [A video looks flat and grey](#troubleshooting/hdr-flat).

### What happens to every pixel {#color-hdr-pixel}

1. The video is converted from YCbCr to RGB with its own matrix and range, as every video is.
2. The curve is undone. PQ becomes nits. HLG is shaped with its system gamma, with the peak limited to 400 to 2000 nits.
3. The value is divided by the reference white, so normal white is 1.0.
4. The brightness goes through the chosen curve and the colour is scaled by the same factor, so hue and saturation stay.
5. The colours are converted to Rec. 709, from Rec. 2020, or from Display P3 or BT.709 when the file says so. A colour that does not fit is moved towards the grey of the same brightness and not cut off.

It is a sensible conversion, not a calibrated one.

## What the file says about its colours {#color-tags}

An HDR file can carry numbers about how it was mastered. NyrexVJ shows them in the video monitor and in the tooltip of a clip in the Library, for example HDR video (PQ, BT.2020, 900 nit), the brightest pixel (MaxCLL), the average picture (MaxFALL) and the brightness and colours of the mastering display. Showing them changes nothing in the picture. Only Take peak and primaries from the video file uses them.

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

With the defaults nothing is converted. With other values the picture of that output alone is converted, after the colour correction of the slice and the output and before the edge blending. The test pattern and the sync bars stay as they are. The NDI source of that output shows the converted picture.

Choose a setting only if the screen or projector really is set to it, for example a projector in a Display P3 mode. A wrong setting makes colours dull or too strong. Reset display returns to the defaults and is greyed out while the defaults are set. The setting is saved in the venue setup and only when it is not the default, see [Venue setups](#outputs/venues).

The picture of NyrexVJ itself stays 8 bit SDR. The conversion assumes that it is right on a Rec. 709 sRGB screen. NyrexVJ does not read the colour profile or the EDID of a screen, so you set it by hand.

### An HDR signal: PQ and HLG {#color-hdr-out}

PQ and HLG turn the window of that output into an HDR signal, and Colour gamut goes to Rec. 2020 with them. Normal white is placed at 203 nits.

NyrexVJ cannot tell the system or the screen that the signal is HDR. So use PQ or HLG only for a screen, an LED processor or a capture device that you set by hand to PQ or HLG on that input. On a normal desktop the picture looks pale.

### 10 bits per channel {#color-10bit}

Ask for 10 bits per channel opens the window of that output again with a 10 bit frame buffer, if the driver gives one. Window format and Signal of this window below it say what you really got. An HDR curve in 8 bits shows bands in soft gradients.

A real gain needs a deeper picture too: switch on 16 bit per channel composition in Settings, Video, Colour, see [Composition with 16 bit per channel](#show-tools/deep-compose). Spout, NDI and recordings stay 8 bit.

> Tip: Most monitors use sRGB. Many video projectors and TVs use gamma 2.4. Look at the picture on the real screen after you change a setting.

## Layers in linear light {#color-linear}

Normally the layers are blended in the stored sRGB values. That is how NyrexVJ has always looked, and it is why a fade to half opacity looks darker than half the light, and why two bright layers added together turn white so quickly. Linear light composition (experimental) blends the layers the way light adds up instead. Switch it on in Settings, Video, Colour.

- The layers are decoded to linear light, blended in two 16 bit float pictures, and turned back into the normal 8 bit picture in one last step. Normal, Add, Screen and Multiply, and the opacity of every layer, then follow the real light. A fade looks lighter than before, an Add looks softer and keeps colours that used to run into white.
- Values above white are kept until that last step. Values above white sets what happens to them there. Clip, the start value, cuts them off, which is what the normal picture does anyway. Soft shoulder and Filmic bring them back into range and keep the colour balance. White point (times white) sets how many times normal white the tone mapping brings down to white. It goes from 1.5 to 16, starts at 4 and appears only with Soft shoulder and Filmic.
- Everything after the composition is as before: the master effects, the colour grade, the transition, the colour stage, the outputs, NDI, Spout and the recording. The picture that leaves NyrexVJ is still 8 bit.
- The effects of a layer and the modes from Subtract upward are still computed on values between 0 and 1, and the layer pictures themselves are 8 bit. An HDR video is tone mapped or cut off before it reaches the composition.
- It needs two more pictures of graphics memory, 31.6 MiB at 1920 x 1080, and more graphics time. On the software renderer used for the tests four layers at 1920 x 1080 took 132 ms instead of 72 ms per picture. A real graphics card is expected to do much better, but this was not measured. Extra graphics memory shows the number, and when you switch the option off nothing is held and the picture is exactly as if it had never been on.

In an example from the tests, a layer with the colour 51 / 153 / 204 at 50 percent over black came out as 26 / 76 / 102 with the normal blending and as 35 / 111 / 149 in linear light. Added to itself, the same layer gave 102 / 255 / 255 normally and 73 / 209 / 255 in linear light with Clip.

NyrexVJ goes back to the normal way while the crossfader, the groups or the A and B buses are mixing, and while a route needs a picture from the middle of the layer stack. Two counters in the controls show how many pictures took which way. If the graphics card has no room for the two extra pictures, linear light switches itself off for the rest of the session.

Linear light is a setting of the program and not of the show. A preset, a show package or a venue setup does not carry it. A show that was built with the normal blending changes its look when you switch it on, so decide before you build a look, not during the show.

## What the graphics card reports {#color-depth}

Settings, Video, Colour ends with Main picture format. It is what the graphics card reports for the main picture, for example 8/8/8/8 bit. On the Output page of Settings every output shows the format of its window as Window format, followed by a verdict, and a line Driver offers with the extensions that the driver lists for pixel formats, float formats, sRGB frame buffers and colour spaces.

The verdict is unknown, 8 bit, 10 bit picture reported or float picture reported. It only tells what the window got when it was opened, not what the cable, the screen or the projector does with it.

## What colour management does not do {#color-limits}

- **Spout, NDI, the network output and recordings are 8 bit SDR.** A recording in a 10 bit format such as ProRes still holds an 8 bit picture. Recordings are tagged as Rec. 709.
- **No HDR metadata** is written anywhere. The numbers of a video file are read and shown, but not passed on.
- **The profile of a screen is not read.** You set the gamut and the curve of an output by hand.
- **One LUT for the whole program** in the colour stage. For a single layer, clip or group use the effect LUT. 1D tables and `.3dl` or `.look` files are not supported.
- **An SDR video with wide colours** (BT.2020 or Display P3) is not converted to Rec. 709, so its colours look less saturated, see [What the file says about its colours](#color/color-tags).

The HDR picture is a sensible conversion, not a calibrated one. The display setting assumes that the screen really is in the gamut and curve you choose, and the peak taken from a file is only as right as the tool that wrote it. An event that needs a true 10 bit or HDR chain cannot be done with this program, see docs/KNOWN_ISSUES.md.

## What was tested and what was not {#color-tested}

The colour calculations were compared with published reference values and with a second calculation on the processor. The largest difference was one level of 255 for the LUT. The command line option `--color-selftest` repeats these checks, see [Self tests](#cli/cli-selftests).

Not measured so far: HDR files from cameras and streaming services, Dolby Vision files, HDR displays, projectors with a wide gamut and capture cards. docs/HDR_DISPLAY_MEASUREMENT.md describes how to measure an HDR display.

> Warning: Look at the picture on the real screen or projector before the show. No calculation replaces that.

# Live sources: Spout, NDI and cameras {#live-sources}

A live source is a clip whose picture comes from outside: another program, a camera, a capture card or a stream from the network. You put it into a cell like any other clip. This chapter also covers the way out over the network and finding people in a camera picture.

| Source | Where the picture comes from | You need |
| --- | --- | --- |
| Spout Input 1 to 4 | A program on the same Windows computer | Nothing more |
| NDI Input 1 to 4 | A program or computer in the network | The free NDI runtime |
| Camera 1 to 4 | A webcam, a capture card, the desktop or a window | The FFmpeg libraries |
| Stream Input 1 to 4 | An RTSP, SRT, UDP, HLS or MPEG-TS stream | The FFmpeg libraries |

Related: [Remote DJs over a stream](#remote-djs), [Stream into a VRChat world](#stream-to-vrchat) and [Outputs, mapping and OBS](#outputs).

## Spout input {#spout-input}

Spout hands the picture of another program to NyrexVJ on the same computer, without a delay worth mentioning. It works with Unreal Engine, TouchDesigner, OBS with the Spout plugin and many games. Spout exists on Windows only, on a Mac the same clips receive Syphon.

1. Put the clip Spout Input 1 into a cell and select it.
2. Pick the sender in the Clip window under Spout sender. Automatic takes the first sender that is not NyrexVJ itself. The list refreshes by itself about once a second.
3. If the image arrives upside down, tick Flip the image vertically. It counts for all four Spout clips.

Under the list you read the state. Connected to with the name, the size and the frame rate means that pictures arrive. While there is no sender the clip shows a placeholder and connects by itself when one comes back.

> Note: The sender and NyrexVJ must use the same graphics card. On a laptop with two of them, set the same one for both programs in the Windows graphics settings. Try your sender before the show.

To send the picture of NyrexVJ to OBS, see [Sending the picture to OBS](#outputs/obs).

## NDI input {#ndi-input}

NDI sends pictures from one computer to another over the network. NyrexVJ reads the picture only, not the sound.

1. Install the free NDI Tools from ndi.video, because NyrexVJ does not ship the NDI runtime. The Clip window has a button for the download page.
2. Put the clip NDI Input 1 into a cell and select it. NyrexVJ starts looking for senders.
3. Choose Automatic or a name from the list. Sources on the network: shows how many it found.

A name that is saved but not on the network stays selected and is searched for again and again, so the picture comes back when the sender does. The choice is saved in the program settings and not in the preset, because names differ from computer to computer. A source with transparency keeps it.

If the Clip window says NDI runtime not found, it lists the files it looked for. The variable `NYREXVJ_NDI_LIB` can name the file if it lies somewhere else. The line NDI runtime: in Settings, Stream shows the version.

Take 16 bit pictures asks for finer colours when a sender has them. It applies when the inputs connect again.

### Moving an NDI camera {#ndi-ptz}

If the sender is a camera with a motor, Camera control (PTZ) appears under the state:

- Camera pan, Tilt and Zoom move the camera, Auto focus lets it focus by itself.
- Eight numbers keep positions. A right click on a number saves where the camera looks now, a click drives it there again.

> Note: NDI was checked with a stand-in library, not with every real sender or camera. Test yours before the show.

## Cameras and capture cards {#cameras}

Four clips, Camera 1 to 4, show a webcam, a capture card or your desktop. On Windows that is the whole desktop with all screens, or a single open window. They need the [FFmpeg libraries](#video/ffmpeg).

1. Plug the device in first.
2. Put the clip Camera 1 into a cell, select it and choose the device in the Clip window. Refresh looks again at once.
3. Set Resolution and Frame rate. 1280 x 720 at 30 fps is the start value, Auto leaves the choice to the device.

A camera only offers fixed modes and answers with the closest one. The Clip window shows the size that really arrives. Resolution and Frame rate count for all four camera clips. The choice of camera is saved in the program settings and not in the preset.

| If | Then |
| --- | --- |
| The picture shows fine stripes on movement | Switch on Deinterlace |
| The colours look pale or too hard | Change Color range or Color matrix |
| Two cameras on one USB port stutter | Choose a smaller size, or plug one into another port |

> Note: No real camera or capture card was available for the tests. Check yours with the clip before the show.

## Network streams: RTSP, SRT, UDP and HLS {#network-streams}

Four clips, Stream Input 1 to 4, show a video stream from the network, for example an IP camera, OBS on another computer or a DJ who sends a picture. The guide for the last case is [Remote DJs over a stream](#remote-djs).

1. Put the clip Stream Input 1 into a cell and select it.
2. Tick Allow network stream inputs in the Clip window. As long as the box is off, no connection is made and no port is opened.
3. Type the address into the Address field and press Enter.
4. Choose the Profile. On a weak network take Smooth.

| Address | What it does |
| --- | --- |
| `rtsp://192.168.1.20:8554/live` | Reads from an IP camera or a streaming server, with user name and password in the address if needed |
| `rtspt://topaz.chat/live/KEY` | Reads from the same kind of server in the form that VRChat uses. Paste the link for viewers as it is |
| A web link that ends in `.ts` | Reads an MPEG-TS stream over the web, with a short delay |
| A web link that ends in `.m3u8` | Reads an HLS stream. HLS is 5 to 30 seconds late by design |
| `srt://host:9000` | Connects to an SRT sender that waits |
| `srt://192.168.1.5:9000?mode=listener` | Opens a port and waits for an SRT sender |
| `udp://@192.168.1.5:5000` | Opens a port and waits for MPEG-TS packets |

Everything else, such as a file or a web page, is refused with a message. The link to a YouTube or Twitch page does not work either. For a DJ take the `rtspt://` or the `.ts` link of the service, not the `.m3u8` one.

| Profile | Lag allowed before a catch-up | SRT latency |
| --- | --- | --- |
| Low latency | 0.4 s | 120 ms |
| Balanced | 1 s | 250 ms |
| Smooth | 2 s | 800 ms |

When the stream falls too far behind, NyrexVJ jumps to the next key frame and counts a catch-up. When the sender stops, the last picture stays and the input reconnects by itself. Its longer side can have up to 8192 pixels, and it is shown as 8 bit video.

### The sound of a stream {#stream-sound}

Open the list Source in the Audio window and choose the input under Live source, for example Stream Input 1. Your visuals then follow the sound of the stream. A recording and the network output can use it as well, like the sound of every other audio input.

- The names of the DJs who use this input in the line-up stand in brackets behind it. The entry Current DJ always takes the live source of the DJ on air and changes with the line-up.
- The stream stays connected as long as its sound is chosen, even when no layer shows its picture.
- You do not hear the sound yourself. To listen along, open the link in a player such as VLC as well.
- The sound comes about a quarter of a second after the picture, because NyrexVJ keeps a small reserve for a restless connection. When the connection stutters often, the reserve grows, up to about one second.
- When the stream drops out, it is silent, and the sound comes back together with the stream.
- If you choose the sound of an `rtsp://` or `rtspt://` stream that already runs, the stream connects once more. The picture stands still for about a second, so do it before the show.
- Below the list you read why nothing is heard: The stream is not connected yet, or This stream has no sound, then the sender sends only a picture.
- A stream that has only sound works too, as soon as its sound is chosen.

NDI, OMT and cameras bring no sound here.

### Addresses that open a port {#stream-ports}

An address with `mode=listener` and a UDP address open a port on this computer. Anyone who can reach it can send a picture. So use them only in a network you trust and allow the port in the firewall on purpose. The Clip window shows the port in orange.

Put the address of one network card into the address, or 127.0.0.1 when the sender runs on this computer. An address without a host, such as `udp://@:5000`, would listen on every network card and is refused. The button Only this computer corrects it, the tick Listen on all network addresses allows it.

### Passwords {#stream-passwords}

A password in the address is hidden in the window and in the log. It is saved in the file `stream_secrets.json` in the data folder, as plain text. Do not pass that file on.

### When a stream does not come {#stream-trouble}

The Clip window says why. This is what the messages mean:

| Message | What to check |
| --- | --- |
| The server cannot be reached | Address, port, firewall and whether the server runs |
| Server returned 404 Not Found | Whether somebody sends already, and the name or key at the end of the address |
| No SRT sender answered in time | Address, port, firewall and network |
| The SRT connection failed at once | The name of the computer and the passphrase |
| The SRT connection was refused at once | The passphrase must be the same on both sides, or neither side uses one |
| Server returned 401 Unauthorized | User name and password of the RTSP camera or server |
| This address has no HLS or MPEG-TS video stream | The link leads to a web page. Take the link to the stream itself, it ends in `.ts` or `.m3u8` |

With NyrexVJ as the listener a wrong passphrase shows nothing at all, because the sender is refused quietly. `mode=rendezvous` is not supported.

> Note: The stream inputs were tested with generated senders on one computer, not with real cameras or hardware encoders. Test your stream before the show. The details are in docs/STREAMS.md of the project.

## Network output: RTMP, SRT and RTSP {#network-output}

NyrexVJ can send its picture and sound to a streaming service, to a server of your own or to another computer. It never starts by itself. For the way into a VRChat world with all steps, see [Stream into a VRChat world](#stream-to-vrchat/direct-way).

1. Open Settings, Stream and find Network output (RTMP, SRT, RTSP). The menu Output, Network output settings... leads to the same place.
2. Choose a Preset, or leave Own settings.
3. Type the address, and the stream key for an RTMP address.
4. Set the sound, the size, the bit rate and the codec.
5. Press Start network output. The same entry is in the menu Output.

| Address | What it does |
| --- | --- |
| `rtmp://server/live` with a stream key | Sends to a service such as VRCDN, TopazChat or Twitch. `rtmps://` is the encrypted form and checks the certificate of the server. RTMP takes H.264 only |
| `srt://receiver:9000` | Connects to a receiver that is already waiting |
| `srt://:9000?mode=listener` | Opens the port and waits until a receiver connects. Only in a network you trust |
| `rtsp://server:8554/live` | Sends to an RTSP server that is already running, for example MediaMTX. The address needs a path |

NyrexVJ is no server itself. If viewers should pull the picture, send it to a service or a server and let them open that one.

### Targets {#network-targets}

Every target has a check box, a name, an address and a key. Add a target makes room for up to four. All of them get the same video from one encoder. While the output runs the check box switches one target on or off. With the box off you can change its address too. Adding and removing only works while the output is stopped.

| A target says | What it means |
| --- | --- |
| Sending and a number | It works. The number is the real bit rate |
| Waiting for a receiver to connect... | Only with `mode=listener`: the port is open, and nobody has connected yet |
| Connection failed, trying again | The server does not answer. NyrexVJ tries again in growing steps, every 10 seconds at the latest, for as long as it takes |
| Refused | The server does not accept the key or the login, or it still holds your old stream. NyrexVJ goes on trying for 90 seconds, then this target stops, and if it was the only one, the output ends. A target that was already live since the program started is never given up. You can correct the address and the key while it says Refused, they are used at once. The message also stands in the menu bar until the stream runs again |

Dropped frames and Reconnects stand next to it. A slow or dead target skips pictures and goes on at the next key frame. The other targets and the show do not notice it.

### The stream key {#network-key}

The key is saved in `stream_secrets.json` in the data folder, apart from the settings. It never appears in a log, in a problem report or in a show file. Show next to the field makes it visible, so take care while you share your screen.

### Picture {#network-picture}

| Setting | What it does |
| --- | --- |
| Picture from | The composition, a side of the crossfader, or an output with its slices and mapping, see [Virtual screens](#outputs/virtual-screens). It can be changed while the output runs |
| Size, Frame rate | A picture with another shape gets black bars, it is never stretched |
| Codec | The formats that work on this computer. The entry of the graphics card costs the least |
| Bit rate | Constant with a number in kbit/s is what services want. By quality lets the bit rate follow the picture, good for a server of your own |
| Profile | Low latency for a cable in the same house, Balanced for most cases and for VRChat, Smooth for a weak or far connection |
| Key frame every | A viewer can only start at a key frame. Worlds in VRChat work best with one every second |
| H.264 profile | High. Main only for old players |
| Color range | Limited range is usual. Try Full range when black is grey in the world or the light strip is read wrong |

The last four are under Advanced. The settings are locked while the output runs.

### Sound {#network-sound}

Under Sound choose Off, Test tone, one of your inputs, the mix of all inputs or the sound of the clips. The stream carries it as AAC in stereo with 48 kHz and 128 to 320 kbit/s.

- While the output runs, two bars show the level left and right. After three seconds of silence it says No signal below them.
- Sound offset moves the sound against the picture, from -2000 to 2000 ms. A positive number plays it later. You can change it live.
- A stream that was started with Off has no sound track. To switch the sound on later, start with a source.

> Warning: Do not take the whole system sound when VRChat or the stream itself plays on this computer, or everybody hears an echo. Take [Only the sound of one program](#one-program-sound).

### If the connection breaks {#network-output-lost}

NyrexVJ keeps going and tries again by itself, at first after half a second and at most every 10 seconds. The show is not slowed down meanwhile. The status bar shows the state, how many targets are sending and the bit rate, for example Network: Sending 2/2, 4.1 Mbit/s.

### SDI with a DeckLink card {#sdi-output}

The section Video connections on the same page can send the picture through a DeckLink card. This needs an FFmpeg that was built with DeckLink support. The FFmpeg that NyrexVJ downloads does not have it, because its licence does not allow passing such a build on. With a matching FFmpeg the section shows Look for SDI devices, SDI mode (720p, 1080i, 1080p and 2160p), Picture from and Start SDI output. Picture from also takes an output with its mapping. No sound is sent over SDI.

> Note: The network output was tested with FFmpeg and small test servers on one computer, not with the real services, the SDI output only with a stand-in. Test your receiver before the show. The numbers are in docs/STREAM_OUTPUT.md of the project.

## Virtual sources inside NyrexVJ {#virtual-sources}

Not every live picture comes from outside. Two kinds of clips take their picture from inside the program or from your own code.

- Route clips play the picture of another layer, of several layers together or of the master. Find them in the Library under the filter Routing. The details are in [Video routing](#outputs/video-routing).
- Plugin Source 1 to Plugin Source 4 show the picture of a video source plugin: 1280 x 720, about 30 times a second. The details are in [What a plugin is](#plugins/plugin-what).

The Plugin Source clips use the same live path as the other sources, with the same states, the same placeholder and the same three seconds before a source is closed. A route clip opens no device. It only copies a picture on the graphics card.

## Finding people in the camera picture {#person-detection}

Person detection looks at the picture of a camera, an NDI source or a stream and finds where people are. It gives you a mask for an effect and numbers that can drive anything that reacts to music. It is experimental and off at first.

### Set it up {#person-setup}

1. Put the camera clip into a cell and make sure that its picture arrives.
2. Open Settings, Video, Person detection (experimental) and choose the method.
3. Choose the Picture source, for example Camera 1.
4. With Background difference let everybody leave the picture and press Learn background now.
5. Look at the small preview of the mask. White is a person, black is the background.

| Method | Good | Bad |
| --- | --- | --- |
| Background difference (no model) | Quick, nothing to download | Needs a camera that does not move. Everything that differs from the empty scene counts, also a chair or a shadow |
| AI model (needs a one time download) | Works in front of a changing background | Slower, about 5 pictures per second. Marks the most prominent object, not only people |

The file of the AI model (4.4 MB) is only loaded from github.com when you tick the box and press Download the model. Nothing from your computer is sent.

### Settings {#person-settings}

| Setting | What it does |
| --- | --- |
| Quality | Fast, Balanced or Fine. If the computer cannot keep up, NyrexVJ lowers it by itself instead of slowing the show down |
| Analysis rate (per second) | How often a picture is analysed, 2 to 30 |
| Sensitivity | Higher finds weaker differences, but also more noise and shadow |
| Softness | Blurs the edge of the mask |
| Stability | Holds the mask longer, so it flickers less |
| Remove ghosts and keep a person who stands still | Only with Background difference. Takes a place where somebody stood while learning into the background |

### Use the mask {#person-mask}

Put the effect Person Cutout on the layer of the camera to see only the person, or Person Key to put the person on a backdrop, see [Person Key and Person Cutout](#effects/person-effects). The mask follows the camera picture, so leave the size and place of the camera layer as they are.

### Use the numbers {#person-numbers}

Choose them as the source of a slot: Person present, Person X (from the left), Person Y (from the bottom), Person size, Person motion and Person count. Body left, Body right and Body top give the edges of the person. They show up in the lists only while person detection is on. X, Y and size keep their last value when nobody is visible, so use Person present as well.

### What to expect {#person-limits}

- A person who walks into an empty, steady scene is found within a second.
- Whoever stands in the picture while the background is learned becomes part of it. Learn again when the stage is empty, and after the camera or the light changed.
- A camera that sees moving projections or stage lights finds false people. Lock its exposure, aim it away from the projection and lower Sensitivity.
- Try it with your own camera and light before you rely on it. It was tested with computer-made pictures. The details are in docs/PERSON.md of the project.

## State and reconnecting {#live-state}

The Clip window shows the state of a live source:

| State | What it means |
| --- | --- |
| Searching | There is no matching source yet: the sender is not on the network, or the camera is not found |
| Connecting | The source was found and is being opened |
| Live | Pictures arrive |
| Signal lost | No picture arrived for 1.5 seconds |
| Reconnecting | The connection was closed and a new attempt is made |
| Idle | No layer shows this clip, so the source is closed |

While the state is Live, the window also shows the size, the frame rate, the Latency and the skipped pictures. Latency is the time inside NyrexVJ. The camera, the cable and the screen come on top. To measure the whole chain, film a stopwatch next to the screen with a phone.

A lost source is searched for again by itself, first after half a second and then with growing pauses up to 10 seconds. A source is opened when a layer shows its clip and closed three seconds after the last use, so it costs nothing while unused.

> Tip: A lost source leaves its last picture on the layer, so a pulled cable does not flash a placeholder on stage. If you want a warning, switch on Watch the output picture in [Settings, Performance](#settings/settings-performance). When nothing moves on the output, the menu bar says OUTPUT FROZEN after 5 seconds.

<!-- part: Output and streaming {#output} -->

# Stream into a VRChat world {#stream-to-vrchat}

This page brings the picture and the sound of NyrexVJ onto the video player of a VRChat world. There are two ways: straight from NyrexVJ, or through OBS. Related: [Several world screens in one picture](#world-screens), [VRSL light through the picture](#vrsl-light), [Outputs, mapping and OBS](#outputs).

## How the picture travels {#stream-how}

NyrexVJ, perhaps OBS, then a streaming server, then the video player of the world. VRChat never talks to your computer. Every guest loads the stream from the server, so the server has to carry as many viewers as there are guests in all instances.

| Part | Its job | Where you set it up |
| --- | --- | --- |
| NyrexVJ | Makes the picture and can send it with the sound | Settings, Output and Settings, Stream |
| OBS, only on the second way | Puts picture and sound together and sends them | OBS, Settings, Output and Stream |
| Streaming server | Hands the stream to everybody, for example VRCDN, TopazChat or a MediaMTX of your own | The page of the service |
| Video player in the world | Shows the link | In VRChat, on the panel of the player |

## Which way {#stream-which}

| You want | Take |
| --- | --- |
| As few programs and as little load as possible | [Straight from NyrexVJ](#stream-to-vrchat/direct-way) |
| The same picture on several services at once | [Straight from NyrexVJ](#stream-to-vrchat/direct-way), up to four targets |
| A webcam, a chat or other things over the picture | [With OBS](#stream-to-vrchat/obs-way) |
| A way that thousands of people use every day | [With OBS](#stream-to-vrchat/obs-way) |

> Tip: Set up both at home. If one way makes trouble in the evening, you start the other one with the same stream key.

## What you need {#stream-need}

- An account at a streaming service, its server address, its stream key and the link for viewers.
- The limits of the service: the highest bit rate and the picture size. Ask before the event.
- A world whose video player can play live streams. In VRChat that is the AVPro player, on many panels the switch is called Stream or Live.
- An upload that is at least one and a half times the bit rate, measured at the time of the event.
- The [FFmpeg libraries](#video/ffmpeg) for the direct way, or OBS on the same computer for the second one.

## Straight from NyrexVJ {#direct-way}

NyrexVJ sends picture and sound itself: over RTMP to services such as VRCDN, TopazChat and Twitch, over SRT or RTSP to a server of your own.

1. In Settings, Output set Resolution to 1920 x 1080 and Frame rate limit to 60.
2. Open Output, Network output settings.... That is the section Network output (RTMP, SRT, RTSP) in Settings, Stream.
3. Choose your service under Preset: VRCDN, TopazChat or Twitch. If yours is not in the list, take VRChat, a good start for any other server. The preset sets size, frame rate, bit rate, key frame and the quality of the sound. You can change every value afterwards.
4. Type the server of your service into Address, for example `rtmp://server/live`. For TopazChat and Twitch the preset fills it in when the field is empty. Below an RTMP address the field Stream key appears, your key goes in there. If you paste an address with the key at the end, NyrexVJ moves the key into this field by itself.
5. Leave Picture from on Composition, or choose an [output with mapping](#outputs/virtual-screens), for example when only this stream should carry the DMX strip.
6. Set Sound to your music, see below.
7. Press Start network output. After a moment each target says Sending with its real bit rate, and so does the status bar. Two bars appear at the sound, they have to move with the music.
8. In the world put the link for viewers into the video player and wait up to 15 seconds.

At the end press Stop network output in the same place. Size, frame rate, bit rate, codec and the values under Advanced are locked while the output runs: stop it, change the value and start it again. Picture from and the source of the sound can be changed in between.

### The values of the presets {#direct-values}

| Preset | Size | Bit rate | Key frame | Sound |
| --- | --- | --- | --- | --- |
| VRChat | 1920 x 1080 | 4000 kbit/s | Every second | 192 kbit/s |
| VRCDN | 1920 x 1080 | 3500 kbit/s | Every second | 192 kbit/s |
| TopazChat | 1280 x 720 | 2000 kbit/s, more is not allowed | Every second | 320 kbit/s |
| Twitch | 1920 x 1080 | 6000 kbit/s, more is not allowed | Every 2 seconds | 160 kbit/s |

All of them use 30 pictures a second and a constant bit rate. These are suggestions, only the limits of TopazChat and Twitch come from the services. For VRSL light in the picture 5000 kbit/s or more is better, if your service allows it.

### The sound, without an echo {#direct-sound}

Under Sound choose the input that carries the music, the mix of all inputs or the sound of the clips. Test tone sends a steady tone, good for the first try.

> Warning: Do not send the whole system sound while VRChat runs on the same computer. The stream would send its own sound back, and everybody hears an echo. Choose [Only the sound of one program](#one-program-sound) as your audio source, for example the browser or the DJ program, or the input of your interface.

Start with a source, not with Off: a stream that was started without sound has no sound track, and you cannot add it while it runs. The source itself and the Sound offset can be changed at any time.

### Several targets at once {#direct-targets}

Add a target adds a second server, up to four. Each has a check box, a name, an address and a key. All of them get the same video, so it is encoded only once. A slow or lost target does not disturb the others, and you can switch each one while the output runs. Adding and removing only works while it is stopped, so set up a spare target before and leave its box off.

> Note: The network output was tested with test servers, not with the real services and not in a real VRChat world. Try your whole way before the event.

## With OBS {#obs-way}

1. In NyrexVJ open Settings, Output and set Resolution to 1920 x 1080 and Frame rate limit to 60.
2. Tick Send to OBS via Spout in the menu Output. The page Settings, Stream shows Sending as and the sender name.
3. Install the obs-spout2-plugin in OBS once. The button OBS Spout plugin on the page Stream opens its page. Start OBS again after that.
4. In OBS add a source of the kind Spout2 Capture and pick the sender NyrexVJ.
5. Right click the source, Transform, Fit to screen. The picture must fill the canvas exactly.
6. Add the sound: a source Application Audio Capture for the DJ program, or the device on which the DJ signal comes in. Mute everything else in the mixer of OBS.
7. Open the settings of OBS and use the values of the table below.
8. Under Stream enter the server and the key of your service. Never show this page on a stream.
9. Press Start Streaming and look at the dropped frames at the bottom of OBS for a minute.
10. In the world put the link for viewers into the video player and wait up to 15 seconds.

> Tip: Switch sleep and the screen saver off in the energy settings of Windows. NyrexVJ keeps the PC awake for its own windows, streams and recordings, but with Spout alone it cannot see that OBS takes the picture.

| OBS setting | Value | Why |
| --- | --- | --- |
| Base and output resolution | 1920 x 1080 | NyrexVJ and VRSL work with this size, nothing is scaled |
| Frame rate | 30 | Most services and many headsets cannot do more. 60 needs twice the bits |
| Encoder | NVIDIA NVENC H.264, or the one of your card | It costs the show almost nothing |
| Rate control | CBR | A steady rate, the players in VRChat need it |
| Bit rate | What your service allows, often 2000 to 6000 kbit/s | More than allowed means that the stream is cut |
| Keyframe interval | 1 s | Guests who join see the picture sooner |
| B-frames | 0 to 2 | Fewer means less delay |
| Audio | 48 kHz, stereo, AAC with 160 to 320 kbit/s | The music is why people are there |

## What you should see {#stream-check}

- On the direct way the status bar shows the network output with Sending, and on the page Stream Dropped frames stays at zero.
- With OBS the status bar of NyrexVJ shows Spout. In OBS the picture moves, the sound meter moves and the number of dropped frames stays at zero.
- In the world the picture appears after a few seconds. The delay between you and the guests is normal: about one to three seconds with an `rtspt://` link, ten seconds and more with an `.m3u8` link.

If the visuals run ahead of the music in the world, because you hear the DJ directly, set the [Delay](#audio/audio-delay).

> Tip: Join the world with a second account or ask a friend to look. What you see on your own computer says nothing about what the guests get.

## If it does not work {#stream-trouble}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Start network output is grey | The address or the key is missing, or the codec is HEVC, which RTMP does not take | Rest the mouse on the button, then it says why |
| The start button is not there at all | FFmpeg is missing, or no encoder works | Set FFmpeg up in Settings, Video |
| A target says Refused | Wrong stream key, user name or password. Or the server still holds the old stream after a power cut or a crash, which can take a minute | Check the key and correct it, it is used at once. After a power cut just wait, NyrexVJ tries again by itself. After 90 seconds without success the target stops. Then press Try again, or Start network output if it was the only one |
| A target says that the connection failed | The server is offline, or a firewall blocks it | NyrexVJ tries again by itself, every 10 seconds at the latest. Check the address |
| The bar at the sound says No signal | The chosen input is silent | Look at the source in Settings, Audio, see [No sound arrives](#troubleshooting/no-sound) |
| Black is grey in the world, or the lamps of VRSL are wrong | The colour range does not fit | Stop the output, set Color range to Full range under Advanced and start it again |
| Spout2 Capture is black | No sender picked, or OBS runs on another graphics card | Pick the sender NyrexVJ. On a laptop set both programs to the same card in the Windows graphics settings |
| There is no Spout2 Capture in OBS | The plugin is missing | Install it and start OBS again |
| The world says that the link is not allowed | The address is not on the list of VRChat | Each guest has to switch on Allow Untrusted URLs in the settings of VRChat, or you use a service that is on the list |
| The player loads for ever | The player is set to normal videos, or the link is the one for sending | Switch it to AVPro or Stream, and use the link for viewers |
| The picture works, the sound is missing | The stream was started without sound, or the player is muted | Look at Sound in NyrexVJ or at the meters in OBS, then at the volume of the player |
| The picture breaks up or stands still | The upload is too weak, or the bit rate is above the limit | Lower the bit rate by a third |
| You hear the music twice | The whole system sound goes into the stream while VRChat runs on the same computer | Send one program only: in NyrexVJ with [Only the sound of one program](#one-program-sound), in OBS with Application Audio Capture |
| It stutters since the stream runs | The graphics card is full | See [When it stutters](#stutter) |

A longer list sorted by symptom is in [The stream does not appear in VRChat](#troubleshooting/no-vrchat-stream).

# Several world screens in one picture {#world-screens}

Many club worlds have more than one screen: a big one behind the DJ, two at the sides, a floor, a ring. All of them read from the same video stream, and each screen shows its own part of the picture. This page shows how you put the right picture into the right part. Related: [Stream into a VRChat world](#stream-to-vrchat), [Slices and picture area](#outputs/slices), [Clip transform](#clip-window/clip-transform).

## The idea {#screens-idea}

The builder of the world cuts the 1920 x 1080 picture into areas and tells each screen which area to show. The plan of these areas is called a template or a UV layout. You need this plan as a picture. Ask for it, there is no way to find it out from the outside.

There are two ways to fill the areas in NyrexVJ:

| Way | Good when | How |
| --- | --- | --- |
| Slices on an output | All screens show parts of the same look, and you want to play freely without thinking about the areas | You mix as always. The output cuts the finished picture up and puts the parts in place |
| Layers in place | Each screen has its own clips, for example a logo at the side and a floor pattern | One layer or one group for each screen, moved and scaled into its area |

## What you need {#screens-need}

- The template of the world as PNG, 1920 x 1080.
- The edge that the VRSL strip uses, if the world has VRSL light. No screen area may lie there.
- About half an hour before the event, and somebody in the world who tells you what arrives there.

## With slices on an output {#screens-slices}

1. Open Output, Outputs and mapping.... Stay on the tab Output 1, tick Virtual screen and set 1920 x 1080. No window is in the way then, and the size is right to the pixel.
2. In the section of the slices open Guide image and LED grid, choose the template with ... and press Use. The plan now lies half transparent on the canvas under Corners and warp. Only you see it, it is never sent.
3. Under Picture area tick Fill the whole window.
4. For the first screen drag the frame under Picture area to the part of your picture that it should show, or leave it on Whole picture. Then drag the four corners of the slice onto the area of the template. If you know the area in pixels, type it under Corners as numbers.
5. Press Add slice for the next screen and do the same. Up to 16 slices are possible. From the second one on you can give each a name, the first is always called Slice 1.
6. To show one layer only on a screen, choose that layer in Picture from in the section Slices.
7. Tick Test pattern. Every slice now shows its name and its size, so you see in the world which area belongs to which screen.
8. Send this output, see below.
9. Save the work: in the section Venue setups type the name of the world and press Save as.

**Straight from NyrexVJ.** In Settings, Stream choose Output 1 with mapping under Picture from and start the network output. The virtual screen opens by itself.

**With OBS.** Open Spout output on the same tab and tick Send this output with Spout. Press Open, the sender only runs while the output is open. In OBS pick this new sender in the Spout2 Capture source, it is called NyrexVJ Output 1, and not the one of the main picture.

> Note: Send to OBS via Spout in the menu Output sends the main picture without slices. The network output sends without slices too as long as Picture from says Composition.

## With layers in place {#screens-layers}

1. Load the template into the Library, put it on the top layer and set the layer to an opacity of about 0.4. It is your plan while you set things up.
2. Take one layer for each screen. Open the window Layer, section Transform.
3. Set Scale and Position X and Y until the layer lies on its area. With Link scale off you can stretch it.
4. Play a test clip on every layer, for example Test Card, and check the edges. You can also move the layer [with the mouse](#layers/transform-mouse).
5. Stop the template with X in the layer strip. Do not forget this before the show.
6. Save the look as a preset with the name of the world.

The transform belongs to the layer, so every clip you play on it lands in the same area.

## What you should see {#screens-check}

- With the test clip Test Card every screen in the world shows the whole card or the part you want, with straight edges.
- Nothing of a neighbour's picture shows at the edge of a screen.
- The VRSL strip, if there is one, is free.

## If it does not work {#screens-trouble}

| What you see | What to do |
| --- | --- |
| A thin line of the neighbour picture at the edge | Pull the slice one or two pixels smaller. The compression of the stream mixes the colours at the border |
| The picture on a side screen is mirrored | Some builders turn the area. Use Mirror horizontally on that slice |
| Everything sits a little beside the area | OBS scales the source. Use Fit to screen, and set base and output resolution to 1920 x 1080 |
| The light goes crazy when the picture is bright | A slice covers the VRSL strip, see [VRSL light through the picture](#vrsl-light) |
| The world shows the old picture without areas | OBS still reads the sender of the main picture, or Picture from in the network output says Composition |

# Projector or LED wall {#projector-led}

This page brings the picture onto a projector, onto two projectors side by side or onto an LED wall. The first section is enough for one screen. Related: [Outputs, mapping and OBS](#outputs), [Edge blending and colour](#outputs/blending), [LED pixel mapping](#stage/pixelmap).

## What you need {#proj-need}

- The cable in the PC before you start NyrexVJ. In the display settings of Windows the screen must be set to Extend, not to Duplicate.
- The real resolution of the projector or of the LED processor.
- Access to the projector: its own keystone and its picture enhancers should be off, they add delay.

## One screen or projector {#proj-one}

1. Open Output, Outputs and mapping.... The tab Output 1 is open.
2. Pick the projector in the list Display.
3. Press Open and then Fullscreen. The picture fills the screen.
4. Tick Test pattern. Set the focus and the position of the projector so that the outer line is visible on all sides.
5. If the projector stands at an angle, drag the four corners in the editor onto the corners of the wall. With Warp points you bend the picture on a round wall.
6. Untick Test pattern.
7. Under Venue setups type the name of the place and press Save as.

> Tip: `Ctrl+Shift+I` shows a large number on every open output for five seconds. So you see at once which screen is which.

## Two or more projectors for one wide picture {#proj-two}

1. Give each projector an output: switch on Output 2 with Use this output and pick its display.
2. Further down, under Several projectors, set Columns to 2, Rows to 1 and Overlap to about 15 percent, and press Arrange outputs. NyrexVJ sets the picture areas and the soft edges. It switches off the outputs that it does not need for this.
3. Open all outputs in fullscreen and switch on the test pattern on both.
4. Move the projectors or the corners until the lines of the overlap lie on each other.
5. Switch the test pattern off and play a bright, even picture. If the overlap is too light or too dark, change Curve and Gamma under Edge blending.
6. If the overlap is lighter in a black picture, raise Black level a little.
7. Save the venue setup.

Up to four outputs are possible. Use screens with the same refresh rate, otherwise a moving picture tears at the seam.

## LED wall with a processor {#proj-led}

An LED processor looks like a screen to the PC. The wall often shows only a part of it, starting at the top left corner.

1. Connect the processor, pick it under Display of an output and press Open and then Fullscreen.
2. Ask for the size of the wall in pixels, for example 1536 x 768. Give your show the same size: Master, Resolution, Own size.... Every pixel of your picture is then one lamp, and nothing is squeezed.
3. Tick Fill the whole window under Picture area. Then unfold Corners as numbers under Corners and warp and type X 0, Y 0, Width 1536 and Height 768. The slice now lies in the top left corner with exactly this size. Next to the numbers is the size of the window. It has to match the resolution of the processor.
4. If the wall has several parts, press Add slice for each one. Set its Picture area with the mouse, see [Exact work in the picture area](#outputs/slice-picture), and its place on the wall with Corners as numbers.
5. Tick Test pattern. Every part shows its name and its size in pixels. Compare that with the plan of the wall.
6. If the wall fills the whole output, unfold Guide image and LED grid and set at LED panels how many hang across and down. The editor then shows their borders.
7. Pull down Brightness limit under Colour of this output, for example to 70 %. A white picture at full power is hard on the eyes and on the power supply.
8. Save the venue setup.

LED strips and matrices without a processor, controlled over Art-Net, belong to [LED pixel mapping](#stage/pixelmap).

## What you should see {#proj-check}

- With the test pattern all lines are straight, and the circle is round.
- The status bar shows how many output windows are open.
- After a restart NyrexVJ finds the same display again, even when its number changed.

## If it does not work {#proj-trouble}

| What you see | What to do |
| --- | --- |
| The picture is on the wrong screen | Leave fullscreen with `Esc`, choose the right one in the list Display and press Fullscreen |
| Display missing | The cable or the projector is off. The window waits and goes back by itself when the display returns |
| The desktop shows instead of the picture | The window is not in fullscreen. Press `F11` in it |
| The circle is an egg | The resolution of the projector does not fit, or Fill the whole window is on for another format |
| The picture stutters only on the projector | Its refresh rate differs from the main screen. Set both to 60 Hz |
| The colours are pale | Choose the right setting under [The display of an output](#color/color-display) |

# Outputs, mapping and OBS {#outputs}

An output is a window with the finished picture for a projector, a LED wall or another program. This chapter covers the ways out of NyrexVJ: OBS, output windows, slices and mapping for projectors, NDI and OMT for the network, and what to do about delay. Related: [Projector or LED wall](#projector-led), [Stream into a VRChat world](#stream-to-vrchat), [Several world screens in one picture](#world-screens).

| You want | Go to |
| --- | --- |
| Stream into a VRChat world | [Stream into a VRChat world](#stream-to-vrchat) |
| Show the picture on a projector or a LED wall | [Projector or LED wall](#projector-led) |
| Feed several screens of a world from one picture | [Several world screens in one picture](#world-screens) |
| Everything about one part | The sections below |

## Sending the picture to OBS {#obs}

### On Windows with Spout {#obs-spout}

Spout hands the finished picture to OBS without a screen capture and almost without load.

1. In NyrexVJ tick Send to OBS via Spout in the menu Output or in Settings, Stream, and choose a Sender name there. The page says Sending as and the name.
2. In OBS install the obs-spout2-plugin once. The button OBS Spout plugin opens its page.
3. In OBS add a source called Spout2 Capture and pick the sender from the list.

### Other ways {#obs-other}

- **NDI.** Send via NDI in the Output menu sends the main picture over the network, to OBS with the NDI plugin, to Resolume, vMix or NDI Studio Monitor. It works on every system and also from one computer to another.
- **Syphon on a Mac.** The same switch Send to OBS via Spout sends with Syphon there. In OBS take the source Syphon Client.
- **Window capture.** Open the output window and capture it in OBS. This always works, but costs more.

Spout, NDI and OMT of the main picture start again at the next start if they were on when you closed NyrexVJ. They carry the composition, or the layer you choose under [Video routing](#outputs/video-routing), and not the mapping of an output window. Each output has its own Spout (Windows) and NDI for the mapped picture, see [NDI and Spout per output](#outputs/ndi-output).

## Video routing {#video-routing}

A route clip plays the picture of another layer, of several layers together or of the master in a layer of its own. So you can use one picture twice, for example large in the back and small with an effect in front.

1. Open the Library, filter Routing, and put one of these clips into a cell.
2. Play it like any other clip. Its effects, opacity, blend mode and colour grade apply to the routed picture.
3. Output, Video routing... shows every source with a small live preview and who uses it.

| Clip | What it shows |
| --- | --- |
| Route: Layer 1 to Layer 15 | The picture of this layer after its effects, before its opacity and blend mode |
| Route: Selected layer | The same of the layer that is selected right now |
| Route: Group 1-2 to Group 1-15 | The mix of the first layers, up to this number |
| Effect clip: Layers below | All layers below together. The effects of this layer then act on everything that lies under it |
| Feedback: Layer, Group, Layer group or Master | One picture late: a layer, the first layers, a layer group or the master. A layer can even use its own picture. The master is the picture after the master effects, before the master level and colour grade |

- A choice that would make a loop is blocked. The layer draws nothing and the window says Blocked, this would be a loop. Use a Feedback clip when you want a loop on purpose.
- When the source is not playing, the route clip is transparent.

### Send only a layer to OBS {#video-routing-send}

Under Pictures sent to other programs, Spout, NDI and Recording each have a choice: Master, one layer, the first layers together or a layer group. OMT sends the same as NDI. Anything but Master is sent without the master effects, level and colour grade. The output windows always show the master. The choices follow their layer when you insert, remove or move layers.

> Tip: To send only the background to OBS, choose Layer 1 for Spout and leave the output windows on the master.

## Output windows {#output-windows}

Settings, Output has a tab for each of up to four outputs. Output 1 is always in use, the others are switched on with Use this output.

1. Choose the display of the output.
2. Press Open. The window opens as a normal window with a title bar. Drag it wherever you want it.
3. Press `F11`. In the main window it switches all open outputs to fullscreen, each on the display chosen for it. In an output window it makes that window fullscreen on the screen where it is.
4. `Esc` or `F11` leaves fullscreen.

Open all, Close all, Fullscreen and Windowed above the tabs act on every output. Two outputs on the same display get a warning, because they would lie on top of each other. If the window should open together with the program, tick Open the output window on start in Settings, General. It then comes back the way it was, also in fullscreen.

![The Output page of the settings](settings-output.webp)

### More for each output {#output-window-more}

| Setting | What it does |
| --- | --- |
| Freeze | Holds the picture of this output while you change things |
| Brightness limit | Keeps every colour of this output below a value |
| Test pattern | Shows a grid instead of the picture, see [Test pattern](#outputs/test-pattern) |
| Frame rate in the output windows | In the Output menu. Shows the frame rate on the output, good for a test |
| Show the number of each output | In the Output menu or with `Ctrl+Shift+I`. Shows on every screen which output it is |
| Display info | Name, size and the picture sizes that the display offers |

`F8` opens the output windows. `F8` again, `Ctrl+Shift+D` and Close all close them, and NyrexVJ asks before it does. While an output window is open, the computer does not go to sleep and the screens stay on.

### When a display disappears {#output-display-lost}

An output remembers its display by name, size and number, so it finds it again when the order of your displays changes. If a projector loses power or a cable falls out, the output leaves fullscreen and waits in a window. The status bar shows Output display missing in orange. NyrexVJ never moves a fullscreen output to another display by itself. When the display is back, the window goes fullscreen on it again.

Two displays of the same model have the same name. If the wrong one is taken, both get the warning Same display as, and you choose the right one in the list.

## When the window is minimized or moved {#minimized}

The picture does not stop when you minimize the main window. The engine and every output keep running: the output windows, Spout, NDI, the recording, the network sync, MIDI and OSC. Only the interface is not drawn, which saves work.

Click an output window, and the keys for the most important things work there while the main window is minimized: Blackout with `B` or `Ctrl+Shift+B`, [Still picture](#master/still-picture) with `Ctrl+Shift+F`, [Emergency picture](#master/emergency-picture) with `Ctrl+Shift+E` and [Next DJ](#line-up/lineup-next) with `Ctrl+Page Down`. `F11` and `Esc` belong to the output as always. All other keys do nothing until the main window is back.

On Windows the outputs also keep running while you drag the window, change its size or keep a menu open. After such a moment the log holds a line with the longest gap. If an output ever stops while you move the window, tell the maintainers and attach that line.

## Test pattern {#test-pattern}

Test pattern in the tab of an output shows a grid with diagonals, a circle, a cross and a gradient instead of the picture. It is drawn with the slices, corners, warp, masks and blending of the output, but without the colour of the output. Every slice carries its name and its size in pixels. Use it to line up projectors before the doors open. The option `--output-pattern` starts NyrexVJ with it on, see [The command line](#cli). Sync bars is a second pattern, see [Frame lock and delay](#outputs/frame-lock).

## When the graphics driver resets {#driver-reset}

Settings, Performance, Graphics driver has the option Detect graphics driver resets. It is off at first and applies at the next start. With it on, NyrexVJ saves the session and starts itself again after a reset of the graphics driver. See [Performance](#performance/perf-memory).

> Warning: There is no limit on restarts in a row. If a driver reports a reset right after every start, switch the option off again. Try it at home before you rely on it.

## Slices and picture area {#slices}

A slice shows a part of the picture in a part of the output. You need slices when one output feeds several surfaces, or when several projectors share one picture. An output holds up to 16.

1. Open the tab of the output in Settings, Output, Output windows and press Add slice. Duplicate and Remove are next to it.
2. Open Picture area. You see the picture that the slice takes in its real shape, with one frame for every slice. Drag the frame to the part that you want to show, and drag the orange squares to change its size.
3. Open Corners and warp. The canvas there is the output, and a new slice fills all of it. Drag its four orange squares to the right place. The canvas shows the other slices in blue.
4. Give it a name. Show this slice switches it on and off.

- **Fill the whole window** stretches the picture over the window. With it off the picture keeps its proportions and gets black bars. The tick is at the first slice and counts for all of them.
- **Mirror horizontally** and vertically flip it for rear projection.
- Later slices are drawn on top of earlier ones. Where a slice has a mask, the slice below shows through.
- The first slice decides the frame of the window. Removing it makes the second one the first.
- **Reset everything for this output** removes all extra slices, the mask and the colour.

### Exact work in the picture area {#slice-picture}

| You want to | Do this |
| --- | --- |
| Pick several slices | `Ctrl+click`, or draw a box around them. `Ctrl+A` picks all |
| Keep the proportions | Hold `Shift` while you drag a corner |
| Line up at the edge of another slice | Snap is on: edges stop at other slices and at the picture. Hold `Alt` to place freely |
| Move by single pixels | The arrow keys, ten pixels with `Shift` |
| Type exact values | X, Y, Width and Height below the view are pixels. The sliders under them are percent |
| Copy slices | Copy and Paste, or `Ctrl+C` and `Ctrl+V`, also into another output. Where the same area is already in use, the copies lie a little further to the right and down |
| Line several up | Align... puts edges or middles into one line. Same gaps spreads them out evenly |
| Remove the picked slices | `Delete`. One slice always stays |
| Look closer | The mouse wheel zooms, the middle mouse button moves the view, Show all goes back |

While a slice is an upright rectangle, Corners as numbers under Corners and warp has X, Y, Width and Height too, in pixels of the output. That is the quickest way for LED walls whose processor wants exact numbers. Open the output in fullscreen first, because the numbers count for the size of its window. Tick Fill the whole window as well. Without the tick the slices slide away as soon as you change the picture area of the first one.

> Tip: Switch on Test pattern. Every slice then shows its name and its size in pixels, so you see on the wall which panel belongs to which slice.

A controller, a key or OSC can switch a slice on and off with `output/1/slice/2`.

## More tools in the output editor {#output-editor}

| Tool | What it does |
| --- | --- |
| Undo, Redo | At the top of the output settings, or `Ctrl+Z` and `Ctrl+Y` while the window is in front. The editor has its own list of 64 steps |
| Repeat (`Ctrl+D`) | Copies the slice next to itself, moved by its own width in the picture and on the output. Good for a row of equal screens |
| Move to output... | Moves the slice with its mapping to another output |
| Center, Mirror left/right, Mirror up/down | Place the slice on the output |
| Match input | Gives the slice on the output the same place and size as its picture area |
| Turn left, Turn right | Turn the picture of the slice by 90 degrees, for a screen on its side |
| Arrows | Change the drawing order |
| Slice groups | New group with the selected slice makes a group. On and Off switch all its slices, Same colour gives them the colour of the selected slice |
| Picture from | Lets a slice show one layer, one group, the Preview or the picture of another output instead of the composition |
| Whole picture, Left half, Right half, Top half, Bottom half | Set the picture area in one click |
| Rotation | Turns the picture area around its middle, for screens that hang at an angle |
| Slice grid | Columns, Rows and Make slice grid replace all slices with a grid of equal ones |
| Guide image and LED grid | A photo or plan of the stage on the canvas: choose it with ... and press Use. Guide opacity makes it paler. LED panels adds the borders of the panels, for example 8 across and 4 down. Both show only in the editor |
| Snap to grid, Snap to other slices | Points snap to a grid of 1 to 10 percent, or to other slices. Hold Shift to place a point freely |

Every number field takes calculations like `1920/3`.

## Polygon slices and virtual screens {#polygon-slices}

**Polygon slice** is a slice with up to 32 points. First put the slice into place with its corners, then press Triangle, Pentagon, Hexagon, Star or Circle, the shape fills exactly this area. In the list below every point has its place in the picture and its place in the output, as numbers from 0 to 1, counted from the top left. Drag a number, or double click it and type. Add a point makes a new one, the x at the start of a line removes one.

Drag the whole shape to its place in the picture under Picture area. Output like input then puts all points at the same place in the output, and Back to a rectangle makes a normal slice again. Warp and edge blending do not work on polygon slices, Soft edge does.

### Virtual screens {#virtual-screens}

A virtual screen is an output without a window and with a size of its own, from 16 to 8192 pixels. All four outputs can be one. It is made for pictures that go somewhere else than to a display:

- **A stream or a recording with mapping, without a window in the way.** Tick Virtual screen in the tab of output 1, set the size to 1920 x 1080 and choose Output 1 with mapping under Picture from of the [network output](#live-sources/network-output), of the SDI output, of the webcam or of the recording. That is handy when VRChat runs on the same computer.
- **A picture for one receiver only.** With [Draw into](#stage/strip) the DMX strip lands on this output alone.
- **A picture that you use several times.** The slices of other outputs take it with Picture from, Output 1. It can arrive one frame later.

A virtual screen opens by itself as soon as something uses its picture. When you choose an output that needs a window and that window is closed, the composition is sent instead, and the page says so. To see a virtual screen yourself, open a [monitor](#show-tools/monitors) and choose the output in its list.

## Slice layouts {#slice-layouts}

A slice layout is a saved set of picture areas that you can use again on any output, for example left, middle and right.

1. Open Settings, Output and unfold Slice layouts in the tab of the output.
2. Pick a layout. Built in are Whole picture, Left and right, Top and bottom, Three columns, Three rows, Four quarters and Middle and two sides.
3. Press Use the picture areas. It sets the picture area, the name and the visibility of the slices and adds slices when the layout needs more. Use and remove other slices also removes the rest.

Corners, warp, masks, colour and edge blending of the slices stay as they are. Save the slices as a layout keeps your own arrangement under a name.

## Corners, warp and masks {#warp-masks}

### Fit the picture to a wall {#warp-corners}

The canvas shows the output as the projector draws it. Switch on the [test pattern](#outputs/test-pattern) while you do this.

1. Drag the squares at the four corners until the picture lies straight on the wall.
2. For a curved surface drag the round points. Warp points sets the grid from 2 x 2 up to 17 x 17. Bend in small steps, because a point that moves too far folds the picture over itself.
3. For a round curve tick Bezier handles, click a point or a corner and drag its blue handles to bend the lines through it.

Reset corners and Reset warp go back to the plain rectangle.

### Cut out a shape {#mask-shape}

A mask cuts a slice to a shape, for example around a pillar or a stage set. It lives in the space of the output, so it stays where it is when the picture changes.

| Kind | How it works |
| --- | --- |
| Polygon | Switch on Use mask and choose Mask above the canvas. Rectangle, Ellipse, Triangle and Hexagon are good starts. Drag the green points, double click to add one, right click to remove one. Draw a box to move several together. Up to 32 points |
| Curved edges | Smooth edges turns the corners into curves with two blue handles each. Hold Alt to move one handle on its own. Straight edges goes back |
| Freehand | Press, draw around the surface and let go. The stroke becomes a normal mask that you can edit |
| Picture | Choose the Image file with ... and press Use image. PNG, JPG, BMP, TGA and SVG work, up to 8192 pixels and 16 MB. White or opaque parts show the slice |

- **Soft edge** blurs the border by up to 25 percent of the picture height, **Invert** hides the inside instead of the outside.
- **Add mask** adds another mask to the slice. The mask you edit is always number 1, and **Next** swaps it with the next one. All masks cut the slice together, so an inverted mask makes a hole. **Remove this mask** takes one away.
- NyrexVJ copies a mask picture into its own folder. If it is missing later, the slice stays hidden and the page says why. Reload image tries again.

## Edge blending and colour {#blending}

### Two projectors, one picture {#blending-edges}

Where two projectors overlap, both are bright. Edge blending fades each of them out there, so the overlap looks like the rest.

1. Let the two pictures overlap, about 10 to 20 percent. [Arrange outputs](#outputs/arrange) sets this up for you.
2. Set the same width on both neighbours, on the edge they share: Left, Right, Top or Bottom.
3. Look at a grey picture. If the overlap is brighter or darker than the rest, change Curve and Gamma. 2.2 suits most projectors. Luminance and Gamma R/G/B are for the fine work.
4. Raise Black level when a black picture looks lighter in the overlap than beside it.

Soft edge fades the picture towards the outline of a slice of any shape, also of polygons and circles.

### Match the colours {#blending-colour}

Every slice has its own colour correction and so has the whole output. Use it to match projectors of different age.

| Control | Range |
| --- | --- |
| Red, Green and Blue gain | 0 to 150 % |
| Saturation | 0 to 200 % |
| Contrast | 25 to 200 % |
| Gamma | 0.4 to 2.5 |
| Black lift | 0 to 30 % |

Colour of this slice is applied first, then Colour of this output, so the two add up. The test pattern shows neither. Reset colour goes back. Display of this output tells NyrexVJ what the projector expects, see [The display of an output](#color/color-display).

## Several projectors at once {#arrange}

Arrange outputs sets up a grid of overlapping projectors in one click.

1. Enter the number of Columns and Rows, for example 2 x 1, 3 x 1 or 2 x 2. Up to four outputs are possible.
2. Enter the Overlap in percent of the whole picture.
3. Press Arrange outputs. NyrexVJ turns the outputs on and sets their picture areas and edge blending.
4. Line up the corners, then the colours.

The corners, warp, brightness, masks, black level and colours you made before are kept.

## 3D mapping onto surfaces {#spatial}

Corners and warp fit a picture onto one flat screen. 3D mapping is for a room with real things in it, such as a wall, a pillar or a box: you tell NyrexVJ where the projector stands and where the surfaces are, and the picture is drawn onto them with the right perspective. It is off until you switch it on, it works per slice, and the other slices and outputs stay flat, so one venue can mix both.

Open Settings, Output, pick the output and find the block 3D mapping. Tick Use 3D mapping for this slice. NyrexVJ starts with a projector and one wall in front of it. While it is on, the corners and the warp of that slice are not used; the mask, the edge blending and the colour still are.

### Describing the room {#spatial-room}

Every position is in metres: X to the right, Y up, Z towards the audience. With all angles at zero a projector looks along minus Z, away from the audience. Positive yaw turns it to the left, positive pitch looks up, positive roll lifts its right side. The block prints this above the controls.

Enter the projector first:

| Value | What it means |
| --- | --- |
| Position, Angles | Where the projector stands and where it points. Aim at the surfaces turns it towards the middle of the surfaces |
| Field of view, Throw ratio | How wide the lens opens. Both are the same setting, the throw ratio is in the data sheet |
| Aspect | Has to match the output |
| Lens shift | For projectors that throw upwards |
| Near and far | Between these two distances the surfaces are drawn |

Then add the surfaces, the real things that the projector lights. Add wall and Add box give you a start, and up to 16 surfaces fit.

- A surface has four corners in metres. Seen from the front the order is top left, top right, bottom right, bottom left.
- The front has to face the projector. The back is drawn only with Both sides.
- Picture rectangle is the part of the picture on this surface, from 0 to 1. Show all of the picture resets it.
- Subdivisions make the surface finer. A flat one needs very few.

Two choices below the tick box decide what the surfaces show:

| Choice | What you get |
| --- | --- |
| Picture on the surfaces | Each surface shows its own rectangle of the picture |
| Picture seen by a viewer | A virtual camera stands in the room, the Viewer. Each surface shows what that viewer would see there. Use it for forced perspective, where a picture looks right from one spot only |

### Calibrating by hand {#spatial-calibrate}

Calibration finds where the projector really stands from points you know. It needs a tape measure and some patience.

1. Pick points you can find again in the room, such as corners and marks on the surfaces, and measure them in the same coordinates as the surfaces. Four points are the least, and they must not lie on one line. Spread them over the surfaces and use more for a better result.
2. Add them under Calibration with Add point, or Add the corners of the selected surface. Enter the position in Place in space.
3. Tick Show the points on the output and switch on the test pattern. Each point shows a green cross where the light has to land and an orange X where the current projector pose puts it.
4. For each point move the green cross, with the mouse or with the arrow buttons (one pixel at 1920 wide, ten with Shift), until the light lands on the real mark. Put the cross where the pose puts the point shows you what the pose says now.
5. Press Solve the projector pose. The result shows the average and the worst error in pixels at 1920 wide, and the list shows the error of every point. A point with a large error is usually a wrong measurement or a cross on the wrong mark.
6. If the numbers look good, press Apply to the projector. Undo puts the old pose back. A result that does not fit is reported and changes nothing.

Leave Solve the field of view too off when you know the lens; with it on you need six points and the pose is less steady.

> Tip: Look at the line under the title of the block. It counts the triangles that are drawn, that face away, that are behind the projector, that are cut at the near plane and that fall outside the picture, which tells you quickly why a surface stays dark.

### What to know {#spatial-limits}

- A pillar in front of a wall hides it, as in the real room.
- With several projectors give each output its own projector, calibrate each one, and set the edge blending on both as usual. The blend does not know which surface the light hits.
- The markers are drawn on the output window, not in NDI.
- Output, Stage simulator... shows what your surfaces and projectors cover without being in the room, see [Stage simulator](#stage/stagesim).
- Not built: calibration with a camera, lens distortion, surfaces that are not flat rectangles and a projector that moves during the show.

> Warning: 3D mapping was tested against a computer model of the projector and the room, not with a real projector. Calibrate with real points before the show and check the result with a tape measure.

## Dome: a fulldome picture on a half sphere {#dome}

For a planetarium or a tent with a dome. The picture has to be a domemaster, a round fisheye picture with the zenith in the middle.

1. Open the block 3D mapping of the output, go to Dome and tick Fulldome.
2. Enter the Centre and the Radius of the dome in metres.
3. Give every projector its place, as in [Describing the room](#outputs/spatial-room). Point the projector at the zenith is a good start.
4. Each output now shows its part of the dome.

| Setting | What it does |
| --- | --- |
| Tilt | Tilts the dome towards the audience |
| Spin | Turns the picture around the zenith, so its front faces the audience |
| Coverage | 180 for a half sphere, more for a fisheye that reaches below the horizon |

## Venue setups {#venues}

A venue setup saves all outputs of a room in a small file: displays, slices, corners, warp, masks, blending, colour and the NDI settings. You build the mapping once in a club and load it in one click the next time.

1. Set up your outputs and slices.
2. Under Venue setups type a Name and press Save as. Overwrite replaces a setup that exists.
3. Next time pick the setup in the list and press Load, then open the outputs. `--venue NAME` loads one at the start.

Duplicate, Delete and Open folder manage the list. Export writes a setup to a file, Import reads one, and you can also drop a setup file onto the window.

> Tip: After loading a setup from another computer, look at the display list first. A setup only knows the number of a display, so it can point to one that is not there. Its mask pictures must be in the mask folder of this computer too, a [show package](#presets/show-packages) takes them along.

## NDI and Spout per output {#ndi-output}

Each output can send its own picture to another program, exactly as the window shows it, with slices, masks, warp and colour.

1. Open the output window. The sender only runs while it is open. With [Virtual screen](#outputs/virtual-screens) ticked the output sends without a window, press Open then too.
2. In the tab of the output tick Send this output with Spout (Windows, same computer) or Send this output as NDI (network), and type a name.
3. Pick the name in the other program.

For NDI install the free NDI Tools first, because NyrexVJ does not ship the NDI library. The tab shows Receivers connected or that it waits for a receiver. An NDI source that nobody watches costs nothing. The window may be at most 4096 pixels wide and high for NDI, and the picture arrives one frame late.

- **Memory.** The tab shows Output memory as used of 384 MiB. When a setup needs more, for example four 4K outputs with NDI and a long delay, the NDI of the last one is refused, and the outputs themselves keep running.
- **Send in 16 bit** sends finer steps. The detail is as deep as the output window, see [10 bits per channel](#color/color-10bit).
- **Send with transparency** makes the areas outside the slices and the masked parts transparent. It works only when the graphics driver gives the output window an alpha channel.

This is separate from Send via NDI of the main picture, and both can run together.

## OMT: video over the network without NDI {#omt}

Open Media Transport (OMT) is an open way to send video over the network, similar to NDI.

1. Get libomt and libvmx from the OMT release page. Put them next to NyrexVJ or into the omt folder of the data folder and press Look again in Settings, Stream, OMT.
2. Send via OMT sends the main picture. Send this output as OMT in the tab of an output sends that output, with a name and a quality.
3. To receive OMT, use a Stream Input clip, tick Allow network stream inputs and pick a source under OMT source, or type `omt://host:port` as the address.

The picture is only read back while a receiver is connected. OMT was tested with a stand-in library, so try it with your receiver first.

## Virtual webcam {#virtual-webcam}

On Linux the picture can show up as a webcam in other programs, for example in a video call.

1. Load the module once: `sudo modprobe v4l2loopback video_nr=10 exclusive_caps=1`.
2. Open Settings, Stream, Video connections and enter the Webcam device under Virtual webcam, for example /dev/video10.
3. Pick a Webcam mode and Picture from, and press Start the virtual webcam.

On Windows and macOS send the output to OBS with Spout, Syphon or NDI and start the virtual camera of OBS.

## Frame lock and delay {#frame-lock}

Several screens should change at the same moment. Two settings help.

- **Show the same frame on all outputs** is on at first. It draws all output windows first and swaps them right after each other.
- **Delay** holds one output back by 0 to 8 frames, for example when one LED processor is slower than the others. The page shows how many milliseconds that is.

### Check it {#frame-lock-check}

1. Switch on Sync bars. Every open output shows a frame counter, a flash and a moving bar.
2. Film all screens at once with a phone, best in slow motion.
3. Raise the delay of the screen that is early until all show the same.

The table Refresh rate and swap timing lists the refresh rate of every screen and how evenly it is served. An orange note appears when the screens have different refresh rates. The software cannot keep those in step, so set the same rate in the system. The numbers are times inside the program, only the film shows what the screens really do.

### Genlock {#genlock}

The line Genlock always says Not active and why, because NyrexVJ does not control sync boards. With a professional graphics card and a sync board you can let an output join the swap group of the driver, see [Hardware frame lock and genlock](#sync/genlock).

## Sending the picture over the network {#output-network}

NyrexVJ can also send picture and sound to a streaming service, a server or another computer, see [Network output: RTMP, SRT and RTSP](#live-sources/network-output). The same page covers the way through a DeckLink card. The way into a VRChat world is in [Stream into a VRChat world](#stream-to-vrchat).

All these ways take the composition, a side of the crossfader or an output with its mapping. You choose it under Picture from.

## Backup output and failover {#output-backup}

Two PCs can run the same show. One is the main PC. The other is on standby, follows the show and keeps its outputs black. If the main PC stops, the standby takes over. NyrexVJ does not switch projectors or video cables, so you need a video switcher in front of them. All steps are in [A backup PC for the evening](#backup-pc).

## Transparency on outputs {#output-alpha}

The output windows, Spout, NDI of the main picture, the network output and a live recording write an opaque picture. Transparent parts of a scene look black there. Only an offline render with Transparent background keeps the transparency, see [Transparency in the render](#recording/offline-alpha).

## What was never tried {#outputs-tried}

The mapping was built with test pictures and a software renderer. These things were not tried with real hardware by the maintainers, so test them in the venue before the show:

- Several real projectors with overlap, and 3D mapping in a real room.
- Unplugging a display during a show.
- The real NDI and OMT libraries with a real receiver, and the virtual webcam.
- Sync boards and screens with different refresh rates.

# Record a set or render a video {#record-render}

There are two ways to a video file. The **recording** runs along while you play and takes what goes out. The **offline render** makes a video of a prepared show, picture by picture, as slowly as it needs, so that nothing is lost. All details are in [Recording](#recording). Related: [Video and image clips](#video).

## Which way {#recrender-which}

| You want | Take |
| --- | --- |
| The whole evening, as it happened | Recording |
| A clean loop or a short video for a post | Offline render |
| Only the sound of the evening | Recording, Record only the sound |
| A clip that plays without NyrexVJ | Render this clip to a video file, see [Rendering one clip](#recording/offline-clip) |

## Record while you play {#recrender-record}

**Before.** You need the FFmpeg libraries, see [Setting up FFmpeg for video](#install/install-ffmpeg). One hour with H.264 at 1920 x 1080 and Quality 70 takes about 4.5 GB at 30 pictures a second and 9 GB at 60. Record on a fast disk and not on the one that your videos play from.

1. Open Output, Recording settings....
2. Set Format to H.264 MP4 (GPU) if it is in the list, otherwise H.264 MP4.
3. Leave Size at Same as output and set Frame rate to 30 for a long evening.
4. Tick Record sound. The sound is the one of the audio source, in stereo. If that is one program, for example the browser with the music, only this program is in the file. The demo signal is not recorded.
5. Leave Keep the file readable after a crash on.
6. Make a test: press `Ctrl+Shift+R`, wait ten seconds, press it again. Open the file with Open folder and check picture and sound.
7. Start for real with the same keys. The status bar says Starting for a moment and then shows REC and the time.
8. At the end press the keys again and wait until the status bar no longer says Saving the recording....

> Warning: Do not switch the computer off while the recording is being saved.

## Render a video {#recrender-render}

**Before.** Build the show so that it runs by itself: clips in cells, the timeline or an automation. The render does not listen to a live input. Bring the music as a WAV file.

1. Open Output, Offline render... and tick Allow offline rendering.
2. On the tab New job type a name and choose format, size and frame rate. For editing later take ProRes, for the web H.264.
3. Set the start and the length in seconds.
4. Under Audio source choose WAV file and type the path of your music. The visuals react to this file, and it becomes the sound of the video. Leave Clip sound on when your videos have sound of their own, it is mixed in.
5. Tick Play the timeline if you use it. All blocks, cues and keyframes are then in the video.
6. Press Add to the queue and then Run the queue one job after the other, or start the single job in the queue.
7. Try five seconds first. If they are right, render the whole length.

For a video that plays in a VRChat world with VRSL light, tick VRSL strip as well and render at 1920 x 1080. The video then brings its light along.

> Note: The output windows show the render while it runs, and the show is locked. Do not do this during a performance.

## What you should see {#recrender-check}

- While recording, the page Recording says No frames dropped.
- The file plays in a normal player, is as long as the set and has sound.
- The report of a render job lists nothing under the findings.

## If it does not work {#recrender-trouble}

| What you see | What to do |
| --- | --- |
| FFmpeg is needed for recording and was not found. | Press Open Video settings, set it up there, go back and press Check again |
| The number of dropped frames grows | Use the format of the graphics card, 30 pictures a second or a smaller size. ProRes and FFV1 are the heaviest |
| The file has no sound | Choose a real source in Settings, Audio, for example one program or System audio. Off and Demo signal give no sound |
| The recording ended by itself | The disk was almost full, at 256 MB free it stops cleanly |
| The show stutters since you record | See [When it stutters](#stutter). Record at 30 pictures or on a second PC |
| The render shows a black picture | Cameras, NDI, Spout and streams render as nothing |

# Recording {#recording}

NyrexVJ can record the show while you play, turn a moment into a still picture, and calculate a video frame by frame when quality matters more than time. The short guide with all steps is [Record a set or render a video](#record-render). This chapter explains the options. Related: [Outputs, mapping and OBS](#outputs).

| You want | Use |
| --- | --- |
| Keep the evening | [A recording](#recording/record-start) |
| A clean video with the same picture every time, or transparency | [An offline render](#recording/record-offline) |
| One generated clip as a video file | [Rendering one clip](#recording/offline-clip) |
| A still picture as a clip | [A snapshot](#recording/snapshot) |

## Start and stop {#record-start}

1. Check the format and the size once in Settings, Recording. If it says that FFmpeg is missing, press Open Video settings and see [FFmpeg](#video/ffmpeg).
2. Press `Ctrl+Shift+R`, use Output, Start recording, or press Start recording at the top of Settings, Recording. For a moment the status bar says Starting: the encoder opens in the background, and the show goes on. On a graphics card this can take a second or two.
3. As soon as it runs, the status bar shows REC, the recorded time and, in orange, the dropped frames.
4. Press the same keys to stop. Stop saves the file.

The files are in the Recordings folder of the data folder, for example `NyrexVJ_2026-11-25_20-15-00.mp4`. Open folder opens it. For another one fill in Folder under File, for example on a fast disk. If you close the program during a recording, it saves the file first.

Cancel and delete stops and throws the file away. It asks first, and Keep recording goes on as if nothing had happened. While it says Starting, Cancel stops the start.

> Tip: Put Start recording, hold to stop on a pad of your controller. A tap starts, one second of holding stops, see [Stopping a recording or a stream by button](#control/control-hold).

### File names {#record-names}

The field File name in Settings, Recording, File says how the files are called. The line below shows what the next one would be.

| You write | It becomes |
| --- | --- |
| `{date}`, `{time}` | The date and the time of the start of this file |
| `{dj}` | The DJ who plays, from the [line-up](#line-up) |
| `{show}` | The name of the show |

What is empty is left out, so `NyrexVJ_{date}_{time}_{dj}` also works without a line-up. Default brings this pattern back. Signs that a file name must not have are replaced.

Tick A new file for every DJ, and the recording is cut by itself: when the line-up goes to the next DJ, the running file ends and a new one starts. Both overlap by one second, so nothing is lost. When the new file cannot be opened, the old one goes on and a message says so.

### Start on the beat, stop by itself {#record-timing}

| Setting | Choices |
| --- | --- |
| Start | Right away, On the next beat, On the next bar, or when a clip starts |
| Length | Until you stop it, a number of seconds, a number of beats, or until the clips have played once |
| Put the recording into an empty cell of the selected layer | Adds the saved file to the library and to the grid, so you can loop your own show at once |

## What is recorded {#record-what}

Normally the recording takes the main picture, the same one that goes to the preview, to Spout and to NDI. Picture from offers more:

- an output with its slices, warp and masks. The output must be open, otherwise the main picture is recorded. A [virtual screen](#outputs/virtual-screens) opens by itself. Same as output under Size then means the size of that output, so an upright output gives an upright file.
- Crossfader bus A or Crossfader bus B.
- As set in Video routing, for example a single layer, see [Send only a layer to OBS](#outputs/video-routing-send).

A live recording is always opaque. For a transparent video use an [offline render](#recording/offline-alpha).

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

MP4 and VP9 files get AAC sound, the others uncompressed sound. HAP needs a picture size that is a multiple of 4, every other format a multiple of 2, and the size is rounded down.

> Tip: For a long show record with H.264 on the graphics card and a moderate quality. ProRes and FFV1 fill a disk quickly.

## Size, frame rate and quality {#record-size}

| Setting | Choices |
| --- | --- |
| Size | Same as output, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 or Custom, up to 3840 x 2160 pixels in total |
| Frame rate | 24, 25, 30, 48, 50, 60, 90 or 120. The show itself keeps its own speed |
| Quality | For H.264, HEVC, VP9 and Motion JPEG. More quality means bigger files. The other formats have a fixed quality |

An H.264 recording at 1920 x 1080 needs about 4.5 GB an hour at 30 pictures a second and about 9 GB at 60, at the quality that is set at first. The recording also needs memory, about 110 MB at 1920 x 1080 and about 380 MB at 3840 x 2160. Settings, Recording shows this memory and the free space on the disk.

A picture with another shape gets black bars. It is never stretched. If the size of the output changes during a recording, the file keeps its size and the picture is scaled.

## Sound {#record-sound}

Tick Record sound. The sound is in stereo and comes from the audio source in Settings, Audio, or from the input that you choose as Recorder source, see [More inputs and a mix](#audio/multi-input). There you can also choose Mix of all inputs or Sound of the clips.

- When your audio source is [Only the sound of one program](#one-program-sound), only this program is in the file. Voices from the voice chat stay out.
- The demo signal is not recorded. Without a real source the file has no sound track, and the page says so.
- Sound and picture stay in step. When an audio device stalls, silence is added, and when it runs ahead, some sound is dropped. Sound corrected shows how much.
- A [delay](#audio/audio-delay) for a stream goes into the file as well, so picture and sound fit there too.

Record only the sound, at the top of Settings, Recording, writes a stereo WAV file without a picture. The file stays playable after a crash or when the disk runs full. At 4 GB, that is after about six hours, it goes on in a second file.

## The show comes first {#record-safe}

The recording never makes the show wait. If the encoder is slower than the show, pictures are dropped and counted instead of stalling the picture. The file keeps real time, so video and sound stay in sync even when the show stalls.

| Number in Settings, Recording | What it tells you |
| --- | --- |
| Recorded frames, File size | What is in the file so far |
| Encoder load, Queue | How busy the encoder is |
| Time in the render loop | What the copy costs the show, in milliseconds |
| Dropped frames | The encoder is too slow. Choose the graphics card, a smaller size or a lower quality |
| Repeated frames | The show is too slow, not the encoder. See [When it stutters](#stutter) |
| Sound recorded, Sound corrected | Seconds of sound, and how much was added or dropped |

## When something goes wrong {#record-failures}

A recording problem never stops the show. While a recording runs, the computer does not go to sleep and the screen stays on.

| Situation | What happens |
| --- | --- |
| Less than 256 MiB free on the disk | The recording ends cleanly. The file is finished and plays |
| A disk error or a removed drive | The recording stops with a message, and the part so far stays |
| The encoder fails | The same, and the text of FFmpeg is in the log |
| FFmpeg is missing or no file name is free | Nothing starts, and the message says why |
| The program or the computer stops | With Keep the file readable after a crash (on at first, for MP4 and MOV) everything up to a moment before still plays |

## Snapshot into a clip {#snapshot}

Output, Snapshot into a clip takes the picture that goes out right now and turns it into an image clip. It lands in the Library and in the first free cell of the selected layer, and a message names the place. The picture is a PNG file in the folder `snapshots` of the data folder, or in the Snapshot folder that you choose in Settings, Recording.

Use it to freeze a good moment of a feedback effect and bring it back later as a still.

## Offline render {#record-offline}

A recording captures the show as it plays. An offline render calculates a video at its own pace, picture by picture. No picture is dropped, and the same show gives the same video twice. With the [show timeline](#timeline) it holds everything that the live show has: all blocks, cues, keyframes and the sound of the clips. While it runs, the show is locked, so do not use it during a performance.

### Step by step {#offline-steps}

1. Open Output, Offline render... and tick Allow offline rendering.
2. On the New job tab choose the name, the format, the size, the frame rate, the quality and the start and length in seconds.
3. Choose the Audio source. It moves the reactions: a WAV file, which also becomes the sound of the video, Sound of the clips, the Demo signal or silence.
4. Choose the options from the table below. Leave Clip sound on when your videos have sound.
5. Press Add to the queue. The job keeps a copy of the show as it is now, so you can go on editing.
6. Press Run the queue one job after the other, or start a single job in the queue.

A small window shows the progress, the time left and the memory, with Pause, Continue and Cancel the render.

| Option | What it does |
| --- | --- |
| Play the timeline | Plays the blocks, cues and keyframes of the timeline, exactly at the position where the live show has them |
| Clip sound | Writes the sound of the clips into the video, with the faders, groups and sound effects of the [mixer](#video/clip-sound). A WAV file and the clip sound are mixed together |
| VRSL strip | Draws the light channels into the picture, so that a video for a VRChat world brings its light along. It needs 1920 x 1080. Off at first |
| Give shaders a timecode | Runs a timecode from the start time, for shows whose timeline, shaders or controls follow timecode |
| Warm-up frames | Pictures before the start, 0 to 600, so that feedback and particles are filled. They are not saved |
| Transparent background | Keeps the transparency, needs ProRes 4444, HAP Alpha, FFV1 or VP9 |
| Render even when files are missing | Missing files stay empty. Without it the job does not start |

> Tip: Try a short job of a few seconds first. The window shows the estimated file size and warns when the disk may be too small.

### What the check tells you {#offline-check}

Above Add to the queue the window lists what cannot be in the video: blocks of clips or effects that do not exist any more, columns without clips, blocks on locked layers, controls that do not exist, and cues that only work live, for example for a recording, a stream, the outputs or real lights. The loop of the timeline, audio plugins and animations that follow the mouse are left out too. Read it before you start a long job.

When a job starts in the middle of the show and there are cues or columns before that point, NyrexVJ first plays the show from the beginning without drawing it. The progress window counts this as Frames before the start.

## Rendering one clip {#offline-clip}

Right click a cell with a clip and choose Render this clip to a video file.... NyrexVJ puts a job into the offline queue that renders only this clip, with the effects of its layer, on an otherwise empty composition. The Offline render window opens on the Queue tab, and the job runs like any other.

- The length is the length of the clip divided by its speed. A clip without a fixed length, such as a shader or a text, renders 10 seconds.
- Format, size, frame rate and folder come from the Offline render window as they are set there.
- Use it to turn a generated clip into a video that plays on a computer without NyrexVJ, or to bake heavy effects into a file.

## What makes a render repeatable {#offline-same}

On the same computer, graphics card and driver the same show gives the same pictures. For that the render owns the clock, waits until every text, image, 3D scene and video frame is ready, and sets the beat to the tempo of the show.

| What | What happens |
| --- | --- |
| Clips from NDI, camera, stream or Spout | Skipped. They render as nothing and are counted in the report |
| Plug-in sources, person tracking, optical flow | Not part of the promise, person tracking and optical flow are off during the job |
| MIDI, OSC, the web page, network sync and the DJ show | Wait until the job is done |
| A video with a variable frame rate | A picture can land on a neighbour. The report counts it |
| Another graphics card or driver | Colours and particles can differ a little |
| An encoder on the graphics card | The pictures are the same, the bytes of the file may differ |

A WAV file that is shorter than the job ends in silence.

## Transparency in a render {#offline-alpha}

With Transparent background the video keeps the transparency of your layers. Layers in the normal blend mode keep their transparency and their opacity. These still write opaque pixels, and the report says so:

- The blend modes from Subtract on.
- Deck transitions.
- The master colour grade.
- Effects that fill the empty area, see [Transparent areas](#effects/effect-alpha).

## The queue in detail {#offline-queue}

- The states are Waiting, Rendering, Paused, Done, Failed, Cancelled and Interrupted.
- A job can be moved, removed and tried again. Clear finished jobs removes the finished ones.
- The queue is saved. After a crash or a power loss a running job comes back as Interrupted, and Try again starts it from the first picture.
- Every job has a report with the state, the render time, the file, the counters and the error text.
- A job does not start while a live recording runs. When a job fails, the partial file is removed and the next job runs.

## Offline limits and settings {#offline-limits}

| Limit | Value |
| --- | --- |
| Memory | The job stops when the program uses more than Memory limit in MB: 3,072 at the start, 512 to 65,536 |
| Disk | The job stops when less than 256 MiB are free |
| Length | The start up to 24 hours, the length 0.05 seconds to 6 hours, at most 1,500,000 pictures |
| Size | At most 3840 x 2160 pixels in total. The size of the show is in the list too, and it is the first choice when the show is not 16:9 |
| Queue | At most 64 jobs, one runs at a time |

The files go into the folder `offline` in the data folder unless you choose another one. An existing file is never overwritten. The settings are kept in `settings.json` under these keys:

| Key | Default | Meaning |
| --- | --- | --- |
| `offlineEnabled` | `false` | Allows jobs |
| `offlineTickMs` | 24 | Work per step in milliseconds (4 to 200) before the window gets a turn |
| `offlineMemoryMb` | 3072 | The memory limit in megabytes |
| `offlineFolder` | empty | The folder for the files |

## What was not tried {#record-tried}

The formats were tested on a computer without a graphics card, and the files were played back with FFmpeg. The encoders of the graphics card, a very long recording and a drive that is pulled out during a recording were not tried by the maintainers. Record a few minutes with your real show before the event and play the file in the program where you need it.

<!-- part: Light and control {#light} -->

# VRSL light through the picture {#vrsl-light}

Worlds with VR Stage Lighting (VRSL) read their light from the video stream. A narrow strip of grey blocks at the edge of the picture carries the DMX channels, one block for each channel. NyrexVJ can draw this strip itself, so your lamps move with the same bass, macros and LFOs as your visuals. This page shows the way from the first channel to light in the world. Related: [Stage: DMX, VRSL and VRChat](#stage), [Light with HNode](#hnode), [Stream into a VRChat world](#stream-to-vrchat).

## Strip or HNode {#vrsl-which}

| You have | Take |
| --- | --- |
| Visuals and light in one hand, a few lamps that follow the music | The strip of NyrexVJ, this page |
| A light program such as Nyrex Magic DMX or QLC+, on this PC or on another one | The strip of NyrexVJ as well. The program fills it, see [Input from a light program](#stage/light-input) |
| A light operator who already works with HNode | [Light with HNode](#hnode). OBS lays its strip over your picture |

## What you need {#vrsl-need}

- The patch of the world: which lamp sits in which universe and on which channel. Ask the builder of the world.
- The edge at which the world reads the strip. The example worlds of VRSL use the bottom edge, or the right edge for a vertical strip.
- A picture of 1920 x 1080 from NyrexVJ to the server. The blocks are 16 pixels wide, every scaling blurs them.
- A bit rate that is not too low. 3500 kbit/s is the minimum, 5000 or more is better for light.

## Step by step {#vrsl-steps}

1. Open Settings, Output and set Resolution to 1920 x 1080.
2. Open Settings, Stage and go to DMX strip in the video (VRSL). Tick Draw the strip into the video.
3. Set Position to the edge that the world uses.
4. Leave Size at 1920 x 208, unless the camera of the world is set to a smaller strip. If an orange text says that the strip uses the old channel layout, press Use 40 columns per universe.
5. Test before you build anything: under Test patterns choose All 255. All lamps of the world must go on fully. Chase then lights one channel after the other.
6. Set Test patterns back to Off.
7. Press Add channel. Give the row a name, the universe and the channel from the patch.
8. Choose the source: Fixed for a value that stays, for example the dimmer of a lamp, Kick or Bass for a pulse, LFO 1 for a slow movement, Macro 1 for a knob in your hand.
9. The two numbers next to the source set the lowest and the highest value. 0.2 and 0.8 keep a lamp between 20 and 80 percent.
10. Repeat this for every channel. A channel without a row sends 0. Untick **M** for pan, tilt and colour wheels, so that the light master leaves them alone.
11. Look at the finished picture in the window Output. The strip lies at the chosen edge and its blocks change with the music.
12. Send the picture as in [Stream into a VRChat world](#stream-to-vrchat). In OBS nothing may lie over the strip and nothing may scale it.

> Tip: Put the [light master](#stage/light-master) on a fader of your controller and Light blackout on a button. Then you have a hand on the light at any time, without touching the picture.

## Keep the picture clean for the guests {#vrsl-crop}

The strip is part of the video, so a guest would see it on the screen of the world. World builders usually cut the edge off in the world.

For your projector or a second stream without the strip, draw it only into one output:

1. Switch output 1 on as a [virtual screen](#outputs/virtual-screens) of 1920 x 1080.
2. In Settings, Stage set Draw into to Output 1 with mapping.
3. In Settings, Stream set Picture from of the network output to the same output, with a size of 1920 x 1080. With OBS switch on the Spout output of output 1 instead.

Output 2, the preview and every recording of the composition stay free of the strip. Without this you can still crop the source in OBS: hold `Alt` and pull the edge of the source over the strip. It is 208 pixels high at 1920 x 1080.

## What you should see {#vrsl-check}

- With All 255 the strip is white and all lamps are on. With Off and no rows it is black and all lamps are off.
- The toolkit under Output, VRChat stage toolkit..., tab Overview, names no problem with your channels. Its tab Strip shows for every row the block it lands in.
- In the world a lamp follows a macro after the delay of the stream, not at once.

## If it does not work {#vrsl-trouble}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| No lamp reacts to All 255 | The strip lies at the wrong edge, or the world does not read this stream | Change Position. Look at the stream itself: is the strip visible in it? |
| Lamps react to Chase, but the wrong ones | The patch is different, or the size does not fit | Compare universe and channel. Compare Size with the VRSL camera of the world |
| Universe 1 is right, universe 2 is shifted | The settings still use the old channel layout | Press Use 40 columns per universe |
| Channels at the end of universe 3 are dead | VRSL cannot read the channels 497 to 512 of universe 3 | Patch these lamps lower |
| The universes are mixed up | Nine universes in red, green and blue is on, and the world reads grey, or the other way round | Set both to the same mode |
| The light flickers without music | The stream is compressed too hard, or the strip was scaled | More bit rate, base and output resolution 1920 x 1080 |
| The light jumps when the picture changes fast | A slice or another source lies over the strip, or the player of the world is smoothed | Keep the edge free. Look at the settings of the player |
| The strip is missing in OBS | Spout sends one layer instead of the master | Open Output, Video routing... and set Spout to Master |
| Lamps stay on after the show | The last picture still stands in the player | Press Light blackout before you stop the stream, and wait a few seconds |

# Light with HNode {#hnode}

HNode is a free program that receives DMX as Art-Net and draws it as a VRSL picture. Since 0.137 NyrexVJ can do the same by itself, see [Input from a light program](#stage/light-input). Use HNode when somebody already works with it, or when the light has to run on another PC than the picture. This page shows two ways to work together with it. Related: [VRSL light through the picture](#vrsl-light), [Art-Net in detail](#stage/artnet-details), [DMX input](#control/dmx-in).

## Which way {#hnode-which}

| Situation | Way |
| --- | --- |
| A light program and NyrexVJ, and nobody insists on HNode | [Input from a light program](#stage/light-input), without HNode. One program less that can stop |
| The light operator plays the light with HNode, you play the picture | HNode and OBS: two sources on top of each other |
| You want to move single lamps from NyrexVJ with the music, and the rest comes from the desk | NyrexVJ sends Art-Net to HNode as well |

## What you need {#hnode-need}

- HNode on the PC that runs OBS, because it hands its picture over with Spout.
- The address of that PC in the network, and the universes that the world uses.
- One Art-Net port for each program: only one program on a PC can receive on port 6454.

## HNode and NyrexVJ in OBS {#hnode-obs}

1. Start HNode. Leave the serializer on VRSL, the Art-Net port on 6454 and the resolution on 1920 x 1080.
2. The light program sends Art-Net to the PC with HNode. Watch the preview of HNode: blocks light up when a fader moves.
3. In NyrexVJ switch off Draw the strip into the video and Input from a light program under Settings, Stage. Two strips would cover each other, and two programs cannot share port 6454.
4. In OBS add NyrexVJ as Spout2 Capture, as in [Stream into a VRChat world](#stream-to-vrchat).
5. Add a second Spout2 Capture and pick the sender HNode Output. Put it above NyrexVJ in the list of sources.
6. Cut the second source so that only the strip is left: hold `Alt` and pull its edges in. The strip is 1920 x 208 pixels.
7. Check that the strip lies at the edge that the world reads. HNode can be set to the top or the bottom.

## NyrexVJ sends Art-Net to HNode {#hnode-artnet}

1. Open Settings, Stage, Art-Net output and tick Send Art-Net.
2. Type the address of the PC with HNode. On the same PC that is 127.0.0.1. Leave the Port at 6454 and Net at 0.
3. First universe is the number that universe 1 of NyrexVJ gets. HNode counts from 0, so 0 is the first one.
4. Add channels as in [VRSL light through the picture](#vrsl-light/vrsl-steps).
5. Agree on who owns which universe. If two programs send the same universe, the lamps jump between both.

## What you should see {#hnode-check}

- Under Art-Net output a green line says Sending to and the address, and the number of packets grows.
- The preview of HNode shows the same block that the tab Strip of the VRChat stage toolkit names for your row.
- In OBS the strip lies over the picture, and in the world the lamps follow.

## If it does not work {#hnode-trouble}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| HNode gets nothing | Wrong address, or the Windows firewall blocks it | Check the address, allow HNode in the firewall for the network you are in |
| HNode says that the port is in use | Another program on this PC receives Art-Net, for example NyrexVJ itself | Set Input under Settings, Stage, Input from a light program to Off and untick Receive DMX over Art-Net in Settings, Control, or change the port there |
| The right block, the wrong lamp | The universe is shifted by one | Change First universe by one |
| The blocks of both programs flicker | Two programs send the same universe | Give each program universes of its own |
| The strip is there, the lamps do not move | OBS scales the source | Set base and output resolution to 1920 x 1080, no transform on the strip |

> Note: The Art-Net output follows the standard and is checked by tests. It was compared with HNode in the code, a run with your own set-up before the event is still a must.

# Stage: DMX, VRSL and VRChat {#stage}

NyrexVJ can move light as well as pictures. The same bass, macros and LFOs that move your visuals can go out as DMX to lamps, as a strip in the video for a VRChat world, as colours for LED panels, as values for an avatar and even to a laser. Every part works on its own and is off at first. Related: [VRSL light through the picture](#vrsl-light), [Light with HNode](#hnode), [Control: MIDI, OSC and the web page](#control).

| You want | Go to |
| --- | --- |
| Light in a VRChat world with VRSL | [VRSL light through the picture](#vrsl-light) |
| Light from Nyrex Magic DMX, QLC+ or a desk into the world | [Input from a light program](#stage/light-input) |
| The same with HNode on another PC | [Light with HNode](#hnode) |
| Lamps over Art-Net or sACN | [A first test](#stage/stage-first) |
| LED panels and strips that show the picture | [LED pixel mapping](#stage/pixelmap) |
| Show the title of the track above your head in VRChat | [The title in the VRChat chatbox](#stage/vrchat-chatbox) |
| A plan of the room with projectors | [Stage simulator](#stage/stagesim) |
| A laser | [Laser output](#stage/laser) |

## What it does {#stage-what}

Everything starts in Settings, Stage. You make a list of channels there, and three senders can use it:

- **Art-Net and sACN** send the channels over the network, for example to HNode, QLC+ or a lighting console.
- **The DMX strip** draws the same channels as a row of grey blocks into the picture. That is how VRSL reads light from a video stream. A light program can fill this strip as well.
- **VRChat parameters** send values to your avatar over OSC. The title of the track can stand in your [chatbox](#stage/vrchat-chatbox).

![The Stage page of the settings](settings-stage.webp)

## A first test {#stage-first}

Nothing here is switched on at the start. This is the shortest way to see a channel arrive:

1. Open Settings, Stage and tick Send Art-Net. The Address starts as 127.0.0.1, which stays on this computer. Type the address of your node, or of the PC that runs QLC+, instead. Leave Port at 6454, Net at 0, First universe at 0 and Packets per second at 30.
2. Press Add channel. The new row is called Channel 1, sits on universe U1 and channel 1 and has the source Fixed. Pick Level, Kick or a macro as its source.
3. Look under the Art-Net settings. A green line says Sending to and the address, with a packet counter that grows. A red line is an error, for example an address that is not valid.
4. Set the receiver to the matching Art-Net universe, which is 0 with the start values (see Art-Net in detail), and watch channel 1.
5. Pick the test pattern Chase to see one channel run through universe 1, and Off to go back.

## Light master and light blackout {#light-master}

The section Light at the top of Settings, Stage has one fader and one button for all DMX light. Both are in the Master window too, below Level, as soon as Art-Net, sACN or the strip is on.

| Control | What it does |
| --- | --- |
| Light master | Dims the light. The picture stays as it is |
| Light blackout | Switches the light off, the picture stays |
| Blackout also turns the light off | The normal Blackout then darkens picture and light together. On in new settings, off when older settings already used the light |

Pan, tilt and colour wheels should not follow a dimmer. For your own channels untick **M** in the row. For the channels of a light program there is a list, see [Input from a light program](#stage/light-input).

When NyrexVJ closes, or when you switch an output off, the light goes to zero. No lamp stays on because the last value was never taken back.

> Tip: Put `light/master` on a fader of your controller and Light blackout on a button next to it. Then the light is in your hand like the picture.

## Input from a light program {#light-input}

A light program such as Nyrex Magic DMX or QLC+ can fill the VRSL strip directly. You need no HNode and no second source in OBS. Your own channels, for example a lamp that follows the kick, can stay on top of it.

### Step by step {#light-input-steps}

1. Open Settings, Stage, Input from a light program and set Input to Art-Net or sACN (E1.31).
2. In the light program send Art-Net to 127.0.0.1, port 6454, from universe 0 on. For sACN start with universe 1.
3. Look at the table. A universe that arrives shows its state, the name of the sender, the packets per second and a small live graph of the channels. Move a fader in the light program: the graph moves with it.
4. Choose under Use what each universe takes, see the table below. Highest value is set at first.
5. Tick Draw the strip into the video in the next section and set it up as in [VRSL light through the picture](#vrsl-light).

| Use | What goes into the strip |
| --- | --- |
| Own channels | Only the rows of NyrexVJ |
| Input | Only the light program |
| Highest value | Both. For each channel the larger value wins |

### When nothing arrives {#light-input-trouble}

- **A red text about the port.** HNode, QLC+ or another program already receives on port 6454. Close it, or type another port here and in the light program. NyrexVJ tries again by itself every two seconds.
- **The light program runs on another PC**, or it sends to a broadcast address such as 2.255.255.255: tick Accept packets from other computers. sACN always listens to the network. Choose the Network card when the PC has several. When still nothing arrives, the [firewall](#control/web-access) is the usual reason.
- **Other universes that arrive** names numbers outside of your nine. Change First universe.

The port and the switch for other computers are shared with the [DMX input](#control/dmx-in) in Settings, Control.

### When the light program stops {#light-input-loss}

When the input stops has two choices. Hold the last values keeps the light as it was, good when the program is only started again. Fade out waits for the time under After and then dims the light within the Fade time.

### Pass it on to real lamps {#light-input-forward}

- **Also send the input to the Art-Net and sACN outputs** sends the mix of input and own channels on to real lights.
- **Channels of the light master** says which channels of the input carry brightness, for example `1-24, 30`, or `6/13` for channel 6 of every fixture with 13 channels. Then a blackout does not turn your moving heads. Empty means all channels.

> Note: This was tested with programs on the same computer, not with a real light desk.

## Channels {#channels}

Each row of the list is one DMX channel. You can have up to 128 rows in nine universes.

| Part of a row | What it does |
| --- | --- |
| Name | Up to 48 characters, for example Wash left dimmer |
| Universe, Channel | 1 to 9 and 1 to 512, from the patch of the lamp |
| Source | Fixed with a value you set, or something that moves: a band of the music, an LFO, a macro, Beat, Bar and the other [sources](#modulation/all-sources) |
| Two numbers | What the row sends at source 0 and at source 1. 0.2 and 0.8 keep a lamp between 20 and 80 percent |
| Invert | Turns the source around |
| 16 bit | Uses the chosen channel and the next one for finer steps, good for pan and tilt |
| M | The row follows the [light master](#stage/light-master). Untick it for channels that move a lamp or choose a colour wheel |

A channel without a row sends 0. The small grey text at the right shows the block of the strip that the channel lands in. A macro moves a lamp exactly like it moves an effect, so one knob can move both.

## Art-Net {#artnet}

| Setting | What it does |
| --- | --- |
| Send Art-Net | Switches it on |
| Address | The IP address of the node or of the PC with the DMX program. Find all nodes lists every Art-Net node in the network |
| Port | 6454, the normal Art-Net port |
| Net, First universe | Where universe 1 of NyrexVJ goes. The next universes follow |
| Packets per second | 1 to 44, 30 at first |
| Network card | Sends from the card you choose, when the light has a network of its own |

The line below says Sending to and counts the packets, or it says in red what is wrong.

## Art-Net in detail {#artnet-details}

- **Universe numbers.** The Art-Net universe is Net times 256 plus First universe plus the universe of the row minus 1. With the start values universe 1 of NyrexVJ goes out as Art-Net universe 0, universe 2 as 1 and so on. Many programs count from 1, so look there first when nothing arrives.
- **What is sent.** One packet of 512 channels for every universe that has a row. While a test pattern runs, all nine universes are sent. When a universe is no longer used, its last packet sets everything to zero.
- **Address.** The address of one device is the safe choice. A broadcast address such as 2.255.255.255 also works. Use only addresses in a network you trust.
- **Limits.** Nine universes of 512 channels. For more use [LED pixel mapping](#stage/pixelmap), which can use up to 64.

Sending goes one way only. To move NyrexVJ from a lighting desk or QLC+, see [DMX input](#control/dmx-in).

## sACN and ArtSync {#sacn}

NyrexVJ can send the same channels as sACN (E1.31), next to Art-Net or instead of it. The settings are in Settings, Stage, under sACN output (E1.31).

| Setting | What it does |
| --- | --- |
| Send sACN | Switches it on. It uses the packet rate of Art-Net and UDP port 5568 |
| Multicast | On at first. Every receiver in the network that listens for a universe gets it. Off sends everything to one Address |
| First universe | The sACN universe for universe 1 of NyrexVJ. With 10 the nine go out as 10 to 18 |
| Priority | 0 to 200, 100 is normal. The receiver takes the source with the higher number |

sACN can use its own network card, so Art-Net and sACN can run on two separate networks.

**ArtSync.** Send ArtSync after each frame, in the Art-Net settings, lets receivers show all universes at the same moment. Use it when a lamp or a panel spans two universes and tears.

> Note: Both were checked against the standards by tests, not with real lighting hardware.

## The strip in the video {#strip}

Draw the strip into the video puts 120 by 13 grey blocks at an edge of the picture. Every block is one channel, from black for 0 to white for 255. At 1920 x 1080 every block has exactly 16 x 16 pixels, and the strip is 208 pixels high. It covers the picture below it, so keep that edge free in your visuals. All steps for a VRChat world are in [VRSL light through the picture](#vrsl-light).

| Setting | What it does |
| --- | --- |
| Draw into | Composition puts the strip into the picture of the show, so every output, Spout, NDI and the stream carry it. An output with mapping gets it alone: the strip is drawn last, on top of slices, warp and colour, with its exact values. The other outputs stay free of it |
| Position | Top edge, Bottom edge, Left edge or Right edge. The example worlds of VRSL read the bottom edge, and the right edge for a vertical strip |
| Size | 1920 x 208, 1280 x 139 or 852 x 92, measured in a picture of 1920 x 1080. Vertical they are 208 x 1080, 139 x 720 and 92 x 480. Take the size of the VRSL camera of the world |
| Shift along the edge | Moves the two smaller sizes along the edge |
| Nine universes in red, green and blue | Three universes in each colour, see below |

## Universes in the strip {#strip-layouts}

Every universe gets 40 columns of 13 blocks. This is the order that VRSL and HNode read. The blocks run down a column first: channel 1 is column 1 row 1, channel 2 is column 1 row 2, channel 14 is column 2 row 1.

| Strip | Room for | Channels that VRSL cannot read |
| --- | --- | --- |
| Horizontal, grey | Universe 1 to 3 | Universe 3 from channel 497 |
| Horizontal, nine universes in red, green and blue | 1 to 3 in red, 4 to 6 in green, 7 to 9 in blue. The world needs the extended universe mode of VRSL | Universe 3 from 497, universe 6 from 473, universe 9 from 449 |
| Vertical | Universe 1 and channels 1 to 351 of universe 2 | |

The page warns you when a channel is used that VRSL cannot read or that has no place. It also warns when the blocks get smaller than 7 pixels, because video compression then changes their values.

### Settings from an older version {#strip-old-layout}

Before 0.137 the strip could put the universes directly behind each other. If your settings still do that, an orange text says The strip uses the old channel layout. Press **Use 40 columns per universe** before your next show when you use more than universe 1. Universe 1 stays where it is, universe 2 and 3 move to the place where VRSL looks for them.

A stream with a low bit rate shifts the grey values and lamps flicker, so keep the bit rate high.

## VRChat parameters {#vrchat}

Values can go to your own avatar, for example to let it glow with the kick.

1. In VRChat turn OSC on in the action menu under Options, OSC, Enabled.
2. In Settings, Stage tick Send to VRChat. Address 127.0.0.1 and port 9000 are right when both run on the same PC.
3. Press Add parameter, type the name exactly as it is in the avatar and choose the type and the source.
4. Look at your avatar. The Overview tab of the [toolkit](#stage/vrchat-toolkit) shows the value that goes out.

## VRChat in detail {#vrchat-details}

| Type | What is sent |
| --- | --- |
| Float | 0 to 1 |
| Int | 0 to 255 |
| Bool | True from 0.5 up |

- The name goes out as `/avatar/parameters/` and the name. Letters, digits, `_`, `-`, `.` and `/` are allowed, at most 64 characters. A name that is not valid shows Invalid name in red.
- A value goes out when it changes, and all values once a second. Updates per second go from 1 to 60, 30 at first. There can be 32 parameters.
- VRChat decides which parameters may be driven and how other players see them. It ignores a name that the avatar does not have.

## The title in the VRChat chatbox {#vrchat-chatbox}

The title of the playing track can stand above your head in VRChat. Everybody who sees your chatbox sees it.

1. Turn OSC on in VRChat, as in [VRChat parameters](#stage/vrchat).
2. In Settings, Stage, in the section VRChat avatar parameters, tick Show the title in the VRChat chatbox. The address and the port below count here too, and Send to VRChat does not have to be on for it.
3. Write into the field Text what should stand there. At first it holds `{title}`. The same words work as in a [text clip](#generators/text-live), for example `{dj}, next {next}`.
4. Look at the grey line below the field. It shows what was sent last.

- NyrexVJ has to know the title, from a text file or over OSC. How that works is in [Triggers for a song](#timeline/dj-show-triggers).
- A new text goes out at most every two seconds. VRChat hides it after about 30 seconds, so NyrexVJ sends it again every 22 seconds.
- VRChat shows at most 144 characters and 9 lines. NyrexVJ cuts off what goes beyond that.
- When all words in braces are empty, nothing is shown, not even the text around them. Untick the option or close NyrexVJ and the chatbox is cleared.
- What you type into the chatbox yourself is replaced by the next text.
- A PC that waits as a [standby](#sync/sync-failover) sends no text. During an offline render none is sent either.

> Note: This was tested with a receiver on the same computer, not with VRChat itself. Try it once before the event.

## Test patterns {#stage-test}

A test pattern replaces all channels, on Art-Net, on sACN and on the strip, until you choose Off. Use it to check cables and the world before you build a show.

| Pattern | What you should see |
| --- | --- |
| All 255 | Every lamp fully on |
| Ramp | Values from 0 to 255 over the 512 channels of every universe |
| Chase | One channel after the other in universe 1, 24 a second, about 21 seconds for a round |

While a pattern runs, the page says that the channels below are ignored. A pattern is off at every start.

## VRChat stage toolkit {#vrchat-toolkit}

The toolkit helps you find out why no light arrives. It sends nothing by itself, it looks at the settings of the Stage page. Open it with Output, VRChat stage toolkit...

| Tab | What it is good for |
| --- | --- |
| Overview | Shows the state of Art-Net, the strip and VRChat and a list of checks: two rows on one channel, a row without a block in the strip, a switched on output with nothing to send, a test pattern that still runs |
| Strip | Draws the strip as the program computes it. Hold the mouse over a block to see its universe, channel, value and row |
| Test patterns | The patterns of the Stage page and three more: Single channel, Sector and Strip corners. It shows which block should light |
| Connection | Send one ArtPoll asks the node at your address whether it is there. Find all nodes asks the whole network and lists every node that answers within three seconds, with Send DMX here to use it. Listen shows what VRChat sends on port 9001, and Only my parameters hides the rest. Tick Also accept from other computers when VRChat runs on another PC. Send once sends one test value to VRChat |
| Profiles | Keeps channel rows, layout and VRChat parameters under a name, up to 32, for example one for each world |

To compare with HNode:

1. Use the same Art-Net universe in HNode and in NyrexVJ.
2. Pick Single channel, send the same channel from HNode and look at which block of the strip lights.
3. If it is another block, look whether Settings, Stage offers the button Use 40 columns per universe, and press it. If it still differs, open an issue with a picture of both strips.

For the profiles, Save current settings as new profile makes one, Update with current settings replaces one, and Apply uses it. Applying a profile never switches a sender on, and it changes your addresses only when you ticked Keep addresses and ports in the profile. Export selected and Import move profiles between computers. They are saved in `stageprofiles.json` in the data folder.

## LED pixel mapping {#pixelmap}

Pixel mapping sends the finished picture to LED panels, LED strips and single lamps over Art-Net. Every fixture reads its own part of the picture, at the points where its pixels sit. It is separate from the channel list of the Stage page.

### Step by step {#pixelmap-steps}

1. Open Output, Pixel mapping... and choose the mode Offline test. Nothing is sent yet.
2. Press Add a matrix, Add a strip or Add a ring and set the size and the place in the picture.
3. Set the wiring: the corner where the cable starts, along rows or along columns, and Serpentine if every second line runs back.
4. Set the patch: the Art-Net universe, the First channel and the Fixture type, for example RGB or GRB.
5. Type the Art-Net address of the controller. This address belongs to the pixel mapping alone.
6. Set the Power limit well below 1. It protects your power supply, but NyrexVJ does not know what the supply can carry.
7. Choose the mode Live and the test pattern Chase along the wire. Check the order and the colours, then switch the pattern off.

When you leave Live or close the program, the LEDs go dark first.

### Fixtures {#pixelmap-fixtures}

| Part | What you set |
| --- | --- |
| Send this fixture, Group | Whether it gets data, and which of the eight groups dims it |
| Layout | Matrix, Strip or Ring or points, the number of Columns and Rows, where the cable starts and which way it runs. Serpentine: every second line runs back, as on most LED panels |
| The panel is turned by, Mirror left and right, Mirror top and bottom | How the panel hangs. The picture is read turned the same way |
| Place in the picture | Left, Top, Width, Height and Angle of the part of the picture that the fixture reads |
| Patch | Art-Net universe and First channel. DIP switches shows the channel as the switches of the lamp |
| At the end of a universe | Whole pixels only starts a pixel in the next universe when it does not fit. Run on across the border splits it. 170 RGB pixels fit into one universe |
| Fixture type | What each channel of a pixel does |
| Fixture brightness | The level of this fixture alone |

There can be 64 fixtures, 4,096 pixels in each, 8,192 pixels in all and 64 universes. The window has its own Undo and Redo with 64 steps.

### Rings and free shapes {#pixelmap-points}

For a ring choose Ring or points, enter Pixels in the ring and press Make a ring. For any other shape open Place the points and set every pixel by hand:

| You want to | Do this |
| --- | --- |
| Add a point | Double click on empty space |
| Move points | Drag them, or use the arrow keys. `Ctrl` picks several, dragging on empty space picks a group. With one point picked, Point left and Point top set its place as a number |
| Change many at once | Pick all or pick a group, then Copy the points, Delete the points, Mirror left and right, Mirror top and bottom, Turn 90 degrees, Bigger or Smaller. Pick none lets go of them |
| Make it tidy | Snap the points puts them on the grid, Line up the points sets them in a row, Spread evenly across and Spread evenly down give equal gaps |
| Turn the cable around | Reverse the wire order. The first point is the first pixel on the cable |

### Several fixtures at once {#pixelmap-many}

`Ctrl` and click picks several fixtures. Edit the picked fixtures together then has Send these, Do not send these, Set the group, Set the brightness, Set the type, buttons that move them and Snap the fixtures. Patch one after the other gives every picked fixture channel 1 of its own universe, in the order of the list.

### Fixture types of your own {#pixelmap-types}

The usual colour orders and dimmer layouts are built in. For another lamp:

1. Press New fixture type and enter the Name of the type.
2. Press Add a channel for each channel of the lamp and choose what it does: a colour, Brightness (L), Dimmer, Fixed value or Not used.
3. Raise Gamma when dark parts look too bright. 1 sends the values as they are.
4. Tick Also keep it in the library to use it in other layouts, then press Save the type.

If a layout from another computer uses a type that you have only in your library, Take it from the library puts it in.

### Levels and speed {#pixelmap-levels}

| Setting | What it does |
| --- | --- |
| Brightness | Dims everything together |
| Highest level | No colour goes above it |
| Power limit | Lowers all pixels together when the sum of all channels would pass this share of full white |
| Gamma | 1.0 leaves the picture as it is, 2.2 is common for LEDs |
| Take white out of the colour | For RGBW pixels |
| Groups | Eight groups that dim several fixtures together |
| Frames per second | 1 to 44. It is lowered by itself when there would be too many packets |
| Picture detail (width) | The size of the small picture that the fixtures read, 64 to 512 |

### Test patterns and checks {#pixelmap-tests}

| Pattern | What it checks |
| --- | --- |
| All white, all red, all green, all blue | The colour order |
| Chase, Ramp, First pixels | The cabling and the number of pixels |
| Colour bars, Corner marks, Moving bar | Where the fixtures sit in the picture |

- The patterns are off at every start.
- The list of checks names everything that does not fit, for example channels that two fixtures share.
- Status shows the packets per second, what is sent and whether the power limit lowers the brightness right now.
- The layout is saved in `pixelmap.json` in the data folder.

> Warning: Pixel mapping was tested without a real LED controller. Start with a few pixels and check the cabling with the patterns before you send a picture.

## Stage simulator {#stagesim}

The stage simulator is a 3D room that shows what your outputs would cover: the surfaces, the projectors with their cones, LED walls and platforms. It uses your real settings from the 3D mapping, the venue setups and the pixel mapping. It is a plan, it does not show real brightness.

### Look at the room {#stagesim-look}

1. Set up the [3D mapping](#outputs/spatial) of your outputs first. An output without it has no place in a room.
2. Open Output, Stage simulator... and choose the source: Current outputs or a saved setup under Venue preview.
3. Choose the camera: Free camera, Audience, Top view, Side view or the view of a projector. Drag to turn, right drag to move, wheel to zoom. Save current camera keeps a view under a name, up to 8. Use as current camera goes back to it, Store current camera replaces it with what you see.
4. Under Picture on the surfaces choose Program output for the live picture, or Grid, Colour bars or Corner markers to see where edges land.
5. Press Check coverage. It shows the area that no projector reaches, that one reaches, that several reach and where an overlap has no blending.

Projection cones, Names and Floor grid in the section Preview switch the lines and texts in the room on and off. A smaller Preview size and a lower Preview rate save graphics power. The LED walls stay dark while the pixel mapping is off, and Switch on Offline test turns it on without sending anything.

### Build the room {#stagesim-build}

- Set the size of the room in metres. +X is to the right, +Y up.
- Add platform adds a box, up to 16.
- Add LED wall adds a wall, up to 8. Link it to a fixture of the pixel mapping, and its pixels show the colours that go out.

The status lists what does not fit, for example a projector outside the room or a surface that no light reaches.

### Export {#stagesim-export}

Export plan writes one file with the venue, the pixel layout, the room, every projector and the coverage. Import layout brings back the room, platforms, LED walls and views of such a file. Save picture writes the preview as a PNG. The room is saved in `stagesim.json` in the data folder.

If a platform shows stripes on the floor, change Depth order in the section Preview. This changes only the preview.

## Laser output {#laser}

> Warning: A laser can blind people. NyrexVJ does not replace a safety system. Let a person with the required knowledge set up the laser, keep the beam above heads and have a hardware emergency stop at hand.

1. Open Window, Laser output and choose the DAC: an Ether Dream (found in the network, or typed as an address) or a Helios on USB.
2. Choose the source. Output picture traces the outlines of everything brighter than the Threshold. Shape draws a circle, square, triangle, star, line, Lissajous figure or spiral that moves with Speed.
3. Under Area and safety set the size, position, rotation, mirroring and a low Brightness limit.
4. Look at the Preview. It shows the points that the DAC gets.
5. Press Arm the laser. Stop the laser or Blackout darkens it at once. After a start of NyrexVJ the laser is never armed.

When NyrexVJ does not answer for half a second, for example while a very large show loads or an offline render runs, the laser goes dark by itself and comes back afterwards. It keeps running while the window is minimised.

### After an emergency stop or a lost connection {#laser-stop}

After an emergency stop of the Ether Dream, or when the connection to the DAC is lost, the laser disarms itself and stays off. NyrexVJ never lifts an emergency stop and never starts the laser again by itself. The window says why in red, and the same text stands as a warning in the menu bar:

- Emergency stop. The laser stays off until you arm it again.
- Connection lost. The laser stays off until you arm it again.

1. Find the reason and make the area safe.
2. Wait until the DAC is connected. NyrexVJ connects again by itself, but only the connection comes back, not the beam.
3. Press Arm the laser again. On the Ether Dream this also lifts the emergency stop. If its stop button is still pressed, the laser goes off again at once.

Choosing another DAC disarms the laser too. A Helios does not report an emergency stop, so there only the lost connection counts, and it is noticed only while the laser is armed.

| Setting | What it does |
| --- | --- |
| Detail, Smoothing, Shortest line | Output picture only: how fine the outlines are traced, how much they are smoothed, and from which length a line is drawn at all |
| Colours of the picture | Off uses the one colour you choose |
| Points per second | The speed your scanners are made for, for example 30000. Too fast can damage them |
| Frames per second | 10 to 60 |
| Blank points | Points with the beam off on the way from one line to the next. More when you see tails between the lines |
| Dwell points | How long the beam waits at the start and at the end of a line. More when lines start too late |
| Corner dwell | How long it waits at a corner. More makes sharp corners, less makes them round |
| Largest step | How far apart two points may be. Smaller draws straighter lines and needs more points |

Save 10 seconds as ILDA writes the frames of the next 10 seconds as an ILDA file into the exports folder, for other laser software.

A Helios needs libusb, which NyrexVJ does not ship. On Windows put libusb-1.0.dll next to NyrexVJ and give the Helios the WinUSB driver, for example with Zadig. On Linux and macOS install libusb from the package manager.

> Note: The laser output was tested with a simulated DAC, not with a real laser. The emergency stop of a real Ether Dream was not tried.

## Limits and what is not built {#stage-limits}

- **Nine universes** in the channel list. For more use the LED pixel mapping.
- **No library of moving lights.** You set pan, tilt and gobo channel by channel.
- **VRSL.** The vertical strip, the small sizes and the nine universes follow the code of VRSL, they were not tried in a real world. Light for BinaryStageFlight is not built.
- **Spout and NDI** carry the strip only when they send the master, not a single layer.
- **VRChat.** NyrexVJ does not ask VRChat for the names of the parameters, so you type them.

The maintainers tested the stage part with programs that stand in for the real devices. A lighting desk, an LED controller and a long evening in a VRSL world were not tried in these tests. Check your chain with the [test patterns](#stage/stage-test) before every event.

# Set up a MIDI controller {#midi-controller}

With a controller you play without looking for the mouse. This page connects the device, puts the first controls on it and saves the whole thing as a profile. All modes and limits are in [MIDI](#control/midi) and [MIDI modes and feedback colours](#show-tools/midi-modes). Related: [Control: MIDI, OSC and the web page](#control), [Cheat sheet: keys and gestures](#cheat-sheet).

## What you need {#midi-need}

- A controller that Windows lists as a MIDI device. Install the driver of the maker if there is one.
- No other program that holds the device. A DJ program that uses the same controller usually keeps it for itself.

## Connect it {#midi-connect}

1. Plug the controller in and open Settings, Control, section MIDI.
2. Pick the controller under Device. A green line says Receiving from and the name. If the cable comes loose later, NyrexVJ connects the controller again by itself.
3. Move a fader. The line Last message shows what arrived. If it changes, the connection is fine.
4. Look in the section Controller profiles under Ready-made profiles. For the Akai APC mini, APC mini mk2 and APC40 mk2, the Korg nanoKONTROL2, the Novation Launchpad X and the Launchpad Mini mk3 there is a layout that you can load with one click. It replaces your mappings.

## Put a control on a knob {#midi-map}

There are two ways, and both end in the same table.

**From the control itself.** Right click a fader or a button in the layer strip, choose MIDI learn and move the knob on the controller. The sections with position, size and rotation in the Clip, Layer and Master window and the controls of effects, generators and shaders have a button MIDI learn of their own.

**From the list.**

1. In the section Mappings press Add mapping.
2. Type a part of a name into the search field, for example Blackout, and click the entry.
3. The page says Move a knob or press a key for and the name. Do that on the controller.
4. The new row shows the knob as `CC 7  ch 1` or the key as a note. Range limits how far the knob moves the control, Invert turns the direction around, Learn takes another knob, Remove deletes the row.

## What to map first {#midi-first}

| On the controller | Control in NyrexVJ | Why |
| --- | --- | --- |
| The largest pad | Blackout | You find it in the dark |
| Four faders | Layer 1 to 4, Opacity | You mix the picture with them |
| A row of pads | Column 1 to 8 | One look for each pad |
| Two pads | Previous deck, Next deck | For the next style or the next DJ |
| One knob | Crossfader | If you use side A and B |
| One knob | Macro 1 | It can move many things at once, see [Macros](#modulation/macros) |
| One pad | Tap tempo | When the beat runs away |
| One fader | Light master | If you run the light of the world too, see [Light master](#stage/light-master) |
| One pad you do not hit by accident | Start recording, hold to stop | The recording starts with a tap and ends when you hold the pad for one second |

> Tip: Start with these. More mappings than you can remember do not help you in the dark.

## Lights and motor faders {#midi-lights}

1. Tick Send feedback to the controller.
2. Choose the Feedback device. It often has the same name as the input.
3. Start a clip. Its pad must light up.
4. If the colours are wrong, right click the mode of the mapping and set the values for Empty, Loaded, Playing and Waiting. The numbers are in the manual of the controller, see [Colours of the lights](#control/midi-colours).

## Save it {#midi-save}

1. In the section Controller profiles type a name, for example APC club.
2. Press Save profile. The file lies in the folder `midi_profiles` of the data folder and can be copied to another computer.
3. Make a second profile when you play with another controller, and load the right one before the show.

## If it does not work {#midi-trouble}

| What you see | What to do |
| --- | --- |
| No MIDI devices found | Check cable and driver, press Refresh devices |
| The device is there, but no message arrives | Another program holds it. Close that program, or use a second MIDI port of the controller |
| A knob jumps when you touch it | Tick Faders pick up the value first, see [Nothing jumps](#control/midi-pickup) |
| An endless knob runs to the end | Press Learn in the row and turn the knob a few steps to the right. The mode becomes Endless knob |
| One fader does nothing, the others work | It probably sends pitch bend, as many controllers do in Mackie mode. NyrexVJ reads notes and controllers (CC). Set the fader to CC on the device |
| A pad switches off when you let go | Set the mode to Toggle |
| The lights stay dark | Tick the feedback and look at the Feedback device. On a Launchpad take the port with MIDI in its name. Some controllers need a special mode for lights from outside |
| After pulling the cable nothing works | Wait a second, the controller connects by itself. If it does not, look whether another program took it in the meantime |
| The tempo jumps or doubles | Several devices send a MIDI clock. NyrexVJ counts only the first one. Switch the clock off on the others |

# Control: MIDI, OSC and the web page {#control}

Everything you do with the mouse can also come from a MIDI controller, a Stream Deck, a phone, a lighting desk or another program. The short way for a controller with all steps is [Set up a MIDI controller](#midi-controller). This chapter explains every way. Related: [Macros, LFOs and the beat grid](#modulation), [Stage: DMX, VRSL and VRChat](#stage).

| You have | Section |
| --- | --- |
| A MIDI controller with pads and faders | [MIDI](#control/midi) |
| A gamepad | [Pages, curves and gamepads](#control/midi-pages) |
| A Stream Deck | [Stream Deck](#control/stream-deck) |
| A phone or a tablet | [The web interface](#control/web) |
| TouchOSC, TouchDesigner, Unreal or a script | [OSC input](#control/osc) and [OSC output](#control/osc-out) |
| A lighting desk or QLC+ | [DMX input](#control/dmx-in) |
| Trackers for full body motion, for example SlimeVR | [OSC and body motion as sources](#control/remote-sources) |
| Viewers in a Twitch chat | [Twitch chat as a trigger](#control/twitch-chat) |
| An own program or an AI assistant | [REST API](#control/web-api) and [AI assistants over MCP](#control/mcp) |

## Where it lives {#control-where}

Everything is under Settings, Control. From top to bottom the page has MIDI, Mappings, Controller profiles, Keys on controls, Stream Deck, Gamepad, OSC, Web interface, OSC and body motion as sources, OSC output, Twitch chat, DMX input and Network access.

![The Control page of the settings](settings-control.webp)

A MIDI key, an OSC address, a DMX channel and a click in the web page all lead to the same list of controls. The last one to move a control wins. The controls belong to the working deck, the one you see in the clip grid.

## Control ids and kinds {#control-targets}

Every control has an id, for example `master/level` or `layer/2/fx/1/param/3`. MIDI mappings, OSC addresses (`/nyrex/` followed by the id), DMX mappings, the REST API and the WebSocket stream all use these ids. The Search field in the lists finds a control by its name or by its id.

| Kind | How it behaves |
| --- | --- |
| Value | Follows a number from 0 to 1 |
| On / off | On at 0.5 and above |
| Trigger | Fires when its value reaches 0.5 or more |

In the table L is the layer from 1 to 16, C the column from 1 to 32, S the effect slot from 1 to 32, P the parameter from 1 to 16 and G the group from 1 to 8.

| Id | Kind | What it controls |
| --- | --- | --- |
| `master/level`, `master/mix`, `master/bpm` | value | Master level, the master fader for picture and sound together, tempo (0 to 1 maps to 40 to 240 BPM) |
| `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | value | The colour of the master |
| `master/blackout`, `master/feedback-freeze` | on / off | Blackout, freeze the feedback |
| `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | trigger | Tap tempo, restart the beat, stop all clips, reset the feedback |
| `macro/1` to `macro/64` | value | The knobs of the Dashboard. The first eight are the macros |
| `deck/1` to `deck/16`, `deck/next`, `deck/previous` | trigger | Switch the deck |
| `column/C`, `column/C/stop`, `column/next`, `column/previous`, `column/random` | trigger | Trigger or stop a column, step through the columns, start a random filled column |
| `transport/play` | on / off | Play or pause |
| `tempo/halve`, `tempo/double` | trigger | Half and double tempo, only when the result stays between 40 and 240 BPM |
| `tempo/nudge-down`, `tempo/nudge-up` | on / off | The beat clock runs slower or faster while you hold it, 10 seconds at most |
| `layer/L/opacity`, `speed`, `scale`, `hue`, `saturation`, `brightness`, `contrast`, `mix`, `transition-time` | value | Settings of one layer |
| `layer/L/transform/` with `x`, `y`, `scale`, `scale-x`, `scale-y`, `rotation`, `rotation-x`, `rotation-y` | value | Position, size and rotation of the layer. The middle of a knob is the normal position, see [Moving it with a controller](#layers/transform-live) |
| `layer/L/clip-transform/`, `group/G/transform/`, `master/transform/` with the same names | value | The same for the clip that plays, for a group and for the whole picture |
| `layer/L/source/1` to `16`, `selected-clip/source/1` to `16` | value | The controls of a generator, a shader or an ISF clip, counted in the order of the controls |
| `layer/L/camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z`, `world-yaw`, `glass-refraction`, `glass-dispersion` | value | Camera, world position and glass of a 3D clip |
| `layer/L/scene-light`, `scene-sky`, `scene-sky-background`, `scene-glow`, `scene-beams`, `scene-fog`, `scene-fog-start`, `scene-fog-height`, `scene-fog-color` | value | Light, sky, glow, light beam and fog of a 3D clip, see [Light, glow and fog](#clip-window/scene-look) |
| `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | on / off | Switches of one layer, the two sides of the crossfader and the Auto Pilot |
| `layer/L/clear`, `clip/C`, `previous`, `next` | trigger | Stop the layer, start the clip of column C, step to the previous or next clip |
| `layer/L/blend-select`, `blend-next`, `blend-previous`, `blend-random`, `loop-select`, `loop-next`, `reverse`, `clip-select` | value, trigger, on / off | Choose the blend mode, the loop mode, the direction and the clip from outside |
| `column-select` | value | Start a column by its number: the MIDI value 0 is column 1, 1 is column 2 and so on. `layer/L/clip-select` does the same on one layer |
| `layer/L/cue/1` to `8`, `continue`, `random-jump`, `random-jump-beat` | trigger | Jump to a [cue point](#show-tools/cue-points), play on after a pause mark, jump to a random spot, at once or on the beat |
| `midi-page/1` to `8`, `key-page/1` to `8`, both also with `next` and `previous` | trigger | Change the [page](#control/midi-pages) of the MIDI mappings or of the keys |
| `selected/...`, `selected-clip/trigger`, `opacity`, `speed` | value, trigger | The same for the layer or the clip that is selected right now |
| `layer/L/fx/S/enable`, `master/fx/S/enable` | on / off | Effect slot S on or off |
| `layer/L/fx/S/opacity`, `layer/L/fx/S/param/P`, and the same under `master/fx/S/` | value | Opacity and parameter P of the effect in slot S |
| `group/G/opacity`, `bypass`, `solo`, `eject` | value, on / off, trigger | A layer group: opacity, hide it, show only it, stop its clips |
| `mixer/crossfader`, `mixer/to-a`, `mixer/to-b`, `mixer/to-center` | value, trigger | The crossfader, and moving it to side A, to side B or to the middle |
| `output/freeze` | on / off | The [still picture](#master/still-picture) on every way out, the show goes on behind it |
| `output/1/freeze` to `output/4/freeze` | on / off | A still picture on one output only |
| `output/emergency` | on / off | The [emergency picture](#master/emergency-picture) |
| `output/1/slice/1` to `output/4/slice/16` | on / off | One [slice](#outputs/slices) of an output |
| `venue/1` and so on | trigger | Loads a [venue setup](#outputs/venues), counted in the order of the list |
| `look/1` to `look/64`, `look/next`, `look/previous` | trigger | Goes to a [look](#show-tools/looks) |
| `look/blend` | value | The fader between two looks |
| `dj/next`, `dj/previous` | trigger | The next or the previous DJ of the [line-up](#line-up) |
| `deck/prepare`, `deck/take` | on / off, trigger | [Prepare a deck](#line-up/prepare-deck) while another one plays, and take it on air |
| `record/start`, `record/stop`, `record/toggle` | trigger | The recording. Stop needs the button held for one second |
| `stream/start`, `stream/stop`, `stream/toggle` | trigger | The network output. Stop needs the button held for one second |
| `timeline/play`, `timeline/stop`, `timeline/next-cue`, `timeline/previous-cue`, `timeline/position` | on / off, trigger, value | The show timeline. Play also switches Run the timeline on |
| `light/master`, `light/blackout` | value, on / off | The DMX light, see [Light master and light blackout](#stage/light-master) |
| `sound/layer/L/`, `sound/group/G/` and `sound/master/` with `level`, `mute`, `solo` | value, on / off | The clip sound strips. The master has no `solo`. The audio effects have controls under `fx/` |

### Stopping a recording or a stream by button {#control-hold}

A slip on the controller must not end your recording. The controls that stop a recording or the network output need the button held for one second. The light of the key blinks while you hold it. A single OSC message with 1 also stops it after one second.

The controls for recording, streaming, freezing, the timeline and the light belong to this computer. The [network sync](#sync/sync-network) does not send them to other computers.

## MIDI {#midi}

MIDI works on Windows, Linux and macOS.

1. Plug in the controller, then pick it under Device, or choose All devices. From then on it connects by itself, about a second after it is plugged in, also after a cable was loose in the middle of the show.
2. Press Add mapping and choose what it should control. The page says Move a knob or press a key for and the name.
3. Move the knob or press the key on the controller. From that moment on the two are linked.

| Control on the controller | What it does |
| --- | --- |
| Knob or fader (CC) | Moves a value over its whole range |
| Key or pad (note) | Fires a trigger, or switches something on while you hold it. On a value, how hard you hit sets the value |

Each row shows what it heard, for example `CC 7  ch 1`. Range sets which part of the control the knob moves, for example 0 to 60 percent of the opacity. Invert turns a fader round, Learn gives the row a new knob, and Remove deletes it. One knob can move several controls if you map it several times. The mappings are saved in `controls.json` in the data folder. MIDI clock is not a mapping, it goes to the beat clock, see [MIDI clock](#sync/midi-clock).

> Tip: Map the Blackout switch to a big pad first. It is the control you will want most when something goes wrong.

> Note: On Windows a controller can only be opened by one program at a time. Close the DJ program or the software of the maker when it is missing in the list.

### Nothing jumps: pick up the value first {#midi-pickup}

The fader on the controller stands at the bottom, the layer on the screen is at 80 percent. Without help the layer drops to zero at the first touch. Tick **Faders pick up the value first**. A fader or knob then only takes over when it reaches the current value. Until then the row says waits for the value. You need this after a change of the [page](#control/midi-pages), after a deck switch and after you moved something with the mouse. The switch is off at first.

### Endless knobs {#midi-endless}

Knobs without an end stop send steps instead of values. Press Learn and turn the knob a few steps to the right. NyrexVJ finds out by itself what it sends and sets the mode to Endless knob. If it guesses wrong, right click the mode and choose under Knob sends: Two's complement (1 / 127), Sign bit (1 / 65) or Offset (65 / 63). The numbers are the values for one step to the right and one step to the left, and the manual of the controller names them.

When the knob is too slow or too fast, right click the mode and set Step. At first one step moves the value by 2 percent.

## Feedback to the controller {#midi-feedback}

Lit pads and motor faders can show what NyrexVJ is doing. This works on Windows and macOS, not on Linux yet.

1. Tick Send feedback to the controller under the MIDI device.
2. Choose the Feedback device. It often has the same name as the input.

A pad is lit while its clip plays, while its column has a playing clip, while its deck is the working deck or while its switch is on. A fader follows its value. While you move a knob yourself, NyrexVJ waits until a moment after your last movement, so the controller does not fight your hand.

### Colours of the lights {#midi-colours}

Right click the mode of a mapping. The table there has a value and a channel for four states:

| State | When |
| --- | --- |
| Empty | The cell has no clip |
| Loaded | There is a clip, it does not play |
| Playing | The clip plays |
| Waiting | The clip waits for the beat. It blinks unless you give it a value of its own |

The value chooses the colour, the numbers are in the manual of your controller. Some controllers choose brightness, blinking or pulsing with the MIDI channel, that is what the second column is for. A dash means the channel of the mapping.

After a change of the page, when a mapping is removed and when NyrexVJ closes, the lights go off.

## Controller profiles {#midi-profiles}

A profile keeps all your mappings under a name. Use one for each controller or each kind of show, and switch before you start.

- Ready-made profiles are in the list for Akai APC mini, APC mini mk2 and APC40 mk2, Korg nanoKONTROL2, Novation Launchpad X and Launchpad Mini mk3.
- For a Launchpad choose the port with MIDI in its name, for example LPX MIDI, both as the device and as the feedback device. NyrexVJ switches it to its Programmer mode and back.
- To make your own, type a name next to Profile name and press Save profile.
- Load replaces the current mappings with the chosen profile. Save yours first, or they are gone.

Profiles are plain files in the folder `midi_profiles` in the data folder, so you can copy one to another computer or send it to a friend. A name can have 48 letters, numbers, spaces, dots, dashes and underscores. A damaged file or one from a newer version is refused, and your mappings stay as they were.

> Note: The profiles for the APC mini mk2 and the two Launchpads were made from the documents of the makers and not tried on the devices. Test yours before the evening.

## Pages, curves and gamepads {#midi-pages}

- **Pages.** MIDI mappings and [keys on controls](#show-tools/keys) can sit on one of 8 pages, so a small controller does many jobs. Right click the mode of a row and choose the page. All pages always works. The numbers 1 to 8 above the list and the controls MIDI page and Key page change the page.
- **Curve.** The curve of a knob, from 0.2 to 5. Above 1 it is finer at the bottom, below 1 at the top. You find it after a right click on the mode Automatic.
- **Gamepads and joysticks.** Tick Use gamepads and joysticks under Gamepad on the page Control. Up to four of them send MIDI messages on channel 16, so you map them like a controller: buttons are notes, sticks and triggers are controllers. Gamepad 1 uses the notes 0 to 14 and the controllers 0 to 5, gamepad 2 starts at note 16 and controller 8, and so on.
- **Note names.** The rows show notes with their name. Note names chooses whether middle C is called C3 or C4.

## Stream Deck {#stream-deck}

NyrexVJ talks to the Stream Deck itself, without the Elgato software.

1. Close the Elgato software, because only one program can use the Stream Deck at a time.
2. Open Settings, Control, Stream Deck and switch it on.
3. Choose what the keys show.

| Choice | What the keys do |
| --- | --- |
| Clip grid | Every key shows a clip with its picture, and a green frame marks what plays. Bottom row is layer sets the lowest row. With five or more columns the right column pages back and forward |
| Own buttons | Every key gets a name and a control address, the same as in OSC without the first slash, for example `layer/1/clear` |

The four dials of the Stream Deck + turn one control and press another. Known models are MK.2, Original V2, XL, Mini, Neo and +. On Linux it needs a udev rule that gives your user access to vendor 0fd9.

## OSC input {#osc}

1. Tick Receive OSC messages. NyrexVJ listens on port 9010.
2. If the messages come from a phone or another computer, tick Accept messages from other computers. Then anyone in your network can control NyrexVJ, so do it only in a network you trust.
3. Send one number from 0 to 1 to an address. The page shows the Last message, so you see what really arrives. When nothing arrives from another device, the [firewall](#control/web-access) is the usual reason.

An address is `/nyrex/` followed by a [control id](#control/control-targets). The page lists all of them, and a click copies one. Some examples:

| Address | Meaning |
| --- | --- |
| `/nyrex/master/level` | Master level, 0 to 1 |
| `/nyrex/master/blackout` | Blackout, on at 0.5 and above |
| `/nyrex/layer/1/text` with a text | The words of the text that plays on layer 1, see [Changing a text from outside](#generators/text-remote) |
| `/nyrex/master/bpm` | Tempo, 0 to 1 maps to 40 to 240 BPM |
| `/nyrex/deck/1` | Switch to deck 1 |
| `/nyrex/column/3` | Trigger column 3 |
| `/nyrex/layer/2/clip/5` | Start the clip of layer 2 in column 5 |
| `/nyrex/layer/2/opacity` | Opacity of layer 2 |
| `/nyrex/layer/2/fx/1/param/1` | The first slider of the first effect of layer 2 |
| `/nyrex/macro/1` | The first macro |

- Numbers, true, false and texts such as `40%` and `on` are read, for the transition time of a layer also `5s` and `1200ms`. A message without a value fires a trigger or flips a switch.
- A text `+`, `-` or `*` in front of the number changes the value instead of setting it: `+` and 0.1 raises an opacity by 10 percent. A `?` alone asks for the value, and NyrexVJ answers the sender.
- VRChat uses port 9000, so NyrexVJ takes another one. If the port cannot be opened, the page shows the reason.
- Announce in the network (Zeroconf/Bonjour) makes NyrexVJ show up in the list of apps like TouchOSC. It works only while messages from other computers are accepted.
- OSCQuery: show all controls to other apps tells apps such as TouchOSC, Chataigne or Vezér every control, on port 9012.

## OSC and body motion as sources {#remote-sources}

Eight sources, OSC 1 to OSC 8, can follow any OSC address or a part of your body. You use them like Bass or an LFO: in an Audio reactivity row, in an animation, for a knob of the Dashboard or for a DMX channel. Or you let one move a control directly. Then your hand dims the picture.

Everything is in Settings, Control, OSC and body motion as sources.

### Body motion from SlimeVR {#remote-body}

1. In SlimeVR open Settings, VMC and switch it on. The address is 127.0.0.1, Port out 39539.
2. In NyrexVJ tick Receive body motion (VMC, for example from SlimeVR). The line below turns green as soon as data arrives.
3. At OSC 1 choose Body, then the part and the value, for example Right hand and Height.
4. Press Learn, move the hand from the lowest to the highest point and press Done. The range is filled in.
5. Use OSC 1 as a source, or choose a control in the last field of the row. Only as a source means that it moves nothing by itself.

| Value | What it is |
| --- | --- |
| Height | How high the point is, in metres |
| Left and right, Forward and back | Where it is in the room, in metres |
| Movement speed | How fast it moves, in metres per second. Good for dancing: the wilder you move, the brighter the picture |

You can choose the head, the chest, the hips, the hands and the feet, and single trackers once they have sent something. Any program that sends VMC works the same way.

### Any OSC address {#remote-osc}

1. Tick Receive OSC messages at the top of the section OSC. The other program sends to port 9010.
2. At a free source choose OSC address and press Learn.
3. Move the fader in the other program through its whole range and press Done. Address and range are filled in.

The number behind the address picks a value when the message carries several. Swap the two numbers of the range to turn the direction around. The smoothing slider calms a jumpy signal.

> Note: This was tested with recorded data, not with a real set of SlimeVR trackers.

## OSC output {#osc-out}

NyrexVJ can tell other programs what the music and the show are doing, for example Unreal Engine, TouchDesigner or Max.

1. Tick Send OSC data under OSC output.
2. Set the address and the port. At first it is `127.0.0.1` and 9011. Use only addresses in a network you trust.
3. For values of your own press Add parameter under Parameters to send, choose the control it follows and give it a name of up to 32 characters. There can be 16.

Updates per second goes from 10 to 120, 60 at first.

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
| `/nyrex/out/layer/N/live` | Can be switched on | The live values of a layer |
| `/nyrex/out/pong` | As an answer to a ping | The number of the ping, unchanged |

More can be switched on below:

| Option | What it sends |
| --- | --- |
| Send clip starts and play position | `/nyrex/out/layer/N/clip` with the column at every start (0 when the layer stops), and `/nyrex/out/layer/N/position` from 0 to 1 for videos |
| Send live layer values | `/nyrex/out/layer/N/live` with opacity, scale and speed as they are drawn, after LFOs, audio reaction and fades |
| Send every change of a control | `/nyrex/out/` and the control name, for example `/nyrex/out/layer/1/opacity`, whenever a value changes. Controllers with motor faders or lit buttons can follow the show this way |
| Pack the messages of a frame into one bundle | On at first. Switch it off for a receiver that does not read OSC bundles |

OSC has no connection, so treat five seconds without `/nyrex/out/hello` as a lost link.

To test the way in both directions, send `/nyrex/ping` with a whole number to the OSC input. NyrexVJ answers with `/nyrex/out/pong` and the same number. The full table is in docs/UNREAL.md of the project.

## DMX input {#dmx-in}

A lighting desk, a DMX fader box or a program such as QLC+ can move NyrexVJ the way a MIDI controller does.

1. Tick Receive DMX over Art-Net. The port is 6454.
2. If the desk is another device, tick Accept packets from other computers. Do this only in a network you trust. When still nothing arrives, the [firewall](#control/web-access) is the usual reason.
3. Press Add DMX mapping, pick what it should control and move a fader on the desk. NyrexVJ takes the first channel that moves. Add by number lets you type universe and channel instead.
4. Use Invert to turn the fader round and 16 bit for two channels together.

The status line shows how many packets arrived and how many controls were changed. You can have up to 256 mappings, saved in `dmxinput.json` in the data folder.

- The first packet only tells NyrexVJ where the faders are, so the picture does not jump when you start the desk.
- Two mappings cannot use the same channel for the same control. One channel for two controls is allowed and shown as a warning.
- DMX input is separate from the Art-Net output under Settings, Stage. If your own Art-Net output sends to the port of the input, the input stays closed and the window says why.
- To put the light of a desk into the VRSL strip, take [Input from a light program](#stage/light-input). Both can listen on the same port at the same time.

> Note: DMX input was tested with packets from a program on the same computer, not with a real lighting desk.

## The MIDI, OSC and DMX monitor {#control-monitor}

Window, MIDI, OSC and DMX monitor shows every message that comes in and goes out. It is in the menu Output too. It is the first place to look when a controller does nothing: if the message is there, the mapping is wrong, and if it is not there, the cable or the device is. You can copy the messages, for example for a question to the maintainers.

## Twitch chat as a trigger {#twitch-chat}

Viewers can start something in your show with a message in the Twitch chat.

1. Open Settings, Control, Twitch chat, tick Let the chat trigger actions and type the name of the channel.
2. Press Add a command, type it, for example `!drop`, and choose what it triggers. Only controls that fire or switch something can be used.
3. Set Wait between two uses, so nobody can flood your show. It counts for each command on its own.

NyrexVJ reads the chat without logging in and sends nothing.

## The web interface {#web}

A page in the browser that controls the show, also from a phone.

1. Open Settings, Control, Web interface and tick Turn on the web interface.
2. Click Open web interface. The page opens in your browser, on `127.0.0.1` port 9020.
3. For a phone tick Allow other devices on the network, open the IP address of this computer with the port on the phone, for example `http://192.168.1.20:9020`, and type the token. Show makes it readable, Copy token copies it. All steps are in [Control NyrexVJ from a phone](#recipes/recipe-phone).

The page has the master level, blackout, tap tempo, the decks, every column and the whole clip grid with opacity, bypass, solo and clear. Below it you load presets, which are called Factory looks and Your looks there, and you see which outputs are open.

> Warning: Whoever has the token can control your show. Do not show it on a stream. New token replaces it and signs out every open page. The connection is not encrypted, so use the phone only in a network you trust.

### Which parts are open to other computers {#web-access}

The section Network access at the end of Settings, Control lists every part of NyrexVJ that accepts connections from other computers right now, with its port and what protects it. Only the collaboration has encryption of its own. For the others use a VPN or an SSH tunnel in a strange network, see [Remote access behind a TLS proxy](#control/web-remote).

When nothing arrives from another device although the part is listed here, the firewall of Windows usually blocks it. Windows normally asks the first time whether NyrexVJ may accept connections: allow it for private networks. If you said no back then, search for Firewall in the Start menu and allow NyrexVJ there. The same counts for OSC, DMX and the network sync.

### A web page of your own {#web-own}

If you host a control page on another address, type its address into Allowed web origins, several with spaces between them. The token is still needed. A site you list can do everything that the token can do, so list only your own. It also works without a server of your own: put your page with an `index.html` into the folder `web` in the data folder, and it is at `http://127.0.0.1:9020/custom/`.

### WebSocket stream {#web-socket}

Tools that want to follow the show live tick Turn on the WebSocket stream and connect to `ws://127.0.0.1:9020/api/v1/ws` with the same token. The stream can only read until you tick Allow changes through the WebSocket. The messages are in [The WebSocket stream in detail](#control/web-stream).

## REST API {#web-api}

The web interface server also answers scripts under `/api/v1/`. Every request needs the header `Authorization: Bearer <token>`, and a request with a body needs `Content-Type: application/json`. Replies are JSON, and an error looks like `{"error":{"code":"cell_empty","message":"This cell has no clip"}}`. The token is in the file `api_token` in the data folder.

| Request | What it does |
| --- | --- |
| `GET /api/v1/status` | Program and API version, composition, tempo, active deck, blackout, master level, frame rate and output size |
| `GET /api/v1/controls` | Every control id with its kind and value, or only those that start with a prefix, as in `?prefix=layer/1` |
| `GET /api/v1/controls/{id}` | One control, for example `master/level` |
| `PUT` or `POST /api/v1/controls/{id}` | Set a control with `{"value": 0.5}` or `{"value": true}`. A trigger needs no body |
| `GET /api/v1/layers` | The layers of the show (4 at first, up to 16) with their settings, clips and effect slots. One layer is `/api/v1/layers/{n}` |
| `POST /api/v1/layers/{n}/clips/{c}/trigger` | Start the clip in that cell |
| `POST /api/v1/layers/{n}/clear` | Stop the layer |
| `PUT /api/v1/layers/{n}/clips/{c}`, `DELETE` | Put a clip into the cell with `{"clip": number}` or `{"name": "..."}`, or empty the cell |
| `PUT /api/v1/layers/{n}/effects/{s}`, `DELETE` | Put an effect into slot s with `{"effect": "name"}`, or empty the slot |
| `PUT /api/v1/layers/{n}/blend` | Set the blend mode with `{"blend": "Screen"}` |
| `PUT /api/v1/layers/{n}/text` | Change the [text that plays](#generators/text-remote) on the layer with `{"text": "..."}`. An empty text brings back the text of the file |
| `POST /api/v1/columns/{c}/trigger` | Trigger a column |
| `GET /api/v1/decks` | The 16 decks with their name and whether they are used and active |
| `POST /api/v1/decks/{n}/activate` | Switch to that deck. `POST /api/v1/decks/next` and `previous` step through the used decks |
| `GET /api/v1/clips`, `/effects`, `/presets`, `/outputs` | The clip library, the effect library, the preset names and the four outputs |
| `POST /api/v1/presets/load` | Load a preset with `{"source":"factory","name":"..."}` or with `"user"` as the source |
| `GET` or `PUT /api/v1/title` | The title of the running track. Set it with `{"title": "...", "artist": "..."}`, the artist can be left out. An empty title clears it. `{title}` in a [text clip](#generators/text-live) shows it |

```
TOKEN=$(cat ~/.config/NyrexVJ/api_token)
curl -H "Authorization: Bearer $TOKEN" http://127.0.0.1:9020/api/v1/status
curl -X PUT -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"value":0.4}' http://127.0.0.1:9020/api/v1/controls/master/level
```

The path in the first line is the data folder on Linux. A write goes through the same control system as an OSC message, so there is no second set of rules. Recording and streaming have control ids too, for example `record/start`. The API cannot save or delete presets, upload files or manage several users. The common status codes are 200 for done, 400 for a request that cannot be read or a value out of range, 401 for a missing or wrong token, 403 for a Host or Origin that is not allowed, 404 for something unknown, 409 for an empty cell or deck, 429 for too many requests and 503 when the program did not answer within a second.

- There are also requests that add, remove, move and swap layers and columns, take files of this computer into the library and put effects into the master, a group or a clip, and some for animations of controls, monitor pictures, audio effects, a file check and the media list. All of them are in docs/API.md.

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
| `set_effect`, `clear_effect` | Put an effect into a slot of a layer, with its default values, or empty the slot |
| `set_owner_effect` | The same for the master, a group or a clip. Without a name the slot is emptied |
| `set_blend_mode` | Set the blend mode of a layer by its name |
| `add_layer`, `remove_layer`, `add_column`, `remove_column` | Add a layer or a column, or remove one with everything in it |
| `import_files` | Take files of this computer into the library |

The endpoint speaks JSON-RPC 2.0 with the methods `initialize`, `ping`, `tools/list` and `tools/call`, and answers each request with plain JSON. It does not send a stream of server events, so an assistant that only connects with server-sent events cannot use it. In the assistant, enter the address of the web interface with `/api/v1/mcp` at the end and the header `Authorization: Bearer` with the token.

```
curl -X POST -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' http://127.0.0.1:9020/api/v1/mcp
```

> Warning: An assistant with the token can start and stop clips and remove whole layers during a show. Give it the token only when you want that, and keep the web interface on the local machine or behind the TLS proxy described below.

Three buttons in Settings, Control, Web interface do the setup for you:

| Button | What it does |
| --- | --- |
| Save package for Claude Desktop | Writes NyrexVJ.mcpb into the data folder. Open that file with Claude Desktop. It contains your token, so do not pass it on |
| Copy command for Codex | Copies a command for Codex. It needs Node.js |
| Copy settings for other apps | Copies a block of settings for apps that read their MCP servers from a JSON file |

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
| `{"type":"title","title":"...","artist":"..."}` | Set the title of the running track. Needs the right to change |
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
- Whoever has the token can do everything the API does, including loading a preset in the middle of a show. A program that runs as you can read the token file.
- A browser page must come from the server itself. The Host header must be `localhost`, `127.x.x.x` or `[::1]` with the right port (or the IPv4 address of this computer when other devices are allowed), and an Origin from another site is refused with 403 unless you listed it under Allowed web origins. That keeps a web page in your browser from pressing buttons in your show.
- A request needs a valid token even from a listed origin. A listed site can do everything the token can do, so list only sites you control.
- One address may send 40 requests a second (a burst of 80). Five wrong tokens within a minute lock that address out for a minute. At most 32 connections and 8 per address are open, and a request body over 64 KiB is refused.
- The server runs on one extra thread at background priority and never touches the picture. It reads a snapshot that the main thread makes, and it hands commands to a queue. A stuck main thread cannot block the server, and the server cannot block the picture. A request that waits longer than one second is answered with 503.
- There is no encryption. On a shared network someone can read the token and everything that is sent.

## Remote access behind a TLS proxy {#web-remote}

The web interface has no encryption of its own. To reach the web interface from far away, use a VPN or an SSH tunnel. That is the easy way.

If you want `https://`, put a reverse proxy with TLS in front of it on the same computer:

- Keep Allow other devices on the network off, so that only the proxy can reach the program.
- The proxy must send `Host: 127.0.0.1:<port>`.
- The proxy must check the Origin of the page itself and refuse a page from another site before it rewrites the Origin. Or list the origin of the page under Allowed web origins and let the proxy pass it on unchanged.
- Everybody behind the proxy looks like `127.0.0.1`. One person who guesses wrong tokens locks everybody out for 60 seconds.
- Do not log the Authorization header, and do not put the token in a link.

docs/API.md has an example for nginx and one for Caddy. They were written from the documentation of the two programs and never run against them, so check them before you use them. A proxy that is set up wrongly can leave the program less safe than without one.

## Collaboration {#control-collab}

Several people can edit one project from their own computers, see [Collaboration: working on a project together](#sync/sync-collab). The port for it is open only while somebody hosts a session. It is listed under Network access, and with TLS, which is on at first, its connection is encrypted. Without TLS the same advice counts as for the web interface: a network you trust, a VPN or an SSH tunnel, and no forwarded port on a router.

## What stays out of reports {#control-redact}

The log file, the crash report and the text under Details for bug reports in the recovery window go through one filter. It hides invitations (`nvjc1-...`), the keys that NyrexVJ holds, the token of the web interface, stream passwords, Authorization headers and values such as `password=`, `token=` or `passphrase=` in an address or a line. It writes `[hidden]` in their place.

- The filter works on text. A secret in a form it does not know, for example an invitation split over two lines, would pass.
- The copy buttons (Copy token, an invitation, the key of network sync) copy exactly the one value you asked for and are not filtered, on purpose.
- Passwords and passphrases of stream addresses are not in `settings.json`. They are in `stream_secrets.json` in the data folder, as plain text. The token of the web interface is in `api_token`, and the invitations are in `collab_users.json`. Do not share these files, and do not share a backup of the whole data folder.

## What was not tried {#control-tried}

Most ways were tested with programs that stand in for the real device: MIDI feedback with pads, gamepads, the Stream Deck, a lighting desk, TouchOSC, Unreal Engine and the Twitch chat. Try your own device at home, with your own mappings, before you take it to an event.

<!-- part: DJs and events {#events} -->

# Checklists: before and during the event {#event-checklists}

Lists to tick off. The first two are for the days and the hour before, the third is for the moment when something goes wrong. Print this page or keep it open on your phone. Related: [Cheat sheet](#cheat-sheet), [When it stutters](#stutter), [Troubleshooting](#troubleshooting).

## The day before {#day-before}

- Update NyrexVJ, the graphics driver, OBS and Windows today and not tomorrow. Then restart the PC once.
- In Settings, Updates switch off Download updates automatically, or choose Stable releases. Nothing changes on the evening then.
- Play the whole show once with stream or output running.
- Save it with `Ctrl+S` and export a show package onto a USB stick.
- Ask for the running order, the names and logos of the DJs and the start times, and fill the [line-up](#line-up) with them.
- Set an [emergency picture](#master/emergency-picture) and try the key `Ctrl+Shift+E` once.
- Switch on [Start again by itself after a crash](#interface/crash-recovery).
- Ask for the server address, the stream key and the link for viewers. Test the link in the world.
- Test the light: All 255 in the world, then Off.
- Let the show run overnight once, with the [column autopilot](#show-tools/column-pilot) changing the columns. What goes wrong only after hours shows up now and not on the evening.
- Charge the headset and everything else with a battery, and pack a second cable for the controller.

## Before the event {#before-event}

**One hour before**

- Restart the PC. Start only what you need: NyrexVJ, OBS, the DJ tools, VRChat.
- Windows: power plan on best performance, sleep and screen saver off, notifications off with Do not disturb. While an output window, the network output or a recording runs, NyrexVJ keeps the PC awake by itself. When only Spout carries the picture to OBS, it cannot.
- Close the browser with its many tabs, the launchers and everything that updates itself. If the music comes from a browser, take [a second one](#one-program-sound/oneprog-second) for it.
- VRChat on the same PC: Settings, Performance, keep about 1024 MB of graphics memory free for it, see [Keep free for other programs](#performance/perf-free).
- Plug the power supply into the laptop. On battery the graphics card slows down.
- NyrexVJ: load the show, then open Window, Pre-show check.

**What the check looks at**

| It checks | If it complains |
| --- | --- |
| Media files | Link the missing files in the media manager |
| Output windows | Open them with `F8`. If your picture only goes out through Spout, NDI or the stream, the exclamation mark is fine |
| Audio input | Choose the device or the program again |
| Disk space | Less than 5 GB are free. It looks at the drive with the data folder. Look at the drive for the recordings as well |
| Frame rate | It is below 50, see [When it stutters](#stutter) |
| Blackout | Press `B` |
| Timecode | The line is only there while one arrives. If it is missing although you need it, look under Settings, Sync |

**Ten minutes before**

- Audio: the meters move with the DJ and stand still when you talk. If the music reaches the world later than you, the [Delay](#audio/audio-delay) is set.
- Beat: tap it once, or see that the source of the clock says Locked.
- Picture: a calm column plays, Blackout is off, the master level is at 1.
- Output: the picture is in OBS, on the projector or in the world. If you send straight from NyrexVJ, the status bar shows the bit rate. Somebody else has confirmed it.
- Line-up: NEXT shows the first DJ and Ready. Press Next DJ when the set starts.
- Light: a macro moves the lamps in the world, and the [Light master](#stage/light-master) is up.
- Controller: the first four faders and Blackout work.
- Test patterns are off, the template layer is off, still picture and emergency picture are off, the notes are open.
- Recording runs, if you want one.
- Lock the interface if other people stand at the PC: View, Lock the interface....

## During the event {#during-event}

Every few minutes look at four things: frame rate, audio meters, the stream (dropped frames in OBS, or the bit rate in the status bar), and the picture as a guest sees it.

| What happens | First move | Then |
| --- | --- | --- |
| Ugly or wrong picture | Number key of a safe column, or `Ctrl+Shift+E` for the emergency picture | Look for the reason in peace |
| You must rebuild something | `Ctrl+Shift+F`, the audience keeps the last picture | `Ctrl+Shift+F` again when you are done |
| Picture black | If the menu bar says BLACKOUT in red, press `B`. Otherwise master level up | [The picture is black](#troubleshooting/black-picture) |
| Picture stands still | If the menu bar says Still picture, press `Ctrl+Shift+F`. Otherwise start another column | [Black output](#troubleshooting/black-output) |
| It stutters | Stop the top layer with X, then Layer resolution to Balanced | [When it stutters](#stutter/stutter-now) |
| Visuals do not react | Look at the meters, choose the program or the device again | [No sound arrives](#troubleshooting/no-sound) |
| Beat is off | Tap `Space` eight times, then Bar start here on the one | [The beat is wrong](#troubleshooting/no-beat) |
| Stream gone in the world | Look at OBS or at Settings, Stream: is it still sending? Start the stream again | [The stream does not appear in VRChat](#troubleshooting/no-vrchat-stream) |
| The stream of a DJ is gone | The emergency picture, or a column without the camera | [Remote DJs over a stream](#remote-djs/remote-trouble) |
| Light stuck or wrong | Pull the light macro down, test pattern off | [The light is wrong](#troubleshooting/light-wrong) |
| Controller dead | Go on with mouse and keys | [The controller does nothing](#troubleshooting/controller-dead) |
| NyrexVJ closed itself | Start it and press Restore selected, the newest autosave is already chosen. Then start the output windows (`F8`), the stream and the recording again | [The program crashed](#troubleshooting/crash) |

> Tip: Nobody on the dance floor knows your plan. A quiet picture for a minute is not a mistake.

## After the event {#after-event}

1. Fade the picture out, then all lamps to 0.
2. Stop the recording and wait until the file is saved.
3. Stop the stream in OBS, or press Stop network output in Settings, Stream.
4. Save the show with the date, and write down what was missing. In the line-up More, Start again puts everything back to the start for the next evening.
5. If something crashed, open Settings, Problem report and create the file while you still remember what happened.

# An evening with several DJs {#several-djs}

Several DJs in a row mean: other names, other logos, other styles, and changes that must happen at the right moment. NyrexVJ has a list for that, the [line-up](#line-up). This page shows how to prepare an evening with it, how to change over and what to do when the plan falls apart. Related: [Decks and transitions](#decks), [Remote DJs over a stream](#remote-djs), [Checklists: before and during the event](#event-checklists).

## What you need {#djs-need}

- The running order with the start times as text, for example from Discord.
- For every DJ the name as it should be written, a logo as PNG with a transparent background, and two colours. Ask early.
- The address of the stream, if a DJ plays from home with a camera.
- One word on the style: hard, melodic, bass.

## Prepare the decks {#djs-decks}

**One deck that fits everybody**

1. Build a deck that you like.
2. Open the Library and type `DJ` into the search field. Drag Logo of the DJ onto the top layer and Text: Name of the DJ onto the layer below it.
3. Switch on Keep when switching decks in the menu of these two layers. Logo and name stay in their place all evening, and only the content changes with the DJ.
4. Has the club a logo of its own that must always be visible? Give it a layer of its own with the same switch.
5. Start all three layers once, so that their clips are running.

**The DJs**

1. Open Timeline, Line-up, press Paste a list... and take the running order over.
2. Drag the logos of the DJs onto the NyrexVJ window. They appear in the Library.
3. Click the first DJ in the list. Drag the logo onto the field Logo, tick Colors and set the two colours. The generated clips follow them.
4. Another style needs another deck: right click the tab of your deck, Insert an empty deck here. Right click the new tab, Copy the current deck here. Click it, change the backgrounds and give the deck a name. Then choose it as the Deck of this DJ.
5. Do the same for every DJ. Not everybody needs a deck of their own. With The deck on air stays only name, logo and colours change.
6. Save with `Ctrl+S`. The line-up is saved with the show.

> Tip: Leave one calm deck with the logo of the event for breaks, speeches and a DJ who is late.

## Keep the times in view {#djs-plan}

1. Set At the planned time to Ask me. NyrexVJ then reminds you when a time has come, and you press when the first track really starts.
2. Write into the Note what you must not forget, for example "wants black at the end". It stands in the upper part of the window as long as this DJ is the next one.
3. For points that are not a DJ, such as a countdown at midnight, give a column a planned time, see [Show schedule](#show-tools/show-schedule).
4. Put the window Line-up on the second screen. It shows who plays, who comes next, how long that takes and whether everything is there.

## The change over {#djs-change}

1. About five minutes before the change talk to the next DJ: does the set start with an intro, or with black?
2. Press Prepare, or `Ctrl+E`. You now see the deck of the next DJ, while the audience still sees the current one. Click the clips that should start with it, see [Prepare a deck while another one plays](#line-up/prepare-deck).
3. When the first track comes in, press the button Next DJ, or `Ctrl+Page Down`. Deck, clips, name, logo, colours and live picture change together.
4. Tap the tempo again if the beat does not follow by itself. The new DJ almost never plays the same BPM.
5. Look at the audio meters. A new DJ is often louder or quieter. With [Automatic gain](#audio/analysis-gain) your visuals stay the same anyway.
6. Take the name away after one or two minutes with X in the layer strip. Click the clip again before the next change, or the next name will be missing. For the last minutes there is the clip Text: Next DJ with time.

> Tip: Tick A new file for every DJ in Settings, Recording, File. Everybody then gets a recording with their own name, see [A recording for every DJ](#line-up/lineup-record).

## What you should see {#djs-check}

- ON AIR shows the DJ who plays, NEXT the one after with a countdown and Ready.
- After the change logo, name and colours are those of the new DJ.
- Ten minutes before a change the status bar stays quiet. If it says Not ready, something is missing. A click on it opens the line-up.

## If it does not work {#djs-trouble}

| What you see | What to do |
| --- | --- |
| The wrong logo after the change | A layer holds a fixed logo and has Keep when switching decks on. Put Logo of the DJ there instead |
| The logo moves along during the change | The transition moves the whole picture, for example Slide, Zoom or Cube. Choose Fade in the Trigger window, then it stands still |
| No logo or no name | This DJ has none in the list, or the layer with the clip was stopped. Click the clip again |
| The new deck starts black | No clip starts in it. Choose a Column for this DJ, or press Prepare and click the clips |
| The deck does not change, only name and logo | The deck of this DJ is empty, or it is set to The deck on air stays. Choose a deck with clips |
| Next DJ says Waiting | [Quantize](#clip-grid/quantize) is on in the Trigger window. The change comes on the next beat or bar. With 32 bars that takes up to a minute |
| The change is too hard or too slow | Type and Length in the Trigger window, for example Fade with 8 beats |
| The DJs play in another order than planned | Drag the rows in the list. A right click on a row, Start now, puts any DJ on air |
| You pressed too early | Previous DJ, or `Ctrl+Page Up` |

# The line-up: next DJ with one press {#line-up}

The line-up is the list of the DJs of the evening, with their times, decks, logos and colours. When the next one starts, a single press changes everything that belongs to them. This chapter explains the window, the change, the prepared deck and the clips that show the name. How a whole evening runs is in [An evening with several DJs](#several-djs).

Related: [Decks and transitions](#decks), [Show schedule](#show-tools/show-schedule), [Still picture and emergency picture](#master/cover)

## The window {#lineup-window}

Open it with Timeline, Line-up, with Window, Line-up or with `Ctrl+Shift+L`. The upper part is written large, so you can read it from a step away in the dark.

| Part | What it shows |
| --- | --- |
| ON AIR | The DJ who plays now, and for how long |
| NEXT | The next DJ, the planned time and the time that is left. It turns orange in the last two minutes and red with the word late after that |
| Ready, Not ready | Whether everything for the next DJ is there, with the reason, see [Ready or not ready](#line-up/lineup-ready) |
| The line below | Your note for the next DJ |
| Previous DJ, Prepare, Next DJ | Three large buttons |

Below them is the list with Time, DJ, Plays and State. The DJ on air has a red row, the next one an orange row.

## Fill the list {#lineup-fill}

1. Copy the running order, for example from Discord. One DJ stands in each line, like `22:00 DJ Name`.
2. Press Paste a list.... The text from the clipboard is in the field already, and the preview below shows what was found in it.
3. Press Take over.

These ways of writing are understood: `22:00 Name`, `22:00 - 23:00 Name`, `Name (22:00)`, `10 PM Name`, bullets, numbers and the time stamps of Discord. Links are left out. In a list with times, a heading above it and everything after an empty line are left out too, but a name directly after the last time counts, for example Closing. With Replace the list that is there the old list goes, without it the new names are added. A DJ who is in the list already keeps deck, logo, colours and live source.

- **One by one:** Add a DJ adds a line. Click it and fill in its fields.
- **The order:** drag a row to another place. A right click on a row has Start now, Prepare, Move up, Move down, Duplicate and Remove. The DJ on air cannot be removed.
- **More:** Copy puts the list as text on the clipboard. Save and Load keep it as a file, for the next evening with the same people. If there is a file with this name already, NyrexVJ asks before it replaces it. Start again goes back to the start of the evening, Clear empties the list.

The list holds up to 48 DJs and is saved with the show. `Ctrl+Z` takes every change back.

## What belongs to a DJ {#lineup-entry}

Click a row, and its fields open below the list. You do not have to fill all of them.

| Field | What happens when this DJ starts |
| --- | --- |
| Name | The text clips with the name change, and the file name of the recording |
| Time | The planned start, for example 22:00 |
| Deck | The show changes to this deck. The deck on air stays changes only name, logo and colours |
| Column | This column starts with the deck. As the deck was left keeps the clips that you chose there last |
| Logo | The clip Logo of the DJ shows this picture, video, text or particle clip. You can drag it from the Library onto the field |
| Live source | The clip Live picture of the DJ shows this stream, camera, NDI or Spout input |
| Colors | Colour A and colour B of all layers. Without the tick the colours stay as they are |
| Note | Only for your eyes, for example "wants black at the end" |

## The change {#lineup-next}

Press Next DJ, or `Ctrl+Page Down`. NyrexVJ changes the deck with the transition of the show, starts the column, sets the colours and shows the new name, the new logo and the new live picture. If the deck stays, they fade over in one second. If you want it, a [new recording file](#line-up/lineup-record) starts too.

- At the start of the evening ON AIR says Nobody yet. The first press puts the first DJ of the list on air.
- Previous DJ, or `Ctrl+Page Up`, goes back.
- With [Quantize](#clip-grid/quantize) on in the Trigger window the change waits for the beat. The button says Waiting until then.
- A second press within one second does nothing, so a double press never skips a DJ.
- A key, a controller, a Stream Deck and OSC can press it too. The names are `dj/next` and `dj/previous`, see [Control](#control/control-targets).

Who plays is saved with the show for 12 hours. When you have to restart NyrexVJ in the evening, it goes on at the same DJ. When you load a show without a line-up, for example an older one, your line-up stays, also when nobody has played yet. Only its decks and columns are empty then, because they belong to the other show. A show with a line-up of its own replaces it.

## Start by the clock {#lineup-time}

The list At the planned time says what happens when the time of the next DJ has come:

| Choice | What happens |
| --- | --- |
| Do nothing | Nothing. This is the setting at the start |
| Ask me | A question appears at the top of the window: Start now, In 5 minutes or Leave it out |
| Start by itself | A countdown runs, then the change happens without a question. The same three buttons stop it or bring it forward |

Notice before sets how long the countdown is, 60 seconds at first and up to 600. A start that was missed by more than Not later than is left out, 120 seconds at first. Switching this on never starts something whose time has already passed, and a PC that follows another one in the [network sync](#sync) starts nothing by itself. During an offline render nothing starts either.

> Tip: DJs are rarely on time to the second. Ask me is the safe choice: you are reminded, and you press when the first track of the new DJ really comes in.

## Ready or not ready {#lineup-ready}

NyrexVJ looks at the next DJ all the time and says what is still missing:

| Reason | What to do |
| --- | --- |
| The deck is empty, Column 3 is empty, No clip starts in this deck | Open the deck with Prepare, fill it and click what should start. If the deck is empty and you press anyway, the deck on air stays, and only name, logo and colours change |
| Missing media files: 2 | [Link the files](#video/media-manager) again |
| The logo is missing | Choose another clip as the logo |
| The live source is not set up | Enter the address, or choose the camera, in the Clip window of this input |
| The live source sends no picture | Ask the DJ to start the stream. This is checked from ten minutes before the planned time |
| Loading... | Clips are still loading. Wait a moment |

Ten minutes before the planned time the status bar shows the name and Not ready too, as long as something is missing. A click on it opens the line-up.

## Prepare a deck while another one plays {#prepare-deck}

You can change the deck of the next DJ while the audience still sees the current one.

1. Press Prepare at the right end of the deck tabs, or `Ctrl+E`. In the line-up the same button opens the deck of the next DJ. A right click on a deck tab, Prepare, opens any other one.
2. The tabs now say ON AIR in red and PREPARING in blue, and a blue bar above the grid shows both names. The grid, the layers, the Clip window and the effects belong to the prepared deck.
3. Click the clips or a column that should start with the deck. Nothing changes on air. Dragging, copying, deleting, effects, names and undo work as always.
4. Look at the Preview. It shows the whole deck with everything you chose. Without the tick at Show the whole deck it shows only the selected clip.
5. Press Take on air, or `Ctrl+Shift+T`, when the moment comes. The show changes to the deck with the transition. For the deck of the next DJ the button is called Next DJ with the name, and does everything that belongs to it.

Done goes back without changing anything on air. Your work in the deck stays.

If you need a new deck during the show, press Prepare first and then **+** behind the tabs. The empty deck then only opens for preparing. Without Prepare it goes on air at once, and the picture turns black.

| While you prepare | It belongs to |
| --- | --- |
| Mouse, Clip window, Layer window, effects, undo | The prepared deck |
| Controllers, OSC, web page, timeline, rules, the keys for columns and decks | The deck on air |
| The Output window | The deck on air |

A layer with Keep when switching decks belongs to the deck on air. You see it in the prepared deck, but it is locked there. The block Comp above the layers belongs to the picture on air as well, so it is hidden meanwhile.

What belongs to the whole show is locked too: the audio fader of a layer, knobs, the column autopilot and the buttons for the feedback. A column or a layer that plays on air cannot be removed, because columns and layers belong to all decks. The menu item is grey then, and its tooltip says why. A video that plays on air cannot be dragged or stepped.

The preview is small and runs with at most 30 pictures a second, less when the graphics card is busy, and it pauses during a transition.

## Name, logo and camera as clips {#dj-clips}

Type `DJ` into the search field of the Library. These clips change by themselves with the line-up. The filter Routing only shows the three pictures, the texts are under Generators:

| Clip | What it shows |
| --- | --- |
| Logo of the DJ | The logo of the DJ on air |
| Logo of the next DJ | The logo of the one who comes next |
| Live picture of the DJ | The live source of the DJ on air |
| Text: Name of the DJ | The name |
| Text: Next DJ with time | The next name and the time |

The two text clips open with Edit..., where you change font, size and animation and save them under the same or another name. In a text clip of your own you can write `{dj}`, `{djtime}`, `{next}` and `{nexttime}`, see [Live values in a text](#generators/text-live).

> Tip: Put Logo of the DJ and the name on layers with Keep when switching decks. They stay in their place all evening, and only the content changes.

## A recording for every DJ {#lineup-record}

Tick A new file for every DJ in Settings, Recording, File. At every change the running file ends and a new one starts, with the name of the DJ in its name. Both overlap by one second, so nothing is lost. How the names are built is in [File names](#recording/record-names).

## Limits {#lineup-limits}

- One deck can be prepared at a time, and only a deck of the same show.
- The colours of a DJ are set once at the change. A colour that an animation, the timeline or a rule moves goes its own way.
- The time is a time of day without a date. An evening over midnight works.
- In a [collaboration](#sync/sync-collab) every computer has a line-up of its own.

# Remote DJs over a stream {#remote-djs}

The DJ plays at home, you make the picture at your place, and the guests are in VRChat. For that the sound of the DJ has to come to you first, and picture and sound then go out together. This page shows the set-up. Related: [Stream into a VRChat world](#stream-to-vrchat), [Network streams: RTSP, SRT, UDP and HLS](#live-sources/network-streams), [An evening with several DJs](#several-djs).

## How it hangs together {#remote-idea}

1. The DJ sends the music, with or without a camera, to a server.
2. You receive this stream. NyrexVJ hears the sound and shows the camera if you like.
3. You send the picture and the sound of the DJ as one stream to the world.

Because picture and sound leave together, they fit, however long the way from the DJ to you is. If the DJ sends straight to the world and you send only a picture, both run apart by several seconds.

> Note: Link, Pro DJ Link, MIDI clock and StageLinq work only inside one network. Over the internet you get no tempo from the DJ. Use the sound.

## What you need {#remote-need}

- A server that takes the stream of the DJ, for example your streaming service with a second key, or a MediaMTX of your own.
- For the DJ: OBS, 48 kHz, stereo, 192 kbit/s or more, and the server with the key. Send these values as text, not as a picture.
- For you: the link for viewers of this stream.
- A second way to talk, for example a voice chat. So that your visuals do not hear it, take [Only the sound of one program](#one-program-sound).

## Get the sound {#remote-sound}

1. Enter the link for viewers at Stream Input 1, as described in the next section. You need it even if nobody is to see the camera.
2. Open the tab Audio, click the list Source and choose Stream Input 1 under Live source. Nothing else gets into your visuals, neither the voice chat nor VRChat.
3. With several DJs choose Current DJ there. The sound then changes together with the [line-up](#line-up).
4. Set Beat tracking to Improved in Settings, Audio and switch on Sync BPM to audio. If the tempo jumps, tap it by hand instead.

You do not hear the DJ this way. To listen along, open the link in a player such as VLC as well. What else is good to know is in [The sound of a stream](#live-sources/stream-sound).

**When the sound comes only through a program,** for example from a web page, choose this program under One program, for example the browser, see [Only the sound of one program](#one-program-sound). That works on Windows and Linux. On a Mac let the program play into a virtual cable and choose it as the input, see [With a virtual cable](#one-program-sound/oneprog-cable).

## Show the camera of the DJ {#remote-picture}

1. Put the clip Stream Input 1 into a cell and select it.
2. In the Clip window tick Allow network stream inputs.
3. Paste the link for viewers and press `Enter`, for example `rtspt://topaz.chat/live/KEY`, `rtsp://server:8554/name`, `srt://server:9000` or an `https://` link that ends in `.ts`. A link that ends in `.m3u8` works too, but it is 5 to 30 seconds late.
4. Choose the Profile Smooth for a connection over the internet.
5. Start the cell. The Clip window shows the state Live with size and frame rate.

With several DJs do not put the inputs into the grid one by one. Choose Stream Input 1, 2 and so on as Live source of each DJ in the [line-up](#line-up/lineup-entry), and put the clip Live picture of the DJ on a layer. It changes with the DJ. All [kinds of addresses](#live-sources/network-streams) are in the reference.

> Tip: A camera picture looks better with an effect, for example Duotone in the colours of the evening. It also hides a weak camera.

## Send it out {#remote-out}

**Straight from NyrexVJ.** Choose Input 1 with the live source under Sound in the [network output](#stream-to-vrchat/direct-way). It carries only the stream of the DJ, so picture and sound go out together and nobody hears an echo.

**With OBS.** OBS does not get the sound of a live source. So let the stream play in a player such as VLC, choose this player as the source in NyrexVJ and take its sound in OBS too. The picture of NyrexVJ comes with Spout. Mute everything else in the mixer. Go on as in [With OBS](#stream-to-vrchat/obs-way).

## The change to the next DJ {#remote-change}

- Give every DJ a separate stream name or key. Then the next one can connect and test while the first one still plays.
- Check the new sound ten minutes before, with headphones, without sending it out. The line-up looks at the picture by itself from ten minutes before the time and says The live source sends no picture when nothing comes.
- With Current DJ as audio source the sound changes by itself when you press Next DJ. If you work with a player, start the player of the new stream first, press Next DJ, then close the old one.
- Switch on the [emergency picture](#master/emergency-picture) for live sources without a picture. When a connection dies, the logo comes by itself and goes when the picture is back.
- Have a track of your own ready for the same case.

## If it does not work {#remote-trouble}

| What you see | What to do |
| --- | --- |
| Stream Input stays on Connecting | Test the address in VLC. Check port and firewall of the server |
| The address is refused | NyrexVJ takes `rtsp://`, `rtspt://`, `srt://`, `udp://` and web links that end in `.ts` or `.m3u8`. The page of a YouTube or Twitch channel does not work |
| The visuals do not react to the DJ | Read what stands below the list Source. This stream has no sound means that the DJ sends only a picture. If it says that the current DJ has no network stream as live source, choose one for this DJ in the line-up |
| Picture and sound do not fit | Take the sound as live source from the same stream as the camera, then they are about a quarter of a second apart. A player beside it is later or earlier. On the direct way make up for the rest with Sound offset in the network output, in OBS with a Sync Offset for the sound |
| The camera stutters | Profile Smooth. Ask the DJ for 30 pictures a second and a lower bit rate |
| The visuals react to your voice chat | See [Only the sound of one program](#one-program-sound) |
| The connection of the DJ is gone | The last picture stays. Press `Ctrl+Shift+E` or change the column, start your own track, call the DJ. The input connects again by itself |

# A backup PC for the evening {#backup-pc}

If one PC fails, the picture is gone. With a second PC you have three levels of safety, from a USB stick up to a PC that takes over by itself. Take the one that fits the evening. The technical side is in [Hot standby](#sync/sync-failover). Related: [Checklists: before and during the event](#event-checklists), [Move a show to another PC](#move-show).

## Which level {#backup-which}

| Level | What it needs | How long the picture is gone |
| --- | --- | --- |
| A second PC with the show, switched off or idle | A show package, ten minutes of preparation | Some minutes |
| A second PC that plays along, network sync | Both PCs in one network, same files | A few seconds, you switch by hand |
| Hot standby | The same, plus both picture ways on a switcher or two sources in OBS | About five seconds, by itself if you allow it |

## What you need {#backup-need}

- Two PCs with the same version of NyrexVJ and the same show, see [Move a show to another PC](#move-show).
- A network with a cable. A wireless network works, but it is the weakest part of the chain.
- A way to switch the picture: a video switcher in front of the projector, or two sources in OBS.

> Tip: Also set an [emergency picture](#master/emergency-picture) on both PCs. Most trouble in an evening is a slow clip or a lost stream and not a dead PC, and then one key is enough.

## Let the second PC play along {#backup-sync}

1. On the main PC open Settings, Sync, Network sync and set Role to Master. Tick Allow other PCs in the network. Press Copy key.
2. Allow the UDP port 9030 in the firewall of the main PC.
3. On the second PC set Role to Follower, type the address of the main PC, paste the key and press Use this key.
4. Compare the Key check code on both. It must be the same.
5. Wait for In sync. Start a clip on the main PC: the second one must play it too.
6. Read the list of differences on the second PC. A clip that is not there does not play.

## Switch on hot standby {#backup-standby}

1. On both PCs open Output, Hot standby... and tick Use hot standby. Now allow the UDP port 9030 in the firewall of the second PC too, because after a takeover the main PC connects there.
2. Open the output on both PCs. The second one keeps its picture black. If your show drives light or LEDs, set them up on both PCs as well. The second one sends nothing until it takes over.
3. Look at the table Readiness of this PC on the second PC until it says Ready. Check is only a warning. In the first half minute after the start it is normal.
4. Decide who switches. By hand: Take over... on the second PC. By itself: tick Take over automatically when the primary is lost.
5. Rehearse it. By hand: close NyrexVJ on the main PC, press Take over... on the second one and then Take over now. By itself: pull the network cable of the main PC and wait, because closing the program does not count as a failure. Then change the switcher or the source in OBS.
6. Go back: start NyrexVJ on the main PC, or plug its cable in again. It becomes the standby. When it says Ready, press Take over... and Take over now on it, and move the switcher back. When the second PC took over by itself, press Arm again on it afterwards, or it will not do it a second time.

> Warning: NyrexVJ does not switch the cable, the projector or OBS. Somebody has to move the picture to the second PC. Practise this once before the doors open.

## What you should see {#backup-check}

- The second PC shows In sync and Ready, and its picture is black at the output.
- After a takeover its picture appears within a few seconds and the beat goes on.
- When the main PC comes back, it still shows its picture for up to five seconds. Then it is the standby and turns black.

## If it does not work {#backup-trouble}

| What you see | What to do |
| --- | --- |
| Connecting does not end | Check the address, the port and the firewall. Both PCs must be in the same network |
| Clock only (other version) | The versions differ. Update both to the same one |
| Not ready, clips missing | Import the show package on the second PC |
| Both PCs show a picture | The network between them is cut. The switcher decides what the audience sees |
| The controller does nothing after the takeover | Plug it into the second PC. MIDI does not move by itself |
| The second PC does not take over by itself | It must have been ready for ten seconds before. If it did it once already, press Arm again. If somebody closed NyrexVJ on the main PC, take over by hand |

# Show sync and timecode {#sync}

Sync keeps NyrexVJ in time with something else: the DJ program, the players in the booth, a timecode, a second PC. This chapter covers every source for beat and tempo, several PCs in one show, a backup PC, working on a project together and the cue list. Related: [A backup PC for the evening](#backup-pc), [Remote DJs over a stream](#remote-djs), [The show timeline](#timeline).

| You want | Go to |
| --- | --- |
| The beat from a DJ player or DJ program | [Sources and priority](#sync/sync-sources) |
| Tempo with Ableton, Rekordbox or another Link program | [The Link bridge](#sync/link-bridge) |
| Two PCs that show the same | [Network sync](#sync/sync-network) |
| A PC that takes over when the first one dies | [A backup PC for the evening](#backup-pc) |
| Edit a show with friends | [Collaboration](#sync/sync-collab) |
| Clips at fixed times of a timecode | [The cue list](#sync/cues) |

## One beat clock {#sync-clock}

One beat clock drives everything that follows the beat. Settings, Sync chooses where it gets its beat from.

1. Open Settings, Sync. Under Clock source leave Automatic, or choose one source.
2. Look at the state. Locked means that the clock runs with the source.
3. Look at the picture and listen. If the picture is a little early or late, set Latency, from minus 500 to plus 500 ms. Positive values move the beat forward.
4. Does the music reach the audience seconds later than you, for example through a stream? Then use the [Delay](#audio/audio-delay) on the page Audio. It holds the beat of Pro DJ Link, Mixxx and sync plugins back as well.

Automatic takes the best source that is present and goes to the next one when it disappears. The clock corrects small errors gradually, so the picture does not jerk.

![The Sync page of the settings](settings-sync.webp)

## Sources and priority {#sync-sources}

Automatic goes through this table from top to bottom and takes the first source that is present. The page shows Present or Not present for each.

| Priority | Source | Counts as present while | Gives |
| --- | --- | --- | --- |
| 1 | Network | the clock of the master is live | tempo, beat, jumps |
| 2 | Pro DJ Link | a beat packet arrived in the last 2 seconds | tempo, beat in the bar, phase |
| 3 | Mixxx | the script answers and the followed deck plays | tempo, position inside the beat |
| 4 | Timecode | a timecode position arrived in the last half second | position, so phase and bar |
| 5 | Plugin sync | the chosen plugin reports a tempo | what the plugin says it has |
| 6 | Ableton Link | at least one other program is connected | tempo, position inside the bar |
| 7 | MIDI clock | a clock tick arrived in the last second | tempo, phase after a Start |
| 8 | Audio | the audio runs and Sync BPM to audio is on, or Audio is the chosen source | tempo and a nudge towards the beat |
| 9 | Manual | always | tap tempo, the BPM field, Resync |

| State | Meaning |
| --- | --- |
| Free running | No source is present, only the manual clock runs |
| Searching | A fixed source was chosen and has never been seen |
| Acquiring | A source is present, but the clock is not on it yet |
| Locked | The clock runs with the source |
| Lost | A fixed source was there before and is gone |

- The clock takes tempos from 40 to 240 BPM. The tempo of a source outside that range is not followed.
- Sources that know the position in the bar also set the bar start. Switch off Align to the bar start to follow only tempo and beat.
- The clock only jumps when a source says that its position jumped, for example at a start or a timecode jump.

## Timecode {#timecode}

A timecode is a clock that runs with the show, for example from a player or a DAW. It moves the beat clock, the cue list, the Show timeline and the two sources TC second and TC minute.

| Kind | How it arrives |
| --- | --- |
| LTC | As sound on an audio input of its own. Use a line input that carries only the timecode |
| MTC | Over MIDI, on the device that you chose on the Control page |

If both run, LTC is used.

## Setting up timecode {#timecode-setup}

1. Open Settings, Sync, Timecode. For LTC choose the device under LTC input. For MTC choose the MIDI device on the Control page.
2. Start the timecode. The page shows Signal detected and the position.
3. Set the BPM of the song and keep it fixed. The clock turns seconds into beats, so a tempo change in the middle of a show would move every later position.

- 24, 25, 29.97 drop frame and 30 frames a second are read. 29.97 without drop frame shows as 30 and drifts by 0.1 percent. LTC that is played backwards is not supported.
- If the audio device disappears while LTC runs, set the input to Off and back to the device.

## MIDI clock {#midi-clock}

Many DJ programs, drum machines and DAWs can send MIDI clock.

1. Let the other program send MIDI clock to a port that this computer can hear.
2. Choose that MIDI device on the Control page of the settings.
3. Start the other program. The Sync page shows that the clock arrives.

NyrexVJ follows the tempo, and after a Start or Continue also the position in the bar. If you switch it on while the music already runs, the page says Unknown, tempo only. Then stop and start the sender once, or press Resync on the first beat of a bar. When several devices send a clock, NyrexVJ counts only the first one.

## Pro DJ Link {#prodjlink}

Players such as CDJs talk to each other over Pro DJ Link. NyrexVJ can listen to their beats.

1. Connect the PC to the same network as the players.
2. In Settings, Sync tick Listen for Pro DJ Link beats.
3. Leave Follow player on Automatic, or choose the player to follow. The page shows the players it hears, the tempo and the beat in the bar.

NyrexVJ only listens on UDP port 50001 and never announces itself, so it does not disturb the players. It gets the beats, not the title and not which player is the master. If nothing arrives, the firewall probably blocks the port, or the PC sits behind a router.

## StageLinq {#stagelinq}

Tick Listen for StageLinq devices to see which Denon DJ devices are on your network, with their name, version and address. This is only a list. NyrexVJ does **not** get a beat from it, so use MIDI clock or the audio analysis for the tempo of Denon equipment. It listens on UDP port 51337 and sends nothing.

## Ableton Link {#ableton-link}

Ableton Link keeps tempo and beat in time between programs in the same network. The official downloads of NyrexVJ do not contain the Link SDK, because its licence (GPL) does not fit. So they use a small helper program, see [The Link bridge](#sync/link-bridge). The settings are the same for both ways.

| Setting | What it does |
| --- | --- |
| Follow Ableton Link | Joins the Link session of your network. Link counts as a source while at least one other program is connected |
| Beats per bar | The length of the bar in the session. Set the same number as in the other program, usually 4 |
| Send my tempo to Link | Shares your tempo when you change it. Off at first. For a PC that leads the tempo choose a fixed clock source, not Automatic |
| Share play and pause | Links Play and Pause with start and stop of the other programs. Off at first |
| Half and double time | The beat clock runs from 40 to 240 BPM. Automatic follows a slower or faster session at double or half its tempo. Half time and Double time always do, for example 174 BPM at 87. Off ignores such a session |

The page shows whether the clock follows (Locked), the tempo of the session and how many programs are connected.

If another program is not found, check that both PCs are in the same network, that the firewall lets UDP through, and that the Wi-Fi does not block multicast.

To build NyrexVJ with Link yourself, clone the SDK (`git clone --recurse-submodules https://github.com/Ableton/link`) and configure with `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<the folder>`. A program built this way is GPL.

## The Link bridge {#link-bridge}

The Link bridge is a small separate program that joins the Link session for NyrexVJ. It has its own licence (GPL) and its own repository, https://github.com/MarlonXDev/nyrexvj-link-bridge.

### Install it {#link-bridge-install}

1. Open Settings, Sync, Ableton Link and press Install Ableton Link....
2. Read the licence, tick I accept the GNU GPL v2 or later for the Link bridge and press Accept and install. NyrexVJ downloads about 220 KB and checks the file against a fixed checksum.
3. Use Ableton Link is on now. Leave Clock source on Automatic, or choose Plugin sync.
4. Start the other Link program. The page shows the participants and the tempo.

### Good to know {#link-bridge-notes}

- The bridge starts and stops with NyrexVJ. Untick Use Ableton Link to stop it, Remove the Link bridge deletes it.
- It only listens at first. Send my tempo to the plugin and Share play and pause under Plugin sync let NyrexVJ change the session.
- It talks to NyrexVJ on `127.0.0.1` port 20812 only, with a new secret token at every start (Access check: On).
- Update the Link bridge... installs the version this NyrexVJ was made for. Look for a newer Link bridge asks GitHub and offers only signed versions that fit. If a new one stops three times in a row, NyrexVJ goes back to the old one.
- There is a bridge for Windows, Linux and macOS. The start options `--port`, `--quantum`, `--tempo`, `--allow-tempo` and `--start-stop` are described in its README.

> Note: The bridge was tried on Linux with a real Link peer. On Windows and macOS it was built and tested automatically, not with Ableton Live. Check it with your DJ program before the event.

## Mixxx {#mixxx}

Mixxx is a free DJ program. NyrexVJ can follow the tempo and the beat of its decks, over a small script inside Mixxx (2.4 or newer) and a virtual MIDI port.

1. Copy `NyrexVJ-Bridge.midi.xml` and `NyrexVJ-Bridge-scripts.js` from the folder Mixxx of the NyrexVJ download into the controllers folder of Mixxx: `%LOCALAPPDATA%\Mixxx\controllers` on Windows, `~/.mixxx/controllers` on Linux, `~/Library/Application Support/Mixxx/controllers` on macOS.
2. Make a virtual MIDI port. On Windows use a free program such as loopMIDI, on Linux the port `Midi Through`. Do not use the port of your DJ controller.
3. In Mixxx open Preferences, Controllers, choose the virtual port, pick the mapping NyrexVJ Bridge and tick Enabled.
4. In NyrexVJ open Settings, Sync, tick Follow Mixxx and choose the same port under MIDI port.
5. Choose the deck. Automatic follows the deck that is loudest.
6. Play a track in Mixxx. The page changes from Waiting for Mixxx to Following.

- Mixxx only gives the beat, not the bar. Press Resync on the first beat of a bar.
- The sound leaves Mixxx a little after the position it reports. Set Latency until the picture sits on the beat.
- Mixxx crossfader, Mixxx playing and Mixxx cue can be sources of a slot while Follow Mixxx is on. NyrexVJ sends nothing to Mixxx, and Mixxx gives no track title.

## When Mixxx does not connect {#mixxx-help}

The Mixxx block of the page shows a line of advice when it can tell what is missing.

| What you see | What to do |
| --- | --- |
| The port does not open | Check that the port still exists and that no other program has it open, or choose another one |
| The port is open, but nothing arrives | In Mixxx open Preferences, Controllers and check that NyrexVJ Bridge is enabled on this port |
| MIDI arrives, but none from the script | Another device uses this port. Choose the one that the mapping sends to |
| Wrong script version | Copy the two files of this NyrexVJ again and reload the controller in Mixxx |
| Lost, trying again | Mixxx was closed or the controller was switched off. NyrexVJ keeps trying |
| A deck is missing | Reload the controller in Mixxx after you change the number of decks |
| Connected, no deck playing | Load a track and start it |
| A deck plays but has no usable tempo | The track has no beat grid. Analyze it in Mixxx first |

Mixxx diagnostics shows the messages and times, and Copy diagnostics copies them for a bug report. The text contains the name of your MIDI port.

## Plugin sync {#plugin-sync}

A plugin of the category sync.provider can give the beat clock the tempo, the beat position and the play state of another program or device. The Link bridge works this way too.

1. Switch the plugin on in Settings, Plugins, see [Plugins](#plugins).
2. Choose its source in Settings, Sync, Plugin sync, under Sync provider.
3. Leave Clock source on Automatic, or choose Plugin sync.

- The source counts only while the plugin reports a tempo and at least one other participant.
- Send my tempo to the plugin and Share play and pause are off at first and work only when the plugin supports them.
- If the plugin stops answering, the page shows No answer, and the clock goes to the next source without a jump. A plugin that crashes in its own process is started again, at most 3 times a minute.

## Network sync: several PCs {#sync-network}

Two or more PCs that run NyrexVJ can follow one master: beat, tempo, play and pause, timecode, levels, colours, effects, macros, blackout, the deck and the clip that plays on each layer. Use it for a second output, for a computer that carries a heavy layer, or for a backup. A master serves up to 8 followers.

### Set it up {#sync-network-setup}

1. **On the master** open Settings, Sync, Network sync and choose the role Master. Tick Allow other PCs in the network and press Copy key.
2. Allow the UDP port 9030 in the firewall of the master.
3. **On each follower** choose the role Follower, type the IPv4 address of the master, for example `192.168.1.20`, paste the key and press Use this key.
4. Compare the Key check code on both. It is short, safe to read out loud and must be the same on every PC.
5. Wait for In sync. Start a clip on the master, the followers must play it too.

Follow the controls, Follow decks and clips and Follow beat, tempo and timecode decide what a follower takes over. While it follows the controls, its own timeline and cue list are paused.

### The same files on every PC {#sync-network-files}

Media files are not sent with the sync, only names. A follower lists what is different: a clip that only the master has, a cell that holds another clip, a deck that is not in use. A clip whose name differs is not started, so a wrong picture never plays by mistake.

- The safe way is a [show package](#presets/show-packages) on every PC.
- Or press Get the missing media under Missing media from the master. For this the web interface must be on and open to the network on the master.

### When the connection drops {#sync-network-lost}

The follower says Master lost, holding the last state. It keeps the last values and the tempo, and connects again by itself. If the two versions do not match, it shows Clock only (other version) and follows the beat alone.

> Warning: Network sync is signed, but not encrypted. Nobody without the key can join, but someone in your network can read it. Do not show the key on a stream. New key disconnects every follower until it has the new one.

Each PC draws at its own pace, so two outputs can differ by about one frame. It was tested on one computer and with simulated networks, so rehearse with your own PCs.

## Network sync in detail {#sync-network-details}

This is for people who want to know what runs on the wire.

- **Packets.** UDP datagrams of at most 1200 bytes, each with an HMAC-SHA256 tag made with the key. A packet with a wrong tag gets no answer.
- **What is sent when.** Changes at most 30 times a second, the full state every 5 seconds and when a follower asks, the clock every 0.1 seconds, and the names of decks and clips every 5 seconds.
- **The state.** 150 controls (master, layers, colours, effects, macros and blackout), the deck, and for every layer the playing column. Triggers and the tempo field are not among them.
- **The clock.** The follower pings once a second and works out the offset from the quickest answers.
- **A lost master.** After 3 seconds without packets the follower counts it as lost and tries again every 0.5 to 5 seconds.
- **The key** is in the file `netsync_key` in the data folder. It is not part of settings, presets, packages or the log.
- **Traffic.** About 1 to 3 kB a second for each follower.

## How well the clocks hold {#sync-drift}

Two computers never run on exactly the same clock. In simulated runs of ten minutes the beat of the follower stayed close to the master:

| Case | Mean error | Worst error |
| --- | --- | --- |
| No drift, both at 60 frames a second | 1.0 ms | 2.9 ms |
| Follower clock 200 ppm fast | 3.4 ms | 8.2 ms |
| Follower at 30 frames a second, 80 ppm fast | 5.6 ms | 12.5 ms |
| Wireless: 2 to 40 ms delay, 5 percent lost | 3.6 ms | 8.9 ms |
| Bad network: 5 to 120 ms delay, 10 percent lost | 4.4 ms | 14.3 ms |

Two programs on one computer were within 2 to 17 ms on average. Real computers in a real network were not measured. How to do that is in [The measurement protocol](#sync/measurements).

## Hot standby: a backup PC that takes over {#sync-failover}

Hot standby uses two PCs for one show. The **primary** runs the show. The **standby** follows it through the network sync and keeps its picture black. If the primary stops, the standby releases its picture and becomes the master. All steps from the cable to the rehearsal are in [A backup PC for the evening](#backup-pc).

| Setting in Output, Hot standby... | What it does |
| --- | --- |
| Use hot standby | Tick it on both PCs. The network sync must run already |
| Keep the outputs of the standby black | On at first. While the standby waits, its picture is black and it sends no Art-Net, no sACN and no LED pixel data |
| The primary counts as lost after (seconds) | 3 to 60, 5 at first |
| Take over automatically when the primary is lost | Off at first |
| Port as leader | 0 means the port of the primary, right for two PCs |

**Light and LEDs:** set up Art-Net, sACN and the LED pixel mapping on both PCs. The standby sends nothing while it waits, not even a blackout, so it does not disturb the light of the primary. It starts in the moment it takes over, also with a laser that is armed there. Until then Settings, Stage and the window Pixel mapping show Standby (follower). With the option above switched off, both PCs send to the same lights. The text for the VRChat chatbox is held back too, the values for the avatar are not.

### By hand or by itself {#sync-failover-how}

**By hand** press Take over... on the standby, then Take over now. If the primary still answers, the window says so, because both PCs may then send a picture for a moment.

**By itself** the standby takes over only when it was ready for ten seconds before, the primary does not answer for the set time and did not close on purpose, and nothing is wrong on the standby. This happens once. Arm again makes it ready for another time.

When the old primary comes back, it still sends picture and light for up to five seconds. Then it steps down and becomes the new standby, with its picture black and its light outputs quiet. The way back is the same: press Take over... on it as soon as it is ready.

**Offline render:** you can render a video on the waiting standby, its output stays black meanwhile. It takes over by itself only after it was ready for ten seconds again. Do not render on the primary while the show runs. It does not answer then, and a standby that takes over by itself takes that for a failure.

> Warning: NyrexVJ does **not** switch projectors, video cables or streams. A video switcher in front of the projectors, or a source in OBS, has to move to the standby. Without it the audience sees nothing of the takeover. It also decides which picture counts when the network between the two PCs is cut and both think that they lead.

Only two PCs are supported. A takeover does not open output windows, does not start NDI, Spout or a recording, and does not move your MIDI controller, OSC or the web page to the other PC.

## Hot standby: the checks and the numbers {#sync-failover-numbers}

The table Readiness of this PC has eleven checks. One that fails makes the standby Not ready and blocks the automatic takeover.

| Check | Fails when | Warns when |
| --- | --- | --- |
| Connection to the primary | there is no master, or it is not in sync yet | never |
| Same program version | the versions do not match | never |
| Clock | there is no usable offset | the round trip is over 50 ms or the jitter over 15 ms |
| Show state is current | the newest state is older than 1 second | never |
| Clips match the primary | a clip of the master is missing here | another clip sits in a cell, or a deck is not in use here |
| Clip files on this PC | a clip file is missing on the disk | never |
| Same show as the primary | the names of decks and clips differ | the primary does not report them yet |
| Outputs | outputs are wanted and none is open | fewer are open than wanted, or none is wanted |
| Playing clips work | a clip that plays failed to open or to run | never |
| The primary reports no fault | never | the primary reports a fault of its own |
| Session snapshot | never | there is no snapshot yet, or it is older than 150 seconds |

The checks compare names, so two files with the same name and different content pass. Use the same resolution, refresh rate and output mapping on both PCs, or the picture jumps at the switch.

With the lost time set to 3 seconds, a test with two programs on one computer had the standby serving 3.2 to 3.6 seconds after the primary stopped. Last takeover (measured, not promised) shows the numbers of your own PCs. Media, presets, settings and the position of the timeline are not copied to the standby.

## Collaboration: working on a project together {#sync-collab}

Two or more people can edit the same project from their own computers: one builds the decks, another works on the effects, a third writes the cues. It is made for the preparation, not for the show itself.

The **show** is what plays now on your computer. The **project** is what everybody edits: the decks with their layers, effects and modulation, the cues, the LFOs and the transition settings. The active deck, the playing clip, the master, the tempo, the macros and everything about outputs, audio and MIDI stay on your computer.

### Host a session {#collab-host}

1. Open Output, Collaboration... and tick Allow collaboration.
2. On the Users tab type a name, choose Editor or Viewer and press Invite. An Editor can change the project, a Viewer can only watch and take changes.
3. Press Show invitation and send the text to that person in a private message. It works like a password.
4. On the Session tab enter Your name in the session, tick Allow other computers to join and press Start hosting. Allow the port 9040 in your firewall.

Leave the session ends it. On the People tab Remove from the session sends one person out, and Recent events shows who came, left and changed what.

### Join a session {#collab-join}

1. Open the Session tab, type the address of the host and the invitation text, and press Join.
2. Take the shared project into my show is on at first. It replaces your decks that are not live with the shared ones. Save your own show before you join.

### What happens to a change {#collab-changes}

- A change to a deck that is **not** live goes into your show right away. You see it when you switch to that deck.
- A change to the **live** part waits on the Changes tab until you press Take into the show. So nobody can change your picture during a show. This is the option Keep the live deck as it is, on at first.
- Your own changes stay with you until you press Share my changes. Share my changes automatically does it at once.
- If two people changed the same value, both are listed under Clashes to settle. Take theirs or Keep mine decides.
- Undo my last change takes back your own shared changes, never those of others, and Redo brings them back.

The People tab shows who is online and in which deck each person works. If the connection drops, NyrexVJ connects again by itself and merges what happened meanwhile. When the host leaves, the session ends, and everybody keeps what they have.

> Note: Media files are not sent. Every computer needs the same media in the same order, best through a [show package](#presets/show-packages).

## Collaboration: network, TLS and limits {#collab-limits}

### Encryption {#collab-tls}

Encrypt the connection with TLS is on at first. Guests from other computers must use it then, and each invitation carries the fingerprint of the certificate, so the guest's NyrexVJ checks that it really talks to your computer. The line Connection shows Encrypted with TLS on both sides.

TLS needs OpenSSL 3. On Linux it is usually there. On Windows put `libssl-3-x64.dll` and `libcrypto-3-x64.dll` next to NyrexVJ. Without it the session is not encrypted, and the page says so. An invitation with a fingerprint does not work in versions before 0.121.0.

NyrexVJ makes its own certificate. With a certificate of your own enter Certificate file and Key file, both PEM files, and keep the key file to yourself. Use TLS even when the invitation has no fingerprint is for a host behind a TLS proxy with a domain name.

> Warning: Without TLS do not forward the port on a router to the internet. The invitation protects who may join, but everybody on the way can read the project.

### Over the internet {#collab-internet}

| Way | What to do |
| --- | --- |
| VPN | Both computers join the same VPN. The guest types the address that the VPN gives the host |
| SSH tunnel | The guest opens `ssh -N -L 9040:127.0.0.1:9040 you@host.example.org` and joins `127.0.0.1` |
| Cloudflare | The host presses Open the public address under Public address through Cloudflare. NyrexVJ asks before it downloads the helper cloudflared. The guest types the address that appears, for example `some-words.trycloudflare.com`. Close the public address ends it |

With TLS on, guests whose invitation carries the fingerprint talk to your computer through Cloudflare without Cloudflare being able to read the project. Without TLS it can. The address is new every time and can stop at any moment. An own copy of cloudflared can be named in `NYREXVJ_CLOUDFLARED`. The three ways were not tried by the maintainers with a real VPN or the real Cloudflare network.

### Limits {#collab-numbers}

| What | Limit |
| --- | --- |
| People | 8 invited people and 16 connections at a time |
| Wrong sign-ins | Five within a minute lock that address for a minute |
| Changes | 400 a second for each person |
| Project | 1 MiB |

Applying changes from others can cost one frame. The invitations are in the file `collab_users.json` in the data folder, keep it private. After a restart you are in no session.

## The Unreal link {#unreal}

Unreal Engine, TouchDesigner or a game of your own can run next to NyrexVJ and talk to it in both directions.

- **Picture to NyrexVJ.** The other program sends its picture through Spout, and NyrexVJ shows it as a clip, see [Spout input](#live-sources/spout-input). This is for Windows, and both must use the same graphics card. Unreal needs a community plugin for Spout.
- **Music and control data from NyrexVJ.** Tick Send OSC data under OSC output in Settings, Control. In Unreal turn on the built-in OSC plugin, create an OSC server on `127.0.0.1` port 9011 and bind events to the addresses that start with `/nyrex/out/`. The way back is `/nyrex/...` on port 9010, see [OSC output](#control/osc-out) and [OSC input](#control/osc).

The folder `integrations/unreal/NyrexVJ` of the project holds an experimental Unreal plugin with Blueprint nodes for levels, spectrum, tempo and your own values. Copy it into your project, or run `python3 scripts/package_unreal_plugin.py stage --out <folder>` for a clean copy.

> Note: The plugin was never compiled with a real Unreal Engine, so expect compile errors. The recipes for Blueprints are in docs/UNREAL.md.

## Hardware frame lock and genlock {#genlock}

This section is for people with a professional graphics card and a sync board. Everybody else uses the software [frame lock](#outputs/frame-lock).

NyrexVJ does not control a genlock and says so: the line Genlock in Settings, Output always reads Not active, with the reason. The sync board itself is set up in the control panel of the driver.

| Switch | What it does |
| --- | --- |
| Join a hardware swap group | The first open output window joins swap group 1 of the driver. Works on Windows and on Linux with X11 |
| Bind the group to the barrier of the sync board | Also ties it to the other computers on the same sync network. Turn it on on every computer that should swap together |

Both are off at first. The lines Swap group, Frame pacing, Swap sync and Genlock show what the driver answered. If it refuses something, the software frame lock carries on and the log says why. Only one window joins, the other outputs stay on the software frame lock.

Screens with different refresh rates slip against each other whatever the program does. 60 and 59.94 Hz slip by one picture about every 17 seconds. Set the same rate on all screens.

> Warning: Joining a swap group was never tried on hardware that offers it.

## The measurement protocol {#measurements}

If you have the hardware and want to know how well screens or PCs run together, docs/GENLOCK.md describes a protocol. Nothing in it has been run by the maintainers yet, so your numbers help.

- **Several screens on one computer.** Open all outputs, switch on Sync bars and film the screens for 5 minutes with a camera that runs at least twice as fast as they do.
- **Two computers.** Start the master and the follower with `--netsync-report` and `--run-seconds`, for 10 minutes and for 1 hour.
- **Reading the result.** `scripts/genlock_evaluate.py` reads the counters from the camera pictures (`bars`) or the two report files (`netsync`) and says whether they were in step.

## The cue list {#cues}

The cue list fires something at a fixed time of the timecode: a clip, a column, a deck or a value.

1. Let the timecode run, or stop it where the cue should be.
2. Press Add cue. It creates a cue at the current timecode.
3. Choose the action. Every [control target](#modulation/control-targets) is possible. A trigger needs no value, a switch is on or off, a slider takes a value from 0 to 1.
4. Press Test to fire it at once.
5. Tick Run cues. From now on each cue fires once when the timecode passes its time.

Times are written like `00:01:12:05`. After a jump or a gap of more than half a second the cues in between are skipped and counted under Skipped after jumps, so moving through the timecode does not fire everything. The list holds up to 512 cues and is saved in `cues.json` in the data folder. The [The show timeline](#timeline) draws the same list on its ruler.

> Note: Pro DJ Link, LTC and MTC were tested with generated signals, not with every real player or mixer. Test your chain at the venue.

# The show timeline {#timeline}

The show timeline plays a prepared show along a time line. You put clips, sound, effects and columns on tracks like in a video editor, move sliders with keyframes and fire cues at a fixed moment. It is off until you turn it on, and you can use it for one intro only or for the whole evening.

Related: [Show sync and timecode](#sync), [An evening with several DJs](#several-djs), [Macros, LFOs and the beat grid](#modulation), [Build a show and save it](#build-a-show), [More control for big shows](#show-tools)

## What it is for {#timeline-what}

| You want to | Use |
| --- | --- |
| Open the show with a countdown or an intro, without taking a cell | A clip track and a sound track, see [Tracks and blocks](#timeline/timeline-tracks) |
| Fade a layer or the master over a whole song | A lane with keyframes, see [Lanes and keyframes](#timeline/timeline-lanes) |
| Start a clip, a column or a preset at a fixed second | A cue, see [Cues on the timeline](#timeline/timeline-cues) |
| Run everything against the timecode of a DJ or a light desk | The position source, see [Where the position comes from](#timeline/timeline-time) |
| React to something that happens, not to a time | [Event automation](#timeline/timeline-events) |
| Give every song of a DJ set its own looks | [DJ show automation](#timeline/timeline-dj-show) |

![The show timeline with three lanes, keyframes and cues](timeline.webp)

## Turning it on {#timeline-on}

1. Choose Timeline, Show timeline window.
2. Prepare tracks, lanes and cues. You can do this while the timeline is off. An orange line in the window reminds you that nothing runs yet.
3. Tick Run the timeline in the window or in the Timeline menu.
4. Press Play or Space. The state next to the clock changes to Playing.

The tick is remembered. A program that was closed with the timeline on starts with it on.

Timeline, Place the timeline docks the window at the bottom or on the right, or lets it float. The place is saved with the window layout, and View, Reset window layout takes it out again. The menu also has Play the timeline, Stop the timeline and Release hand moves. They stay grey until Run the timeline is on.

## The window {#timeline-window}

| Part | What it does |
| --- | --- |
| Transport | To the start, Play or Pause, Stop, and a button to the end of the last block. Next to it the position and the state, for example Playing, Following the timecode or Timecode lost, holding the position. |
| Release hand moves | Appears with a number as soon as you moved a control that a lane was driving. It gives them back to the timeline. |
| Show length | How long the show is, with 10 min, 30 min, 1 h, 2 h and Fit to the blocks. The area after the end is shaded. A block that you move past the end makes the show longer. |
| Zoom, Fit | Zoom in and out, or show the whole show. |
| Snap | Blocks snap to the grid, to the playhead and to other blocks. Hold Alt while dragging to do the opposite. The list next to it chooses the grid: Seconds, Bars, Beats, 1/2 beat or 1/4 beat, see [A grid in bars and beats](#timeline/timeline-grid). |
| Follow | The view scrolls along with the playhead. |
| Split blocks | Cuts the selected blocks at the playhead. The second part goes on where the first one ends. |
| Add track, Add lane, Add cue | New track with blocks, new lane for one control, new cue at the playhead. |
| Loop | Repeats the region marked on the ruler. |
| Library, Inspector | Show or hide the lists on the left and the values on the right. The lines between the parts can be dragged. |
| Settings | Opens Timeline settings in its own window: look, track height, track colours, snapping, position source, hand moves and the counters. |
| Undo, Redo | Undo for the timeline only. |

Play and Stop are grey while a timecode sets the position and while the timeline is off.

Below the toolbar are the ruler, the cue row, the tracks and under them the lanes. The bar at the bottom scrolls the time.

## Tracks and blocks {#timeline-tracks}

### Build a first track {#timeline-first-track}

1. Click Add track and choose Clip track, Sound track, Effect track or Column track.
2. Open the matching tab of the Library: Clips, Sound, Effects or Columns.
3. Drag an item onto the track, or double-click it to put it at the playhead. When there is no fitting track yet, one is made.
4. Drag the block to its place. Drag its left or right edge to change its length.
5. Move the mouse over a clip, sound or effect block. Two white handles appear at the top corners. Drag the left one to the right for a fade in and the right one to the left for a fade out.
6. Click a block to see all its values in the Inspector.

If the block does nothing, look at [What can go wrong](#timeline/timeline-trouble).

### What each block does {#timeline-blocks}

| Track | What a block does |
| --- | --- |
| Clip track | Plays a clip of the Library on the layer of its track while the playhead is inside. It takes no cell of the grid: it uses a free column outside the shown grid and leaves it at the end. The clip always shows the picture that belongs to the position, see [Blocks follow the playhead](#timeline/timeline-follow). |
| Sound track | Plays the sound of a clip from the Library and shows its waveform. [Clip sound](#video/clip-sound) has to be on. |
| Effect track | Puts an effect into a free slot of a layer or of the master for as long as the block lasts. Layer 0 is the master. |
| Column track | Presses a column of the deck where the block begins. Its clips follow the position for as long as the block lasts, after that they run on as ordinary clips. |

A clip or sound block takes the length of the file. Blocks on one track never overlap. Clips and effects that a block put in are not saved with the show and are not a step of the undo history.

### Blocks follow the playhead {#timeline-follow}

A block belongs to the position of the timeline. When you click into the ruler, drag the playhead, use the loop, or when a timecode jumps, the clip shows the picture of that moment. A pause of the timeline holds the clip and silences its sound.

- **Your hand wins.** Start another clip on that layer, and it stays until the next block of the layer.
- **Two tracks on one layer:** the block that started last is shown.
- **A locked layer** starts nothing.
- **A cue** presses a clip or a column only once. What it starts runs on its own.

> Note: The same video in two blocks at the same time, on two layers and at two different places, stutters live. Use a copy of the file for the second block. An [offline render](#recording/record-offline) has no trouble with it.

### A clip that starts in the middle {#timeline-clip-start}

Clip start in the Inspector says from which second of the clip the block plays. Example: a song has its drop at 1:30, so type 90. When you drag the left edge of a block, the content stays where it is and Clip start moves along. The sound of a block can be cut the same way.

### A grid in bars and beats {#timeline-grid}

When your show follows a song, let the blocks snap to its beat instead of to seconds.

1. Choose Bars, Beats, 1/2 beat or 1/4 beat in the list next to Snap.
2. A field for the tempo appears. Type the tempo of the song with a double click, or drag it.
3. Move the playhead to the first beat of the song, right click the ruler there and choose First beat here.
4. The ruler now counts bars: `5` is the start of bar 5, `5.3` its third beat.

Blocks, keyframes, cues, fades and the loop snap to these lines. The keys `,` and `.` move the selected blocks by one step of the grid. More is in the Settings of the timeline, section Grid: Beats per bar, First beat and Use the current tempo.

> Tip: Set the tempo before you place the blocks. Changing it later moves only the lines, not your blocks.

### Edit blocks {#timeline-block-edit}

| Do this | What happens |
| --- | --- |
| Shift or Ctrl and click | Adds a block to the selection or takes it out |
| Drag a frame over an empty place | Selects every block inside |
| Drag a selected block | Moves all selected blocks, also to another track of the same kind |
| Double click an empty place of a track | Adds a block there, you pick what it plays |
| Right click a block | Name, colour or Use the track colour, Split at the playhead, Duplicate after it, Copy, Playhead to the start of the block, Delete block |
| Right click an empty place | Add a block here, Paste here, Move the playhead here |
| Replace... in the Inspector | Puts another clip, effect or column into the block and keeps its place |

At the head of a track the eye switches the track off, the lock keeps its blocks in place and the X deletes it. A double click on the name renames it. A right click has more:

| Entry | What it does |
| --- | --- |
| Layer (0 = master), colour | Where the blocks of the track play, and their colour |
| Give all blocks the track colour | Takes back single colours |
| Add a block at the playhead | You pick what it plays |
| Select all blocks of this track | For moving or copying the whole track |
| Move the track up, Move the track down, Duplicate the track, Delete track | Changes the order and the number of tracks |

### How the blocks look {#timeline-look}

Settings in the toolbar opens Timeline settings:

| Setting | What it does |
| --- | --- |
| Track height | Small, Medium or Large |
| Show fades on the blocks, Show the length on the blocks | Draws the fades and the length |
| Stripes inside the blocks, Show a preview inside the blocks | Easier to tell apart, or a small picture of the clip |
| Show counters | A line below the window: jumps, cues fired and cues skipped |
| Snap blocks to the grid, the playhead and other blocks | The same as Snap in the toolbar |
| Grid, Beats per bar, First beat, Use the current tempo | The grid of [bars and beats](#timeline/timeline-grid) |
| Scroll along with the playhead | The same as Follow |
| Track colours | One colour for each track |

A timeline holds up to 16 tracks with 512 blocks each.

### What can go wrong {#timeline-trouble}

| What you see | Do this |
| --- | --- |
| Nothing moves at all | Tick Run the timeline, then press Play. |
| A clip block stays dark | The layer needs a free column outside the shown grid. Make the grid smaller or use another layer. |
| An effect block does nothing | The layer or the master needs a free effect slot. |
| The sound block shows Sound file missing | Put the file back into the media folder. |
| The sound block is there, but you hear nothing | Switch on Clip sound in Window, Clip sound. |
| A lane says Moved by hand | Press Release on the lane. |
| Cues do not fire | Tick Run cues in Settings, Sync. |

## Mouse and keys {#timeline-keys}

The keys work while the timeline window has the focus and you are not typing. Elsewhere Space is still Tap tempo, and Ctrl+Z and Ctrl+Y still undo the composition. All of them can be changed in Settings, Shortcuts, only Ctrl+Shift+Z and Escape are fixed. The Inspector lists the keys that are set now when nothing is selected.

| Key | What happens |
| --- | --- |
| Space | Play or pause |
| Home | Stop and go to the start |
| End | Go to the end of the last block |
| Left, Right | Playhead 1 second back or forward |
| Shift+Left, Shift+Right | Playhead 10 seconds back or forward |
| Up, Down | Playhead to the previous or next edge of a block |
| Ctrl+K | Split the selected blocks at the playhead |
| Ctrl+A | Select all blocks |
| Ctrl+C, Ctrl+X, Ctrl+V | Copy, cut, and paste at the playhead |
| Ctrl+D | Duplicate the selected blocks after themselves |
| Delete or Backspace | Delete the selected blocks, keyframe or cue |
| Comma, Period | Move the selected blocks one grid step left or right |
| M | Add a cue at the playhead |
| N | Snap on or off |
| Equal, Minus, F | Zoom in, zoom out, show the whole show |
| Ctrl+Z | Undo |
| Ctrl+Y or Ctrl+Shift+Z | Redo |
| Escape | Clear the selection |

| Mouse | What happens |
| --- | --- |
| Click or drag on the ruler | Moves the playhead |
| Shift and drag on the ruler | Marks the loop |
| Right click on the ruler | First beat here, Set loop start here, Set loop end here, Clear the loop, Move the playhead here, End the show here |
| Mouse wheel | Scrolls the time |
| Shift and wheel, or the wheel over the track names | Scrolls the tracks |
| Ctrl and wheel | Zooms around the pointer |
| Drag with the right or the middle button | Moves the view |

## Lanes and keyframes {#timeline-lanes}

A lane moves one control over time. It is a curve with keyframes.

1. Click Add lane and pick the control, for example the opacity of layer 2. The search field filters the list.
2. Double click the lane where the movement should begin. That sets a keyframe with this time and value.
3. Set a second keyframe where it should end.
4. Drag a keyframe to move it. Shift keeps the value, Ctrl keeps the time.
5. Right click a keyframe to choose Linear, Smooth or Hold.

| Shape | Handle | What it does |
| --- | --- | --- |
| Linear | Diamond | Goes straight to the next keyframe |
| Smooth | Circle | Eases in and out |
| Hold | Square | Keeps the value until the next keyframe |

The shape belongs to the keyframe where it starts and applies up to the next one. A right click on a keyframe also has Delete keyframe. A right click on the lane has Add keyframe here and Add keyframe at the playhead. It takes the value that the control has now and works only while the timeline is on.

## What a lane can do {#timeline-lane-rules}

A lane can move any control of the Control page that has a value: the opacity of a layer, the position, size and rotation of a clip, a layer, a group or the master, the master level, an effect value, a macro, a colour control, the light master or a switch such as Blackout. The list is the one in [Control targets](#modulation/control-targets).

- **One lane per control.** A control that already has a lane is grey in the list.
- **Triggers are cues.** Clips, columns, decks and presets have no value to follow. Put them on the cue row.
- **The tempo cannot be a lane**, because the beat clock and its sources own it.
- **Switches** flip at the keyframe whatever its shape. They count as on from one half up.
- **Generators, shader and ISF clips:** their controls are in the list too, as Layer 1 / Source / Parameter 1 and so on. They count in the order of the Clip window. The controls of an ISF filter are effect values.

The tick at the left of a lane mutes it, the X removes it. The status says what is going on:

| Status | Meaning |
| --- | --- |
| Following | The timeline writes the control |
| Muted | The lane is switched off |
| Moved by hand | You took over, press Release to give it back |
| Waiting | Nothing to write at this moment |
| Not available | This program does not have the control. The lane is kept, nothing is written |

Limits: 32 lanes, 2048 keyframes per lane, 16,384 keyframes in all, times up to 24 hours.

## Position, loop and hand moves {#timeline-position}

- **Position:** click the ruler to move the playhead. With a timecode the position follows the timecode instead.
- **Loop:** hold Shift and drag on the ruler, then tick Loop. Without a marked region Loop makes one of 8 seconds from the playhead. Exact times are in Timeline settings, Loop start (s) and Loop end (s). The shortest loop is 0.05 seconds.
- **Hand moves:** move a slider yourself and the timeline lets go of it. Release hand moves gives everything back.

A loop repeats only while the timeline runs on its own transport, never with a timecode. Cues inside the loop fire on every pass.

## Where the position comes from {#timeline-time}

The position comes from one place at a time. Timeline settings, Position source decides:

| Choice | What happens |
| --- | --- |
| Automatic | Follows a timecode when there is one, otherwise Play and Stop. This is the start setting. |
| Timecode only | Waits for a timecode and shows Waiting for timecode until one comes. |
| Own transport only | Ignores a timecode. |

Timecode means LTC, MTC or the network, see [Timecode](#sync/timecode). While it runs, Play and Stop are ignored.

When the timecode is lost decides what happens in a gap. Hold the position keeps the place and waits, that is the start setting. Keep running on its own transport carries on from there. When the timecode comes back, the position jumps to it.

A change of more than half a second between two frames counts as a jump. The cues in between are skipped and not fired in a burst. Lanes do not skip: they take the value of the new position at once.

The timeline has no clock of its own. Without a timecode it runs on the beat clock and stands still while the program is paused.

## Cues on the timeline {#timeline-cues}

The cue row shows and edits the normal cue list of Settings, Sync, see [The cue list](#sync/cues). There is only this one list.

- **Add:** press M or Add cue for a cue at the playhead, or double click an empty place of the cue row. Then pick what the cue does.
- **Move:** drag the diamond.
- **Test or delete:** right click the diamond, Fire this cue now or Delete cue.

Cues fire only while Run cues is ticked in Settings, Sync. The timeline settings tell you when it is not. Up to 512 cues fit in the list.

With a timecode the sync system fires the cues, on the own transport the timeline does. It is never both. A PC that follows another PC in the network sync pauses its timeline and its cues.

## Hand moves and who wins {#timeline-hand-moves}

Your hand always wins, whether you use the mouse, MIDI, OSC or the web page. The lane shows Moved by hand and stops writing. How long a hand move wins in Timeline settings has two choices:

| Choice | When the lane takes over again |
| --- | --- |
| Until the next keyframe segment | When the playhead reaches the next keyframe, or after a jump. This is the start setting. |
| Until I release it | Only when you press Release on the lane or Release hand moves. |

When several things write the same control in one frame, the order is: your hand, then the DJ show, then the event rules, then the timeline. One exception: a rule stays away from a control as long as a lane that is not muted holds it, also after Stop.

Your hand move is never recorded as a keyframe.

## Undo and redo {#timeline-undo}

Edits of tracks, lanes, keyframes and cues have their own history of up to 64 steps. Two things to know:

- An undo in the timeline also puts the cue list back to that step. Changes you made in the cue table of Settings, Sync in between can get lost that way.
- What a lane writes into a layer or an effect is not a step of the normal undo. Ctrl+Z outside the timeline leaves such a value alone.

## Saving {#timeline-save}

You do not have to save. Tracks, lanes and the loop go into `timeline.json` in the data folder half a second after the last change, and again when the program closes. A crash while writing leaves the old file whole.

- **Presets do not carry the timeline.** Loading a look does not change your lanes.
- **A show package can carry it.** Tick Pack the timeline when you make the package. When you import one, your own timeline is replaced only with Also replace my timeline, after the next start. See [Show packages](#presets/show-packages).
- **A damaged file** is kept as `timeline.json.damaged`. The log says so and the timeline starts empty.

The format and the settings names are in docs/TIMELINE.md of the project.

## Limits, cost and what was not tried {#timeline-limits}

Switched off, the timeline costs nothing you could measure. The largest set of lanes (32 lanes with 512 keyframes each) took about 6 microseconds per frame on the build machine.

Not there yet: play, stop and seek from MIDI, OSC or the web page, several named timelines, recording hand moves into lanes, and keyframes in beats instead of seconds.

Not tried by the developers: a show of several hours, real LTC and MTC sources, real sound cards for the waveform and a DAW as the source. Run your show once from start to end before the evening.

## Show notes {#show-notes}

Window, Show notes opens a text window for the composition. Write down the running order, the names of the DJs, cues for the light desk or anything you must not forget. The notes are saved with the composition, so they also travel with a show package.

The window counts the characters, and Clear empties it. A note can be up to 64 KiB long, which is far more than a few pages of text.

## Clip clock {#clip-clock}

Window, Clip clock opens a large clock for one layer that you can read from a distance. It shows the name of the clip, the time in big numbers, a bar for the whole length, the length of the clip and the time of day.

- The list at the top picks the layer. Selected layer follows the layer you selected.
- Remaining shows the time that is left instead, with a minus. In the last 10 seconds the numbers turn red.
- A clip without a fixed length, such as a shader or a camera, shows the time since it started.
- The clock follows the in and out points and the speed of the clip, also backwards.

## Event automation {#timeline-events}

Event automation lets rules react to something that happens and then move a control. Two examples: when the kick pushes a macro above one half, switch a layer off two beats later. When the timecode is lost, set the master level to a safe value. The rules reach the same controls as MIDI, OSC and the timeline. They are off until you turn them on.

### Your first rule {#events-first}

Most rules are one sentence: when this happens, do that. The section Rules at the top of the window is made for them. This one shows the [emergency picture](#master/emergency-picture) when the stream of a DJ drops out:

1. Choose Timeline, Event automation....
2. Press Add a rule... and choose A live source drops out.
3. A list of all controls opens. Type emergency and click Emergency picture.
4. In the column Then choose On.
5. Set Run the rules to Live. As long as the rules are off, an orange line reminds you.

Each row is one rule, with When on the left, Then on the right and an X to remove it. When offers a list with a live source, a time or a number of seconds where the rule needs it. Undo and Redo below take back changes of the rules only.

Some rules for an evening:

| When | Then |
| --- | --- |
| At a time of day, 23:59 | The column with the countdown |
| A live source is back | Emergency picture, Off |
| The sound is silent, 20 seconds | The column with the logo of the club |
| The drop in the music | The column with your best look |
| Every few minutes, 5 minutes | Next column |
| Another DJ starts | A macro of your light, for example a bright welcome |

> Tip: Not sure yet? Set Run the rules to Dry run. Then nothing is moved, and the window only lists what would happen.

The mode is remembered. A program that was closed in Live starts in Live again. A rule without a chosen control does nothing and does not disturb the others.

### What can start a rule {#events-when}

| Group | Events |
| --- | --- |
| Time | At a time of day, Every few minutes, A jump in time, Timecode found, Timecode lost |
| Stream, Recording, DJ | The stream starts, stops or fails, the recording starts, stops or fails, A live source drops out, A live source is back, Another DJ starts |
| Music | Every beat, Every bar, A beat from the audio, A snare from the audio, A hi-hat from the audio, A build-up in the music, A breakdown in the music, The drop in the music, The sound is silent, The sound is back |
| Other | A control changes, The rules start |

The sound counts as silent below about -48 dB, or when an input that worked before is gone. How the drop is found is in [Snare, hi-hat, build-up, breakdown and drop](#audio/music-events). A live source is a camera, NDI, Spout or a network stream that plays on a visible layer. It counts as dropped out after two seconds without a picture, and one that was only just opened gets 20 seconds to connect first. You can pick one, or leave it at Any live source.

### Rules with several steps {#events-nodes}

A rule that has to wait, to count or to compare is built from nodes. They are below, under All nodes, and the simple rules stand there too. This one starts a column two beats after the kick has pushed a macro above one half:

1. Click Add a node... and choose Event. Set Fires when to A control changes and pick the macro.
2. Add a Compare with is greater than and 0.5, and pick the first node as its input.
3. Add a Delay of 2 beats behind it.
4. Add an Action behind that and pick the column.
5. Watch the log in Dry run, then set Run the rules to Live.

| Node | What it does |
| --- | --- |
| Event | Starts a chain with one of the events from the table above. For a control you choose whether Anyone, By hand or From the timeline counts. Shortest gap (seconds) merges events that come faster and keeps the newest value. |
| Compare | Passes an event on when its value is greater than, less than, at least, at most, equal to or different from a number. |
| Condition | Combines two switches. Result is on when Both are on, At least one is on, Exactly one is on or The switch is off. It fires when its result changes. |
| Delay | Passes an event on later, after seconds or beats. Beats stand still while the clock is paused. A jump in time throws waiting events away. |
| Gate | Lets events through only while a switch is on. Let events through while the switch is off turns that around. |
| State | Remembers: a Latch stays on until it is reset, a Toggle flips with every event, a Counter fires on every n-th event (2 to 64). |
| Action | Moves a control: Set a value, Pass the value on or Switch over. A trigger is fired. Call a web address sends a GET request, for example to a light in a home automation system. |

An action can run for events with a value from one half up, for the others, or always. A rule may not move the tempo.

The window shows the same nodes as a List and as a Canvas. A node with a problem is marked red or yellow. Debug view counts the events of every node and shows the last value and how long ago it came.

> Tip: The rule most people want: an Event The drop in the music, and an Action that fires the column with your best look. Run it as a Dry run through a few tracks first.

### Working on the canvas {#events-canvas-tools}

The canvas is the same for the rules, for the [geometry graph](#creator/geometry-graphs) of the Clip Creator and in most points for the [node effect editor](#nodes).

| You want to | Do this |
| --- | --- |
| Keep it tidy | Snap lets nodes stick to a grid, `Alt` moves freely. Arrange the nodes sorts them |
| Have more room | Fold Mode and Status away in the window of the rules, or make the window larger. The canvas stands below them |
| Find your way | Overview shows a small map in the corner, click or drag in it. Show everything fits the view |
| Find a node | Find, type a part of the name and press `Enter` |
| Put a node in between | Double click a wire, or drop a loose node on it |
| Switch a rule off without deleting it | Right click a node, Bypass, or `Alt+B`. The first input then goes straight on. A bypassed event never fires, and a bypassed action does nothing |
| Copy a part | Draw a box around it, `Ctrl+C` and `Ctrl+V` |

### Who wins {#events-wins}

Your hand wins, then the timeline, then the rules. The log says why a rule did nothing:

| Line | Meaning |
| --- | --- |
| Blocked by the timeline | A lane holds the control |
| Blocked by a hand move | You moved the control. Give controls back hands it to the rules again |
| Already at the value | The control has the value already |

What a rule writes never starts an event, so a rule cannot start itself.

### Limits and the stop {#events-limits}

- A rule set has up to 64 nodes, and chains are up to 16 nodes long.
- At most 16 controls change per frame, at most 256 delayed events wait, and 400 events per second pass.
- What does not fit is counted under Dropped because of limits. When that goes on for two seconds, the rules stop with Stopped: too many events. Look for two rules that feed each other, then press Start again.
- A rule with a loop, a missing input or a control that does not exist does not run. The others go on. The list of problems names the node.

A PC that follows another PC in the network sync pauses its own rules.

The rules are saved in `events.json` in the data folder. They are not part of presets or show packages. A damaged file is kept as `events.json.damaged`. Details are in docs/adr/0066 of the project.

## DJ show automation {#timeline-dj-show}

DJ show automation follows a DJ set. Every song gets a trigger that you choose, and a cue set: a list of controls that move on certain beats, counted from the start of the song. It is off until you turn it on.

> Note: NyrexVJ does not recognise music. A song starts because you press its button, because its trigger arrives, because the title of the track matches or because the timecode is inside its window. A similar tempo never starts a song, it is only shown as a hint.

### Set up a set {#dj-show-first}

1. Choose Timeline, DJ show automation.... The window has the tabs Live, Sets and Log.
2. On Sets click New set, then Add song. Type a name.
3. Click Add cue set. Go through the song and add cues with Add cue at this beat: a beat, a control and a value.
4. Pick the cue set for the song.
5. Give the song a trigger, see the table below. Learn a MIDI or OSC message waits for the next message of your controller. Add OSC trigger, Add title trigger and Add timecode window make one that you type.
6. Look at the checks under the lists. They name songs without a trigger, double triggers and cues on missing controls.
7. On Live choose it as the Active set and set Run the show to Dry run. Start the songs and watch the Log.
8. Set Run the show to Live.

The mode and the set are remembered. A program that was closed in Live starts in Live again.

### Triggers for a song {#dj-show-triggers}

| Trigger | How it works |
| --- | --- |
| MIDI | A note, a program change or a controller from value 64 up, on one channel or any channel |
| OSC | An address, for example `/show/song1`. A message with the value 0 does nothing |
| Timecode window | From one second to another of the timecode |
| Track title contains | Starts when the title of the playing track contains your text. Upper and lower case do not matter |
| Button | Every song has a button on the Live tab |

A song has up to four triggers.

The track title comes from a text file or from OSC. Many now playing tools for DJ software write the current track into a file. Enter that file under Track titles, and NyrexVJ reads its first line once per second. By OSC, send the title as text to `/nyrexvj/dj/title`. A script or a DJ far away can also send it over the [web interface](#control/web-api) with `PUT /api/v1/title`. Pro DJ Link gives only beats and tempo, and StageLinq gives nothing to the DJ show.

`{title}` in a [text clip](#generators/text-live) shows the same title on the screen.

### When a song starts {#dj-show-start}

- **At the next bar line:** the song waits for the next bar of the beat clock and counts its beats from there. When the clock cannot be used, or the wait would be longer than 30 seconds, it starts at once.
- **Right away:** the song starts the moment it is chosen.
- The song that already plays is not started again. Use the command Restart song for that. A second song within half a second is ignored, so a bouncing pedal does no harm.
- **Launch clips and columns at the exact beat** (on at the start) lets a cue land on its own beat. Without it a cue follows the launch quantize like your hand and can come up to a bar later.

### Commands {#dj-show-commands}

Each command has a button on Live. On Sets, Add command: learn a trigger gives it a MIDI or OSC trigger of its own, for example a pedal for the next song.

| Command | What it does |
| --- | --- |
| Next song, Previous song, Restart song | Move through the set |
| Hold | Writes nothing more. Cues that come due are skipped |
| Resume | Writes again |
| Give hand moves back | The show may move the controls again that you moved |
| Manual only | Songs start only from buttons and commands |
| Automatic again | Triggers and timecode count again |

### Your hand and the show {#dj-show-hand}

Move a control that the show has moved and the show leaves it alone. It takes it back when you press Give hand moves back or when the next song starts. Tick Keep hand moves across songs until given back when you want to keep it longer. A cue that starts a clip or a column is never blocked.

### When the beat clock is gone {#dj-show-lost}

The cues carry on with the last tempo for the time in Hold after the clock is gone (s), 20 seconds at the start. After that the state shows Held: the clock is gone, and cues that come due are skipped, never played late. Carry on without the clock goes on with the free running clock. When the clock is back, the show finds its place again without a burst of late cues.

When the DJ jumps far in a track, the cues in between are skipped. A jump back plays them again from there.

### Limits and saving {#dj-show-limits}

There is room for 16 sets. A set holds up to 64 songs, 32 cue sets with 256 cues each and 16 commands. A cue may not move the tempo. A set can be exported to a file and imported again. An import gets a free name and is never switched on by itself.

The sets are saved in `djshow.json` in the data folder. They are not part of presets or show packages. A damaged file is kept as `djshow.json.damaged`. The Log is empty again after you close the program. Details are in docs/adr/0070 of the project.

# More control for big shows {#show-tools}

This chapter collects the tools that help when a show gets bigger: windows that watch over the evening, clips and columns that run by themselves, and more ways to put a control under your fingers. You need none of them for a first show. Pick the one that solves your problem.

Related: [The show timeline](#timeline), [Control: MIDI, OSC and the web page](#control), [An evening with several DJs](#several-djs), [Checklists: before and during the event](#event-checklists)

## What is where {#show-tools-list}

| You want to | Go to |
| --- | --- |
| See the output, a layer or the crossfader in a small window of its own | [Monitors](#show-tools/monitors) |
| Know which column comes next and when | [Show schedule](#show-tools/show-schedule) |
| Check everything once before doors open | [Pre-show check](#show-tools/preshow-check) |
| Reach any window or setting by typing its name | [Find an action](#show-tools/find-action) |
| Let the columns change by themselves | [The column autopilot](#show-tools/column-pilot) |
| Let one video lead all the others | [Shared playhead](#show-tools/shared-playhead) |
| Jump to fixed spots in a video | [Cue points](#show-tools/cue-points) |
| Put a key of the keyboard on any control | [Keys on controls](#show-tools/keys) |
| Let any slider move by itself | [Animations on any control](#show-tools/animations) |
| Keep a mood and go back to it softly | [Looks](#show-tools/looks) |
| Start songs by their title | [Triggers for a song](#timeline/dj-show-triggers) |

## Windows for the show {#show-windows}

All of these are in the menu Window, sorted by topic. They are normal windows: move them, dock them or put them on a second screen. The complete list of the menu is in [Window](#tour/menu-window).

| Window | What it is for |
| --- | --- |
| Timecode | The running timecode in big numbers, with its source |
| Level meter | Level, bass, mid and high of the sound with peak marks. The quickest look when nothing reacts to the music |
| Pre-show check | A list of the things that go wrong most often, see [below](#show-tools/preshow-check) |
| Multiview | The program, the preview, every layer with the name of its clip and every open output with its mapping, as tiles. `F9` |
| Scopes | Histogram, vectorscope and waveform of the output or of one layer, to see clipped whites and wrong colours |
| Show schedule | Columns with a planned time, see [Show schedule](#show-tools/show-schedule) |
| Find a clip in all decks | Searches every deck, see [below](#show-tools/find-clip) |
| Undo steps | Go several steps back or forward at once. Up to 64 steps are kept, playing a clip is not a step |
| Messages | The last 20 messages of the program with their time |

### Pre-show check {#preshow-check}

Window, Pre-show check shows one line for each point, with OK or an orange !:

- media files that are missing
- output windows that are open
- the audio input
- free disk space, OK from 5 GB
- the frame rate of the interface, OK from 50
- Blackout. If it is still on from the sound check, you see it here
- the timecode, when one arrives

Open it once when the room is still empty. What else to look at is in [Checklists: before and during the event](#event-checklists).

### Find an action {#find-action}

`Ctrl+Shift+P`, or Edit, Find an action..., is the quickest way to anything in the program.

1. Type a word, for example strobe, output or language. A part of the word is enough.
2. Choose with the arrow keys and press `Enter`.

It finds all windows, the panels of the main window, the pages of the settings, single settings, and switches and triggers such as a column or the blackout. A single setting opens on its page and is marked for about two seconds. The English names work in every language.

### Find a clip in all decks {#find-clip}

1. Choose Window, Find a clip in all decks and type a part of the name. The name that you gave a cell counts too.
2. Click a result. That only selects it, the picture does not change.
3. Switch live to deck, the button at the top, brings the deck with that clip on air, with the normal transition.

### Locking the interface {#lock-interface}

View, Lock the interface... asks for a PIN of at least 4 digits. After that mouse and keyboard do nothing until somebody types it. The output, MIDI, OSC and the web interface keep running. Good when you leave the desk and curious guests stand next to it.

### Exporting a show overview {#show-overview}

File, Export a show overview writes the layers, clips, columns and notes as a web page and as a table into the folder `exports` of the data folder. Print it for the desk or send it to the light technician.

### Make a QR code {#qr-code}

1. Choose Window, Make a QR code and type a link, for example your Discord invite.
2. Pick the size: 512, 1024 or 2048 pixels.
3. Press Save to the media folder. The code is now a clip in the Library.
4. Put it on a layer above everything else and scan it with your phone before the show. Leave White on black off when a phone does not read it.

### Draw on the output {#draw-output}

Window, Draw on the output opens the output picture with a pen. Draw with the left mouse button. Colour, Line width and Fade out are at the top; with 0 a line stays until you clear it. Undo line takes back the last line.

> Warning: The drawing is part of the output, the recording, Spout and NDI while this window is open. Close the window and it is gone from the picture.

## Monitors {#monitors}

There are two kinds of monitor windows:

| Kind | How to open it | What it can show |
| --- | --- | --- |
| Monitor 1 to 4 | Window, Monitors | The composition, the selected clip, crossfader side A or B, the crossfader mix, one layer, one layer group or a finished output with its slices and mapping |
| Preview monitor, up to 4 | Output, New preview monitor | The output, the preview, the selected layer or a route |

You pick the picture in the list at the top of each monitor. Output 1 with mapping to Output 4 with mapping also work for a virtual screen that has no window of its own, so you see on your own screen what the projector shows.

Every open monitor costs a little graphics time. Close the ones you do not look at.

## Show schedule: columns with a planned time {#show-schedule}

1. Right click the header of a column and type a time next to Planned time, for example 21:30.
2. Do this for every column that has a fixed time, such as an intro, a countdown or a special show. For the DJs themselves the [line-up](#line-up) is the better place.
3. Choose Timeline, Show schedule....

The window shows the clock, how early or late the last column started, a countdown to the next planned column and a table of the whole evening. Start it now fires the next column.

At the planned time decides what happens by itself: Do nothing, Ask me with a question at the top of the window, or Start by itself with a countdown. Notice before and Not later than work as in [Start by the clock](#line-up/lineup-time). At first nothing starts by itself.

A planned time belongs to the column of one deck, so every deck has its own plan. The window lists the columns of all decks. When the next one is on another deck, the button is called Switch the deck and start: it changes the deck first and then starts the column.

## The column autopilot {#column-pilot}

The column autopilot starts one column after another on all layers. It keeps the picture moving while you are away from the desk.

1. Open the Clip window and the section Column autopilot.
2. Tick Play the columns by themselves.
3. Pick the Order: Next, Previous, Random, Random, not the same or Random, each once.
4. Pick Change after: Seconds, Beats, or a clip of the column that has to play once, for example Longest clip or Clip of one layer. A column without a video uses the beats.
5. Leave Start again after the last column on for an endless run.

Rules per column sets for single columns what comes next (Next, Previous, First, Last, Random, Go to column or Stay) and how long they stay. A length of 0 uses the time above.

Every layer group has a Column autopilot of its own in Master, Groups. It plays only the layers of its group.

## Shared playhead: one clip leads the others {#shared-playhead}

Use this when several videos belong together, for example three parts of one wide picture.

1. Choose Window, Shared playhead.
2. Pick the Lead layer.
3. Move, pause or loop the clip on that layer. All other layers follow it.

Moving the playhead works when the lead clip is a video. With nothing on the lead layer the layers run on their own.

## Where a clip plays and clips that keep playing {#clip-target}

These two settings are in the Clip window, section Transport.

| Setting | What it does |
| --- | --- |
| Plays on | Own layer plays the clip where it is. Selected layer and First free layer put a copy into an empty cell of that layer for as long as it plays. Good together with Piano. Without an empty cell the clip plays on its own layer |
| Persistent on every deck | The clip stays in its cell on every deck where that cell is empty, and it goes on at the same spot when the deck changes |

A clip that plays as a copy says in the Clip window that it is a guest from another layer. It goes away when it stops.

## Cue points {#cue-points}

A video clip has eight cue points under its play head in the Clip window.

- Click an empty one to set it at the current spot.
- Click a set one to jump there.
- Right click to move it, to remove it or to tick Pause here.

With Pause here the clip stops at this spot when it plays forward and waits. Go on with Continue in the Clip window or with the control Layer / Continue after a pause mark.

MIDI, OSC and DMX reach the points as Layer / Cue point 1 to 8, also for the selected layer.

## Clips that follow timecode {#clip-timecode}

The clip jumps to the spot that matches the timecode and plays on from there.

| Setting in the Clip window | What it does |
| --- | --- |
| Follow timecode | Timecode 1 is the timecode of the Sync window (LTC, MTC or network). Timecode 2 is a second LTC input that only drives these clips |
| Starts at timecode | The timecode at which the clip begins. Now takes the one that runs at this moment |
| Delay in frames | Moves the clip against the timecode, to make up for a projector or an LED processor |

To run the whole show on a timecode, use the [timeline](#timeline/timeline-time).

## Tracks and blocks on the timeline {#tracks}

Tracks for clips, sound, effects and columns are described in [Tracks and blocks](#timeline/timeline-tracks).

## Starting songs by track title {#dj-titles}

A song of the DJ show can start when the title of the playing track contains your text. How to set it up is in [Triggers for a song](#timeline/dj-show-triggers).

## Keys on controls {#keys}

You can put any key of the computer keyboard on any control, without a MIDI controller.

1. Open Settings, Control and the section Keys on controls.
2. Press Add a key, then press the key you want.
3. Choose the control in the list next to it. You can type a part of its name.
4. Pick the mode.

| Mode | What the key does |
| --- | --- |
| Press | Fires the control |
| Toggle | Switches it on and off |
| Hold | On while you hold the key |
| Set value | Sets one value |
| Mouse X, Mouse Y | Moves the control with the mouse while you hold the key |

The column Value has two numbers: the right one counts when you press, the left one when you let go or press a second time. Right click the mode to put a key on one key page only. The numbers 1 to 8 above the list and the control Key page change the page.

Take a key that is still free. When it is orange in the list, it is already a shortcut and does both: `B` on a control also switches the blackout. Rest the mouse on it to read which shortcut it is. [The keyboard picture](#interface/keyboard-picture) shows which keys are free. The keys do nothing while you type into a field, and while an editor is in front only those with `Ctrl` or `Alt` and the F keys work.

## MIDI modes and feedback colours {#midi-modes}

Each MIDI mapping has a mode. Right click the mode for more settings.

| Mode | Use it for |
| --- | --- |
| Automatic | Knobs set the value, keys press. Use velocity makes the value follow how hard you hit |
| Toggle | Every press switches between on and off |
| Hold | On while the key is held |
| Set value | A press sets one fixed value |
| Endless knob | Relative encoders without an end stop |
| Step through | Every press starts the next of several targets. After the right click you add up to 32 and choose the order |

The colours for the lights of the controller (Empty, Loaded, Playing, Waiting) can be set per mapping. All devices as the input lets the mappings listen to every MIDI controller.

## Animations on any control {#animations}

An animation moves a control by itself: opacity, speed, colour, transform, switches, the crossfader and more.

1. Choose Window, Animations.
2. Search a control in the field at the top and click it.
3. Pick the source, for example Beats, and how long one run takes.
4. Set the range and the curve, and when it starts: all the time, with the clip, when the show is loaded or when a column is triggered.

It works like the [animation of an effect value](#effects/effect-animation), with the same sources, and can also follow the mouse. The controls of a generator or a shader clip are in the list too, as `layer/1/source/1` to `16`, and the position, scale and rotation of a layer. Phase lock keeps it on the beat grid. An animation writes its control in every frame, so moving the slider by hand has no effect until you remove the animation.

## Looks: keep a mood and fade to it {#looks}

A look remembers the opacity, the colours, the positions, the effect values and the [light, glow and fog of 3D clips](#clip-window/scene-look) for all layers, groups and the master, but no clips. One click takes you there softly, over seconds or beats. So you can go from the calm mood of the opening to the red of the peak time and back, whatever clips play.

1. Set the picture as you like it.
2. Open Window, Looks and press New look. Type a name and press `Enter`.
3. Change the picture and store a second look.
4. Click the first one. The picture goes there, and the bar in the button shows how far it is.

Below the buttons are the settings of the look that you clicked last. But a click always fades there at once. To set up a look only, right click it and close the menu again.

| Setting | What it does |
| --- | --- |
| Time, Beats | How long the way takes, up to 20 seconds or 32 beats. At first it is 2 seconds, at 0 the picture jumps. A new look takes the time of the last one in the row |
| Ease in and out | Starts and ends softly |
| What it changes | Leave out kinds of values or whole layers. Opacity also covers speed, blend mode, bypass and solo, Position also the camera and the light of 3D clips |

- A right click has Rename, Overwrite, Colour, Move left, Move right, MIDI learn and Delete.
- Looks belong to the show and work on every deck. They always change the deck on air, also while you prepare another one. They change effect values only where the same layer has the same effect.
- **Blend of two looks** appears as soon as there are two. Choose both and move the fader between them, like a crossfader for moods.
- Switches and blend modes change in the middle of the way. A control that you move while a look runs stays where you put it.
- What is no longer in the show, for example a removed effect, is left out and listed under the look.
- Undo takes a look back in one step.

Looks are `look/1` to `look/64`, with `look/next`, `look/previous` and `look/blend`, for MIDI, OSC, keys, the Stream Deck, the timeline and rules. A show holds up to 64. In a [collaboration](#control/control-collab) they are not shared.

## Knobs for groups and clips {#knob-scopes}

A knob of the Dashboard can belong to the project, a deck, a layer, the master, a layer group or a clip. Knobs of a group or a clip also show at the top of that group or clip. See [Settings of a knob](#modulation/dashboard-settings).

## Copying effect chains {#copy-chains}

The buttons above an effect rack work on the whole chain:

- Copy effects takes all effects with their values, names, colours and animations.
- Paste effects replaces the effects of another layer, a group or the master with them.
- Add effects puts them into the free slots and keeps what is there.

## The Text effect and ten more effects {#more-effects}

The Text effect writes a text over the picture. A `|` starts a new line. Everything about it is in [The Text effect](#effects/text-effect), and all effects are listed in [Effects](#effects/effect-ref).

## Composition with 16 bit per channel {#deep-compose}

Dark gradients and slow fades show steps because a normal picture has only 256 levels per colour. Settings, Video, Colour, 16 bit per channel composition blends layers, groups, decks and fades in 16 bit pictures, and the picture for the outputs is 16 bit as well. It needs twice the graphics memory for these pictures. Spout, NDI and recordings stay 8 bit.

[Layers in linear light](#color/color-linear) is a separate setting. Both can be on at the same time.

## Outputs: snapping, keys and corners {#output-tools}

The output editor has some helpers for exact work:

- Points snap to a grid and to other slices.
- Draw a frame around several mask points, move them with the arrow keys and remove them with Delete.
- Corners from the input area and Input area from the corners copy one shape to the other.
- Black background makes a slice cover what lies under it, also where its picture is transparent.
- Is key hides the slice and uses its picture as a mask for the slices under it.

See [Slices and picture area](#outputs/slices) for the basics.

## DMX: colour channels, ranges and ArtPoll {#dmx-more}

Fixture profiles know channels for cyan, magenta, yellow, amber and luminance, and a gamma for the colour channels. Every DMX input mapping has a range of its own. NyrexVJ answers ArtPoll, so a lighting desk finds it on the network. See [LED pixel mapping](#stage/pixelmap) and [DMX input](#control/dmx-in).

## NDI cameras {#ptz}

An NDI source that offers camera control shows Camera control (PTZ) in the Live window: Camera pan, Tilt, Zoom, focus with Auto focus, and presets that you save with a right click.

## Recording only the sound {#sound-only}

Record only the sound in the Recording window writes the sound of the recorder into a WAV file, without a picture. You choose the source of the sound in Settings, Audio. See [Sound](#recording/record-sound).

## Defaults and small helpers {#defaults}

Settings, General, Defaults sets what new clips and layers get. Cells that are already filled keep their settings.

| Setting | What it does |
| --- | --- |
| Loop mode for new clips | Loop, Ping-pong, Once, hold last frame, Once, then disappear or Random jumps |
| Start mode for new clips | Restart, Continue, Pick up or Relative pick up |
| Trigger style for new clips | Normal, Toggle or Piano |
| New clips play on | Its own layer, the selected layer or the first free layer |
| Clip start delay | Every clip starts this far into its own time line, to make up for a slow controller or long cables |
| Ask before quitting | Off closes the program at once, for fixed installations |
| Blend mode for new layers | The blend mode of every new layer |
| Tempo nudge | How much the nudge buttons change the tempo while you hold them |

A `#` in the name of a layer becomes its number. Ten colour looks, such as NyrexVJ Warm, are in the LUT list from the first start.

## Thumbnails, REST and your own web page {#web-more}

- `GET /api/v1/clips/{n}/thumbnail` gives the thumbnail of a clip, `POST /api/v1/clips/import` imports files.
- MCP has the tool `import_files` for AI assistants.
- A folder `web` in the data folder with an `index.html` is served under `/custom/`, for your own control page. See [A web page of your own](#control/web-own).

## Limits {#show-tools-limits}

Not tried by the developers with real hardware: NDI cameras with camera control, a second LTC input, a lighting desk that sends ArtPoll, and the lights of every MIDI controller. Test these with your own gear before the evening.

<!-- part: Creating own things {#create} -->

# Your own clips and 3D scenes {#own-content}

Your own logo, your own video, a text, a model: this page brings each of them into the grid and says what to watch for so that they run smoothly. Related: [Video and image clips](#video), [The Clip Creator](#creator), [Text, particles and effect chains](#generators).

## Which way for what {#own-which}

| You have | Do this |
| --- | --- |
| A video or a picture | Drag it onto the window, see below |
| A folder with videos | Drag the whole folder onto the window, it becomes a deck, see [A whole folder as a deck](#clip-grid/drop-folder) |
| A folder of pictures | Several files at once, then As a slideshow |
| Numbered pictures from Blender or After Effects | Copy their folder into the media folder. It becomes one clip, see [A folder of numbered pictures](#video/image-sequences) |
| A name or a title | Creator, Text and particles... |
| A .glb or .gltf model | Drag it onto the window, it becomes a clip |
| An idea in 3D | [The Clip Creator](#creator) |
| A short film with a logo that should cover a change | [A video as a transition](#decks/video-transitions) |
| Lyrics or a text that follows the beat | [Lyrics on the beat](#generators/text-lyrics) |
| A shader from the web | [Your own shaders](#shaders) |

## Bring in videos and pictures {#own-video}

**Before.** Videos need the FFmpeg libraries once, see [Setting up FFmpeg for video](#install/install-ffmpeg).

1. Drag the files from the file manager onto the NyrexVJ window. They are copied in the background, and a message names each file that was added.
2. Open the Library and press the filter Media.
3. Drag your clip onto a cell and click the cell to start it.
4. In the Clip window set the Loop mode under Playback, and the In and Out point if you need only a part.
5. If the picture does not fill the output, change Fit mode under Clip transform to Fill.

**So that videos run smoothly**

- 1920 x 1080 is enough for most screens. 4K costs four times the work.
- H.264 runs on nearly everything. For many videos at once or for playing backwards HAP is better. The [batch converter](#video/batch-converter) makes HAP files out of a whole folder.
- A loop is clean when its last picture fits the first one. If not, use Loop crossfade in the Clip window.

## A logo with a transparent background {#own-logo}

1. Save the logo as PNG with transparency, about 1000 pixels wide. White or light works best on moving pictures.
2. Drag it onto the window and put it on the top layer.
3. Leave the blend mode on Normal. Add makes it glow and a black part disappears.
4. Make it smaller with Scale and move it with Position X and Y under Clip transform.
5. Let it live a little: in the window Layer, Audio reactivity, choose Kick and Scale with an amount of 0.1.

## A text {#own-text}

1. Open Creator, Text and particles....
2. Type the text, choose a font and the size, and an animation if you like.
3. Values in curly brackets are filled in live, for example `{time}` for the clock or `{countdown 22:00}`, see [Text clips](#generators/text-clips).
4. Type a name under Save and press Save as clip. The clip is in the Library.

## A 3D scene {#own-scene}

1. Open Creator, Start from a template and pick a scene that is close to your idea.
2. Click an object. The gizmo moves, turns or scales it: `G`, `R` and `S` switch between them.
3. Add objects with `Shift+A`. Your own .glb models are in the list as well.
4. Give the object a material on the right, for example Chrome or Neon, and under Audio a reaction, for example the bass on the scale.
5. If other layers should be visible behind it, switch on the transparent background in the scene settings.
6. Save with `Ctrl+S` under a name. The scene appears in the Library under the filter Scenes and can go into any cell.

> Tip: Keep models below about 200,000 triangles and textures at 2048 pixels. The Clip window shows both under the model information.

## If it does not work {#own-trouble}

| What you see | What to do |
| --- | --- |
| Load failed on a video | FFmpeg is missing, or the file is damaged. Test it in a player |
| A file is skipped when you drop it | A picture or a model is larger than 256 MiB. Save it smaller. Videos may be up to 512 GiB |
| A click on the clip in the Library does nothing | One click only selects. Double click it, or drag it onto a cell |
| The logo has a black box | The file has no transparency. Save it again as PNG with alpha |
| The model is black | It has no light. Open the scene in the Clip Creator and add one |
| It stutters with your video | Convert it to HAP or make it smaller, see [When it stutters](#stutter) |

# The Clip Creator {#creator}

The Clip Creator builds your own 3D scenes from shapes, models and lights. Everything in a scene can move with the music, and the result is one `.nyxclip` file that you can play like any clip and give to others. If you know Blender, the tools and many keys will feel familiar.

Related: [3D models](#models), [Your own clips and 3D scenes](#own-content), [The 3D camera in the Clip window](#clip-window/clip-scene), [Your own shaders](#shaders)

## What it is {#creator-what}

![The Clip Creator with a sphere, the object list and the material settings](creator.webp)

### Your first scene {#creator-first}

1. Choose Creator, New 3D scene. A ball with a light is already there.
2. Press `Shift+A`, choose Mesh, Torus. The new ring is selected.
3. Drag one of its arrows to move it. `R` gives you rings to turn it, `S` handles to scale it.
4. On the right under Material pick a Preset, for example Chrome or Neon.
5. Under Animation tick the first row. The ring spins.
6. Under Audio set a row to Kick and Size. With Simulate audio ticked the ring now jumps with a demo beat.
7. Under Scene, camera and sky tick Transparent background when layers below should show through.
8. Choose File, Save, then File, Use as clip. The scene lands in the selected cell of the grid.

Creator, Start from a template opens one of the built-in scenes instead. That is the quickest way to something good looking.

## Menus, workspaces and areas {#creator-layout}

| Part | What is there |
| --- | --- |
| File | New, Open with the templates and your scenes, Save, Save copy, Use as clip |
| Edit | Undo, Redo, Duplicate, Delete, Delete with everything inside |
| Add | Mesh with 14 shapes, Text, Geometry graph, Model from the library, Glass prism model, Light. `Shift+A` opens the same menu at the mouse |
| Select | All, None, Invert, Children, Parent |
| Object | Put the selection into the active object and Take out of the parent, Hide selected, Reset position, Reset rotation and Reset scale, Put on the floor, Move to the middle, Mirrored copy on X, Row of copies..., Show only the selection |
| View | Grid, Snap, Wireframe, Snap steps, the fixed views, playback, Simulate audio, Free camera, Use this view as the clip camera |

Two workspaces sit next to the menus:

- **Layout** shows the list of objects on the left, the preview in the middle and the values of the selected object on the right.
- **Shading** shows the preview on top, ready Material presets and all material values below it, and World with the scene, the cameras and the sky on the right.

Drag the lines between the areas to change their size. The preview always keeps its 16:9 picture.

Under the preview are the playback buttons, the time, the vertices, triangles and graphics memory of the scene, and warnings. With Free camera on you look around freely. With it off the preview plays with the camera of the scene, as your audience will see it. With Simulate audio off the preview uses the sound of the program.

## Moving, turning and scaling in the preview {#creator-gizmos}

The four buttons at the top left of the preview pick the tool. They work while Free camera is on.

| Tool | Key | How to use it |
| --- | --- | --- |
| Select | `Q` | Click an object or a light. Drag on empty space to orbit |
| Move | `G` | Drag the red (X), green (Y) or blue (Z) arrow. A point light can be moved too |
| Rotate | `R` | Drag along the red, green or blue ring |
| Scale | `S` | Drag a handle for one axis, or the white box in the middle for all |

- Arrows and rings follow the axes of the scene, not those of the object.
- With Snap on you move in steps. Hold `Ctrl` while dragging to get the opposite for this one drag. View, Snap steps sets the size: 0.05 to 1 for moving and scaling, 5 to 90 degrees for turning.
- One drag is one step for Undo.
- The mouse wheel zooms. The middle or right mouse button orbits at any time, also over an object.
- Click an axis of the small cross at the top right to look along it. `Home` puts the view back to the start.

In the list on the left the eye hides or shows an object. The buttons above it add, duplicate, delete and move up or down.

## Objects, materials and animation {#creator-objects}

### Material {#creator-material}

| Value | What it does |
| --- | --- |
| Material type | Standard PBR, Glass refraction or Custom GLSL, see [Glass and materials of your own](#creator/creator-glass) |
| Preset | Ready looks such as Matte, Plastic, Rubber, Metal, Chrome, Gold, Glass and Neon |
| Color, Metallic, Roughness | The basic look. Low roughness is shiny |
| Glow color, Glow strength | Makes the surface shine by itself. With a strength of 3 to 6 and [Glow](#creator/creator-look) switched on, the light spills over the edges |
| Picture | Shows a video, a live input or the layers below on the surface, see [A picture on an object](#creator/creator-screens) |
| Wireframe, Line width | Draws only the lines of the shape |
| Texture, Normal map, Glow map | Pictures on the surface |
| Opacity | Below 1 the object is translucent |
| Double sided | Also draws the inside of the shape |
| Follow the layer colors | The object takes the colours of the layer it plays on. One scene can then be recoloured with one click |

A model keeps the materials of its file until you choose another type.

### Movement {#creator-movement}

Animation has two rows per object. Each has a tick and a kind:

| Kind | What it does |
| --- | --- |
| Spin | Turns around X, Y or Z |
| Bob | Goes up and down |
| Orbit | Flies in a circle |
| Pulse | Grows and shrinks |
| Sway | Swings from side to side |

Speed runs from -8 to 8 turns per second. With **In time with the beat** it counts turns per beat instead: 0.25 is one turn in a bar of four beats.

### Copies {#creator-copies}

- **Repeat** under Transform makes 2 to 64 copies of an object. In a ring you set the Ring radius, in a line the Spacing. The copies belong to the object and share its values. Offset per copy lets them move one after another.
- **Row of copies...** in the menu Object makes up to 32 separate objects. Set Copies and the Step from one to the next, then press Make the copies.

Take the tick from Counts for camera framing for a large floor or background, so that the camera frames only the objects that matter.

### Reactions to the music {#creator-music}

Under Audio each object has four rows with a source, a target and an amount.

- **Sources:** Bass, Mid, High, Level, Kick, Beat, or one of eight bands from deep to high. Beat follows the beat clock, so it also works with tap tempo and without sound.
- **Targets that move the shape:** Size, Twist, Lift, Inflate and Ripple.
- **Targets that change the look:** Glow, Colour shift (0.33 turns red into green), Roughness, Texture shift X and Y, and the glass values.
- Several rows on the same target add up.
- A light has rows for its intensity, and the camera has rows too, see [Cameras and sky](#creator/creator-cameras).

Settings, Performance, 3D scenes, Music moves 3D materials turns the material targets off when a scene gets too heavy.

### Objects inside objects {#creator-parents}

Drag an object onto another one in the list, or pick it under Parent. The child then moves, turns, scales and reacts together with its parent. Objects nest up to 8 levels. Delete moves the children up one level, Delete with everything inside takes them along.

### Lights {#creator-lights}

A scene has up to eight lights. Add, Light offers three kinds, and the list Type changes one into another later:

| Kind | What it is good for |
| --- | --- |
| Directional light | Shines on everything from one side, like the sun. Direction (towards the light) says where it comes from |
| Point light | A lamp in one place. Move it with Position or with an arrow of the Move tool |
| Spotlight | A stage light with a cone. Points at says where it shines |

Color and Intensity set how it looks. Under Audio a light gets up to four reactions to the music, so it can flash with the kick. The sky adds soft light from all sides, see [Sky, background and transparency](#creator/creator-background).

A **spotlight** has more:

- **Angle** from 4 to 150 degrees, and **Softness** for the edge of the cone. The preview draws the cone of the selected light. When you move it with the handles, it keeps shining at the same point.
- **Light beam** makes the light visible in the air. 0 is off, 1 is normal, 4 is the most. A scene draws four beams. It works without fog and looks best over a dark background.
- Light gets weaker with the distance, so a spotlight needs a high intensity. 20 to 100 is normal.

**Casts shadows** is there for directional lights and spotlights. One directional light and two spotlights can cast a shadow at the same time, the first ones in the list win.

**Lights in the models:** when a model in the scene brings lights of its own, Add, Light lists them. The light is copied, and its brightness is fitted to the scene.

## Look of the scene: edges, glow, shadows and fog {#creator-look}

Click the scene at the top of the object list to see these values. New scenes start with smooth edges, glow, a shadow and a little dark fog. Scenes from older versions keep their look, everything is off there until you switch it on.

| Setting | What it does |
| --- | --- |
| Smooth edges | Off, 2x, 4x or 8x. 4x is a good start |
| Glow | Bright places shine over their edges. Strength and Radius set how much and how far. Threshold 1 leaves lit white surfaces alone, lower values let everything bright glow |
| Shadows | Resolution from 512 to 4096 and Softness. 0 is a sharp edge. They only show when a light of the scene casts shadows |

### Fog {#creator-fog}

Tick Fog and set Color and Density. Start says how far from the camera it begins, and Height lets it lie on the ground: 0 fills everything. Both are measured in half scene sizes. A black fog lets far things fade into the dark, which makes a stage look deep.

Fog also fills the background. With a transparent background only the objects get foggy.

> Tip: Glow, beams, shadows and smooth edges cost graphics power. NyrexVJ lowers them by itself when a frame takes too long, see [3D scenes](#performance/perf-3d).

## A picture on an object: build an LED wall {#creator-screens}

Your 3D stage can play the show. A video, a camera, NDI, Spout, a stream, a shader, a text or the layers below appear on the surface of an object.

1. Choose Add, Mesh, Cube and make it flat, for example Scale 3.2, 1.8 and 0.1.
2. Under Material open the list Picture. Choose **Layers below**, or type into Search a clip and pick one.
3. Set Shown as: **LED wall** shines by itself in the exact colours of the picture. **Color** is paint on the surface and needs light. **Both** does the two together.
4. Choose the Fit mode: Fill, Fit or Stretch. The program knows the shape of the surface.
5. Set the Brightness. Above 1 the wall glows, when Glow is on. To let it pulse with the music, use an Audio row of the object with the target Glow.
6. If a model shows the picture the wrong way round, tick Mirror left/right or Mirror up/down.
7. Save the scene and put it on a layer above the layers it should show.

| Good to know | |
| --- | --- |
| Layers below | The mix of all layers under the layer of the scene. In the Clip Creator a test pattern stands in for it |
| Several pictures | Up to four different ones in a scene. The same clip on many objects counts once |
| A video that also plays on a layer | Runs in step with that layer. Otherwise it loops by itself |
| A model | The picture goes on all material slots or on one, see Material slot |
| Round shapes | The middle of the picture faces the front. Turn the object to turn the picture |
| Not possible | A 3D scene or a [clip list](#library/clip-lists) as the picture, and layers at or above the layer of the scene |

A missing clip leaves the wall dark, and the clip window says why.

### The ready-made stage {#creator-club-stage}

The Library has the 3D scene **Club Stage Mesh**: a stage with LED walls and four spotlights that follow the bass and the kick.

1. Play a video on layer 1.
2. Play Club Stage Mesh on layer 2, with the blend mode Normal. The walls show your video.
3. To make it yours, choose Creator, Start from a template, Club Stage Mesh, move things around and save it under a new name.

Without a layer below the walls stay dark.

## 3D text {#creator-text}

Choose Add, Text. The name of your event can stand on the stage as a solid object.

| Setting | What it does |
| --- | --- |
| The text field | Up to 256 letters in several lines. Live values work as in [text clips](#generators/text-live), for example `{time}`, `{title}` or `{countdown 22:00}` |
| Font | The same list as for text clips |
| Depth, Bevel | How thick the letters are and how much their edges are cut |
| Horizontal alignment, Line spacing, Letter spacing | The layout. Left, Center and Right also decide in which direction a text grows that changes |

One line is as high as a new cube. Everything of a material works on it: chrome, glass, glow or a picture.

## Tools and keys for objects {#creator-tools}

The keys work while the Clip Creator has the focus and you are not typing. You can change them in Settings, Shortcuts, in the group Clip Creator.

| Key | What happens |
| --- | --- |
| `Q`, `G`, `R`, `S` | Select, Move, Rotate, Scale |
| `Shift+A` | Add menu at the mouse |
| `Shift+Alt+1`, `Shift+Alt+2`, `Shift+Alt+L` | Add a cube, a sphere, a light |
| Ctrl or Shift and click | Select several objects |
| `A`, `Alt+A` | Select all, select nothing |
| `Ctrl+C`, `Ctrl+V` | Copy, paste |
| `Shift+D` or `Ctrl+D` | Duplicate |
| `Ctrl+R` | Rename |
| `X` | Delete |
| `H`, `Alt+H` | Hide the selection, show everything |
| `Slash` | Show only the selection, again shows everything |
| `Ctrl+P`, `Alt+P` | Put into the active object, take out again |
| `Shift+F`, `Shift+C` | Put on the floor, move to the middle |
| `Ctrl+M`, `Alt+D` | Mirrored copy on X, row of copies |
| `Period`, `Home` | Frame the selection, reset the view |
| `Alt+1`, `Alt+3`, `Alt+7`, `Alt+0` | Front, side, top, through the scene camera |
| `Shift+Z`, `Shift+G`, `Ctrl+Shift+S` | Wireframe, grid, snap |
| `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S` | Undo, redo, save |

## Glass and materials of your own {#creator-glass}

3D objects can be made of glass that bends and splits the picture of the layers below them, and they can use a material shader that you write yourself.

### Glass over a video {#glass-over-video}

1. Put a video clip on layer 1.
2. Put the 3D scene Glass Prism Mesh from the Library on layer 2 and leave its blend mode on Normal.
3. Play both. The prism and the ball show the video bent and split into colours, and around them the video stays as it is.
4. Open the Clip window of the scene. Under Glass, Glass refraction and Glass dispersion make every glass of the scene bend and split more or less (0 to 2, 1 leaves the glass as it was made). MIDI, OSC, DMX and the timeline can move both.
5. To make your own, open the scene in the Clip Creator, select an object, set Material type to Glass refraction and choose a Glass preset: Clear Glass, Crystal Prism, Rainbow Dispersion or Frosted Glass.
6. Turn on Make the background transparent if the Clip Creator offers it. With a coloured background the glass shows only its own scene.

> Tip: In the Clip Creator there is nothing below the scene, so the glass shows a test pattern there. The video appears behind the glass once the scene plays on a layer above it.

### The glass values {#glass-values}

| Value | What it does |
| --- | --- |
| Index of refraction | How strongly the glass bends the picture: 1.0 is air, 1.5 window glass, 2.4 diamond. |
| Refraction strength | How far the picture behind moves. 0 shows it straight through. |
| Dispersion | Splits red, green and blue like a prism. |
| Edge reflection | How much of the sky the glass reflects where you look at it flat. |
| Tint and Transmission | The colour of the glass and how much light gets through. |
| Frost | Blurs the picture behind like frosted glass. |

Under Audio, an object has the targets Glass refraction, Glass dispersion, Edge reflection and Tint strength, so the bass can split the colours or the beat can push the refraction.

### Your own material shader {#glass-shader}

- Set Material type to Custom GLSL and choose a Shader file. Material shaders are .glsl files in the shaders folder whose first line is // nyrexvj-material 1.
- New shader from the glass copies the built-in glass into a new file and opens it in the Shader editor. The Shader editor also has the templates 3D material: glass and 3D material: rim glow.
- The sliders and colours of the shader appear under the material. Shader value A and B under Audio move the first two of them.
- When a shader has a mistake, the Clip Creator shows the line and the message, and the object keeps the last version that worked, or the standard material. The show does not stop. Reload reads the file again.
- How to write one is in SHADERS.md on GitHub, under 3D material shaders.

### Models, presets and music {#glass-more}

- A 3D model keeps its own materials (Original glTF material) until you choose another type. Material slot puts the new material on all slots or on one slot only, and only on this copy of the model.
- Add, Glass prism model (example .glb) writes a small glass prism into the models folder and adds it to the scene.
- Save as preset keeps the material type, the glass values and the shader with its values under a name. Saved presets puts one on the selected object.
- The Browser lists the same presets under Presets, 3D material presets, next to the four glass presets. A click puts one on the objects selected in the open Clip Creator, Undo takes it back.

### What the glass cannot do {#glass-limits}

- The glass bends a picture of the screen, not the 3D world. It sees the layers below its layer, and in a group or on a bus only the layers there.
- Objects of other layers in the same shared 3D world, other glass objects and see-through objects behind the glass are not seen through it.
- On a moved, scaled or cropped layer the picture behind is a little out of place, and other blend modes than Normal mix the video in twice.
- Light that bends off the screen takes the colour at the edge, and the back of the glass is not traced.
- The glass was only tried on a computer without a graphics card, not on Windows, macOS or a real graphics card.

## Cameras and sky {#creator-cameras}

Click Scene, camera and sky in the list to see these values. A scene can hold up to eight cameras. A click on a name plays that camera.

### Cut between cameras {#creator-cuts}

1. Press New or Duplicate under Cameras and place each camera with Distance, Height angle, Start angle, Field of view and Orbit speed. Use this view as the clip camera takes over what you see in the preview.
2. Set Cut (beats), for example 8. The clip now cuts between all cameras every 8 beats. With 0 it stays on the one you picked.
3. Shot length (beats) gives a single camera its own length. 0 uses Cut (beats).
4. Glide into the next camera above 0 lets the camera travel instead of jump. 1.00 uses the whole shot for it. The curve is Smooth or Linear.

Every camera also has Height sway, which moves it slowly up and down, Roll, which tilts it, and Move X, Y and Z, which shift it. Reset camera in the menu View puts the free camera of the preview back.

Cuts and glides follow the beat clock, so they also work with tap tempo and MIDI clock.

### Music on the camera {#creator-camera-music}

A camera has audio rows as well. A value of 1.00 means:

| Target | Movement |
| --- | --- |
| Zoom | Closer to the scene |
| Orbit | 90 degrees around the scene |
| Tilt, Roll | 45 degrees |
| Field of view | 30 degrees wider |
| Move X, Y, Z | Half a scene radius |

### Cameras from a model {#creator-model-cameras}

When a model in the scene has cameras, they are listed under Cameras in the models. Use camera and the name adds one with its field of view. It keeps the place it has at rest: an animation of that camera is not played, and it does not follow the model.

### Sky, background and transparency {#creator-background}

Sky and exposure sets the colours of the sky, the horizon and the ground, and the Sky brightness. The sky lights the scene and shows in shiny objects. Tick **Sky as background** to see it behind the objects too. It then covers the layers below, so use it on the lowest layer. Exposure makes the whole scene brighter or darker.

| Setting | What it does |
| --- | --- |
| Transparent background | Leaves the background out, so the layers below show through |
| Background color | Fills the background when it is not transparent |
| Scene opacity | Fades the whole scene and is saved in the clip |
| Translucent objects | How see-through objects are drawn over each other. Sorted per object is the start setting. Try Sorted per object, stable order when objects flicker while the camera turns. Weighted blended, no sorting suits many crossing objects, the picture is then an approximation |

Output windows, Spout, NDI and live recordings have no transparency: there you see a transparent scene over black. Only an offline render keeps it, see [Transparency in a render](#recording/offline-alpha).

### On the layer {#creator-camera-layer}

In the Clip window a scene clip has Camera orbit, Camera tilt and Camera field of view. They add to the camera of the scene and can be moved by MIDI, OSC, the web page and lanes of the timeline.

The Clip window also has [Light, glow and fog](#clip-window/scene-look) for a scene that plays.

Settings, Performance, 3D scenes, Camera moves in 3D scenes turns glides, roll, shot lengths and these camera controls off. Cuts and Zoom keep working.

## Shared 3D worlds {#shared-worlds}

Normally every 3D layer draws its own scene and the upper layer covers the lower one. In a shared world the layers stand in one room, so their objects hide each other where they overlap, whichever layer is on top. Every layer keeps its own animation, effects, blend mode and opacity.

1. Put scene clips on two or more layers and play them.
2. Open the Clip window of each clip and set World under Shared 3D world to the same world, 1 to 4.
3. The lowest visible layer owns the world: its camera, lights, sky, fog, glow, shadows and smooth edges count for all. Objects of the other layers get shadows but cast none.
4. Place the other layers with World position X, Y and Z, World turn and World size. Size 1 fits a layer to the size of the owner.

Position and turn can be moved by MIDI, OSC, the web page, macros and the timeline.

Good to know:

- A see-through surface blends only with objects of its own layer.
- A hidden layer, a scene that is still loading and a layer with another resolution than the owner draw on their own.
- Only the owner uses its camera and Zoom.
- The older built-in scenes keep their own lights.
- Settings, Performance, 3D scenes, Shared 3D worlds turns all of this off.

An example with a preset is in `docs/examples/shared-3d-world` of the project.

## Geometry graphs {#geometry-graphs}

A geometry graph builds a shape in small steps: start with a shape, roughen it, twist it, repeat it in a ring and let the music swell it. It is a graph of its own and not the node editor for effects.

### Build one {#geometry-first}

1. Choose Add, Geometry graph. You get a rock made of five nodes: Primitive, Subdivide, Noise, Material and Output. When the scene has a graph already, the object uses that one, and New graph gives it one of its own.
2. Change something in the list of nodes: another shape in Primitive, more Levels in Subdivide, more Amount in Noise.
3. Press Add node at the bottom and choose Instance. It takes the last node before the Output as its Input. Choose Ring under Pattern.
4. Unfold Output and choose the Instance as its Input. Now twelve rocks stand in a circle. Remove node takes a node away again.
5. Look at the line above the list. It shows vertices, triangles and instances.

Open the canvas shows the same nodes with connections, comments, search, copy and paste, see [Working on the canvas](#timeline/events-canvas-tools). Duplicate graph makes a copy to try something out, Delete graph removes the graph.

In the canvas, the button **Examples** has three ready graphs: Crystal Ring, Twisted Tower and Asteroid Field. An example replaces the nodes of the open graph, and Undo brings them back.

### The nodes {#geometry-nodes}

| Node | What it does |
| --- | --- |
| Primitive | The start, one of the built-in shapes |
| Subdivide | Splits every triangle, 1 to 4 levels. Each level makes about four times as many |
| Transform | Moves, turns and scales. A negative scale mirrors |
| Noise | Pushes the surface in and out: Amount, Frequency, Octaves (1 to 4), Seed. Works best after Subdivide |
| Twist | Turns the shape around the vertical axis, more the higher it is |
| Merge | Joins two shapes |
| Instance | Repeats the shape as Ring, Line, Grid or Scatter, up to 1,024 times. Merge has to come before it, and it cannot be repeated again. Size variation makes the copies different in size, Seed gives another arrangement |
| Material | Colour, Metallic, Roughness and glow for the result |
| Audio | One music reaction, up to four per graph |
| Output | The end. There must be exactly one |

The shape is worked out once when the scene loads, so the music does not build it again. The music can only use reactions that the shader can do, such as Size, Glow, Twist, Lift, Inflate and Ripple.

### Limits of a graph {#geometry-limits}

A graph has up to 48 nodes, 200,000 vertices and 1,024 copies, and draws at most 4,000,000 triangles per frame. Every copy is drawn one by one, so use a simple shape for many copies. When a graph is over a limit, runs in a loop or has no Output, the object is left out, a message names the node and the rest of the scene plays.

Settings, Performance, 3D scenes, Geometry graphs turns them off for scenes that load from then on. An example is in `docs/examples/geometry-graph` of the project.

## Templates, saving and using {#creator-save}

| Command | What it does |
| --- | --- |
| Save (`Ctrl+S`) | Writes a `.nyxclip` file into the clips folder. The scene shows up in the Library under Scenes as Scene: name |
| Save copy | Saves it under a new name |
| Use as clip | Also puts it into the selected cell |
| Open | Your scenes and the templates |

One `.nyxclip` file holds everything: the scene, its `.glb` models and its PNG or JPEG textures, up to 200 MiB. You can hand it to somebody as it is. A `.gltf` model that needs separate files cannot be stored, convert it to `.glb` first.

A star in the title means there are unsaved changes. New and Open ask before they throw them away. An unsaved scene is also kept in the recovery folder in case the program closes unexpectedly.

## Limits {#creator-limits}

| What | Limit |
| --- | --- |
| Objects in a scene | 256 |
| Lights | 8, of these one directional light and two spotlights with a shadow, and four light beams |
| Different pictures on objects | 4 |
| Letters in a 3D text | 256 |
| Cameras | 8 |
| Geometry graphs | 8 |
| Audio rows per object or light | 4 |
| Animation rows per object | 2 |
| Copies of a Repeat | 2 to 64 |
| Objects inside objects | 8 levels |
| Undo steps | 64 |
| Models and textures in one `.nyxclip` | 200 MiB together |

The limits for models are in [Limits that protect the show](#models/model-limits).

Glass and material shaders of your own get fog but no shadows.

> Note: The automatic tests run on a computer without a graphics card, and nobody has tried a big scene next to VRChat yet. If a scene looks different or slow on yours, please report it with the Problem report in the settings.

# 3D models {#models}

NyrexVJ plays 3D as ordinary clips: built-in scenes, your own glTF models and scenes from the Clip Creator. This chapter is about model files: which ones work, how to get them in, what the limits are and how transparency behaves.

Related: [The Clip Creator](#creator), [Your own clips and 3D scenes](#own-content), [When it stutters](#stutter)

## Built-in 3D clips {#builtin-3d}

The Library has ready 3D clips: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh, Pulse Columns Mesh and Glass Prism Mesh. You use them like every other clip.

- They follow the colours of the layer and pulse with bass and kick.
- The camera circles the scene by itself. Scale of the layer zooms, Speed drives the camera and the animation.
- Every effect works on them.

## Your own models {#own-models}

1. Drag a `.glb` or `.gltf` file onto the NyrexVJ window. Or copy it into the models folder and press Scan again in the Library.
2. The model appears in the Library as Model: file name.
3. Drag it into a cell. It loads in the background while the show goes on, until then the layer is empty.
4. Look at the [model information](#models/model-info) in the Clip window.

> Tip: Use `.glb`. It holds the pictures and the shape in one file. A `.gltf` needs its `.bin` file and its pictures next to it, in the same folders as before.

An animation in the file plays by itself, and Speed of the layer drives it. Layers and decks that play the same model share it in memory. Models in subfolders of the models folder are not listed.

### Where models come from {#model-export}

Other formats have to become `.glb` first. The free program Blender opens FBX, OBJ, STL and many more. Choose File, Export, glTF 2.0 there, set the format to glTF Binary (.glb) and tick the animation if there is one.

Check the licence of a model from the internet before you show it in public.

### What works {#model-support}

| Area | What works | What does not work yet |
| --- | --- | --- |
| Files | `.glb` and `.gltf` (glTF 2.x) | A required extension that NyrexVJ does not know. The message names it |
| Shapes | Triangles, normals, vertex colours, skins, morph targets, the first set of texture coordinates | Points and lines, a second set of texture coordinates |
| Materials | Colour, metal, roughness, normal map, glow map, transparency, double sided, PNG and JPEG pictures | Occlusion maps and moved or scaled texture coordinates |
| Movement | Animated parts, characters with a skeleton, blend shapes | Curved animation (cubic spline) plays as straight lines |

### When a model does not load {#model-trouble}

| What you see | What to do |
| --- | --- |
| Load failed with a reason | Read the reason in the Clip window. Technical details are in English. The reason also stands in the log. Try again loads the file once more |
| "the scene is too large" | Reduce the triangles, in Blender with the Decimate modifier |
| `the file needs KHR_draco_mesh_compression` | Export it again without Draco compression |
| The model is there but black | There is no light in the scene. In the Clip Creator add a light, or take one that the model brings along under Add, Light, Lights in the models |
| The pictures are missing | They are not PNG or JPEG, or not next to the `.gltf`. Export as `.glb` |
| The figure stands still | The file has no animation, or it was not exported with it |

## Compressed models: Meshopt and Draco {#model-compression}

| Compression | In the program |
| --- | --- |
| Meshopt, made for example by `gltfpack` | Works |
| Draco | Not in the normal download. Whoever builds NyrexVJ can switch it on with `-DNYREXVJ_DRACO=ON` |

Compressed files have the same limits as plain ones.

## Lighting and materials {#lighting}

Models are drawn with physically based light, so metal looks like metal. A model that plays as a clip of its own has a light set of NyrexVJ. In the Clip Creator you can take over the [lights](#creator/creator-lights) and the [cameras](#creator/creator-model-cameras) of the file one by one.

The edges of models can be smoothed in Settings, Performance, Render quality, Smooth 3D edges, and glow and fog are in the Clip window under [Light, glow and fog](#clip-window/scene-look).

To give a model another material, open the Clip Creator, add it with Add, Model from the library and choose a Material type.

## Limits that protect the show {#model-limits}

A file from the internet must not stop your show. NyrexVJ checks every model before anything reaches the graphics card and refuses what goes too far.

| What | Limit | What happens |
| --- | --- | --- |
| Files in the list | 64 models and 128 scenes (`.nyxclip`) | The rest is not listed, the log says so |
| Size | 256 MiB for a dragged file, 192 MiB for the shape data | The file is refused |
| Vertices and indices | 2,000,000 and 6,000,000 | The file is refused |
| Nodes, meshes, animation keys | 10,000, 4,096 and 200,000 | The file is refused |
| Pictures | 8192 pixels on each side, 192 MiB together | A larger picture is made smaller. One that does not fit into the memory is left out, and the model loads without it |
| Skeletons | 64 with up to 128 joints each | The file is refused |
| Animated figures | 1024 joints per frame together | Figures that do not fit are not drawn, the log counts them |
| Morph targets | 32 per mesh, the eight strongest are used | A face with more looks nearly right |
| Graphics memory | 640 MiB per scene | The file is refused |
| Loading time | 60 seconds | Loading stops. Cancel loading stops it earlier |
| Copies in one scene | 8,192 | More are not drawn |

The limits of a Clip Creator scene are in [Limits](#creator/creator-limits).

> Tip: These limits protect the memory, not the speed. For a smooth show keep a model below about 200,000 triangles with textures of 2048 pixels, and less when several layers show 3D.

## The model information {#model-info}

Select a model clip and look at the Clip window. It shows the loading state, the vertices and triangles, skeletons and joints, morph targets, blended materials, lights and cameras in the file, the graphics memory and the load time.

A model costs graphics time on every layer that shows it. Settings, Performance shows how much.

## Music, cameras, worlds and graphs {#scene-features}

Scenes from the Clip Creator can do more than a plain model. Four switches in Settings, Performance, 3D scenes turn these features off when a computer is too slow. All are on at the start.

| Switch | What it controls | Ranges |
| --- | --- | --- |
| Music moves 3D materials | [Reactions to the music](#creator/creator-music) that change the material | Colour shift up to 8 turns, Roughness, Inflate and Ripple up to 1, Texture shift up to 8 |
| Camera moves in 3D scenes | [Roll, glides and shot lengths](#creator/creator-cameras) | Roll 180 degrees each way, Move up to 4 scene radii, Shot length up to 32 beats |
| Shared 3D worlds | [Several layers in one room](#creator/shared-worlds) | Position up to 4 sizes of the owner, turn 180 degrees each way, size 0.1 to 4 |
| Geometry graphs | [Shapes built from nodes](#creator/geometry-graphs) | See [Limits of a graph](#creator/geometry-limits) |

## Transparent background and scene opacity {#scene-transparency}

A scene from the Clip Creator can stand in front of a video. Tick Transparent background in the box Background of the scene, see [Sky, background and transparency](#creator/creator-background).

- Some effects fill the empty area with colour. Which ones is in [Transparent areas](#effects/effect-alpha).
- Glow and Light Rays add light around the object on purpose.
- Trails and motion blur fill a little of the empty area.
- An object with Opacity below 1 also glows less.
- Thumbnails in the Library are always drawn solid.

## Translucent objects {#translucent-objects}

An object is translucent when its Opacity is below 1 or when the material in the file blends. Such objects are drawn after the solid ones. How they lie over each other is set with Translucent objects in the box Background of the scene:

| Choice | How it draws | What it can get wrong |
| --- | --- | --- |
| Sorted per object (the start setting) | From far to near by the centre of each object | Two objects that cut through each other are in the wrong order in a part of the overlap. Turning the camera can change the order |
| Sorted per object, stable order | The same, but the order never changes only because the camera turns | Objects that cut through each other, as above |
| Weighted blended, no sorting | All in one pass, near objects count more | The colour is an approximation. It needs about 20 MiB more graphics memory at 1920 x 1080 |

Look at your own scene with all three while the camera moves and take the one that looks best. When a graphics card cannot do Weighted blended, the stable order is used and the log says so.

## The alpha convention and the outputs {#scene-alpha}

| Where | What you get |
| --- | --- |
| Layers, effects and the mix of the layers | Transparency works, soft edges have no dark or light border |
| Output window, Spout, NDI, live recording | No transparency. Empty areas are black |
| Offline render with Transparent background | Transparency, in ProRes 4444, HAP Alpha, FFV1 or VP9 |

For a video with transparency make an [offline render](#recording/record-offline). For developers: pictures inside the program are premultiplied.

# Text, particles and effect chains {#generators}

Three tools for content of your own, without a video program and without a shader: text clips for names and messages, particle clips for sparks, snow and confetti, and effect chains that keep a set of effects for later. Text and particles are normal clips. You put them in a cell, blend them over other layers and add effects.

Related: [Your own clips and 3D scenes](#own-content), [Effects](#effects), [Your own shaders](#shaders), [The Clip Creator](#creator)

## The window {#generators-window}

Creator, Text and particles... opens one window with the tabs Text and Particles. Creator, Effect chains... opens the window for chains. It also opens with the button Effect chains... under the effects of a layer or of the master.

![The Text tab of the Text and particles window with a preview](generators.webp)

### Put the name of a DJ on the screen {#text-first}

1. Choose Creator, Text and particles... and the tab Text.
2. Type the name. Pick a font and the size.
3. Pick an Animation, for example Typewriter or Neon. The preview moves with the music that plays.
4. Type a name under Save and press Save as clip.
5. The clip is in the Library under the filter Generators. Drag it onto the top layer and play it.
6. Fit it into the picture with the opacity and the blend mode of that layer.

To change it later press Edit... in the Clip window of the clip. When you save, the clip changes at once, also while it plays.

With the [line-up](#line-up) you do not need a clip for every DJ: the finished clip Text: Name of the DJ changes the name by itself, see [Name, logo and camera as clips](#line-up/dj-clips).

## Text clips {#text-clips}

The background of a text is transparent, so the layer below stays visible around the letters.

| Setting | What it does |
| --- | --- |
| The text box | Up to 1000 characters and 40 lines. Line breaks stay where you put them |
| Font | The fonts of your system and your own fonts, see [Fonts and characters](#generators/text-fonts) |
| Size | Height of the text as a share of the picture (0.02 to 0.9) |
| Line spacing, Letter spacing, Pair kerning | The space between lines, between letters, and the fine fitting of letter pairs |
| Wrap width | Lines break at this width. At 0 the text is not wrapped |
| Position X, Position Y, Rotation | Where the text sits and how far it is turned |
| Horizontal and vertical alignment | Left, Center, Right and Top, Middle, Bottom |
| Colour | Layer colour, White, Rainbow, Own colour or Gradient. A gradient has two colours and an Angle and runs over the whole text |
| Outline, Glow, Shadow | How strong they are. When Outline or Glow is above 0, its colour appears below it |

### Animations {#text-animations}

| Setting | What it does |
| --- | --- |
| Animation | Typewriter, Fade in, Slide up, Wave, Pulse, Follow the audio level, Bounce, Spin in, Zoom in, Drop in, Ticker, Neon, Fly through, One word at a time or One line at a time |
| Animation speed, Animation strength | How fast and how much. For the Ticker the strength picks the direction: below 0.5 to the left, from 0.5 up to the right |
| Animate | The movement runs per character, per word, per line or for the whole text |
| Order | From the start, from the end, from the middle or random |
| Delay between parts | Time between two parts. 0 uses the timing of the animation. With Beat sync it is a length in beats |
| Beat sync | The animation counts beats instead of seconds. At speed 1 a new word comes on every beat, a new line on every fourth, and the typewriter writes four letters per beat |

Pulse and Bounce always follow the beat. Most of the others count seconds and meet the beat only when you tick Beat sync.

### Lyrics on the beat {#text-lyrics}

1. Type the words of the hook into the text box, one line for each phrase.
2. Choose the animation One word at a time and a big font.
3. Tick Beat sync. Every beat now shows the next word. Animation strength makes the change softer.
4. Give the letters an Outline, then they stay readable over a wild picture.

### Changing a text from outside {#text-remote}

The words of a text that plays can come from another program, for example a lyrics tool, a chat bot or a script:

- **OSC:** send a text to `/nyrex/layer/1/text`. The number is the layer.
- **Web API:** `PUT /api/v1/layers/1/text` with `{"text": "Hello"}`, see [REST API](#control/web-api).

It changes the text clip that plays on this layer, also on other layers with the same clip. An empty text brings back the text of the file, and nothing of it is saved.

If no text clip plays there, the [effect Text](#effects/text-effect) of the clip or the layer gets the new words. That is as if you had typed them: they stay and are saved with the show.

### Live values in a text {#text-live}

Write one of these into the text and it is filled in while the clip plays:

| You type | The screen shows |
| --- | --- |
| `{time}`, `{seconds}`, `{date}` | The time of day, the seconds, the date |
| `{countdown 22:00}` | The time left until 22:00 |
| `{bpm}`, `{beat}`, `{bar}` | The tempo and the place in the music |
| `{timecode}` | The running timecode |
| `{title}` | The title of the track that plays, empty when no title is known. Where it comes from is in [Triggers for a song](#timeline/dj-show-triggers) |
| `{dj}`, `{djtime}` | The DJ who plays and the planned start, from the [line-up](#line-up) |
| `{next}`, `{nexttime}` | The next DJ and the planned time |
| `{subtitle name.srt}` | The line of a subtitle file from the folder `subtitles` in the data folder, at the clip time or at the timecode |
| `{web URL}` | The text of a web address, read again every 30 seconds |
| `{web URL key}` | One value of a JSON answer from that address |

You can mix them with your own words, for example `Now: {title}` or `{dj}, next {next} at {nexttime}`. Two finished clips with the names of the DJs are in the Library, see [Name, logo and camera as clips](#line-up/dj-clips).

> Tip: A countdown to the start of the show is one text clip with `{countdown 22:00}` in a big font. Put it into the first column.

## Fonts and characters {#text-fonts}

Open fonts folder shows the folder for your own `.ttf`, `.otf` and `.ttc` files. Copy them into it, close the window Text and particles and open it again. Then they are in the list, with the words your font behind them. Umlauts, accents, Greek, Cyrillic, Japanese and Chinese work as long as the font has the characters.

When the font does not have a character, NyrexVJ looks for it in a Japanese or Chinese font of your system. If it is not there either, a question mark stands in its place, and the window says so. Arabic and Indian scripts, text from right to left, ligatures and colour emojis do not work.

> Warning: Use only fonts from sources you trust. A font is a file that a program has to read, and a manipulated one can do harm.

## Particle clips {#particle-clips}

A particle clip shows many small dots that are born at a place, move and fade away. Sparks, Snow, Embers, Fountain, Confetti and Bubbles come with the program.

1. Open the tab Particles and pick one of them at the top.
2. Change the values until it fits. The preview shows it at once.
3. Type a name and press Save as clip.

| Group | Settings |
| --- | --- |
| Emission | Particles per second (0 to 2000), Burst on every beat (0 to 500), Lifetime (0.2 to 10 seconds) |
| Motion | Speed, Direction, Spread, Gravity, Drag, Turbulence, Swirl |
| Look | Size, Size at the end, Fade in, Softness, Colour, Add light (glow) |
| Emitter | Shape (Point, Line, Ring, Box), Origin X and Y, Extent, Random seed |
| Music | Level adds particles, Level grows particles, Level speeds particles up |

Several values also have a variation, so not every particle looks the same. For confetti only on the beat set Particles per second to 0 and use Burst on every beat. The same Random seed gives the same movement every time.

## GPU particles {#gpu-particles}

The graphics card can move the particles itself. Then up to 1,048,576 fit instead of 16,384. The three built-in clips GPU Nebula, GPU Beat Burst and GPU Rain use it.

This is experimental and off at the start. Turn it on with Settings, Performance, Text and particles, Experimental GPU particles, and test it on your computer before a show.

| Setting | What it does |
| --- | --- |
| Run on the graphics card | In the tab Particles under Graphics card. The file remembers it |
| Particle pool | How many particles the card keeps, 1,024 to 1,048,576. When it is full, the oldest are used again |
| Particles per second, Burst on every beat | Up to 200,000 a second and 100,000 on every beat |
| Graphics memory for GPU particles | In Settings, Performance: 8 to 512 MB for all GPU clips together, 64 MB at the start. That is enough for about a million particles |

![The Particles tab with the GPU Nebula clip running on the graphics card](gpu-particles.webp)

When the setting is off or the graphics card cannot do it, the clip runs on the processor with fewer particles, and the window says why.

## Limits that protect the show {#generator-limits}

| What | Limit |
| --- | --- |
| Particles alive per layer | 2048 at the start. Settings, Performance, Text and particles, Particle limit per layer: 64 to 16,384 |
| More particles than that | Newer ones are dropped and the window counts them |
| A text | 1000 characters, 40 lines |
| Files | 32 KiB each, 64 of each kind |

A clip that is not on a layer costs nothing. When a text file, a particle file or a font is damaged, only that clip stays empty and says why.

## Effect chains {#effect-chains}

A chain keeps all effects of a layer or of the master with their settings and their reaction to the music. Use it for your favourite looks, and give it to others as a file.

### Save and use a chain {#chain-steps}

1. Set up the effects of a layer, then press Effect chains... under them.
2. Type a name under Save the current effects as a chain, add a short description if you like and press Save chain.
3. To use it later, pick a layer or the Master under Applies to and select the chain.
4. Tick Show a preview to see it on a test picture.
5. Press Apply to replace the effects of that layer, or Add as a rack to put the chain behind the effects that are there, with an opacity and a bypass of its own.

`Ctrl+Z` takes it back. The search finds chains by name, description or effect.

![The Effect chains window with the list, the search and the preview](effect-chains.webp)

### Give a chain to others {#chain-share}

Export writes the chain to a folder or a file ending in `.nyxchain`. Import a chain file reads one. If a chain uses an effect that your computer does not have, for example a node effect of somebody else, the window names it and leaves that place empty. A chain file holds only values, nothing in it is ever run.

## Files and sharing {#generator-files}

| File | Folder in the data folder | What it holds |
| --- | --- | --- |
| `.nyxtext` | `texts` | A text clip |
| `.nyxpart` | `particles` | A particle clip |
| `.nyxchain` | `chains` | An effect chain |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Your own fonts |

> Note: A show package brings the text clips and particle clips of the show, and the fonts from the folder `fonts` that a text clip uses. Effect chains have to be copied by hand. See [Move a show to another PC](#move-show).

# Your own shaders {#shaders}

A shader is a small program that the graphics card runs for every pixel of the picture. In NyrexVJ a shader file can become a clip, an effect, a deck transition or a material for 3D objects. You can load files from Shadertoy and ISF, or write your own in the editor of the program.

Related: [Your own transitions](#decks/custom-transitions), [The node effect editor](#nodes), [Glass and materials of your own](#creator/creator-glass), [Your own clips and 3D scenes](#own-content)

## Making a shader clip {#shader-clip}

1. Drag a `.glsl`, `.frag` or `.fs` file onto the window, or put it into the shaders folder.
2. It shows up in the Library as Shader: file name, under the filter Shaders.
3. Put it into a cell and play it.

No file at hand? Library, Create example shader writes a small one, and Creator, Shader editor has ready templates.

You can also edit the file in any text editor. NyrexVJ looks at the folder once a second and loads a saved change while the clip plays. If the shader does not compile, the clip stays dark and the Clip window shows the message in red with the line number.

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

5. Add sliders. A line `#pragma nyrexvj param width float "Width" 0.005 0.1 0.02` makes a slider named Width from 0.005 to 0.1 that starts at 0.02; in the code you simply write `width`. The sliders show in the Clip window. See [Controls for your shader](#shaders/shader-controls).

6. Save. The file goes into the shaders folder and the clip appears in the Library under its name. Drag it onto a cell and play it.

The editor marks every mistake on its line. The most common ones are a missing semicolon at the end of a line, `1` where a decimal number is needed (write `1.0`), and mixing a `vec2` with a `vec3`. The menu Reference lists every name you can use, with a short note, and a click puts the name into your code.

The templates are a good second step: Neon tunnel (3D) and Raymarched shapes (3D) show 3D with ray marching, Transparent background shows how to write alpha, Two passes with a buffer shows a buffer that keeps the last frame, and Shadertoy style shows how to paste a shader from Shadertoy.

## The shaders folder {#shader-folder}

Library, Open shaders folder opens it. It is the folder `shaders` in the [data folder](#files/data-where).

| Rule | Details |
| --- | --- |
| Files | `.glsl`, `.frag` and `.fs`, up to 128 files of up to 256 KiB each |
| Name | Presets and sessions remember a shader clip by its file name. Do not rename a file that a show uses |
| Deleted files | The clip stays in the list with the note that the file is gone |
| `#version` lines | Are removed, so a file can keep its own |
| Umlauts in comments | Are fine, they are replaced by spaces before compiling |

A file without `void main()` and without `mainImage` is listed with a message that says so.

## Two styles {#shader-styles}

NyrexVJ finds out by itself which style a file has.

| Style | How you recognise it |
| --- | --- |
| NyrexVJ style | It has `void main()` and sets `fragColor` |
| Shadertoy style | It has a function `mainImage` and no `void main()` |

### Names in the NyrexVJ style {#shader-names}

These names are ready to use, nothing has to be declared:

| Name | What it is |
| --- | --- |
| `vUv` | The position in the picture, from 0 to 1 |
| `uRes` | The size of the picture in pixels |
| `centered()` | The position from about -1 to 1 with the right aspect ratio. It follows the Scale slider |
| `uTime` | The time in seconds. It follows Speed and Pause of the layer |
| `uBeat`, `uBpm` | The beat counter and the tempo |
| `uColorA`, `uColorB`, `uRainbow` | The colours of the layer. `duo(t)` mixes the two colours, `pal(t)` gives the palette (the rainbow when it is on) and `rainbow(t)` the rainbow |
| `uAudio`, `uKick` | A `vec4` with bass, mid, high and level, each from 0 to 1, and the kick |
| `spec(x)`, `wave(x)` | The spectrum at x from 0 to 1, and the wave form from -1 to 1 |
| `uWallClock`, `uDate` | The time and the date of the computer. Declare them first: `uniform vec4 uWallClock;` gives hour, minute, second and the seconds since midnight, `uniform vec4 uDate;` gives year, month, day and the seconds since midnight |
| `PI`, `hash21`, `h22`, `vnoise`, `fbm`, `ss`, `rot`, `sdBox` | Helpers. `ss` is a smooth step that is safe for equal edges |

Do not give your own function or variable one of these names, the compiler reports a redefinition.

### Shaders from Shadertoy {#shader-shadertoy}

1. Copy the code of a shader with one Image tab.
2. In the shader editor press New, Shadertoy style, and replace the example with it.
3. Save it under a name.

| Name | What it is in NyrexVJ |
| --- | --- |
| `iResolution`, `iTime`, `iFrame`, `iTimeDelta`, `iSampleRate` | As on Shadertoy |
| `iChannel0` | The sound: `vec2(x, 0.25)` is the spectrum and `vec2(x, 0.75)` the wave form |
| `iMouse` | Always zero |
| `iDate` | The local date and time, as on Shadertoy: year, month from 0 to 11, day, seconds since midnight |
| `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio`, `uKick` | Work too, the helper functions do not |

Without a `#pragma nyrexvj` line the picture is opaque and the alpha that you write is ignored. A shader with buffers needs the lines of the next section. Check the licence of a shader before you use it in public.

The full list of names, helpers and limits is in docs/SHADERS.md of the project.

## Transparency and several passes {#shader-passes}

Lines that start with `#pragma nyrexvj` tell the program what a file can do. A misspelled line is an error with its line number, so a typo cannot silently turn a feature off.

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

### What a channel can read {#shader-channels}

| Source | What it is |
| --- | --- |
| `audio` | Spectrum and wave form. The default for channel 0 |
| `wave`, `spectrum` | The wave form or the spectrum alone, in red, green and blue. The wave is 0.5 at rest. A number from 1 to 128 behind it sets the columns, for example `#pragma nyrexvj channel 1 spectrum 16` |
| `buffer a` to `buffer d` | The picture of a buffer |
| `media "Image: name"`, `media "Video: name"` | An image or a video of the Library, by its clip name or its file name |
| `picture` | The picture of the layer, in a filter only |
| `none` | Transparent black |

After the source you can add `nearest` or `linear` (the default) and `clamp` (the default) or `repeat`.

### How the passes run {#shader-order}

The passes run once per frame in the order Buffer A, B, C, D and then Image, like on Shadertoy. A pass that reads a buffer that was already drawn in this frame sees the new picture. A pass that reads itself or a later buffer sees the picture of the frame before. Buffers hold 16 bit floating point colour, so values above 1 and below 0 survive from frame to frame.

- `iResolution` is the size of the pass you are in, `iChannelResolution[N]` the size of what channel N reads and `iChannelTime[N]` the shader time. In the NyrexVJ style the same names are `uChannel0` to `uChannel3`, `uChannelRes[4]`, `uChannelTime[4]`, `uFrame` and `uDelta`.
- `iFrame` counts the frames this shader has drawn since it started, and `iTimeDelta` is the step of the shader time (it follows Speed and is zero when paused). A trigger, a deck switch and a layer that was hidden for a moment restart the buffers, which are cleared to transparent black, and `iFrame`.
- Scale zooms only the image pass, so the buffers keep their own screen space.
- A video that is used as a channel is drawn with the shader time. Do not play the same video in a layer at the same time, because both would pull the video to different positions.

### Limits of several passes {#shader-pass-limits}

- A file can have up to 4 buffers, 4 channels per pass and 4 different images or videos.
- Buffers need graphics memory. Each buffer is two pictures (the current and the previous one) of 8 bytes per pixel, so 4 buffers at 1920 x 1080 take about 133 MB for each layer that shows such a shader. All shader buffers together stay inside a budget of 512 MiB. When a new buffer does not fit, it runs smaller, down to a quarter of the size, and the Clip window says so. When even that does not fit, the layer stays transparent, the Clip window shows the reason and the other layers keep running.
- Buffers are freed when the shader has not been drawn for 240 frames (about four seconds at 60 frames per second), on a reload and when the picture size changes. Settings, Performance shows the memory they use in the line Shader buffers.
- An error in one pass is reported with the name of the pass (`Buffer B:`) and the line number of your file.

Not supported: mouse and keyboard input, cubemaps and 3D textures, mipmapped sampling, sound shaders, and live inputs (NDI, camera, Spout) as a channel of a file that you write by hand. A graph of the [node editor](#nodes/nodes-pictures) can use live inputs.

## ISF files {#isf}

ISF files, the format of VDMX and others with a header between `/*{` and `}*/`, are read from the same folder. A file with an `inputImage` input becomes an effect named ISF: file name. Any other ISF file becomes a clip. The inputs of the file show as controls in the Clip window, or as the sliders of the effect. An ISF file with the inputs `startImage` and `endImage` is a deck transition and shows in the transition list (see [Your own transitions](#decks/custom-transitions)). What an ISF file cannot do, like vertex shaders and cube maps, is listed in the Clip window.

### What is read {#isf-read}

| In the ISF file | What NyrexVJ does |
| --- | --- |
| `DESCRIPTION`, `CREDIT`, `CATEGORIES`, `ISFVSN` | Shown in the Clip window under the type of the clip. |
| `float` input | A slider. A default outside the range is moved into it, and the Clip window says so. |
| `long` input (`VALUES`, `LABELS`) | A menu. `VALUES` holds the numbers that the shader gets as `int`. |
| `bool` input | A switch. |
| `event` input | A button. The shader sees it for one frame each time you press it, or when MIDI, an animation or the timeline takes the control from 0 to 1. |
| `point2D` input | Two sliders. Without `MAX` the range 0 to 1920 by 0 to 1080 is used. |
| `color` input | A colour with alpha. |
| `image` input named `inputImage` | The picture that the filter works on. |
| `audio` input (`MAX`) | The wave form of the sound as a picture with one row, 0.5 at rest. `MAX` sets the number of samples, up to 128. |
| `audioFFT` input (`MAX`) | The spectrum as a picture with one row, from the lowest to the highest frequency. `MAX` sets the number of bands, up to 128. The sound is mono in both. |
| `IMPORTED` | A picture from the Library, found by the file name without the ending (as `Image: name`). Copy the picture into the media folder under that name. |
| `PASSES` with `TARGET` | The targets become buffers A to D in the order of the file. Buffers are always kept between frames and always 16 bit floating point, so `PERSISTENT` and `FLOAT` need no setting. The last pass has no `TARGET` and is the picture that is shown. |
| `WIDTH`, `HEIGHT` of a pass | Calculated from `$WIDTH`, `$HEIGHT` and the names of float inputs with `+ - * /`, brackets, `floor`, `ceil`, `round`, `abs`, `min` and `max`. A fixed share of the picture (for example `$WIDTH/2`) becomes the scale of the buffer, from a quarter to the full size. |
| `PASSINDEX`, `TIME`, `TIMEDELTA`, `FRAMEINDEX`, `RENDERSIZE`, `isf_FragNormCoord`, `IMG_PIXEL`, `IMG_NORM_PIXEL`, `IMG_THIS_PIXEL`, `IMG_THIS_NORM_PIXEL`, `IMG_SIZE`, `texture2D`, `gl_FragColor` | Supported. `TIME` is the shader time, which follows Speed and pause. The alpha of `gl_FragColor` is used as straight alpha. |
| `DATE` | The local date and time of the computer: year, month from 1 to 12, day, seconds since midnight. |

### What is not supported {#isf-missing}

- **Vertex shaders and old OpenGL.** Only the fragment part is read, and NyrexVJ uses OpenGL 3.3. A file that uses `varying`, `attribute`, `isf_vertShaderInit`, `gl_TexCoord`, `gl_Vertex`, the old matrices, `ftransform`, `sampler2DRect` or `texture2DRect` is refused with the name of the first one found. `.vs` files are not read.
- **Cube maps and other image inputs.** Cube map imports and image inputs other than `inputImage` read transparent black. The shader still runs, and the Clip window lists each one.
- **Too many controls.** More than 8 controls or 16 numbers: the rest keep their default values and the file keeps working. In a filter, points and colours keep their default too, because the controls of an effect are single numbers.
- **Buffer sizes.** A size that is not a fixed share of the picture (a fixed pixel size, different factors for width and height, an expression that is not understood) uses the full picture size, and the Clip window says so.
- **Too many buffers or pictures, and reserved names.** More than 4 buffers, or more than 4 different pictures (buffers, imported images and the filter picture together) in one file is refused. So is an input name that GLSL 3.30 reserves (`filter`, `input`, `long`, `common`, `smooth` and so on) or a name of NyrexVJ or of ISF, with the name in the message.

### Limits and mistakes {#isf-limits}

The header may be up to 64 KiB with at most 64 inputs, 16 passes, 8 imported pictures and 8 categories. A mistake in the header is reported with the line number inside the header, a mistake in the shader with the line number of the file. A file that fails stays in the list with its message, and every other layer and effect runs on.

The folder `docs/shaders/` of the project has examples. Copy one into your shaders folder to try it:

| File | What it shows |
| --- | --- |
| `isf_sound_wave.fs` | An `audio` input drawn as a glowing line |
| `isf_spectrum_rings.fs` | An `audioFFT` input with 48 bands around a circle |
| `isf_burst.fs` | An `event` input: every press sends a ring outwards |
| `isf_clock.fs` | `DATE` as a clock with hands, for example for the countdown to midnight |
| `isf_plasma.fs` | A generator with sliders, a menu, a colour and a switch |
| `isf_feedback_dots.fs` | A generator with a buffer that fades at half size |
| `isf_color_shift.fs`, `isf_blur.fs` | A filter with one pass, and one with two passes and a half size buffer |
| `isf_trails.fs` | A filter with a buffer that is kept between frames |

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
| `event` | nothing | `uniform bool name`, true for one frame each time the button is pressed or its value goes from 0 to 1. Holding it does not repeat it |
| `point` | minX, minY, maxX, maxY, defaultX, defaultY | `uniform vec2 name` |
| `color` | red, green, blue and alpha, each from 0 to 1 | `uniform vec4 name` |
| `list` | the number of the default entry, then pairs of `"Label" value`, 1 to 16 entries | `uniform int name`, the value of the chosen entry |

The name uses letters, digits and underscores, up to 32 characters, and must not be a name that NyrexVJ, Shadertoy or GLSL already use (for example `iTime`, `uTime`, `texture`, `filter` or `input`). The names `uFxBlend`, `nyrexFxBlend`, `uProgress`, `uFrom`, `uTo`, `colFrom` and `colTo` are reserved too. The label has 1 to 40 characters and the numbers lie between -1,000,000 and 1,000,000. A file can have up to 16 controls and up to 16 numbers together (a point is 2 numbers, a colour is 4). An ISF file can have up to 8 controls.

- In a clip, the Clip window shows the controls under Shader controls for the cell that is playing. A right click resets a control to the default of the file, and Reset controls resets all of them. Every cell keeps its own values, so the same shader can sit in two cells with different settings. Presets and sessions store the values of a cell only when you changed one.
- MIDI learn below the controls puts them on a knob, for the clip that plays on the layer or for the selected clip. In every other list of controls, for OSC, the timeline, rules and the window Animations, they are `layer/1/source/1` to `16` and `selected-clip/source/1` to `16`, counted in the order of the controls. A colour takes four numbers, a point two. So a shader can follow the music too, with an animation on its control, see [Animations on any control](#show-tools/animations).
- In an image filter the controls are the sliders of the effect and can follow the music, LFOs and macros directly, see [Image filters](#shaders/shader-filters).

> Note: Shader files are programs for your graphics card. A shader can only draw: it cannot read files or use the network. But a broken or very heavy shader can slow the picture down, freeze it or make the graphics driver reset, and on Windows a reset can also close NyrexVJ. NyrexVJ cannot stop a drawing that the graphics card has already started.

## Image filters {#shader-filters}

A file with the line `#pragma nyrexvj filter` is an effect and not a clip. It shows up in the effect list as ISF: file name (every filter file gets this name, whatever its style) and not in the Library. The picture of the layer, everything before this effect in the rack, is the input: `#pragma nyrexvj channel 0 picture` reads it as `iChannel0`, or `uChannel0` in the NyrexVJ style.

- The result is mixed with the input by the strength of the effect, so a filter fades in and out like every other effect, and the gate of the music reaction uses that strength. Opacity and Blend of the slot are applied after your filter, inside the same pass.
- The controls of the kinds float, int, bool, event and list become the sliders of the effect, up to 16, with the label and the default from the file. They are saved with presets and can follow audio, LFOs and macros like any effect slider. Points and colours keep the value from the file.
- A filter can have buffers and several passes like a clip. Its buffers are held for each effect slot, freed after four seconds without use, and count in the 512 MiB budget.
- An error stays with the effect: the picture passes through unchanged, the effect panel shows the message in red with the line number of the file, and the other effects and layers keep running.
- A filter file that cannot be read at all (a mistake in the ISF header, an unsupported feature) cannot be told apart from a clip.

## Transitions as shader files {#shader-transitions}

A file with the line `#pragma nyrexvj transition` is a deck transition. It shows up in the transition lists under Your transitions, and not in the Library or in the effect list. Up to 512 transition files are listed next to the built-in ones, from the folder `transitions` and from the shaders folder. How to choose one is in [Your own transitions](#decks/custom-transitions). This is a complete example:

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
| `colFrom(uv)` | The old picture. Between decks that is the finished picture of the outgoing deck, for a layer the last picture of the old clip. |
| `colTo(uv)` | The same for the new picture. |
| `uFrom`, `uTo` | The two samplers behind them (`uChannel0` and `uChannel1`). |

The names `uProgress`, `uFrom`, `uTo`, `colFrom` and `colTo` cannot be used for your own controls.

- The file has exactly one image pass. Buffers, `picture`, media channels, `alpha` and `filter` are refused with a message. The lines `channel 0 from` and `channel 1 to` are what a transition file has by itself and are not written.
- Between decks the result is always opaque. Between two clips of a layer both pictures can be transparent, and the alpha that the file writes is kept.
- Controls with `param` work like in a clip. Their values are saved with the show, once for each transition, and show in the window Transitions and in the Trigger window under Shader controls.
- A file in the format of GL Transitions, with a function `vec4 transition(vec2 uv)`, works as it is. Its parameters become controls, a comment such as `// = 0.3` behind one is its default, and so is a value in the line itself, as in `uniform float size = 0.3;`.
- An ISF file with the inputs `startImage` and `endImage` and a float input `progress` is read as a transition too, and `progress` becomes `uProgress`. It cannot also have an `inputImage`, import pictures or use passes with a `TARGET`.
- A file with a mistake stays in the list, marked with `(!)`, and shows its message in red.
- If the file is gone, is changed into something that is not a transition, or does not compile, the deck switch uses the built-in transition that is chosen next to it, the message stays visible and nothing else changes.

A new deck switch while a transition runs freezes the picture you see and fades from there, whichever kind was running and whichever kind starts. A transition can also be built from nodes, see [Transitions from nodes](#nodes/nodes-transitions). The folder `docs/shaders/` has two examples: `transition_iris.glsl` (an opening circle with a soft edge and a centre you can move) and `isf_transition_slide.fs` (an ISF transition that pushes the new picture in from one of four sides).

## The shader editor {#shader-editor}

Creator, Shader editor opens a window with the text on the left, a live preview on the right and the list of problems below the text. For the file of a clip press Edit in shader editor in the Clip window.

| Button or menu | What it does |
| --- | --- |
| New | Starts from a template: Starter with controls, NyrexVJ style, Neon tunnel (3D), Shadertoy style, Raymarched shapes (3D), Transparent background, Two passes with a buffer, 3D material: glass or 3D material: rim glow |
| Open | A file of the shaders folder |
| Save, Save as | Writes into the shaders folder. A clip that uses the file reloads by itself |
| Reload from disk | Drops your changes and reads the file again |
| Compile now (`F5`) | Compiles at once |
| Live preview | Turns the preview and the compiling off |
| Insert, Reference | Ready functions, and every name a shader can use |
| Add info header | Puts the four lines with name, author, info and category on top |

### While you type {#shader-typing}

The shader is compiled about half a second after you stop typing. A mistake is marked in red on its line and listed below the text. A click on it jumps to the line. The last working picture stays until the text compiles again, and clips that play are never touched before you save.

A very slow shader is drawn only every few frames in the preview, and one that needs more than 120 ms for a frame is stopped until you press Resume. Image filters and material shaders are not shown in the preview, and channels with images or videos are empty there.

### Saving {#shader-saving}

A name may use letters, digits, space and `- _ . ( )`, up to 64 characters, and must end in `.glsl`, `.frag` or `.fs`. If another program changed the file while you were editing, the editor asks whether to keep your version, load the disk version or save a copy. There are no recovery files for unsaved text, so save often.

> Warning: A shader that never ends can freeze the graphics driver, in the preview as in a clip, because a drawing that has started cannot be stopped. Do not edit shaders on the show computer during a show.

## Find, replace, lines and snippets {#shader-editor-tools}

| Key | What it does |
| --- | --- |
| `Ctrl+S`, `F5` or `Ctrl+Enter` | Save, compile now |
| `Ctrl+Z`, `Ctrl+Y` | Undo, redo |
| `Ctrl+F`, `Ctrl+H` | Find, find and replace. `Enter` goes to the next match, `Shift+Enter` to the previous one. Match case and Whole word narrow it down |
| `Ctrl+G` | Go to a line |
| `Ctrl+D` | Duplicate the line or the selected lines |
| `Alt+Up`, `Alt+Down` | Move the lines up or down |
| `Tab`, `Shift+Tab` | Indent, outdent |
| `Ctrl+/` | Turn a line into a comment and back |
| `Ctrl` and mouse wheel | Bigger or smaller text, 60 to 250 percent |

The keys for saving and compiling can be changed in Settings, Shortcuts. The others belong to the text. Next to a bracket the editor marks its partner.

### Ready functions {#shader-snippets}

The menu Insert holds 17 GLSL functions in five groups. A click puts the function above the main function. You still write the call yourself.

| Group | Snippets |
| --- | --- |
| Color | HSV to RGB, Cosine palette, Brightness of a color |
| Noise | Hash (random number), Value noise, Fractal noise (fbm) |
| Shapes | Circle distance, Box distance, Line segment distance, Soft edge from a distance, Smooth union |
| Space | Rotate 2D, Mirror into segments (kaleidoscope), Polar coordinates, Repeat space |
| Motion | Ease in and out, Pulse on the beat |

## Plugin effect formats {#shader-plugins}

There are several ways to get an effect of your own or of others into the effect list:

| Way | Runs on | Name in the effect list |
| --- | --- | --- |
| A shader file with `#pragma nyrexvj filter`, or an ISF filter | The graphics card | ISF: file name |
| A node effect, see [The node effect editor](#nodes) | The graphics card | Node: name |
| An FFGL 2 effect, see below | The graphics card, inside NyrexVJ | FFGL: name |
| A video effect plugin, see [Video effects](#plugins/plugin-effects) | The processor, one to three frames late | The name of the plugin |

A shader or a node effect is the first choice. It has no delay and cannot crash the program as easily as a plugin. CLAP and VST3 plugins are for sound and live in the [clip sound](#video/clip-sound).

## FFGL plugins {#ffgl-plugins}

FFGL is the plug-in format for video effects that Resolume and other VJ programs use. NyrexVJ loads effects of version 2 (FFGL 2) that take one picture. Sources, mixers and FFGL 1 plug-ins are listed with the reason and not loaded.

1. Open Settings, Plugins, FFGL plugins (experimental) and tick Load FFGL plugins.
2. Press Open FFGL folder and put the plug-in files into it. On Windows these are 64-bit `.dll` files; on Linux and macOS they have to be built for that system.
3. Press Rescan. Every file shows up with its name and how many of its controls NyrexVJ can use, or with the reason why it was not loaded.
4. The effect is now in the effect list as FFGL: name and works like any other effect, with opacity, blend mode, bypass, music reaction, animation and automation.

- The first 16 controls of the types number, whole number, list or switch are the sliders of the slot. NyrexVJ does not open the window of a plug-in, so the other controls keep their default.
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

The shader features are tested automatically on a computer without a graphics card. Drivers differ: a shader that works on one card can need a small fix on another, and how fast a shader runs only your own computer can tell. Play every shader once on the show computer, in the size of the show, before the evening.

# The node effect editor {#nodes}

With the node editor you build an effect, a deck transition, a source or a blend mode of your own without writing code. You place nodes, connect them with wires, and NyrexVJ turns the graph into a shader for the graphics card. The first effect takes a few minutes, and fifteen finished examples show what is possible.

Related: [Effects](#effects), [Your own shaders](#shaders), [Your own transitions](#decks/custom-transitions), [Your own clips and 3D scenes](#own-content)

## What it does {#nodes-what}

| New makes | What it is | Where you find it |
| --- | --- | --- |
| New effect | A normal effect for layers, clips, groups and the master | In the effect list as Node: name |
| New transition | A way from one picture to the next | In the transition list under Your transitions |
| New source | A clip that draws its own picture | In the Library as Shader: name |
| New mixer | A blend mode | In the Blend list of every layer under Your mixers |

A graph can use the picture, the music, the beat, LFOs, the macros, MIDI, OSC, the time of day, files, live pictures, text, maths, colours, shapes and noise. It becomes one shader with one draw, so a node effect costs about as much as one written by hand. Only passes and [nodes with memory](#nodes/nodes-memory) add small draws of their own.

## Quick start {#nodes-quick}

A kaleidoscope that turns with the beat:

1. Open Creator, Node effect editor.
2. Press New and choose New effect.
3. Right click empty space, open Distort and click Kaleidoscope. Do the same for Distort, Sample Picture and for Input, Beat.
4. Drag from the output UV of Kaleidoscope to the input UV of Sample Picture, and from Sample Picture to Output.
5. Drag from Beat to the input Rotation of Kaleidoscope.
6. Click the name field and give the effect a name. It is saved by itself a moment after each change.
7. Press Add to layer. The button carries the number of the selected layer, and the effect is now in the first free slot of it.

![The node effect editor with a graph of connected nodes](node-editor.webp)

You see the picture turn with the beat. If nothing changes, read the line below the graph: it is red and names the node when something is wrong.

To edit an effect that sits on a layer, press Edit nodes below it in the effect rack.

> Tip: How nodes work opens a short help inside the window, with this first effect and the colours of the sockets.

## Examples {#nodes-examples}

Press Examples at the top of the editor. A window lists 15 finished graphs with a sentence about each. Open makes a copy of your own that you can change, the original in the list stays as it is.

| Example | Kind | What you see | What you learn |
| --- | --- | --- | --- |
| Wavy Rainbow | Effect | A wave and a turning hue with three sliders | Control as a slider, Map Range |
| Mirror Swirl | Effect | Two distortions one after the other | A changed UV goes through several nodes |
| Kick Pulse | Effect | Every kick zooms into the picture | Audio |
| Trails | Effect | Bright parts leave a trail | Previous Picture |
| Zoom Echo | Effect | An echo that keeps growing out of the picture | Pass and Read Pass |
| Colour per Beat | Effect | The colours turn a step further with every beat | Counter and Smooth |
| Bass Follower | Effect | The picture jumps with the bass and settles slowly | Envelope Follower |
| Title Wave | Effect | A waving title over the picture | Text, and how to colour it |
| Aurora | Source | Northern lights | Noise as a picture of its own |
| Ring Swarm | Source | Many rings from one small group | Collection and Copy Number |
| Neon Path | Source | A light runs along a line in time with the beat | Path with Trim, Stroke |
| Spectrum City | Source | Bars that follow the sound | Spectrum, Floor and Fraction |
| MIDI Keys | Source | Every key you play lights up at its place | MIDI Keyboard, MIDI Pitch Bend |
| Burning Edge | Transition | The old picture burns away | From Picture, To Picture, Progress |
| Glass Layer | Mixer | The layer bends the picture below like glass | Layer Picture, Picture Below |

A source is in the Library about a second after you open it, ready for a cell. The transition is in the transition list of the decks, the mixer in the Blend list of every layer. Create examples writes all 15 into your nodes folder at once.

The [geometry graph](#creator/geometry-graphs) of the Clip Creator has three examples of its own.

## The window {#nodes-window}

| Control | What it does |
| --- | --- |
| How nodes work, Monitor, Examples | Open a tool window beside the graph: the short help, the [picture at a node](#nodes/nodes-monitor), the finished graphs |
| New | New effect, New transition, New source, New mixer |
| Open an effect... | All graphs of the nodes folder, with their kind behind the name |
| Name field | The name of the effect in the Library |
| Duplicate, Delete | Makes a copy, or removes the file after a question |
| Add to layer | Puts the effect into the first free slot of the selected layer |
| Undo, Redo | One step back or forward |
| Arrange | Places the nodes in columns from the inputs to the output |
| Group | Turns the picked nodes into a group |
| Select unused | Picks everything that does not reach the output |
| Costs | Lists what each node costs, the most expensive first. Click a row to show the node |
| Find | Finds a node by a part of its name. `Enter` picks the first one and moves the view to it |
| Snap | Nodes stick to a grid while you move them. Press Alt only after you have started to drag, and they move freely. Alt before the click makes a copy |
| Overview | A small map of the graph. Click or drag in it to move the view |
| Flow | Dots that run along the wires and show which way the picture goes |
| Values | The present numbers on the sockets and wires, see [Live numbers and the monitor](#nodes/nodes-live) |
| Export, Import | Copy the graph with its pictures and LUTs to the path in the field File path, or read one from there. You can also drop a `.nyxfx` file on the window |
| Create examples, Open folder | Writes all examples into the nodes folder, or shows the folder |

The panel at the side has:

- **Effect controls:** the sliders of the effect, up to 16. Each has a label and a default value.
- **About this effect:** author, credits and licence. Ask others to check with you before changing it puts a note with your name at the top for everyone who opens the file. It does not stop anybody.
- **Selected node:** its name, its group and how often it reads the picture. Hold the mouse on a node for a moment to read what it does.
- **Zoom** and **Mouse and keys:** a reminder of the most important actions.

The line below the graph is green when the effect compiles. When something is wrong it is red and names the node and the problem. The last line says Saved or Saving....

## Live numbers and the monitor {#nodes-live}

Two tools show what happens inside a graph. Together they answer most questions of the kind "why does nothing move?".

### Values on the wires {#nodes-live-values}

Values is on at the start. Every socket and every wire then shows the number that runs through it right now: sound, MIDI, OSC, macros, values of the program, time, beat, controls and everything that is calculated from them. A colour shows as a small square.

So you see at once whether a signal arrives and how big it is. Read the number before you set From low and From high of a Map Range, then you do not have to guess.

A picture, a noise or a shape has another value at every point, so its wire stays empty. Look at those in the monitor.

### The monitor {#nodes-monitor}

1. Press Monitor. The window Node monitor shows the picture at the selected node, with the clip of the selected layer.
2. Click one node after the other, from left to right. The place where the picture turns wrong is the place to look at.
3. Click a point in the picture. Below the picture, Value shows the numbers at this point, and the wires of this node show them too.
4. Right click a node and choose Show in the monitor to pin it, then you can work on another node and still watch this one. Unpin lets the monitor follow the selection again.

A node with several outputs has a list for the output. A transition has the slider Progress, a mixer the slider Opacity. The monitor works for every kind of graph and inside groups, and when it cannot show a node it says why. While its window is closed it costs nothing.

## Working in the graph {#nodes-graph}

### Mouse {#nodes-mouse}

| Action | How |
| --- | --- |
| Add a node | Right click empty space or press `Shift+A`, then type a part of its name. `Enter` adds the first one |
| Connect | Drag from an output (right side) to an input (left side) |
| Add a node that fits | Drag a wire and let go on empty space. The menu lists only nodes that can take this wire, and the one you pick is connected at once. Also show nodes that do not fit lists all of them |
| Put a node into a wire | Double click the wire and pick a node, or drop a loose node on the wire |
| Remove a wire | Drag the connected input away |
| Change a value | Drag the value box (with Shift finer), or double click it and type a number or a formula |
| Open the settings of a node | Double click its title |
| Make an input a slider | Right click the node, Make an input a slider |
| Copy a node | Press Alt first, then drag the node |
| Select several | Ctrl+click nodes, or Shift+drag on empty space for a box |
| Move the view | Middle mouse button, drag empty space, or the mouse wheel (with Shift sideways) |
| Zoom | Ctrl and the mouse wheel |

### Numbers and formulas {#nodes-numbers}

Double click a number, type and press `Enter`.

| You type | You get |
| --- | --- |
| `0.35` | The number |
| `1/3`, `2*pi`, `sqrt(2)` | The result of the formula |
| `*2`, `/2` | The present value doubled, or halved |
| `+0.1` | 0.1 more than now |

A comma works like a point: `0,35`.

### Keys {#nodes-keys}

| Key | What it does |
| --- | --- |
| `Ctrl+Z`, `Ctrl+Y` | Undo, redo |
| `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` | Copy, cut, paste, duplicate |
| `Ctrl+A`, `Delete` | Select all, delete |
| `Ctrl+F` | Find a node |
| `Ctrl+G` | Group the selection |
| `Ctrl+M` | Comment around the selection |
| `Ctrl+L` | Arrange the selected nodes |
| `Ctrl+K` | Remove the links of the selection |
| `Ctrl+P` | Pack two numbers into a vector or three into a colour |
| `Ctrl+Shift+A` | Select the nodes that do not reach the output |
| `I` | Put a node into the wire under the mouse |
| `Alt+B` | Bypass: the first input goes straight through |
| `Alt+R` | Rename the node |
| `F` | Show the selection, or everything |
| `=`, `-`, `0` | Zoom in, zoom out, 100 percent |

You can change them in Settings, Shortcuts.

### The menu of a node {#nodes-menu}

| Entry | What it does |
| --- | --- |
| Settings of the node... | The file, the text, the address or the code of the node, like a double click on the title. For Image File, LUT, Video Clip, Text, Shader Code, MIDI Controller, MIDI Note, OSC Address and Program Value |
| Open the group | Goes into a group, like a double click |
| Copy, Duplicate, Delete, Group the selection | As with the keys above |
| Rename... | A name of your own. Use the normal name takes it back |
| Change into | Turns the node into another kind. Choose a group and a kind. Wires and values that fit stay, and a message says how many links were removed |
| Copy the values, Paste the values | Takes the values over to all selected nodes. Values with the same name change, the others stay |
| Bypass | Passes the first input straight on, so you can compare with and without the node |
| Put a comment around the selection, Colour | Keeps a big graph clear |
| Pack into a vector or colour | Joins two numbers to a vector or three to a colour |
| Arrange the selection, Align left, Align top, Spread out from left to right, Spread out from top to bottom | Tidies up the picked nodes |
| Turn into a collection, Turn back into a group | See [Sources, mixers, passes and collections](#nodes/nodes-sources) |
| Show in the monitor | Pins this node in the monitor. Choose it again to let go |
| Make an input a slider | The input gets a slider in the effect slot |
| Remove all links of the selection, Disconnect inputs, Disconnect outputs | Take the wires away |

A right click on a comment and on empty space has its own menu, for example Add a comment and Edit the text.

### Values {#nodes-values}

There are four kinds of values. The colour of a socket shows the kind:

| Kind | Colour of the socket | What it is | Goes into |
| --- | --- | --- | --- |
| Number | Grey | One value | Everything, it is copied into every part |
| Vector 2 | Green | A position with X and Y | Vector 2 |
| Colour | Orange | Red, green, blue | Colour with alpha, too |
| Colour with alpha | Pink | A colour with transparency | Colour, the alpha is dropped |

An input with a wire shows no value box, the wire wins. A new wire into an input replaces the old one. A connection that would make a loop is refused. Nodes such as Add, Mix or Clamp work with every kind.

The dot in the title of a node shows its cost: green is low, yellow medium, red high.

> Tip: A number that you change by hand builds the shader again, which takes a moment. For everything that has to move during the show, use a Control, a Macro, an LFO or another live value.

## Groups, comments, copy and paste {#nodes-groups}

A group turns several nodes into one. That keeps a big graph clear, and you can use the group as often as you like.

1. Select the nodes and press `Ctrl+G`. Type a name.
2. Double click the group to work inside it. Back leaves it.
3. Inside, Group Input nodes are the inputs of the group and Group Output nodes its outputs. The default of a number input is the value that you see on the group.
4. Add it again with Your groups in the add menu. When you change a group, every copy of it in this effect changes.

- Groups can contain groups, up to 4 levels.
- Inside a group the line below the graph shows no errors. Whether the whole effect is right you see there when you go back. Every change is saved all the same, so a running effect changes along with it. The live numbers and the monitor work inside a group too.
- Undo starts again when you open or leave a group.
- The Output node cannot be in a group.

A comment is a coloured box with text. `Ctrl+M` puts one around the selection, a right click on empty space adds a free one, and a double click changes the text.

Copy and paste also work between two effects and between two NyrexVJ windows. Groups come along. What does not fit is left out, and a message says so.

## MIDI, OSC and values of the program {#nodes-signals}

These nodes bring something from outside into the graph. They work in effects, sources, transitions, mixers and groups. A knob that is also mapped to a control of the program reaches the node all the same.

| Node | What it gives |
| --- | --- |
| MIDI Controller | A knob or fader, from 0 to 1 |
| MIDI Note | One key or pad: Held, Velocity, Seconds since the last press, Presses |
| MIDI Keyboard | The last key that was played: Note, Velocity, Held, Seconds |
| MIDI Pitch Bend | The wheel, from -1 to 1 |
| OSC Address | A number from any address |
| OSC Value | A number from `/nyrex/node/1` to `/nyrex/node/16` |
| Program Value | A value the program knows already, for example an LFO, the timecode or the sound of a group |
| Clock, Date | The time and the date of this computer |

### Take over a knob or a key {#nodes-midi}

1. Add MIDI and OSC, MIDI Controller or MIDI Note.
2. Double click the title of the node.
3. Move the knob or press the key on your controller. The window shows its number and its channel.
4. Press Use it on any channel, or Use it on this channel when two devices send the same number.

A keyboard on stage is a good reason for this: with the example MIDI Keys every key that is played lights up in the picture.

### Read an OSC address {#nodes-osc}

1. Switch on Receive OSC messages in Settings, Control, OSC. Otherwise the list of the node says OSC is off.
2. Add MIDI and OSC, OSC Address and double click its title.
3. Send something from your phone or the other program. Received lists the addresses with their present number.
4. Click the address, or type it.
5. Set Lowest and Highest to the range that is sent. Value then goes from 0 to 1. Raw gives the number as it is, and Live is 1 once something has arrived.

Argument picks a number when a message carries several. The list holds up to 256 addresses with 16 numbers each.

## Nodes with memory {#nodes-memory}

A shader normally knows only the present frame. These nodes remember something from one frame to the next:

| Node | What for | Tip |
| --- | --- | --- |
| Smooth | Makes a jumping value soft. Rise and Fall are the seconds up and down | Rise 0.02 and Fall 0.6 turn a kick into a flash that fades |
| Envelope Follower | Follows the strength of a signal with Attack, Release and Hold | Put it behind Audio, Bass |
| Sample and Hold | Keeps a value until Take goes from 0 to 1 | A new value on every beat, see below |
| Counter | Counts how often Count went from 0 to 1. After Steps it starts again | Share goes into a hue, so the colour turns step by step |
| Trigger | One pulse when a value crosses Level | Margin keeps it calm when the value trembles, Pause is the shortest time between two pulses |

A random colour on every beat:

1. Add Maths, Random and Input, Time. Connect Time to Seed of Random, so the number changes all the time.
2. Add Memory, Sample and Hold. Connect Random to Value.
3. Add Logic, Beat Trigger and connect it to Take. From now on the value stays still for one beat.
4. Add Colour, Rainbow Palette and connect Sample and Hold to Position.

The list Start says what happens when a new clip starts: Keep running goes on, Reset on clip start begins again. The same effect on two layers remembers separately. Nothing of it is saved with the show, so after loading a show the memory is empty.

> Note: Nodes with memory work with numbers, not with pictures, and only in effects and sources. Transitions and mixers cannot use them. For a picture that remembers, use Previous Picture or Pass and Read Pass.

## Pictures, video and text {#nodes-pictures}

| Node | Where to choose the picture |
| --- | --- |
| Image File | Double click the title and choose a file. Snapshot of the output takes the present picture of the show |
| Video Clip | Double click the title and choose a video of the Library. It plays in a loop. When the same clip runs on a layer, both show the same moment |
| LUT | Double click the title and choose a `.cube` file. LUT folder opens the folder |
| Camera Picture, NDI Picture, Spout Picture | The number on the node is input 1 to 4. The source itself is chosen in the Clip window of such a clip, see [Live sources: Spout, NDI and cameras](#live-sources) |
| Text | Double click the title and type up to 240 characters |

The settings of a Text node have the text, Font, Size, Horizontal alignment and Colour. Own fonts go into the fonts folder as `.ttf`, `.otf` or `.ttc` files. The background is clear, and several Text nodes in one graph can look different.

To lay a text over the picture:

1. Add Colour, Blend. Connect Picture to Base and the Colour of the Text node to Top.
2. Add Vector, Split Colour, connect the Text node to it and its Alpha to Amount of Blend.
3. Connect Blend to Output. The example Title Wave shows the same with a wave.

One graph can use up to 6 different pictures (files, live pictures, video and text together) and 2 LUTs. The same picture in several nodes counts once. All graphs of a show together keep up to 24 text and video pictures open. Files are read in the background, so opening one never holds up the output. When a file is missing the picture stays clear, and the log says which one.

## Canvas for the event graph and the geometry graph {#nodes-canvas}

The rules of the [event automation](#timeline/timeline-events) and the [geometry graphs](#creator/geometry-graphs) of the Clip Creator use the same canvas. Mouse and keys are the same there, also Snap, Overview, Find, Bypass and putting a node into a wire. Errors are red on the node, warnings yellow, with the message as a tooltip. Groups, live numbers and the monitor exist only in the node effect editor.

## Transitions from nodes {#nodes-transitions}

1. Press New, New transition. The graph starts with From Picture, To Picture, Progress and Output and mixes the two.
2. Progress runs from 0 to 1 while the transition goes. Use it to drive a shape, a movement or a mix.
3. Both pictures have to reach the Output, otherwise the graph is refused.
4. Press Monitor and move the slider Progress to see every moment of it.
5. Choose the transition for a deck under Your transitions, see [Your own transitions](#decks/custom-transitions).

The transition is saved as a `.nyxtr` file in the nodes folder, together with a shader file of the same name in the shaders folder. A shader file that you wrote yourself is never replaced.

## Sources, mixers, passes and collections {#nodes-sources}

These are for the moment when a simple effect is not enough.

- **A source** draws a picture without an input. It becomes a clip in the Library, and its controls are the shader controls of the clip.
- **A mixer** gets Layer Picture, Picture Below and Layer Opacity and returns the mix. The opacity of the layer is applied on top. When it does not compile it is marked with (!), and the layer uses its normal blend mode.
- **Passes:** Pass draws what arrives into a buffer (A to D), Read Pass reads it anywhere. Reading the pass you are in gives the last frame, so you can build feedback. Delay Value gives a value from up to 120 frames ago. All of them together can use 4 buffers.
- **Collections:** right click a group, Turn into a collection. The group then runs up to 64 times. Copy Number tells each copy which one it is, and Combine adds the copies, keeps the lightest, lays them over each other or averages them.
- **Your own code:** double click a Shader Code node. An ISF header with `INPUTS` at the top turns up to four float or bool inputs into Value 1 to 4 of the node.

Not every node exists in every kind of graph. The add menu lists only those that work:

| Nodes | Effect | Source | Transition | Mixer |
| --- | --- | --- | --- | --- |
| Sound, beat, LFO, macros, MIDI, OSC, Program Value, Clock, Date | Yes | Yes | Yes | Yes |
| Image File, LUT, Camera, NDI, Spout, Video Clip, Text, Person | Yes | Yes | Yes | Yes |
| Pass, Read Pass, Delay Value, nodes with memory, Previous Picture | Yes | Yes | No | No |
| Picture, Sample Picture and everything that reads the picture of the layer: Blur, Edges, Sharpen, Colour Split, Glow | Yes | No | No | No |
| Depth | Yes | No | No | No |

> Note: Mixers do not work in linear light, and they ignore Fit and Fill of an own layer size and the channel switches of a clip.

## All nodes {#nodes-catalogue}

There are 171 nodes. Their names, pins and options are English in every language, and the groups are the same as in the add menu. The tables list the inputs, the options (values on the node itself) and the outputs. Start with these: Sample Picture to read the picture at a changed position, Mix to blend two things, and Beat, LFO or Audio to make something move.

### Input {#nodes-cat-input}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Picture | The picture that comes into the effect, with alpha. | - | - | Colour |
| Previous Picture | The picture this effect made in the previous frame, for trails and echoes. Needs a second picture buffer. | - | - | Colour |
| UV | The position in the picture, 0 to 1 from the lower left corner. | - | - | UV |
| Centered UV | The position with 0,0 in the middle, x corrected by the aspect ratio. | - | - | UV |
| Time | The running time in seconds. In a source it follows the speed and pause of the clip. | - | - | Seconds |
| Beat | The beat position, counting up by one every beat. | - | - | Beats |
| Audio | The audio analysis: bass, mid, high, the overall level and the kick pulse. | - | - | Bass, Mid, High, Level, Kick |
| Spectrum | The audio spectrum at a position from 0 (low) to 1 (high). | Position | - | Value |
| Waveform | The audio waveform at a position from 0 to 1. | Position | - | Value |
| Control | The value of effect control 1 to 16, which are the sliders of the effect. | - | Control (1 to 16, whole numbers) | Value |
| Macro | The value of knob 1 to 64 of the Dashboard. The first eight are the macros. | - | Macro (1 to 64, whole numbers) | Value |
| LFO | A low frequency oscillator on the beat clock: one cycle takes the chosen number of beats. | - | Shape (Sine, Triangle, Saw, Square); Beats per cycle (0.25 to 64) | Value |
| Number | A constant number. | - | Value (-16 to 16) | Value |
| Colour | A constant colour. | - | Red (0 to 1); Green (0 to 1); Blue (0 to 1) | Colour |
| Vector 2 | A constant pair of numbers. | - | X (-2 to 2); Y (-2 to 2) | Vector |
| Clock | The time of day of this computer. Day goes from 0 at midnight to 1 at the next midnight. | - | - | Hours, Minutes, Seconds, Day |
| Date | The date of this computer. | - | - | Year, Month, Day |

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
| Quantize | Rounds the value to a number of steps, for stepped movement. | Value, Steps | - | Result |
| Factorial | The product of all whole numbers from 1 to the value: 4 gives 24. Values are rounded and end at 20. | Value | - | Result |
| Replace Broken Values | Puts a value of your choice in place of numbers that are not valid. | Value, With | - | Result |

### Vector {#nodes-cat-vector}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Make Vector 2 | Builds a pair of numbers from X and Y. | X, Y | - | Vector |
| Make Colour | Builds a colour from red, green and blue. | Red, Green, Blue | - | Colour |
| Add Alpha | Adds an alpha value to a colour. | Colour, Alpha | - | Colour |
| Split Colour | Splits a colour into red, green, blue and alpha. | Colour | - | Red, Green, Blue, Alpha |
| Split Vector 2 | Splits a pair of numbers into X and Y. | Vector | - | X, Y |
| Distance | How far two positions are apart. | A, B | - | Distance |
| Normalize | The direction of a vector, with the length 1. | Vector | - | Direction |
| Dot Product | How much two directions agree. | A, B | - | Dot |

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
| LUT | Grades the colour with a `.cube` file of the LUT folder. Double click the title to choose the file. | Colour, Amount | - | Colour |
| Colour Harmony | The opposite colour and two neighbours on the colour wheel. | Colour | Spread (0 to 0.5) | Complement, Left, Right |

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
| Flip | Mirrors the whole picture from left to right, top to bottom or both. | UV | Flip left to right (0 to 1, whole numbers); Flip top to bottom (0 to 1, whole numbers) | UV |

### Noise {#nodes-cat-noise}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Noise | Smooth value noise that moves over time. | UV, Scale, Speed | - | Value |
| Fractal Noise | Fractal noise of 1 to 5 layers. | UV, Scale, Speed | Octaves (1 to 5, whole numbers) | Value |
| Cells | The distance to the nearest point of a moving cell pattern. | UV, Scale, Speed | - | Distance |
| Static | Fine grain like an old TV, new every frame. | UV, Speed | - | Value |
| Ridged Noise | Fractal noise folded into sharp ridges. | UV, Scale, Speed | Octaves (1 to 5, whole numbers) | Value |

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
| Line | A straight line through the middle, with an angle and a width. | Position, Angle, Width, Softness | - | Mask |
| Checker | A chess board pattern with square cells. | UV, Cells | - | Value |
| Stripes | Soft stripes at an angle that can move. | UV, Frequency, Angle, Speed | - | Value |
| Path | A line through up to six points, open or closed. Gives the distance to the line, whether you are inside and the place along the line. Trim cuts a piece out, Move shifts single points. | UV, Trim From, Trim To, Move 1, Move 2, Move 3, Move 4, Move 5, Move 6 | Points (2 to 6, whole numbers); Closed (Open, Closed); X 1 to X 6 and Y 1 to Y 6 (-2 to 2) | Distance, Inside, Along |
| Stroke | Draws a line from a distance, for example from Path. Offset draws it beside the path. | Distance, Width, Softness, Offset | - | Mask |
| Heart | A heart. | Position, Size, Softness | - | Mask |
| Moon | A crescent moon. | Position, Radius, Shift, Softness | - | Mask |
| Parallelogram | A slanted box. | Position, Width, Height, Slant, Softness | - | Mask |
| Vesica | The almond shape where two circles overlap. | Position, Radius, Overlap, Softness | - | Mask |

### Filter {#nodes-cat-filter}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Blur | A blur of the incoming picture with 2 to 16 samples on a disc. | UV, Radius | Samples (2 to 16, whole numbers) | Colour |
| Edges | An edge detector on the brightness of the incoming picture. It reads the picture 4 times. | UV, Strength | - | Value |
| Sharpen | Makes edges crisper. | UV, Amount | - | Colour |
| Colour Split | Moves red and blue apart in a direction, like a bad lens. | UV, Amount, Angle | - | Colour |
| Glow | Lets bright parts shine over their surroundings. | UV, Radius, Strength, Threshold | - | Colour |

### Spectrum {#nodes-cat-spectrum}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Spectrum Range | The average and the highest level between two positions of the spectrum, 0 is the lowest and 1 the highest frequency. | From, To | - | Level, Peak |
| Read Spectrum Bin | The level of one of 64 bands, 1 is the lowest. | - | Bin (1 to 64, whole numbers) | Value |
| Spectral Centroid | Where the weight of the sound is, from 0 (dark, much bass) to 1 (bright). | - | - | Centroid |
| Spectral Flatness | Near 1 for noise and claps, near 0 for clear tones. | - | - | Flatness |
| Spectral Flux | How fast the spectrum changes. Jumps up on hits and new sounds. | - | - | Flux |

### Logic {#nodes-cat-logic}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Gate | Lets the value through while Open is on, otherwise gives 0. | Value, Open | - | Result |
| Beat Trigger | Gives 1 for a short time at the start of every beat, or every few beats. | Length | Every beats (1 to 64, whole numbers) | Trigger |
| Beat Counter | Counts the beats from 0 up and starts again, and gives the share from 0 to 1. | - | Every beats (1 to 64, whole numbers); Count to (2 to 64, whole numbers) | Count, Share |
| Beat Toggle | Switches between 0 and 1 every few beats. | - | Every beats (1 to 64, whole numbers) | State |
| And | 1 when both inputs are on. | A, B | - | Result |
| Or | 1 when one of the inputs is on. | A, B | - | Result |
| Not | Turns on into off and off into on. | Value | - | Result |

### Memory {#nodes-cat-memory}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Smooth | Follows a value softly. Rise and Fall are the seconds up and down. | Value, Rise, Fall | Start (Keep running, Reset on clip start) | Value |
| Envelope Follower | Follows how strong a signal is: up with Attack, down with Release. Hold keeps the peak for a while. | Value, Attack, Release, Hold | Start (Keep running, Reset on clip start) | Level |
| Sample and Hold | Takes the value when Take goes from 0 to 1 and keeps it until the next time. | Value, Take | Start (Keep running, Reset on clip start) | Value |
| Counter | Counts every time Count goes from 0 to 1. After Steps it starts again at 0, with 0 steps it counts on. | Count, Back to 0 | Steps (0 to 256, whole numbers); Start (Keep running, Reset on clip start) | Count, Share |
| Trigger | Gives 1 for one frame when a value crosses the level. | Value, Level | Fires (Going up, Going down, Both); Margin (0 to 1); Pause (0 to 4); Start (Keep running, Reset on clip start) | Pulse, Above, Seconds |

### Pictures and Vision {#nodes-cat-pictures}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Person | The person mask, 1 where a person is. Needs [person detection](#live-sources/person-detection). | UV | - | Mask, Ready |
| Depth | The depth of the picture, 0 far and 1 near. Only in effects, and it needs Depth for effects in Settings, Video. | UV | - | Depth, Ready |
| Image File | A picture file, or a snapshot of the output. | UV | - | Colour, Ready |
| NDI Picture | The picture of NDI input 1 to 4. | UV | Input (1 to 4, whole numbers) | Colour, Live |
| Spout Picture | The picture of Spout input 1 to 4. | UV | Input (1 to 4, whole numbers) | Colour, Live |
| Camera Picture | The picture of camera 1 to 4. | UV | Camera (1 to 4, whole numbers) | Colour, Live |
| Video Clip | A video of the Library that plays in a loop. | UV | - | Colour, Ready |
| Text | A text as a picture with a clear background. | UV | Size (0.02 to 0.9); Align (Left, Middle, Right); Red (0 to 1); Green (0 to 1); Blue (0 to 1) | Colour, Ready |

### MIDI and OSC {#nodes-cat-signals}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| MIDI Controller | The last value of a knob or fader, CC 0 to 127, from 0 to 1. | - | Controller (0 to 127, whole numbers); Channel (All, 1 to 16) | Value |
| MIDI Note | One key or pad: held or not, how hard, the seconds since the last press and the number of presses. | - | Note (0 to 127, whole numbers); Channel (All, 1 to 16) | Held, Velocity, Seconds, Presses |
| MIDI Keyboard | The last key that was played: its number, how hard, held or not and the seconds since then. | - | Channel (All, 1 to 16) | Note, Velocity, Held, Seconds |
| MIDI Pitch Bend | The pitch bend wheel, from -1 to 1 with 0 in the middle. | - | Channel (All, 1 to 16) | Bend |
| OSC Value | A number that is sent to `/nyrex/node/1` to `/nyrex/node/16`, from 0 to 1. | - | Slot (1 to 16, whole numbers) | Value |
| OSC Address | A number that is sent to an address of your choice. Lowest and Highest become 0 and 1. | - | Argument (1 to 16, whole numbers); Lowest (-100000 to 100000); Highest (-100000 to 100000) | Value, Raw, Live |
| Program Value | A value that the program knows already, for example an LFO, the timecode or the sound of a group. | - | - | Value |

### Transition (only in transition graphs) {#nodes-cat-transition}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| From Picture | The colour of the picture the transition leaves, at a position. | UV | - | Colour |
| To Picture | The colour of the picture the transition goes to, at a position. | UV | - | Colour |
| Progress | How far the transition is, from 0 at the start to 1 at the end. | - | - | Progress |

### Group (only inside a group) {#nodes-cat-group}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Group Input (Number, Vector 2, Colour, Colour with alpha) | One input of the group node. | - | Default (Number only) | Value |
| Group Output (Number, Vector 2, Colour, Colour with alpha) | One output of the group node. | Value | - | - |

### Passes, Collection, Mixer and Utility {#nodes-cat-more}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Shader Code | Your own GLSL code. Double click the title to edit it. | UV, Colour, A, B | Value 1 (0 to 1); Value 2 (0 to 1); Value 3 (0 to 1); Value 4 (0 to 1) | Colour |
| Pass | Draws what arrives into a buffer and passes it on. Read Pass can read it at other places. | Colour | Buffer (A, B, C, D); Size (0.25 to 1) | Colour |
| Read Pass | Reads a buffer that a Pass node writes. In the same pass it gives the last frame. | UV | Buffer (A, B, C, D) | Colour |
| Delay Value | The value of some frames ago. Uses one buffer. | Value | Buffer (A, B, C, D); Frames (1 to 120, whole numbers) | Value |
| Copy Number | Inside a collection: the number of this copy, how many there are and the share from 0 to 1. | - | - | Index, Count, Share |
| Collection | Runs a group many times and puts the copies together. | Copies | Combine (Add, Lightest, Over, Average) | Colour |
| Layer Picture | In a mixer: the picture of the layer. | UV | - | Colour |
| Picture Below | In a mixer: the picture of the layers below. | UV | - | Colour |
| Layer Opacity | In a mixer: the opacity of the layer. | - | - | Opacity |

### Output {#nodes-cat-output}

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Output | The result of the effect. There must be exactly one, and its colour is what the effect returns. | Colour | - | - |

## Controls, files and sharing {#nodes-share}

### Sliders for your effect {#nodes-controls}

1. Under Effect controls press + Control and type a label.
2. Set the default value.
3. Under Look and range choose what it is: Slider, Switch or Trigger button. A unit (percent, pixels, degrees, seconds), a range and a group are optional.
4. Read the control in the graph with a Control node. Or right click a node and choose Make an input a slider, which does all of this at once.

A control without a label does not show on the effect. Sliders can follow the music, MIDI, OSC and the timeline like those of every other effect. In a source and a transition they are the shader controls, in a mixer they stand next to the Blend list.

### Give an effect to others {#nodes-files}

An effect is a `.nyxfx` file in the folder `nodes` of the [data folder](#files/data-where), a transition a `.nyxtr`, a source a `.nyxsrc` and a mixer a `.nyxmix` file. They are small text files.

- **Send it:** use Export. When the effect uses pictures or LUTs, a folder with them appears beside the file, for example `Logo files` beside `Logo.nyxfx`. Send both together, best as a ZIP. The other person unpacks it and drops the file on the NyrexVJ window, and the pictures and LUTs come along by themselves. A name that exists gets a number.
- **Pictures and LUTs:** About this effect lists the files the effect needs, missing ones in red. Copy the files next to the effect puts copies into the nodes folder, so it does no harm when you move the originals. Videos belong to the Library and do not come along.
- **Your name:** About this effect has fields for the author, credits and a licence, and an option that asks others to check with you before they change it.
- **Presets** remember a node effect by its name. When the file is missing on another computer, that slot stays empty and a warning names the effect. Send the `.nyxfx` file along with a preset.

## Limits and what happens when a graph is wrong {#nodes-limits}

When a change makes the graph invalid, the last good version of the effect keeps running. The message stands on the node, and the effect has a red mark in the effect list and the rack. An effect that never worked lets the picture through unchanged. So you cannot break the show with a half finished graph, but build new effects before the evening.

| Limit | Value |
| --- | --- |
| Nodes and links in a graph | 96 and 256 |
| Nodes and links after the groups are put in | 384 and 1,024 |
| Nodes in the groups of all collections together | 4,096 |
| Controls of an effect | 16, with labels of up to 24 characters |
| Reads of the picture per pixel | 64 (Blur counts its samples, Edges counts 4) |
| Different live values (macros, MIDI, OSC, values of the program, clock, date) | 32 |
| Different pictures (files, live pictures, video, text) | 6 |
| LUTs | 2 |
| Nodes with memory | 32 |
| Buffers for Pass and Delay Value | 4 |
| Groups in one file | 16, up to 4 levels deep, 8 inputs and 8 outputs each |
| Comments in a graph | 32, 200 bytes each |
| Code of a Shader Code node | 8 KiB |
| Node effects in the Library | 64 |
| Size of a file | 256 KiB |

Over a limit, the editor says so on the node. Previous Picture needs a second picture buffer and costs graphics memory, and the line below the graph says when it is used. There are no nodes that send MIDI or OSC.

# Plugins {#plugins}

A plugin adds something to NyrexVJ that the program does not have itself: a new effect, a source for modulation, a picture or a connection to another program. You do not need plugins for a show. If you want some, start with the official ones, they install with one click.

Related: [Effects](#effects), [FFGL plugins](#shaders/ffgl-plugins), [CLAP and VST3 for the clip sound](#video/clip-sound), [Macros, LFOs and the beat grid](#modulation)

## Official plugins {#official-plugins}

The NyrexVJ project makes these plugins itself. They are free, also for paid shows, and exist for Windows and Linux (64 bit).

| Plugin | Kind | What it does |
| --- | --- | --- |
| Heat Map | Video effect | Colours the picture like a heat camera |
| Light Leaks | Video effect | Soft light drifts in from the edges, like in an old film camera, and can flare up on every beat |
| Light Sweep | Video effect | A band of light sweeps over the picture in time with the beat |
| VHS | Video effect | Colour bleed, tracking errors and scan lines like a worn tape |
| Bar Counter | Image source | Bar, beat, phrase and tempo in big digits |
| Countdown | Image source | Counts down to a time of day, runs as a timer or shows the clock |
| Beat Patterns | Modulation | Five sources that follow the beat, from a pulse to a build over many bars |
| Euclid Rhythms | Modulation | Rhythms beyond four to the floor: Euclid patterns, chance gates and rolls |

### Install one {#plugin-first}

1. Open Settings, Plugins, Official plugins and press Show the official plugins. Nothing is loaded from the internet before that.
2. Press Install next to the plugin. NyrexVJ downloads the file for your system and compares it with its checksum.
3. A new plugin is switched off. Tick Enable for it under Installed plugins.
4. Use it: a video effect is in the effect list, an image source and a modulation source get a slot, see [Use a plugin](#plugins/plugin-enable).

When a newer version is there, the button reads Update to and the version. Switch the plugin off first, then update it.

You may use these plugins for free. Changing them or passing them on needs the written permission of MarlonXDev, link to [NyrexVJ-Plugins on GitHub](https://github.com/MarlonXDev/NyrexVJ-Plugins) instead. NyrexVJ itself is under the MIT licence.

## What a plugin is {#plugin-what}

| Kind | What it adds | Where you find it |
| --- | --- | --- |
| Modulation source | A number that moves, about 60 times a second | As Plugin 1 to Plugin 8 next to the audio bands |
| Image source | A picture of 1280 x 720, about 30 times a second | As the clips Plugin Source 1 to Plugin Source 4 |
| Video effect | Changes the picture of an effect slot | In the effect list |
| Sync source | Tempo and beat of another program or device | In Settings, Sync, Plugin sync |

> Warning: A plugin is a program with the same rights as NyrexVJ. There is no sandbox. Enable only plugins from sources you trust, and try every plugin before the show.

## Use a plugin {#plugin-enable}

Plugins are off until you tick Enable in Settings, Plugins. What comes next depends on the kind:

- **Modulation source:** pick it for Plugin 1 to 8 in Modulation sources. Then choose that name as the source of a modulation, like Bass or Kick.
- **Image source:** pick it for one of the four slots in Image sources. Then put the clip Plugin Source 1 to 4 into a cell.
- **Video effect:** press Add to the selected layer or Add to master, or take it from the effect list.
- **Sync source:** choose it in Settings, Sync, Plugin sync.

`--no-plugins` starts NyrexVJ once without any plugin. That helps when a plugin makes trouble.

## Install and remove {#plugin-install}

A plugin from another source is a folder with a `plugin.json` and a library file.

1. Open Settings, Plugins and press Open plugins folder.
2. Put the plugin folder into it, so that you have `plugins/<folder>/plugin.json` with the library next to it (`.dll` on Windows, `.so` on Linux).
3. Press Rescan. The plugin appears in the list.
4. Tick Enable. Only now does NyrexVJ open the library.

**Remove it:** untick Enable, close NyrexVJ and delete the folder. A plugin that came in a [community package](#presets/community-packages) is removed together with the package. When a plugin of a show is missing, its effect lets the picture through and the effect list says why.

At most 16 plugin folders are read.

## The Plugins page {#plugin-manager}

Under Installed plugins every plugin shows its name, its version, its category, what it needs and its state:

| State | Meaning |
| --- | --- |
| Not enabled | Switched off. None of its code has run |
| Loading, Loaded | The library is being opened, or its sources can be used |
| Failed | The plugin broke a rule. It stays off until you restart NyrexVJ. The reason is shown |
| Not compatible | It was made for another version or system |
| Safe mode | It was running when NyrexVJ crashed. Press Enable again when you have found the cause |

Next to a slot you see how the source runs: Idle, the slowest call in milliseconds, Slowed down or Failed with the reason. A source runs only while something uses it.

Extra plugin folders in the same page names more folders that are searched for FFGL, CLAP and VST3 plugins.

## Parameters {#plugin-parameters}

The controls of a source are on the Plugins page: sliders, whole numbers, switches, lists and text. Reset to defaults sets them back. The values are saved and come back after a restart.

For a video effect the first four numbers and switches are also the sliders of the effect slot. Only those can follow the music, MIDI or an animation.

## Video effects {#plugin-effects}

A video effect of a plugin works like any other effect, with opacity, blend mode, bypass and automation. There are two ways it can run:

| Way | What it means |
| --- | --- |
| On the processor | The picture comes back one to three frames late. The page shows it as Delay on screen |
| On the graphics card | No delay. The plugin hands over shader passes and NyrexVJ draws them. The page says Runs on the graphics card |

- A slow effect repeats its last picture instead of stopping the show.
- On the processor pictures up to 1920 x 1080 are processed, larger ones pass through unchanged.
- An effect goes back to the processor when its passes take longer than 6 ms for three frames.
- An offline render leaves plugin effects out.

> Tip: Where the timing has to be exact, take a built-in effect, an [ISF](#shaders/isf) filter or a node effect.

## Sync sources {#plugin-sync}

A sync source reports the tempo and the beat of something with its own clock. NyrexVJ keeps the clock and smooths it like every other source, see [Show sync and timecode](#sync).

- With the source on Automatic a plugin comes after Timecode and before Ableton Link.
- It drives the clock only while somebody else takes part and it reports a tempo. Without new data for one second it shows No answer, and NyrexVJ takes the next source.
- When it fails or is switched off, the clock keeps its last tempo. Nothing jumps.
- Send my tempo to the plugin and Share play and pause are off at the start.

There is an adapter for a separate Link bridge program, see [The Link bridge](#sync/link-bridge). Do not use it together with the built-in Ableton Link.

## Safety {#plugin-safety}

A plugin must not stop your show. NyrexVJ watches every call:

| Call | Time allowed |
| --- | --- |
| A modulation value, a sync update, a parameter | 20 ms |
| A picture of an image source or an effect | 100 ms |
| Creating and destroying an instance | 500 ms |
| Loading the library | 1 s |

A plugin that is too slow, hangs or returns nonsense is switched off for the session, the picture goes on, and the list shows the reason. After a crash the plugin that was running stays off at the next start (Safe mode), so the program does not crash again and again.

What NyrexVJ cannot do is stop a plugin from doing harm on purpose or from writing into memory that is not its own.

### Reasons you may read {#plugin-reasons}

| Reason | Meaning |
| --- | --- |
| Load error | The library could not be opened or is built wrong |
| Call failed, Exception | An error inside the plugin |
| Time budget exceeded | A call took too long or never came back |
| Invalid result | A picture with the wrong description |
| Memory guard | The plugin wrote behind its picture. It is switched off at once |
| Limit reached | Too many instances or sources |
| Process stopped | Its own process ended again and again |

## Running a plugin in its own process {#plugin-process}

Tick Run in its own process and the plugin runs in a second NyrexVJ process. When it crashes, hangs or wants too much memory, only that process ends and your show goes on. This is the safer way for a plugin you do not know well. It is off at the start.

- The process is started again up to 3 times within a minute. After that the plugin is off with the reason Process stopped.
- It has a memory limit of 2 GiB.
- You see it as a second NyrexVJ in the task list. It ends together with the program.
- Every call takes a little longer, a picture about 1 ms.
- Effects always run on the processor there.

It is still not a sandbox. The plugin can read files, use the network and start programs.

## Limits {#plugin-limits}

| Limit | Value |
| --- | --- |
| Plugin folders | 16 |
| Sources per plugin | 32 (8 for plugins older than API 1.2) |
| Parameters per source | 16 (4 for plugins older than API 1.2) |
| Instances | 12 per plugin, 24 in total |
| Share of one thread | 80 percent, then the source waits and the page says Slowed down |
| Log lines | 20 a second per plugin |
| Calls that never came back | 16 in a session, then no plugin is loaded any more until a restart |

## API versions and categories {#plugin-versions}

This part is for people who write plugins. The interface is a C header with version 1.4. A plugin for an older 1.x version keeps working. One that needs a newer version is listed as Not compatible.

| Version | What it added |
| --- | --- |
| 1.0 | Modulation sources and image sources |
| 1.1 | Capabilities (`requires` and `has_capability`), `get_limits`, `set_error` |
| 1.2 | Sync sources, categories, typed parameters, more sources and parameters |
| 1.3 | Video effects |
| 1.4 | Shader passes for video effects, drawn by NyrexVJ on the graphics card |

| Category in `plugin.json` | Kind |
| --- | --- |
| `control.input` | Modulation source |
| `source.video` | Image source |
| `sync.provider` | Sync source |
| `effect.video` | Video effect, needs API 1.3 |

The names `source.audio`, `control.output`, `effect.audio` and `service.background` are kept free for later. A plugin that uses one is Not compatible.

## Writing a plugin {#plugin-write}

A plugin is one library with one exported function, `nyrexvj_plugin_entry`. The header is plugins/include/nyrexvj_plugin.h, the full reference is docs/PLUGINS.md of the project.

1. Write `plugin.json`: the format `nyrexvj-plugin`, a unique id, a name, a version, the API version and the library file for each system (`linux-x64`, `windows-x64`).
2. Write the entry function. It fills in a table with the sources, their kind and their parameters.
3. Write the function of each kind. A modulation source writes a number from 0 to 1, an image source a picture of 1280 x 720 as RGBA with straight alpha, a sync source the tempo and its status, a video effect an output picture.
4. Build a shared library. Plain C99 is enough.
5. Copy the folder into the plugins folder and check it with `--plugin-selftest FOLDER`, once with and once without `--plugin-isolated`.

Calls run on threads of their own. A plugin must not wait for ever, must not start threads that live longer than `destroy`, and needs a lock around global state.

## Example plugins {#plugin-examples}

| Folder in the project | What it shows |
| --- | --- |
| plugins/example/ | A modulation source (Pulse) and an image source (Plasma) |
| plugins/example-sync/ | A simulated sync session with typed parameters |
| plugins/example-effect/ | A video effect on the processor (Tone) |
| plugins/example-gpu-effect/ | A video effect with shader passes (Colour Split) |
| plugins/link-bridge-adapter/ | The adapter for the Link bridge |

```
cmake -S . -B build
cmake --build build --target nyrexvj_example_plugin
```

The result is the folder `build/plugins/nyrexvj-example`. Copy it into the plugins folder.

## Files and start options {#plugin-files}

| File or option | What it holds or does |
| --- | --- |
| `plugins/<folder>/plugin.json` | The description of a plugin |
| `plugins/config.json` | Which plugins are on, their slots and values |
| `plugins/disabled.json` | The plugins in safe mode |
| `--no-plugins` | Starts once without plugins |
| `--plugin-selftest FOLDER` | Loads a plugin, checks it and ends with 1 on an error |

## What is not checked and not tried {#plugin-tried}

The rules above are covered by automatic tests on Windows and Linux with test plugins that break every rule on purpose. Not tried by the developers: plugins of other authors, sync plugins with a real partner such as Ableton Live, and the cost of video effects on many different graphics cards. Look at Delay on screen and at the frame rate before you use one in a show.

# Bring a Resolume show over {#resolume-import}

ResoPort reads a composition that you saved in Resolume and builds a NyrexVJ show from it. Clips, names, decks and blend modes come along, effects do not. This page shows the way and the work that is left. What exactly is read is in [Importing from Resolume (ResoPort)](#presets/resoport). Related: [The window at a glance](#tour), [Presets and sessions](#presets).

## What comes along {#reso-what}

| Comes along | Does not |
| --- | --- |
| Video and picture clips at the same place in the grid | Effects and their values. They are listed in the report |
| Names of clips, decks and the composition | Generators of Resolume, except text if you tick it |
| Opacity and blend mode of the layers | Clip settings such as loop, speed, in and out |
| The picture size, also an unusual one for an LED wall | Transitions. Choose them again, see [The window Transitions](#decks/transition-window) |
| Up to 16 layers, 32 columns and 16 decks | Advanced Output: slices, masks, screens |
| Text blocks, only the words, if you tick it | MIDI, OSC and DMX mappings, the dashboard |

## What you need {#reso-need}

- The composition as `.avc` file. In Resolume use Composition, Save As.
- The media files, best in the same folder as the `.avc` file.
- FFmpeg for the videos. DXV files are converted to HAP on the way, that takes time and space on the disk.

## Step by step {#reso-steps}

1. Save your open NyrexVJ show with `Ctrl+S`.
2. Open File, Import Resolume composition (ResoPort)..., or drop the `.avc` file onto the window.
3. If the media are somewhere else, type that folder into the second field.
4. Press Check file and read the report. It names the clips that will come, the files that are missing and what is left out.
5. Untick decks that you do not need.
6. Choose the mode. Save as a new preset, keep the open composition is the safe one.
7. Press Import and wait until the media are copied.
8. Play every column once. Clips that are still being converted appear after a while.

## The work after that {#reso-after}

1. Save report before you go on. It lists every effect with its values, layer by layer.
2. Put similar effects in place. Most have a counterpart with the same or a similar name in the Library.
3. Set loop mode and speed for clips that need it. Several cells at once go with [Shared settings](#clip-grid/cell-selection).
4. Build the outputs new, see [Projector or LED wall](#projector-led) or [Several world screens in one picture](#world-screens).
5. Set up the controller new, see [Set up a MIDI controller](#midi-controller).

## What is called what {#reso-words}

| In Resolume | In NyrexVJ |
| --- | --- |
| Click on the name of a clip, to select it | `Ctrl` and click on the cell |
| Sources | The clips in the [Library](#library), filters 2D, 3D and Generators |
| Beat Snap | [Quantize](#clip-grid/quantize) in the Trigger window |
| Autopilot | The [autopilot](#clip-window/clip-autopilot) of a layer, and the one for [whole columns](#show-tools/column-pilot) |
| Dashboard | [Macros](#modulation/macros) and the [Dashboard](#modulation/dashboard) |
| Envelopes | [Animations](#show-tools/animations) |
| Layer Router | The clips under the filter Routing, see [Video routing](#outputs/video-routing) |
| Advanced Output, screens and slices | Settings, Output, Output windows, with up to four outputs and 16 slices each, see [Slices and picture area](#outputs/slices) |

## If it does not work {#reso-trouble}

| What you see | What to do |
| --- | --- |
| The file ends in .pack or .avc2 | Open it in Resolume and save it as `.avc` |
| Many media not found | Copy the media next to the `.avc` file, or type their folder and press Check file again |
| The video is there, but stays black | It is still being converted, or it is DXV and FFmpeg is missing. See [DXV videos](#video/dxv) |
| You do not like the result | Restore the composition from before the import, or Edit, Undo |

> Note: ResoPort was made with a small number of real Resolume files. Check your show from the first to the last column before you play it.

# Move a show to another PC {#move-show}

You built the show at home and play it on another computer. A show package carries the show with all its files in one file. This page shows how to pack, open and check it. All the details of the package are in [Show packages](#presets/show-packages). Related: [A backup PC for the evening](#backup-pc), [Files and the data folder](#files).

## What travels and what does not {#move-what}

| Travels in the package | Stays behind |
| --- | --- |
| Decks, clips, effects, colours, macros | Plugins. The other PC needs them installed |
| Your images, videos, shaders, models, picture sequences, your own transitions and video transitions | Live sources: Spout, NDI, cameras and streams |
| Text clips, particle clips and clip lists, also with the videos that are only in a list | The [event rules](#timeline/timeline-events) and the sets of the [DJ show automation](#timeline/timeline-dj-show) |
| Node effects, your own sources, transitions and mixers made of nodes, with their pictures, LUTs and fonts | Saved effect chains in the folder `chains`. The effects in the deck do travel |
| The line-up with decks, logos and colours | The emergency picture, it belongs to the settings of the PC |
| Presets and venue setups that you tick | OBS with its scenes and stream key |
| The cue list and the timeline, if you tick them | The graphics driver and FFmpeg |
| MIDI, OSC and DMX mappings and shortcuts, with Pack my controls | The choice of audio device, camera and NDI sender, and the switches for Spout and NDI |

A version before 0.137.0 does not know text clips, particle clips, clip lists, picture sequences, video transitions and node mixers in a package yet. It opens the package anyway but leaves these things out. Use the same version on both PCs.

## Pack it {#move-pack}

1. Open File, Export show package....
2. Type a name, then press Suggest a place or type a path on your USB stick.
3. Open Presets to pack too and Venue setups to pack too and tick what you need.
4. Tick Pack the cue list, Pack the timeline and Pack my controls if you use them.
5. Press Check what goes in. Read the list: missing files are named here.
6. Press Create the package. At the end a line says Show package saved with the path.

## Open it on the other PC {#move-open}

1. Install NyrexVJ, best the same version, and set up FFmpeg, see [Setting up FFmpeg for video](#install/install-ffmpeg).
2. Copy the package from the stick to the disk of the PC.
3. Drop the file onto the NyrexVJ window, or open File, Import show package.... Press Check package.
4. If files with the same names are there, choose Keep mine, Keep both or Replace mine, save it first.
5. Press Import, then Open the show.

## Check it there {#move-check}

- Open Window, Pre-show check.
- Choose the audio device and play music.
- Pick the display of each output, or load the venue setup and look at the display list. The number of a display differs from PC to PC.
- Load the controller profile and move every fader once.
- Play every column once and watch the frame rate. A weaker card may need Layer resolution at Balanced.
- Switch on Spout or NDI again and look into OBS.

## If it does not work {#move-trouble}

| What you see | What to do |
| --- | --- |
| Some cells are empty or say File missing | Press Find missing files and point to the drive with the originals |
| The package is refused | It comes from a newer NyrexVJ or it is damaged. Update this PC and copy the package once more |
| A line says that entries of an unknown kind were ignored | This version is older than the package. Update this PC and import it again |
| Videos do not play | FFmpeg is missing on this PC |
| An effect is missing | It belongs to a plugin. Install it under Settings, Plugins |
| The colours of the output are different | The display settings belong to the venue setup and to the screen, see [The display of an output](#color/color-display) |

<!-- part: Settings and help {#help} -->

# Troubleshooting and FAQ {#troubleshooting}

Start with what you see. The first part of this chapter goes by symptom and names the quick checks first. The second part goes by area and quotes messages as the program shows them. In the middle of a show go to [During the event](#event-checklists/during-event), it is shorter. Related: [When it stutters](#stutter), [Checklists: before and during the event](#event-checklists), [Performance](#performance).

## What do you see? {#symptoms}

| Symptom | Go to |
| --- | --- |
| No picture at all | [The picture is black](#troubleshooting/black-picture) |
| The preview is fine, the output is black or stands still | [Black output](#troubleshooting/black-output) |
| You start clips, and the audience sees nothing of it | [Black output](#troubleshooting/black-output) |
| The audio meters do not move | [No sound arrives](#troubleshooting/no-sound) |
| The meters move, the picture does not react | [The visuals do not react to the music](#troubleshooting/no-reaction) |
| The picture is beside the beat | [The beat is wrong](#troubleshooting/no-beat) |
| OBS shows nothing | [OBS shows nothing](#troubleshooting/obs-nothing) |
| The world shows nothing | [The stream does not appear in VRChat](#troubleshooting/no-vrchat-stream) |
| Lamps are wrong, dead or stuck | [The light is wrong](#troubleshooting/light-wrong) |
| The controller does nothing | [The controller does nothing](#troubleshooting/controller-dead) |
| A click does nothing, or a window or a setting is gone | [After an update something works differently](#troubleshooting/after-update) |
| It stutters | [When it stutters](#stutter) |
| A video does not play | [A video does not play](#troubleshooting/video-no-play) |
| The program closed itself or does not start | [The program crashed](#troubleshooting/crash), [Start-up](#troubleshooting/trouble-start) |

## The picture is black {#black-picture}

Go through the list from top to bottom. The window Output shows whether the picture is black in NyrexVJ itself.

| Check | How |
| --- | --- |
| Is Blackout on? | Press `B` once. The button Blackout in the Status window lights up while it is on |
| Is the emergency picture on? | Press `Ctrl+Shift+E` once. It lies over everything, and set to a color it can be black |
| Is the master level at zero? | The fader V in the block Comp, or Level in the Master window |
| Does a clip play? | A playing cell has a frame in the accent colour. Press `1` |
| Is the layer visible? | Fader V and M of the layer up, B off, and no other layer on S (solo) |
| Is the crossfader on the empty side? | Move it to the middle, or set the layers to Neutral |
| Is it an effect? | Switch the master effects off with B, one after the other |
| Is the clip itself black? | Try Plasma. If that works, look at the Clip window of the other clip, it names the error |
| Is this PC a standby or a follower? | A standby holds its outputs black on purpose, see [Hot standby](#sync/sync-failover) |

If OUTPUT BLACK stands in the menu bar, the output watch has found the black picture, see [Output and memory watch](#performance/perf-watch).

## Black output {#black-output}

The window Output in NyrexVJ shows a picture, but the projector, the second screen or OBS does not, or the picture there stands still.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| The output window is black | A slice hides everything: Show this slice is off, or a mask image is missing | Settings, Output: look at the slices. Reset everything for this output helps if you have no mapping to lose |
| The output window shows a grid | Test pattern is on | Untick it |
| The output window stands still | Freeze is on for this output | Untick it |
| Everything the audience sees stands still, and the window Output says Not visible yet | The [still picture](#master/still-picture) is on | Press `Ctrl+Shift+F` |
| You start clips and nothing changes, the deck tabs say PREPARING | You are [preparing a deck](#line-up/prepare-deck) that is not on air | Press Take on air, or Done to go back |
| There is no output window | It was closed, for example with `F8` or `Ctrl+Shift+D` | `F8` opens it again |
| Display missing | The display is off or not connected | Switch it on. The window goes back to it by itself |
| OUTPUT FROZEN in the menu bar | The picture has not changed for five seconds | Start another clip. If a camera or a stream is on air, its signal is gone |
| Everything stands still, also the clock | The graphics driver has restarted, or the program hangs | Wait ten seconds, then start NyrexVJ again and restore the last autosave |

## No sound arrives {#no-sound}

1. Open the tab Audio. If a meter moves, the sound is there, go on with the next section.
2. Read the line under the list Source at the top of this tab. Waiting for this program means that the program is closed or plays nothing yet. No sound is arriving on this device means that the device is there but silent.
3. Did you choose one program? Start the music, open the list again and take the program that plays now. The browser with the music may be another one than last time, see [Only the sound of one program](#one-program-sound/oneprog-trouble).
4. Play music and try the entries under System audio. Windows often has several devices with nearly the same name. The right one is the one on which you hear the music. Press Refresh devices if your device is missing.
5. Choose Demo signal. If the meters move now, NyrexVJ is fine and the cause is the device or its level.
6. For an input, check in Windows under Settings, Privacy, Microphone that desktop programs may use it.

More cases are in [When something does not work](#audio/audio-problems), and how to hear only one program is in [Only the sound of one program](#one-program-sound).

## The visuals do not react to the music {#no-reaction}

The meters move, but the picture does not.

1. Open the window Layer, Audio reactivity. In one row the first list must not be Off, and the slider must be above zero.
2. Give the value room. If Opacity already stands at 1, a slot cannot push it higher. Set it to 0.6.
3. Look whether the layer you changed is the one you see. Its tag in the layer strip is lit when it is selected.
4. For an effect, choose a band in the row under its sliders, a mode and a target, see [Reacting to the music](#effects/effect-react).
5. Bass and Level stand at the top or at the bottom all the time: switch on Automatic gain in Settings, Audio, or change Gain by hand.

Without an audio source the clips follow the BPM clock, so they still move, but not with the music.

## The beat is wrong {#no-beat}

| What you see | What to do |
| --- | --- |
| No tempo is found, Listening for the beat... | The music has no clear kick. Tap `Space` at least eight times. Or choose Improved under Beat tracking |
| The tempo is half or double | Press /2 or x2 next to the BPM field |
| The tempo is right, the hits come early or late | With Improved move Audio latency. For every other source use Latency in Settings, Sync |
| It fits at your desk, but in the world the picture is ahead of the music | The stream needs time. Set the [Delay](#audio/audio-delay) |
| Changes come on the wrong beat of the bar | Press Bar start here in the Trigger window exactly on the one |
| The tempo jumps around | Switch off Sync BPM to audio and tap. Or lower Beat sensitivity |
| A clip starts late | Quantize waits for the beat. Set it to Off in the Trigger window |
| Tapping changes nothing | Another source leads the clock. Settings, Sync, Clock source to Manual |
| Nothing moves at all | The transport is on Pause. Press Play below the grid |

## OBS shows nothing {#obs-nothing}

1. Is Send to OBS via Spout ticked in the menu Output? The status bar must show Spout. Spout works on Windows only.
2. Is the obs-spout2-plugin installed, and was OBS started again after that?
3. Is the source of the kind Spout2 Capture, and is the sender NyrexVJ picked in it?
4. Is the source visible (the eye) and not behind another one?
5. On a laptop with two graphics cards both programs must run on the same card. Set both to High performance in the Windows graphics settings.
6. Did you choose another layer for Spout under Output, Video routing...? Set it back to Master.

If nothing helps, open the output window with Output, Open output windows and take it in OBS as Window Capture, or use NDI. The whole way is in [Stream into a VRChat world](#stream-to-vrchat).

## The stream does not appear in VRChat {#no-vrchat-stream}

Look for the place where the picture gets lost, from your PC to the world.

| Step | Check | If it fails |
| --- | --- | --- |
| 1. NyrexVJ | The picture is in the window Output | [The picture is black](#troubleshooting/black-picture) |
| 2. OBS | The picture and the sound meter move, OBS says that it is live | [OBS shows nothing](#troubleshooting/obs-nothing) |
| 2. Without OBS | The status bar shows Sending and a bit rate | Settings, Stream: the line of each target names the reason, see [If it does not work](#stream-to-vrchat/stream-trouble) |
| 3. Server | The link for viewers plays in VLC on another PC | Key wrong, bit rate above the limit, wrong server. Look at the page of the service |
| 4. World, player | The player is on AVPro or Stream, not on YouTube or Unity | Change the type and enter the link again |
| 5. World, link | It is the link for viewers, `rtspt://` or `https://` with `.ts` or `.m3u8` at the end | The address for sending never plays |
| 6. VRChat | Allow Untrusted URLs is on in the settings of VRChat | Every guest needs it for servers that are not on the list of VRChat |
| 7. World, others | Another guest sees it | Then only your own VRChat has the problem: press the button for loading again on the player |

- **Only some guests see it.** Some have Untrusted URLs off, some a weak connection. The world can have a second player with a lower quality.
- **It breaks off after a while.** The upload or the server is at its limit. Lower the bit rate by a third.
- **Picture without sound.** Look at the meters in OBS, or at the bar under Sound in Settings, Stream. A stream that was started with Sound on Off has no sound track until you start it again. Then check the volume of the player and of the world in VRChat.
- **The delay is long.** An `.m3u8` link is ten seconds and more behind. Ask your service for an `rtspt://` link.

## The light is wrong {#light-wrong}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| No lamp does anything | The strip is off, at the wrong edge or cut off in OBS | Settings, Stage: Draw the strip into the video, Position. Look at the picture in OBS |
| No lamp does anything, the strip is there | The [Light master](#stage/light-master) is at zero, or Light blackout or Blackout is on | Pull the Light master up, switch both off. They are in the Master window too |
| The light of your light program does not arrive | Another program holds the port, or the universe has another number | See [When nothing arrives](#stage/light-input-trouble) |
| Moving heads swing to the side in a blackout | Pan and tilt follow the Light master | Untick M in the row of the channel. For a light program fill in Channels of the light master |
| All lamps stay on or blink in a row | A test pattern is still running | Set Test patterns to Off |
| The wrong lamps react | Universe or channel is wrong, or the Channel layout | Set 40 columns per universe (520 cells) and compare the patch |
| The light flickers or trembles | Too little bit rate, or the strip was scaled | 1920 x 1080 all the way, more bit rate |
| The lamps follow late | That is the delay of the stream | Nothing to do. Picture and light have the same delay and fit together |
| Art-Net does not arrive | Address, port or firewall | Settings, Stage: the green line Sending to with the packet counter. Then the firewall of the other PC |
| Lamps stay on after the end | NyrexVJ sets the light to zero when it closes. Another program is still sending, or NyrexVJ did not close normally | Start NyrexVJ again and pull the Light master to 0, or close the other program |

The way from the start is in [VRSL light through the picture](#vrsl-light) and [Light with HNode](#hnode).

## The controller does nothing {#controller-dead}

1. Settings, Control, section MIDI: is the controller picked under Device, and is the line under it green?
2. Move a fader. If Last message changes, the connection works and only the mapping is missing or on another page.
3. If nothing arrives, another program holds the controller. Close it. DJ programs and the software of the maker do that often.
4. Was the cable out for a moment? Press Refresh devices and pick the controller again.
5. A fader does nothing until you have moved it far? [Faders pick up the value first](#control/midi-pickup) is on. Move it once past the value on the screen.
6. No device in the list: another cable, another USB port, no hub, the driver of the maker.
7. Did somebody load another profile? Load yours under Controller profiles.

The keys go on working in any case: `1` to `8` for columns, `B` for Blackout. More messages are in [MIDI or OSC does nothing](#troubleshooting/control-nothing).

## After an update something works differently {#after-update}

Version 0.137 moved a few things and changed what a click does. This is on purpose, and nothing of your work is gone.

| What you see | What has changed |
| --- | --- |
| A click on a clip in the Library or on a preset does nothing | One click only selects, so nothing goes on air by mistake. A double click plays the clip or loads the preset, see [Using a clip](#library/using-clips). The box One click is enough brings back the old way |
| A clip that you drag onto another one swaps places with it | Hold `Ctrl` while you let go, and it copies over the other one, see [Dragging cells](#clip-grid/drag-cells) |
| A setting is not where it was | Type its name into the search at the top of the settings, or look at [Where a setting has moved to](#settings/settings-moved) |
| A window is missing in the menu Timeline | All tool windows are in the menu [Window](#tour/menu-window) now |
| The visuals react differently to loud and quiet music than on another PC | Automatic gain is on in new installations and off in older settings, see [Automatic gain](#audio/analysis-gain) |
| A preset that you deleted is not gone from the disk | It waits in the [trash](#presets/preset-trash) of the tab Presets, and you can bring it back |
| A key without `Ctrl` does nothing to the show | An editor is in front, for example the timeline or the Clip Creator. That way you start nothing by mistake while you build, see [Safe during the show](#interface/live-safety) |
| A question comes before the outputs close or something is deleted | A wrong click no longer turns the screen dark. `Enter` is a yes, `Esc` is a no |
| The old picture stays for a moment while a show loads | It stays until the first clips of the new show are ready, then the transition runs. The switch is called Load a show with its transition, see [Settings, Output](#settings) |
| A new Strobe flashes more slowly than its rate says | All Strobes together flash at most 3 times a second, see [Flashing light](#effects/strobe). The effect Strobe in old shows keeps its speed |
| The visuals react more strongly with Voicemeeter or a 7.1 headset | Devices with more than two channels are heard louder on Windows now. Turn the gain down if you had turned it up before, see [Automatic gain](#audio/analysis-gain) |
| A key or a cue for a deck does nothing, and a message says The deck is missing | This deck does not exist any more. Before, an empty deck went on the screen |
| The laser stays off after an emergency stop | It waits until somebody arms it again, see [After an emergency stop](#stage/laser-stop) |
| The standby PC sends no light | It is silent while it waits and starts in the moment it takes over, see [Hot standby](#sync/sync-failover) |
| The network output stops after 90 seconds | The server refused the key, the name or the password. A target that was already live is never given up, see [Network output](#live-sources/network-output) |
| Buttons in German say Ebene, Knoten or Zeitleiste | The German interface says Ebene instead of Layer, Knoten instead of Node and Zeitleiste instead of Timeline everywhere |

You do not find a function at all? Press `Ctrl+Shift+P` and type what you want to do.

## The program crashed {#crash}

Start NyrexVJ again. The window Recover your work opens.

1. Select the first line of Autosaves, it is marked latest and at most 30 seconds old when you changed something.
2. Press Restore selected. All decks and clips are back.
3. Start a column if nothing plays. Then check the output, Spout and the audio device.

The network output never starts again by itself. Spout and the NDI sender of the main picture start again if they were on when you closed the program normally.

If it crashes again right away:

| Try | How |
| --- | --- |
| Without plugins | Start with `--no-plugins` |
| Without the session | Press Start fresh in the window, or start with `--fresh` |
| With the standard layout | Start with `--reset-interface` |
| An older version | Settings, Updates, Versions, see [Updates](#install/updates-intro) |

For a long evening switch on Start again by itself after a crash in the settings, see [After a crash: Recover your work](#interface/crash-recovery). Afterwards please send a report, see [Collecting a report](#troubleshooting/trouble-report).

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

## Network streams, NDI and cameras {#trouble-streams}

| What you see | Likely cause | What to do |
| --- | --- | --- |
| NDI runtime not found. See Settings, Stream. | The NDI runtime is not installed or not found | Install the NDI runtime with Download NDI Tools. NDI was never run with the real runtime. |
| Network streams are not available | The FFmpeg libraries are missing | Set up FFmpeg, see [FFmpeg](#video/ffmpeg). |
| The four stream clips stay empty | Allow network stream inputs is off, as it is at the start | Tick it only if you want to receive video from the network. |
| A listener address is refused | A udp:// or srt:// listener address without a host would open a port on every network card | Use an address such as 127.0.0.1, or tick Listen on all network addresses. |
| Network output could not be started, or Connection failed, trying again in 5 s | FFmpeg is missing (FFmpeg is needed for network output and was not found.) or the receiver cannot be reached | Set up FFmpeg, check address, port and firewall of the receiver. NyrexVJ tries again by itself. |

Try the whole way from sender to receiver at home before the event. See [Live sources: Spout, NDI and cameras](#live-sources).

## A video does not play {#video-no-play}

Video needs the FFmpeg libraries. Look at the Clip window. If it says that FFmpeg is missing, use Set up FFmpeg. If the video plays slowly, look at the list of running videos in Settings, Video, Videos, and try a HAP version of the file.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| FFmpeg is missing or incomplete. | The FFmpeg libraries are not found | Use Set up FFmpeg, see [FFmpeg](#video/ffmpeg). |
| The file of this clip is missing. The clip stays in the project and plays again as soon as the file is back. | The file was moved or renamed, or its drive is not connected | Put the file back, or link it again with the [media manager](#video/media-manager). It finds missing and duplicate media and never deletes or moves anything. |
| A video ends too early | The file is cut short | Cut test files give a message. Damaged files from real sources were not tried, so copy or convert the file again. |
| A Dolby Vision or HDR10+ file looks wrong | The list of running videos only detects and names them. The base layer plays and the extra data is ignored | Convert the file to HDR10 (PQ, BT.2020) or to SDR before the show. |

## A video looks flat and grey {#hdr-flat}

The file is probably an HDR video. The list of running videos in Settings, Video, Videos says so.

1. Open Settings, Video, Colour.
2. Tick Tone map HDR videos to SDR. A settings file from an old version has it off.
3. Leave Convert video colours on the graphics card on, otherwise the first option does nothing.
4. Still wrong? Change Reference white and Video peak.

HAP videos and videos that the processor converts stay flat. Convert such a file to SDR before the show.

## A shader does not compile {#shader-error}

The Clip window shows the message with the line number of your file. Fix the file and save it, NyrexVJ reloads it. The last working version keeps playing until then.

## MIDI or OSC does nothing {#control-nothing}

The settings page shows the last message that arrived. If it changes, the connection works and only the mapping is missing. If it does not change:

| Signal | Check |
| --- | --- |
| MIDI | The right entry under Device. No other program holds the controller. On Linux it is listed by `aconnect -l` |
| OSC | Receive OSC messages is ticked, the port is 9010, and the firewall lets the other computer in |
| DMX | Receive DMX over Art-Net is ticked, the port is right, and the desk sends to this computer. The window counts the packets |

Output, MIDI, OSC and DMX monitor... shows everything that arrives.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| NyrexVJ could not open this MIDI port | The port is gone, or another program has it | Connect the controller again, close the other program or choose another port |
| The web page does not load | The web interface is off until you turn it on, and every request needs the token | Tick Turn on the web interface and use the token shown there |
| A guest shows could not sign in, is locked out for a minute or uses a version that does not fit | The invitation does not fit, too many wrong tries, or another version | Send a new invitation. Both computers need the same version. See [Collaboration](#control/control-collab) |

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

If an update keeps failing, take the file from the Releases page and replace the old one by hand. Your data folder is not touched. See [Updates](#install/updates-intro).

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
| The video below a transparent 3D layer disappears when you add an effect | A light effect (Glow, Light Rays and others) throws light into the empty area, or a smear or echo effect repeats the object there | Put the effect on a layer below or on the master chain, or use an effect that keeps the transparent area. |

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

## Collecting a report {#trouble-report}

The bug report form on GitHub asks for the version of NyrexVJ, what happened, your system and graphics card, and the report file or the end of the log. Settings, Problem report puts it together for you.

- **This computer** lists the version, the system, the processor, the memory, the graphics card with its OpenGL version, whether FFmpeg is loaded, the audio source and the data folder.
- **Problems** counts the errors and warnings in the log of this session and shows the last of them in red and yellow. It also says when the last session ended with a crash. Open log file shows the log in the file manager.
- **Report for GitHub** has a box for what happened. Create report file writes a text file into the `reports` folder of the data folder with all of the above, the crash report of the last session, the end of the previous log and the end of this log. Your home folder becomes `~`, your user name becomes `[user]`, and secrets become `[hidden]`. Show file shows it, Copy text copies it, and Report on GitHub opens a new bug report with the version and the system filled in and shows the file, so that you can drag it into the issue.

Read the file before you upload it. Names of your files, clips and folders outside the home folder stay in it.

Without the program, or if it does not start, collect the same by hand:

1. Open the data folder with File, Open data folder.
2. Take the end of `nyrexvj.log`. After a crash take `nyrexvj.previous.log` too, because the next start renames the old log to it and replaces an older one. After a very long run there can be a `nyrexvj.earlier.log` with the part before.
3. After a crash the window Recover your work shows the crash report and the end of the previous log under Details for bug reports. Copy details copies them.
4. For a video problem press Copy video path report (Settings, Video, Videos). For a Mixxx problem press Copy diagnostics (Settings, Sync, Mixxx).
5. Look through the text before you post it. Secrets are replaced by `[hidden]`, but the names of your files and folders are not, see [Log, crash report and what to send](#files/data-logs).

NyrexVJ sends nothing by itself. Post the text or the file at [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues).

## Questions that come up {#faq}

| Question | Answer |
| --- | --- |
| Is it free? | Yes. NyrexVJ is open source under the MIT licence, also for paid events |
| Does it need the internet? | Only for updates and for downloads that you start yourself, for example FFmpeg. Everything else works offline, and nothing from your computer is sent |
| Can I use it with VRChat? | Yes, that is what it was made for. See [Stream into a VRChat world](#stream-to-vrchat) |
| Do I need OBS? | No. NyrexVJ can send the stream itself, see [Straight from NyrexVJ](#stream-to-vrchat/direct-way). OBS is still good when you want to mix in other pictures |
| Can the visuals hear only the music and not my voice chat? | Yes, on Windows and Linux: choose the program with the music as the source, see [Only the sound of one program](#one-program-sound) |
| Can they hear a single tab of the browser? | No, a browser is heard as a whole. Take a second browser only for the music, see [One browser for the music only](#one-program-sound/oneprog-browser) |
| Which computer do I need? | A graphics card with OpenGL 3.3 is enough to start. For VRChat and the show on one PC use a fast card and read [When it stutters](#stutter) |
| Does it run on a Mac? | Yes, from macOS 11, on Apple silicon and Intel. It has not run on a real Mac yet, see [macOS](#install/macos) |
| Does it run on Linux? | Yes, see [Linux](#install/linux). Spout is missing there |
| Can I open my Resolume show? | A large part of it, with ResoPort. See [Bring a Resolume show over](#resolume-import) |
| Do FFGL plugins work? | Yes, see [FFGL plugins](#shaders/ffgl-plugins) |
| How many screens can I use? | Up to four outputs, each with up to 16 slices. See [Outputs, mapping and OBS](#outputs) |
| Does the audience see my interface? | No, only the output window, Spout, NDI or the stream leaves the program |
| Can two people work on one show? | Yes, see [Collaboration: working on a project together](#sync/sync-collab) |
| Why do the clip names stay in English? | They match what other VJ programs call them, so you find them in tutorials |
| Where do I report an error or a wish? | On [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues), see [Collecting a report](#troubleshooting/trouble-report) |

# When it stutters {#stutter}

A smooth picture needs every frame in time: at 60 pictures a second that is 16.7 milliseconds for everything. When something takes longer, you see it. This page helps you first in the middle of a show, then to find the cause in peace, and gives settings for a PC that runs VRChat as well. The background is in [Performance](#performance). Related: [Stream into a VRChat world](#stream-to-vrchat), [Troubleshooting and FAQ](#troubleshooting).

## Right now, during the show {#stutter-now}

Do these things in this order and look at the frame rate in the status bar after each one.

1. Stop the top layer with X in the layer strip, or go to a calm column.
2. Take the last effect you added off again. The button B on it is enough.
3. Open Settings, Performance and set Layer resolution to Balanced. Hardly anybody sees the difference, but the graphics card has 44 percent less to do in clips and effects.
4. Still too slow: Layer resolution to Performance.
5. Close windows that show extra pictures: Multiview, monitors, scopes, the stage simulator, the Clip Creator.
6. Stop the recording, if one runs.
7. In VRChat switch mirrors off, hide avatars, and look at the floor.

> Tip: The program hardly reacts to your clicks any more? Press `Ctrl+Shift+E`. The audience sees the [emergency picture](#master/emergency-picture), NyrexVJ draws the show only now and then, and you have time to stop the clip or the effect that is to blame.

## Is it really NyrexVJ? {#stutter-where}

| Where it stutters | Who is to blame |
| --- | --- |
| In the window Output and in the status bar the number is orange | NyrexVJ or the graphics card, read on here |
| NyrexVJ shows a green 60, OBS stutters | OBS. Open its statistics: dropped frames because of rendering mean the graphics card is full, because of encoding mean the encoder, because of the network mean the upload |
| OBS is fine too, only the world stutters | The server, the connection of the guest, or VRChat itself |
| Only one screen or projector stutters | Its refresh rate differs from the main screen |
| Only one clip stutters | The clip: a large video, a heavy shader or 3D scene |

## Find the cause {#stutter-find}

1. Open Settings, Performance and look at the table Measured. If the row GPU is high, the graphics card is the limit. If the row CPU work is high, the processor is.
2. Press Restart measurement, play the moment that stutters and look again.
3. For the graphics card tick Measure every render pass. The table below names the clip or effect that takes the most. Untick it afterwards.
4. For the processor look at the videos. The list in Settings, Video, Videos shows size, codec and how each one is decoded.

**The usual causes, most frequent first**

| Cause | How you see it | What to do |
| --- | --- | --- |
| VRChat takes the graphics card | It is smooth as soon as VRChat is closed | The settings in the next section, less in VRChat |
| A heavy effect | Star Burst, Image Terrain, Pixel Smear, Shatter, Light Rays or Glow on several layers | Use it once on the master, or take a lighter one |
| A heavy 3D clip | Clips with 3D in the name, such as Mandelbox Fly or Tesseract | Only one of them at a time, Layer resolution Balanced |
| A 3D scene with everything switched on | Shadows, light beams and smooth edges of your own scenes | Leave 3D effects on Automatic, or set it to Reduced, see [Render quality](#performance/perf-quality) |
| Large videos | 4K, or many videos at once | HAP and 1920 x 1080, see [Batch converter](#video/batch-converter) |
| Graphics memory is full | It gets worse over time, clips appear late | Keep free for other programs, see below. Close the browser |
| The recording or the stream | It started together with it | The encoder of the graphics card, 30 pictures a second |
| Background programs | Short hitches every few seconds | Close launchers, updates, cloud sync, overlays |
| The laptop runs on battery | Everything is slow | Power supply, best performance |
| Experimental switches | Person detection, depth, optical flow, GPU particles are on | Switch them off for the show |

## Settings for an RTX card next to VRChat {#stutter-vrchat}

These are good starting values for a card of the middle class with 8 GB, for example an RTX 5060 or 4060, when NyrexVJ, OBS and VRChat run on one PC. Change one thing at a time and watch the frame rate for a few minutes.

| Where | Setting | Value |
| --- | --- | --- |
| Settings, Output | Resolution | 1920 x 1080 |
| Settings, Output | Frame rate limit | 60, or 30 if the stream has 30 pictures anyway and VRChat needs the card |
| Settings, Performance | Target frame rate | The same number as the limit |
| Settings, Performance | Layer resolution | Automatic, or Balanced if it keeps changing |
| Settings, Performance | 3D effects | Automatic |
| Settings, Performance | Keep free for other programs (0 = off) | 1024 to 1536 MB. If your card does not report its free memory, set Memory budget to 2500 MB instead |
| Settings, Performance | Release clips that are not in use when over the budget | On |
| Settings, Performance | Feedback budget (0 = off) | 256 MB |
| Settings, Performance | Particle limit per layer | 2048, GPU particles off |
| Settings, Video | Video decoder | Automatic |
| Settings, Video | Prepare the next clip of every layer | On. Off if the graphics memory is tight |
| Settings, Video | Optical flow, person detection, depth | Off |
| OBS | Encoder | NVENC, 30 pictures a second, preview switched off during the show |
| OBS | Start | As administrator. Windows then gives it its share of the graphics card |
| VRChat | Graphics | Low or medium, mirrors off, a limit on the number of shown avatars |
| VRChat | Frame rate on the desktop | Limited to 60 or less |
| Windows | Graphics settings | NyrexVJ, OBS and VRChat all on High performance |

> Note: These values are a proposal and not a measurement on your card. A rehearsal with stream, light and VRChat for half an hour shows more than any table.

> Tip: If you can choose, let VRChat run on a second PC. That helps more than all settings together.

## What helps in the long run {#stutter-later}

- Convert videos that you use often to HAP.
- Build looks from three or four layers. The guests do not see the seventh one.
- Test every column in the rehearsal with everything switched on that will run in the evening.
- Load the show a minute before it starts. NyrexVJ prepares effects and clips of all decks in the background, and after that the first start of an effect is immediate.
- Switch on Warn when memory runs low and Watch the output picture in Settings, Performance.

# Performance {#performance}

A live show needs a steady frame rate. This chapter explains the page Settings, Performance: how to see what takes the time, which settings make a real difference and how to share the computer with VRChat or OBS. If your picture stutters right now, go to [When it stutters](#stutter) first, that page is made for the moment.

Related: [When it stutters](#stutter), [Video and image clips](#video), [Checklists: before and during the event](#event-checklists), [Troubleshooting and FAQ](#troubleshooting)

## Why it matters {#perf-why}

At 60 frames per second one frame may take 16.7 milliseconds. Every layer, every effect and every large video takes a part of that time. When a frame takes longer, the picture jerks.

| This helps most | Where |
| --- | --- |
| Convert big videos to HAP | [Video and image clips](#video) |
| Draw the layers smaller | Settings, Performance, Render quality, Layer resolution: Balanced |
| Turn the most expensive effect off | [Find what costs the time](#performance/perf-find) |
| Leave room for VRChat | Settings, Performance, Frame rate, Frame rate limit: 60 or 30, and [Keep free for other programs](#performance/perf-free): 1024 MB or more |
| Hide layers you do not need | A layer at opacity 0 is not drawn and costs almost nothing |

![The Performance page of the settings](settings-performance.webp)

## Reading the Performance page {#perf-read}

### The status bar {#perf-status}

The frame rate at the bottom of the window is green while it reaches at least 92 percent of your target. Show timings in the status bar adds the processor time and the graphics time of a frame. Show CPU and memory in the status bar adds how much of the computer NyrexVJ uses. A coloured number next to it counts warnings.

### Measured {#perf-measured}

| Row | What it is | When it is too high |
| --- | --- | --- |
| Frame interval | Time from one frame to the next | You see stutter |
| CPU work | Time the processor needs per frame | Large videos, many things to prepare |
| GPU | Time the graphics card needs per frame | Heavy clips, effects or a large picture |

The columns are the average, the slowest 5 percent, the slowest 1 percent and the worst frame. Look at the slowest 1 percent: that is what the audience notices. Restart measurement begins again, use it after every change.

### Find what costs the time {#perf-find}

1. Play the moment that is slow.
2. Under Where the GPU time goes tick Measure every render pass.
3. Look at the top of the list. A pass that takes a quarter or more is marked.
4. Switch that clip or effect off, or replace it.
5. Untick the box again. It costs a little time itself and is off at every start.

## Frame rate and budget {#perf-frame}

| Setting | What it does |
| --- | --- |
| Frame rate limit | 30, 60, 90, 120, 144 or Unlimited. A limit leaves time for other programs |
| Sync to display refresh (VSync) | Waits for the display, so the picture does not tear. On at the start |
| Target frame rate | What NyrexVJ measures against. Set it to the same value as your limit |
| Use the strong graphics card on laptops | Windows laptops often have two graphics cards. This asks for the strong one after the next start |
| Detect graphics driver resets | After a reset of the driver NyrexVJ saves the show and starts itself again. Works from the next start on, see [When the graphics driver resets](#outputs/driver-reset) |

> Tip: Test the driver reset at home and not at the event: press `Win+Ctrl+Shift+B` with the option on.

## Frame pacing {#perf-pacing}

With a limit NyrexVJ sleeps for the rest of each frame, so the processor can rest. When the main window is minimised, the show runs on and only the interface is not drawn.

Two effects depend on the frame rate: the trails of Trails and Hue Feedback are shorter at 144 frames than at 60. Trails and Hue Feedback fade by time, in the section Feedback, removes that difference. It is off at the start so that older shows look the same. Turn it on for a new show, or when you play on computers with different frame rates.

## Render quality {#perf-quality}

Layer resolution draws the layers and their effects smaller and scales them up when they are mixed. Master effects and outputs stay at full size.

| Choice | Size | Good for |
| --- | --- | --- |
| Full quality | 100 percent | A strong graphics card |
| Balanced | 75 percent, about 44 percent fewer pixels | The best trade for most shows |
| Performance | 50 percent, 75 percent fewer pixels | An older computer, or VRChat on the same card |
| Automatic | 100 to 50 percent, as needed | A show with changing load |

Sharp edges get a little softer. Effects that work with pixels, such as Pixelate, Halftone, Scanlines or Film Grain, get coarser. Trails start again once when the size changes.

Automatic goes one step down when the graphics time stays above 92 percent of the budget for 20 frames, and up again when it is below 60 percent for 180 frames.

### 3D scenes {#perf-3d}

| Setting | Choices | What it does |
| --- | --- | --- |
| 3D effects | Automatic, Full quality, Reduced, Off | Shadows, light beams and smooth edges of 3D scenes. Automatic lowers them in small steps while a frame takes longer than the budget, before the layer resolution goes down |
| Smooth 3D edges | As set in the scene, Off, 2x, 4x, 8x | Smooths the edges of every 3D clip, also of models and of the built-in scenes. Smooth edges need the most graphics memory |

Next to VRChat leave 3D effects on Automatic.

## Graphics memory and warnings {#perf-memory}

When the graphics memory is full, the driver moves pictures into the slow memory of the computer, and everything stutters. VRChat needs a lot of it too.

The page shows two numbers: what the driver reports for the whole card, if it reports anything, and what NyrexVJ itself uses as an estimate.

| Setting | What it does |
| --- | --- |
| Memory budget (0 = off) | The most NyrexVJ should use. When it goes over, clips that are not playing are unloaded: prepared videos first, then images, then 3D scenes. A clip that plays is never unloaded |
| Keep free for other programs (0 = off) | How much memory of the card should stay free for VRChat, OBS and others, up to 16384 MB, see below |
| Release clips that are not in use when over the budget | Does the unloading for both numbers. On at the start |
| Also lower the layer resolution when it is still too much | When that is not enough, layers are drawn at 75 and then 50 percent |
| Warning limits | When the warnings appear |

Warnings show as a coloured number in the status bar: slow frames, dropped frames, memory near the budget, little free memory on the card and a very high upload.

### Keep free for other programs {#perf-free}

This is the setting for a PC that runs VRChat or OBS on the same graphics card. Once a second NyrexVJ reads how much memory the driver reports as free. When it is less than your number, NyrexVJ unloads clips that do not play. What plays, and the next column, stays. An unloaded clip loads again when you start it, which takes a moment.

1. Open Settings, Performance, Graphics memory and traffic.
2. Set Keep free for other programs (0 = off) to 1024 or 1536 MB.
3. Play through your show next to VRChat. When clips of the next column appear late, take a smaller number.

> Note: This needs a driver that reports the free memory. NVIDIA and AMD do, Intel usually does not. Then the setting is grey. Set a Memory budget instead that leaves several GB for VRChat, and try it with a full world.

### Large pictures and models {#perf-large}

- A picture is shown with at most 4096 pixels on its longer side. A larger one is made smaller while it loads, the file stays as it is.
- Textures of 3D models can be up to 8192 pixels and are made smaller to fit.
- An animated GIF keeps as many pictures as fit into 192 MiB.
- Clips load one after the other in the background, so the show goes on. A file that does not fit into the memory shows an error on its clip.

## Video memory {#perf-vram}

| What | Memory at 1920 x 1080 |
| --- | --- |
| The pictures NyrexVJ always needs | About 40 MiB, four times as much in 4K |
| A deck transition | About 16 MiB, freed five seconds after it |
| One prepared video clip | About 15 MB for each layer |
| A video that plays backwards | Up to 96 MiB |
| One feedback effect | 8.3 MB, 33.2 MB in 4K |
| One shader buffer | About 33 MB |

Prepare the next clip of every layer, in Settings, Video, Video playback, makes clips start without a wait. Turn it off only when memory is short.

## Feedback memory {#perf-feedback}

Effects such as Trails, Time Echo and Accumulate keep the last picture. Feedback budget (0 = off) limits their memory, 256 MB at the start. When it is full, new buffers are made smaller and the trails look softer. The page says how many run smaller.

Freeze feedback holds the trails where they are, Reset feedback clears them. Both can be on a MIDI button. See [Feedback effects](#effects/feedback-effects).

## Text and particles {#perf-generators}

| Setting | What it does |
| --- | --- |
| Particle limit per layer | 64 to 16,384, 2048 at the start. More particles than that are dropped |
| Experimental GPU particles | Lets clips that ask for it run on the graphics card |
| Graphics memory for GPU particles | 8 to 512 MB for all of them together |
| Show text and particle clips in the library | Hides them when it is off |

See [Text, particles and effect chains](#generators).

## Passes that only copy {#perf-graph}

Settings, Performance, Render graph, Skip passes that only copy leaves out steps that would not change the picture. It is on at the start, and the picture is exactly the same. Turn it off only when you suspect a fault there.

## Output and memory watch {#perf-watch}

Two watches tell you when something is wrong. They never change the show. Both are off at the start. Turn them on for an event.

| Message in the menu bar | Meaning | What to do |
| --- | --- | --- |
| OUTPUT BLACK | The picture has been black for three seconds, and neither Blackout, the master fader nor an empty deck explains it | Start another clip or column |
| OUTPUT FROZEN | The picture has not changed for five seconds although a moving clip plays | Start another clip, then look at the source |
| LOW MEMORY | Less than five percent of the memory of the computer is free | Close other programs |

You find them under Output and memory watch: Watch the output picture and Warn when memory runs low. A black video or a shader that stands still can raise the alarm as well.

## What NyrexVJ does by itself {#perf-self}

You do not have to switch any of this on.

- **No sleep during the show.** While an output window, a stream, a recording or an offline render runs, while this computer waits as a [hot standby](#sync/sync-failover), or while somebody receives your picture over NDI, OMT, SDI or the webcam, the computer does not go to sleep and the screen stays on. After that the normal settings of your system count again. With Spout NyrexVJ cannot see whether another program takes the picture. If Spout is your only way out, switch sleep and the screen saver off in Windows by hand.
- **Slow receivers do not slow you down.** NDI, OMT, SDI and the webcam send on threads of their own. When a receiver is slow, only its picture jumps.
- **Slow drives do not stop you.** A video on a USB stick or a network drive that stops answering keeps its last picture, and the sound of the other clips goes on. You can change the clip or close the program as usual.
- **Everything is prepared.** Effects, shaders and transitions of the loaded show are built in the background, so a deck change does not wait for the graphics driver.
- **An error does not end the show.** When NyrexVJ catches an internal error it saves the show, says An internal error was caught and the show was saved, and goes on. Please send the log then, see [Collecting a report](#troubleshooting/trouble-report).

On a laptop plug the power supply in. NyrexVJ asks Windows not to slow it down when its window is covered or minimised, but a limit of the maker for battery operation still counts.

## What costs time {#perf-cost}

| What | How expensive |
| --- | --- |
| A hidden layer | Almost nothing. Only a layer with a feedback effect goes on being drawn |
| A normal effect | One more pass over the picture |
| Star Burst, Image Terrain, Light Rays, Glow, Shatter, Pixel Smear | High, they read the picture many times |
| Mandelbox Fly, Tesseract, Cube Field 3D and other raymarched clips | High |
| A 4K video in H.264 | High for the processor. As HAP it costs almost nothing there |
| 3D models | By the number of triangles, on every layer that shows them |
| Live sources | Closed three seconds after the last use |

Several simple effects in a row can be built as one [node effect](#nodes), which is only one pass.

## Measured numbers {#perf-numbers}

These numbers come from a computer without a graphics card, so the milliseconds are much higher than on yours. What carries over is how much work a setting saves.

| Setting | Result |
| --- | --- |
| Three of four layers hidden | 68 percent less time per frame |
| Balanced | 38 to 40 percent less |
| Performance | 66 to 67 percent less |
| Skip passes that only copy, one layer | 37.5 percent less |
| Skip passes that only copy, four layers | 12 percent less |

To measure your own computer, run the shader benchmark in [Benchmarks](#cli/cli-bench). All measurements are in docs/PERFORMANCE.md of the project.

## Tips by symptom {#perf-symptoms}

| Symptom | Likely cause | What to do |
| --- | --- | --- |
| Low frame rate, GPU high | A heavy clip or effect | [Find it](#performance/perf-find), then lower Layer resolution |
| Low frame rate, CPU work high | Large videos | Convert them to HAP, or make them smaller |
| 60 frames on a faster display | The limit is 60 | Set Frame rate limit and Target frame rate to the rate of the display |
| Stutter when a clip starts | The clip has to load first | Tick Prepare the next clip of every layer, raise the memory budget |
| It gets worse over the evening | Memory is running out | Look at the memory numbers, close other programs, turn on the memory watch |
| Only VRChat stutters | Both programs want the whole card | Limit NyrexVJ to 60 or 30 frames, use Balanced, set Keep free for other programs to 1024 MB or more |
| Video memory full | Large videos and pictures, many trails | Lower Layer resolution and the feedback budget, close other programs |

# Settings reference {#settings}

## Opening Settings {#settings-open}

This chapter is the reference for the settings window: every page with the name of each option, what it does, its start value and its range. You do not have to read it from front to back. Search for the option in the window itself, or look it up here.

- Open the window with the menu Settings or with `Ctrl+,`. The first time it opens at the bottom right, so the deck stays visible. After that it keeps its place and its size, also after a restart.
- Drag its title into another panel to dock it, like every other window. `Esc` closes it.
- There is no Apply or Save button. A change works at once and is saved right away. The few options that wait for the next start say so in the tables.

Related: [Interface, workspaces and accessibility](#interface), [Performance](#performance), [Files and the data folder](#files)

The pages are in five groups on the left. In a narrow window they are a drop-down list instead.

| Group | Page | What you find |
| --- | --- | --- |
| Sound and beat | Audio | The sound that NyrexVJ hears, gain, beat, music events, more inputs |
| Sound and beat | Sync | Where the beat comes from, timecode, DJ players, network sync, the cue list |
| Picture and output | Output | Picture size, output windows with slices and mapping, several projectors |
| Picture and output | Stream | OBS over Spout, the network output, NDI, OMT, SDI and the virtual webcam |
| Picture and output | Recording | Start and stop, format, size, sound and folder of recordings |
| Picture and output | Video | Video playback, FFmpeg, DXV and HAP, colour, person detection, depth |
| Light and control | Stage | Light master, the VRSL strip, DMX in and out, VRChat parameters |
| Light and control | Control | MIDI, keys, Stream Deck, gamepad, OSC, web interface, Twitch, DMX input |
| Program | General | Language, what happens at the start, defaults for new clips and layers |
| Program | Appearance | Theme, interface size, contrast, status bar, workspaces |
| Program | Shortcuts | All keys: change, clear or reset them |
| System | Performance | Frame rate, render quality, what takes the time, graphics memory |
| System | Plugins | Official plugins, installed plugins, FFGL, CLAP and VST3 |
| System | Updates | Update channel, automatic checks, older versions |
| System | Problem report | System details, errors of the log, a report file |
| System | About | Version, links, the data folder |

![The General page of the settings](settings-general.webp)

## Finding a setting {#settings-search}

1. Click into Search settings at the top left, or press `Ctrl+F` while the window is in front.
2. Type a word. The search knows the names in your language, the English names and many everyday words, for example projector, headphones or phone.
3. Pick a result with the arrow keys and press `Enter`, or click it. The page opens, scrolls to the setting and marks it for about two seconds.
4. `Esc` clears the search.

`Ctrl+Shift+P` finds single settings too, together with windows and actions, see [Find an action](#show-tools/find-action). Single shortcuts are not in the search, look on the page Shortcuts for them.

Sections that can be switched on and off, such as Art-Net output or OSC, show On or Off at the right end of their title. While they are off they are closed. A click on the title opens them.

### Setting a page back {#settings-reset}

Reset this page at the top right of a page puts its values back to the start. It asks first. Your devices, folders, names, addresses, ports, universes, mappings and lists stay as they are. The button is not on the pages Stream, Plugins, Problem report and About, and on the page Recording it is locked while a recording runs. `Ctrl+Z` does not take the reset back.

## Where a setting has moved to {#settings-moved}

You know an older version? These things have a new place since 0.137.

| Setting | Before | Now |
| --- | --- | --- |
| Spout, NDI, OMT, network output and video cards for the main picture | Output | Stream |
| Video playback, FFmpeg, DXV to HAP, proxy copies, the list of running videos | Performance | Video |
| Colour, optical flow, person detection, depth for effects | Performance | Video |
| Start, stop and cancel a recording | Middle of the page Recording | Top of the page Recording |
| Interface size, contrast, keyboard navigation, window position | Four sections of Appearance | One section Interface |
| Show notes, Scopes, Clip sound, Media manager and all other tool windows | Menu Timeline | Menu [Window](#tour/menu-window) |
| Export a show overview | Menu Timeline | Menu File |
| Find an action | Menu Timeline | Menu Edit |
| Lock the interface | Menu Timeline | Menu View |

## Audio {#settings-audio}

The sound that NyrexVJ hears and what it makes of it. The same controls are in the Audio window, and [Audio and music](#audio) explains them.

| Option | What it does | Default and range |
| --- | --- | --- |
| Source | Off, Demo signal, one program, System audio (what your PC plays) or an input such as a microphone or a line-in, see [Choosing a source](#audio/sources) | Off |
| Level | Shows the level after Gain, with the words Sound arrives or No signal next to it | Display |
| Refresh devices | Looks for programs and devices again | Button |
| Automatic gain | Brings quiet and loud music to the same level | On in a new installation, off with settings from an older version |
| Gain | Makes the sound louder or quieter for the analysis only | 1.0. 0.1 to 8.0 |
| Smoothing | Makes the bands calmer | 0.5. 0 to 1 |
| Beat sensitivity | Decides how easily a beat is found | 0.5. 0 to 1 |
| Spectrum scale | Logarithmic, Linear or Mel | Logarithmic |
| Sync BPM to audio | Sets the BPM of the show to the detected tempo | Off |
| Mode (Beat tracking) | Classic or Improved | Classic |
| Audio latency | Moves the beat against the sound. Only with Improved | 0 ms. -250 to 250 ms |
| Tempo range | Automatic, 60-120 BPM or 100-200 BPM | Automatic (80 to 200) |
| Tempo | Normal, Half time or Double time | Normal |
| Delay | Holds the sound back before the analysis, see [Delay for a stream that arrives later](#audio/audio-delay) | 0 s. 0 to 30 s |
| Delay beat and title from DJ software too | The same delay for the beat of DJ programs and for track titles | On |
| Channel | Analyse Mix, Left or Right | Mix |
| Bass and mid split, Mid and high split | Where Bass ends and Mid begins, and where High begins | 150 Hz and 2000 Hz. 60 to 400 and 800 to 6000 Hz |
| Sensitivity (Music events) | How easily Snare, Hi-hat, Build-up, Breakdown and Drop are found | 0.5. 0 to 1 |
| More inputs and mix | Up to eight inputs and a mix of them. Each has a gain and In mix. Drives the show and Recorder source choose who gets which sound | |
| Connect lost devices again | Connects an input again when it comes back | On |

## Sync {#settings-sync}

Beat clock, timecode, DJ players and cues. [Show sync and timecode](#sync) explains each source.

| Option | What it does | Default and range |
| --- | --- | --- |
| Clock source | Where the beat comes from: Automatic, Manual, Audio, MIDI clock, Timecode, Pro DJ Link, Network, Ableton Link, Mixxx or Plugin sync | Manual |
| Latency | Moves the beat against the source | 0 ms. -500 to 500 ms |
| Align to the bar start | Waits for the start of the bar when the clock changes | On |
| Half and double time | Corrects a source that sends half or double the tempo | |
| Timecode | LTC input and LTC input 2, and MTC. When LTC and MTC both run, LTC wins | |
| Listen for Pro DJ Link beats | Listens on UDP port 50001. Follow player takes Automatic or Player 1 to 6 | Off |
| Listen for StageLinq devices | Shows Denon devices in the network | Off |
| Follow Ableton Link | Beats per bar (1 to 16), Send my tempo to Link and Share play and pause. The official builds leave Link out and offer the Link bridge | Off, 4 beats |
| Follow Mixxx | The MIDI port, the deck (Automatic or 1 to 4) and Copy diagnostics | Off |
| Network sync | Role (Off, Master or Follower), a name, the address of the master, Port, Allow other PCs in the network, what to follow, and the key | Off, port 9030 |
| Run cues | Switches the cue list on or off | On |

Hot standby and collaboration have their own windows. See [Network sync](#sync/sync-network), [Hot standby](#sync/sync-failover) and [Working together](#sync/sync-collab).

## Output {#settings-output}

The picture size and the output windows. [Outputs, mapping and OBS](#outputs) explains how to use them.

| Option | What it does | Default and range |
| --- | --- | --- |
| Resolution | The picture size of the show, from the list or with Own size..., see [Resolution](#master/resolution). It is saved with the show, so a preset can set it | 1920 x 1080 |
| Frame rate limit | 30, 60, 90, 120, 144 or Unlimited | 60 |
| Sync to display refresh (VSync) | Waits for the display. Turn it off to render as fast as possible | On |
| Still picture and emergency picture | The clip or the colour of the Emergency picture, Fade, Switch it on by itself when a live source on air has no picture with After, Fade after the still picture, The recording shows them too, see [Still picture and emergency picture](#master/cover) | Only the color, 0.4 s, off, 1 s, on |
| Load a show with its transition | The last picture stays until the first clips of the new show are ready, then the transition runs, see [Your own presets](#presets/own-presets) | On |
| Output windows | Open all and Close all, Fullscreen or Windowed. Closing asks first | |
| One tab per output | Up to four outputs: Use this output, Virtual screen, Open or Close, Test pattern, Freeze, Display and Delay | |
| NDI output, OMT output, Spout output | Send this one output, with its mapping | Off |
| Slices of this output | Slices with Picture area, Corners and warp, masks, Edge blending, Slice layouts and 3D mapping | |
| Brightness, Colour of this output, Display of this output | Limit, colour and gamut of the output | Changes nothing at first |
| Several projectors | Columns, Rows and Overlap (0 to 40 percent), and Arrange outputs puts the outputs in a grid | |
| Venue setups | Saves and loads the whole output setup under a name | |
| Frame lock | Show the same frame on all outputs, Sync bars to film the swap timing, and the genlock line, which always says Not active | On |

## Stream {#settings-stream}

Everything that sends the main picture to other programs, to other computers and to the internet.

| Section | What it does | Default and range |
| --- | --- | --- |
| Spout (OBS) | Windows only. Send to OBS via Spout, Sender name and a button for the plugin of OBS | Off, name NyrexVJ |
| Network output (RTMP, SRT, RTSP) | Sends picture and sound to up to four targets, for example a VRChat world, Twitch or your own server. See [Straight from NyrexVJ](#stream-to-vrchat/direct-way) and [Network output](#live-sources/network-output) | Never starts by itself |
| NDI | Send via NDI and NDI name. Without the NDI runtime the page offers Download NDI Tools and Search again | Off, name NyrexVJ |
| OMT | Send via OMT and OMT name, see [OMT](#outputs/omt) | Off |
| Video connections | The state of Network and NDI, the SDI output with a DeckLink card, and the virtual webcam on Linux | |

## Recording {#settings-recording}

Records the final picture to a video file. [Recording](#recording) has the details.

| Option | What it does | Default and range |
| --- | --- | --- |
| Start recording, Stop recording | At the top of the page. `Ctrl+Shift+R` does the same. Cancel and delete throws the file away and asks first | Buttons |
| Format | H.264 MP4, H.264 MP4 (GPU), HEVC MP4 (GPU), ProRes 422 HQ MOV, ProRes 4444 MOV, HAP MOV, HAP Alpha MOV, HAP Q MOV, Motion JPEG MOV, FFV1 MKV, VP9 MKV. Only the formats that work on this computer are listed | H.264 MP4 |
| Size | Same as output, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 or Custom up to 7680 | Same as output |
| Frame rate | 24, 25, 30, 48, 50, 60, 90 or 120 | 60 |
| Quality | For the formats that use it | 70. 0 to 100 |
| Record sound | Adds the sound of the Recorder source to the file, in stereo | On |
| Keep the file readable after a crash | Writes in pieces, for the formats that allow it | On |
| Folder, Snapshot folder | Where the files go. Open folder, Default and Free space help | `Recordings` in the data folder |
| File name | How the files are called, with `{date}`, `{time}`, `{dj}` and `{show}`, see [File names](#recording/record-names) | `NyrexVJ_{date}_{time}_{dj}` |
| A new file for every DJ | Starts a new file when the [line-up](#line-up/lineup-record) goes to the next DJ | Off |
| Picture from | The composition, a crossfader side or an output with its mapping | Composition |
| Start, Length | Start right away, on the next beat or bar or when a clip starts, and stop by itself after a time, after beats or when the clips have played once | Right away, Until you stop it |
| Put the recording into an empty cell of the selected layer | The finished file becomes a clip | Off |

## Video {#settings-video}

Video playback, FFmpeg, colour and the analysis of pictures. [Video and image clips](#video) and [Colour: LUTs, HDR videos and the display](#color) explain the sections.

| Section | What it holds | Default and range |
| --- | --- | --- |
| Video playback | Video decoder (Automatic, Prefer hardware or Force software), Graphics card for decoding, Convert video colours on the graphics card, Prepare the next clip of every layer, Upload HAP videos compressed, Test hardware decoding | Automatic, the other switches on |
| FFmpeg | Status, Download and set up FFmpeg, Set up by hand, Open FFmpeg folder and Check again, see [FFmpeg](#video/ffmpeg) | |
| Convert DXV videos to HAP | Import mode (Off, Ask or Automatic), HAP format, Cache size limit (256 to 51200 MB), Open cache folder, Clear cache and Convert library now | Ask, 4096 MB |
| Proxy copies | Small copies of videos for a weak computer | Off |
| Colour | Colour stage with LUT (experimental), Tone map HDR videos to SDR with Reference white (nits) from 80 to 400 and Video peak (nits) from 400 to 4000, 16 bit per channel composition, Linear light composition (experimental) | HDR tone mapping on in a new installation, 203 and 1000 nits, the others off |
| Optical flow | Off, Interpolate frames, Motion blur or Show motion vectors, Quality, Graphics memory limit (32 to 2048 MB) and Shutter | Off, 256 MB, 50 |
| Person detection | Off, Background difference or AI model, with a download that needs your consent | Off |
| Depth for effects | A depth model for the depth effects, with a download that needs your consent. 3D scenes need no model, see [Depth effects](#effects/depth-effects) | Off, 5 pictures per second |
| Videos | All running videos with their path, their load and their memory | Display |

## Stage {#settings-stage}

Light for real lamps and for VRChat. [Stage: DMX, VRSL and VRChat](#stage) explains how to use it. Nothing is sent while the switches are off.

| Section | What it holds | Default and range |
| --- | --- | --- |
| Light | Light master, Light blackout and Blackout also turns the light off, see [Light master and light blackout](#stage/light-master) | 1, off, on in a new installation |
| Input from a light program | Art-Net or sACN from a program such as Nyrex Magic DMX or QLC+, with a table of all universes, see [Input from a light program](#stage/light-input) | Off, port 6454 |
| DMX strip in the video (VRSL) | Draw the strip into the video, Draw into, Position (Top, Bottom, Left or Right edge), Size, Shift along the edge and Nine universes in red, green and blue | Off, top edge, 1920 x 208 |
| Art-Net output | Send Art-Net, Address, Port, Network card, Net, First universe, Packets per second and Send ArtSync after each frame | Off, 127.0.0.1, port 6454, net 0, universe 0, 30 per second (1 to 44) |
| sACN output (E1.31) | Send sACN, Multicast, Address, First universe, Network card and Priority | Off, multicast, universe 1, priority 100 |
| Test patterns | Off, All 255, Ramp or Chase | Off |
| Channels | The rows: up to 128 over nine universes of 512 channels, each with a source, a range, **M** for the light master and optionally 16 bit | |
| VRChat avatar parameters | Send to VRChat, [Show the title in the VRChat chatbox](#stage/vrchat-chatbox) with the field Text, Address, Port, Updates per second, and up to 32 parameters, each a Float, Bool or Int | Off, text `{title}`, 127.0.0.1, port 9000, 30 per second (1 to 60) |

## Control {#settings-control}

Play NyrexVJ with MIDI, keys, OSC and other devices, see [Control: MIDI, OSC and the web page](#control). The last section, Network access, lists every part that accepts connections from other computers. Except for the collaboration none of these connections is encrypted, so use them in a network you trust.

| Section | What it holds | Default and range |
| --- | --- | --- |
| MIDI | Device and Refresh devices, Note names, Faders pick up the value first, Send feedback to the controller and Feedback device | Feedback off, pick up off |
| Mappings | The list of assignments with Learn, Range, Mode, Invert and Remove, and Add mapping | |
| Controller profiles | Ready-made profiles and your own, saved under a name | |
| Keys on controls | A key of the keyboard for any control | |
| Stream Deck | Use a Stream Deck, Brightness and what the keys show | Off |
| Gamepad | Use gamepads and joysticks | Off |
| OSC | Receive OSC messages, Port, Accept messages from other computers, OSCQuery and the list of addresses | Off, port 9010 |
| Web interface | Turn on the web interface, Port, Allow other devices on the network, the WebSocket stream and the token | Off, port 9020 |
| OSC and body motion as sources | OSC 1 to OSC 8 from any address or from SlimeVR, see [OSC and body motion as sources](#control/remote-sources) | Off |
| OSC output | Send OSC data, Address, Port, Updates per second, Send spectrum bands, Send every change of a control and the parameters to send | Off, 127.0.0.1, port 9011, 60 per second (10 to 120) |
| Twitch chat | Let the chat trigger actions | Off |
| DMX input | Receive DMX over Art-Net, Port, Accept packets from other computers and Add DMX mapping. Up to 16 universes can be learned | Off, port 6454 |

## General {#settings-general}

Language, what happens at the start, and new clips.

| Option | What it does | Default and range |
| --- | --- | --- |
| Language | The language of the interface, and every file in the languages folder, see [Languages](#languages) | English. Changes at once |
| Open languages folder, Export translation template, Reload languages | For your own language files | Buttons |
| Restore last session on start | Opens the decks and layers exactly as you left them | On |
| Open the output window on start | Opens the output window when NyrexVJ starts. It does not apply when you start with `--no-update-check` or `--frames` | Off |
| Start again by itself after a crash | Starts again after the Waiting time and loads the last autosave. After five crashes in a row it stops trying | Off |
| Ask before quitting | Off closes the program at once, for fixed installations | On |

The section Defaults on the same page sets how new clips and layers behave, see [Defaults and small helpers](#show-tools/defaults).

## Appearance {#settings-appearance}

How the interface looks. Workspaces and accessibility are explained in [Interface, workspaces and accessibility](#interface).

| Option | What it does | Default and range |
| --- | --- | --- |
| Theme | The accent colour of the interface: Arena, Studio, Orange, Blue, Red, Green, Purple, Pink, Cyan, Gold or Mono | Arena |
| Interface size, Match the display scale | Makes texts and controls bigger or smaller, see [Interface size and display scale](#interface/interface-size) | As large as the display scale asks for |
| High contrast | Bright outlines and stronger colours for readability | Off |
| Keyboard navigation | Move through the interface with the keyboard, see [Keyboard navigation](#interface/keyboard-nav) | Off |
| Remember the window position | Opens the main window where you left it | Off |
| Show status bar | Shows or hides the bar at the bottom | On |
| Reset window layout | Puts all panels back to their default places | Button |
| Workspaces | Save the layout under a name, load it, export it as a `.nyxlayout` file, import one by its path, delete one and open the export folder | |

## Shortcuts {#settings-shortcuts}

Keyboard shortcuts for live use. Click a shortcut, press the new keys, and `Esc` cancels.

| Section | What it holds |
| --- | --- |
| The whole program and every editor | Every action with its key. Clear removes a key, Default brings the original back. The keys of an editor count only while that editor is in front |
| Columns and decks | The keys 1 to 8 for the columns and `Ctrl+1` to `Ctrl+8` and `Ctrl+Shift+1` to `Ctrl+Shift+8` for the decks. Keys play columns switches the digits off |
| Keyboard | A picture of the keyboard with the keys that are taken |
| Presets | Ready-made and your own sets of shortcuts, and Reset all shortcuts |
| Fixed shortcuts | Keys that cannot be changed |

All keys are in [Keyboard shortcuts and mouse](#shortcuts), and the way to change them is in [Your own shortcuts](#interface/own-shortcuts).

## Performance {#settings-performance}

Frame time, budget and memory. [Performance](#performance) explains each section and what it costs. The sections in the order of the page:

| Section | What it holds | Default and range |
| --- | --- | --- |
| Frame rate | Frame rate limit and VSync, as on the page Output, and on Windows Use the strong graphics card on laptops | 60, VSync on |
| Render quality | Layer resolution: Full quality, Balanced (75 %), Performance (50 %) or Automatic. For 3D scenes also 3D effects and Smooth 3D edges | Full quality, Automatic, As set in the scene |
| Frame budget | Target frame rate (30, 45, 60, 90, 120 or 144), Show timings in the status bar and Show CPU and memory in the status bar | 60, timings on |
| Measured | Frame interval, CPU work and GPU as Average, Slowest 5%, Slowest 1% and Worst, and the share of frames within the budget. Restart measurement starts again | Display |
| Where the GPU time goes | Measure every render pass shows which clip or effect takes the time | Off at every start |
| Memory | Graphics memory, video memory and program memory as numbers | Display |
| Graphics memory and traffic | What the driver reports, Memory budget (256 to 65536 MB), Keep free for other programs (up to 16384 MB), Release clips that are not in use when over the budget and Also lower the layer resolution when it is still too much | Both numbers 0, which is off. Release on, lower off |
| Warnings | Show warnings in the status bar, and the Warning limits: slow frames (110 to 400 percent of the budget), dropped frames per minute (1 to 120) and memory budget used (50 to 99 percent) | On, 150, 5, 85 |
| Output and memory watch | Watch the output picture and Warn when memory runs low | Both off |
| Graphics driver | Detect graphics driver resets. It applies the next time NyrexVJ starts | Off |
| Text and particles | Particle limit per layer (64 to 16384), Experimental GPU particles, Graphics memory for GPU particles (8 to 512 MB) and Show text and particle clips in the library | 2048, off, 64 MB, on |
| 3D scenes | Music moves 3D materials, Camera moves in 3D scenes, Shared 3D worlds and Geometry graphs | All four on |
| Feedback | Feedback budget (0 = off, 64 to 8192 MB), Reuse feedback buffers, Trails and Hue Feedback fade by time, Exact fade by time, Freeze feedback and Reset feedback | 256 MB, reuse on, the two fade switches off |
| Render graph | Skip passes that only copy | On |
| Render load | Layers on air, Effect passes and Render passes per frame | Display |

## Plugins {#settings-plugins}

Extra modulation sources and image sources from plugin files. A plugin is native code that runs inside NyrexVJ, so only use plugins from sources you trust, see [Plugins](#plugins).

| Section | What it holds | Default and range |
| --- | --- | --- |
| FFGL plugins (experimental) | Load FFGL plugins, Open FFGL folder, Rescan and the list of the files, see [FFGL plugins](#shaders/ffgl-plugins) | Off |
| Audio plugins, CLAP and VST3 (experimental) | Load audio plugins (CLAP and VST3), Open CLAP folder, Open VST3 folder, Rescan and the list, see [Clip sound](#video/clip-sound) | Off |
| Official plugins | Plugins of the project, to install with one click | |
| Extra plugin folders | More folders in which NyrexVJ looks for plugins | |
| Installed plugins | Each plugin has Enable, and Run in its own process. A plugin that failed has Enable again | Plugins start off |
| Modulation sources | Plugin 1 to 8, for use like any other modulation source | |
| Image sources | Source 1 to 4, which feed Plugin Source 1 to 4 in the Library, and Add to the selected layer or Add to master for plugin effects | |

## Updates {#settings-updates}

Update channel and automatic updates. Details are in [Updates](#install/updates-intro).

| Option | What it does | Default and range |
| --- | --- | --- |
| Check now, Download and install, Restart now, Install when closing, Open download page | The buttons for the state that is shown, with the release notes. While an output, a stream or a recording runs, only Install when closing is offered | |
| Channel | Latest build (every commit) or Stable releases | Latest build |
| Check for updates on start | Looks for a new version when NyrexVJ starts | On |
| Download updates automatically | Needs the check. The new version is prepared in the background, and you decide when to restart | On |
| Versions | Load version list, Go back to version, Switch to version and Install the newest build | Nothing is loaded before you press Load version list |

An update card also appears at the top right when one is available, downloading or installed, and Later puts it away.

## Problem report {#settings-report}

The system details, the errors and warnings of the log, a crash of the last session, and Create report file, Show file, Copy text and Report on GitHub. [Collecting a report](#troubleshooting/trouble-report) explains them.

## About {#settings-about}

Version and links. It shows the version and the build number, What's new, the manual, GitHub and Releases, and the Data folder with its path. The path is the folder described in [Files and the data folder](#files).

# Interface, workspaces and accessibility {#interface}

This chapter is about the program around your clips: moving windows, saving an arrangement, the size and look of the interface, your own keys, and what to do when the program ended unexpectedly. If something looks wrong on the screen, View, Reset window layout puts everything back.

Related: [The window at a glance](#tour), [Settings reference](#settings), [Keyboard shortcuts and mouse](#shortcuts), [Files and the data folder](#files)

## Tool windows {#tool-windows}

Windows for a single job, such as the settings, the manual, the Clip Creator or the timeline, have an X at the right of their title bar. `Esc` closes them too, as long as you are not typing in a field.

You open them from the menu [Window](#tour/menu-window), which holds all of them sorted by topic, or with `Ctrl+Shift+P`. Drag the title of such a window into another panel to dock it.

In a path field the button ... opens the file window of the system. The picture keeps running while it is open.

## The View menu {#view-menu}

| Entry | What it does |
| --- | --- |
| Workspaces | Saves the arrangement of the windows and brings saved ones back |
| Reset window layout | Puts all windows back to their first place |
| Larger interface, Smaller interface, Normal interface size | `Ctrl+=`, `Ctrl+-`, `Ctrl+0` |
| High contrast | Black background, white text, strong borders |
| Keyboard navigation | Move between controls with the keyboard |
| Show status bar | The bar at the bottom |
| Lock the interface... | Mouse and keyboard rest until the PIN is typed, see [Locking the interface](#show-tools/lock-interface) |

## The windows and where they sit {#default-layout}

NyrexVJ has ten main windows: Deck, Output, Preview, Master, Layer, Clip, Trigger, Browser, Audio and Status. [Every window and where it starts](#tour/all-windows) shows them all.

- **Move:** drag a window by its title. Drop it on the edge of another window to put it beside that window, in the middle to make it a tab, or anywhere else to let it float.
- **Hide:** Window, Panels of the main window, untick it. The main windows have no X, so none closes by a slip in the middle of a show. The program runs on as before.
- **Bring back:** Window, Panels of the main window, Show all windows. When everything is a mess, View, Reset window layout.

The arrangement is saved by itself. When the main window is narrow, the deck tabs turn into one button and some controls of the transport bar are left out.

## Placing the timeline {#timeline-dock}

Timeline, Place the timeline offers Dock at the bottom, Dock on the right and Float as a window. You can also drag it by its title into any block. When it leaves its block, the other windows get their old sizes back.

## Workspaces {#workspaces}

A workspace remembers where every window sits and how big it is. Use one for building, one for the show and one for a second monitor. It does not contain clips or settings.

1. Arrange the windows as you like them.
2. Choose View, Workspaces, Save current layout as..., type a name and press Enter.
3. To bring it back choose its name in the same menu.

Saving under the same name replaces it. In Settings, Appearance, Workspaces you load, export and delete them. You can keep up to 32. After an update with a new arrangement your old one is there as Before the update.

When you load a workspace on a screen of another size, docked windows keep their proportions.

### Giving a workspace to a friend {#workspaces-share}

Export in Settings, Appearance, Workspaces writes a `.nyxlayout` file and opens its folder. The other person drops the file onto the NyrexVJ window and then loads it from the list. An imported layout never replaces one that is already there, and nothing changes on the screen before it is loaded.

## Interface size and display scale {#interface-size}

You find both in Settings, Appearance, Interface.

| Setting | What it does |
| --- | --- |
| Interface size | 70 to 250 percent for text, controls and windows. Reset takes the recommended size for your screen |
| Match the display scale | Follows the scaling of your system on top, also when you move the window to another screen. On at the start |

The quickest way is `Ctrl+=` and `Ctrl+-`. In a dark club a little bigger is easier to hit.

## Window size and position {#window-size}

NyrexVJ opens in the size it had when you closed it. Tick Remember the window position in Settings, Appearance to open it at the same place as well. When that screen is not connected any more, the window comes back to one that is.

## Look and colour {#look-themes}

Settings, Appearance, Theme has eleven accent colours. A click changes the colour at once. The accent is used for sliders, check marks and the selected column, layer and deck. All greys and shapes stay the same.

A few things that are good to know about the controls:

- Grey bands with a triangle are sections. A click folds them.
- A slider has two small cells, - and +, for fine steps.
- Double click a slider to type a value, see [Typing numbers and formulas](#interface/slider-formulas).
- Right click a control to see what else it can do. Many controls have a menu there.

## High contrast {#high-contrast}

View, High contrast switches to a black background with white text, stronger borders and a yellow ring around the control in use. Your theme colour stays as the accent, a little lighter. Normal text reaches a contrast of at least 7 to 1, which is the stricter level of the WCAG.

## Keyboard navigation {#keyboard-nav}

View, Keyboard navigation turns it on. It is off at the start.

| Key | What it does |
| --- | --- |
| `Tab`, `Shift+Tab` | Next and previous control |
| Arrow keys | Move between neighbours |
| `Enter`, `Space` | Press a button, toggle a box |
| `Esc` | Leave the control |
| `Page Up`, `Page Down`, `Home`, `End` | Scroll the window |

The control in use has a coloured ring. As long as you see the ring, `Space` does not tap the tempo and `Page Down` does not switch the deck. A click with the mouse or `Esc` gives these keys back to the show.

## Safe during a show {#live-safety}

NyrexVJ takes care that a slip on the keyboard or a wrong click does not change the picture.

| Situation | What happens |
| --- | --- |
| The Clip Creator, the node effect editor, the shader editor, the timeline or the pixel mapping is in front | Keys without `Ctrl` or `Alt`, for example `B`, `Space`, `1` to `8` and `Page Down`, do nothing to the show. This also counts for keys that you put on a control. F keys and combinations with `Ctrl` or `Alt` still work. Click the deck to use the single keys again |
| You need black right now | `Ctrl+Shift+B` switches the Blackout in every window, also in an output window and while you type a text |
| An output window is in front | The shortcuts work there too. `F11` and `Esc` belong to the output. While the main window is minimized only [the most important keys](#outputs/minimized) work |
| You close the output windows with `F8`, `Ctrl+Shift+D` or Close all | NyrexVJ asks first |
| An update is ready while an output, a stream or a recording runs | Only Install when closing is offered. The new version starts the next time you open the program |
| You press Cancel and delete on a recording | NyrexVJ asks. Keep recording goes on |

> Tip: Learn `Ctrl+Shift+B` before your first event. It is the one key that always gives you black.

## Your own shortcuts {#own-shortcuts}

Settings, Shortcuts lists every action in groups: the main window first, then Columns and decks, then each editor.

1. Search the action and click its key.
2. Press the new combination. It is saved at once. `Esc` cancels.
3. When another action already uses it, the message names that action, and nothing changes.

Clear removes a key, Default puts the original back, and Reset all shortcuts restores everything. All keys of the program are in [Keyboard shortcuts and mouse](#shortcuts).

- The keys for the columns and decks are in the section Columns and decks. You can change or clear each of them. Keys play columns switches the digits `1` to `8` off, for example when you type a lot during the show.
- `Ctrl+Shift+Z` for Redo is fixed.
- Blackout, works in every window and Emergency picture, works in every window need `Ctrl`, `Alt` or an F key, because they also work while you type.
- The keys of an editor work while that editor is in front. Two editors can use the same key.
- In the shader editor a key needs `Ctrl` or a function key, because the others type text.
- `Ctrl`, `Shift` and `Alt` have to match exactly: `B` does nothing while you hold `Ctrl`.
- Every other shortcut does nothing while you type in a field.

### Sets of shortcuts {#shortcut-presets}

Under the table, Presets holds whole sets. Default is the normal one. Left hand puts the important keys on the left side of the keyboard, so the right hand stays on the mouse or the controller. Save current shortcuts as preset keeps your own set. Apply preset replaces all keys at once.

To put a key on a slider or a switch, use [Keys on controls](#show-tools/keys).

## The keyboard picture {#keyboard-picture}

In Settings, Shortcuts, Keyboard a picture of a keyboard shows which keys are taken: bright when the key alone does something, darker when it needs `Ctrl`, `Shift` or `Alt`, grey when it is free.

- Rest the mouse on a key to see its actions.
- Click a coloured key to change its shortcut.
- The two lists above choose the area and the combination, so you see for example which `Ctrl` keys are still free.

NyrexVJ recognises your keyboard layout and draws the letters where they are on your keyboard, for example QWERTZ or AZERTY.

## Zooming the node canvas {#canvas-zoom}

In the node effect editor `Ctrl` and the mouse wheel zooms towards the mouse. `=` and `-` zoom in steps, `0` goes back to 100 percent, `F` shows everything. See [Working in the graph](#nodes/nodes-graph).

## The Dashboard window {#dashboard-window}

Window, Dashboard opens your knobs in a window of their own. Leave it floating or drag it into a block. How the knobs work is in [Dashboard: knobs with curves](#modulation/dashboard).

## Typing numbers and formulas {#slider-formulas}

Double click a slider, or click it while you hold `Ctrl`, and type a value. The field also calculates:

| You type | You get |
| --- | --- |
| `1920/4` | 480 |
| `0.5 + 0.25` | 0.75 |
| `2^3` | 8 |
| `10 % 3` | 1 (the rest of a division) |
| `sin(pi/4)` | 0.7071 |
| `max(2, 3)` | 3 |

You can use `sin`, `cos`, `tan`, `abs`, `sqrt`, `pow`, `min`, `max`, `floor`, `ceil`, `round` and `clamp`, and the names `pi`, `tau` and `e`. Angles are in radians. A formula with a mistake leaves the old value.

## Tooltips {#tooltips}

Rest the mouse on a control for a moment, and a small box explains it. Help, Help under the mouse opens a window that shows this text at once for whatever is under the mouse. That is a good way to get to know the program. If the small boxes are in the way, tick No pop-up help while this window is open.

## After a crash: Recover your work {#crash-recovery}

When NyrexVJ did not close properly, the window **Recover your work** opens at the next start. It appears after a crash, a power cut or when the program was ended from outside.

1. Look at the list of autosaves. The first line, marked latest, is at most about 30 seconds older than the end.
2. Double click it, or select a line and press Restore selected.
3. If you were working in the Clip Creator, Open the unsaved Creator scene brings that scene back as well.

Start fresh keeps what is on the screen. Nothing is deleted, the latest autosave stays as a dated copy. Details for bug reports shows the crash report, and Copy details copies it. Passwords and tokens are hidden in it, names of files and folders are not.

NyrexVJ saves the session every 30 seconds when something has changed, and about every two minutes a dated copy. The newest ten are kept, see [Autosave and recovery](#files/data-autosave).

> Tip: For an event tick Start again by itself after a crash in Settings, General, Startup. NyrexVJ then starts by itself after the waiting time and loads the last autosave. After 5 crashes in a row it stops trying.

## If the layout or a setting file is damaged {#interface-recovery}

A power cut can leave a file unreadable. NyrexVJ still starts and sets that file aside:

| File | What happens |
| --- | --- |
| `layout_v9.ini` | The normal arrangement is built. The old file is kept with the ending `.bad` |
| `settings.json` | The start values are used. The old file is kept with the ending `.bad` |
| `shortcuts.json` | The normal keys are used. The old file is kept with the ending `.bad` |

A message tells you about it. When a newer version of NyrexVJ wrote the settings, a copy is kept as `settings.json.from-<version>`.

If you cannot use the window at all, start NyrexVJ from a command prompt with one of these:

- `NyrexVJ --reset-layout` builds the normal arrangement. Keys and settings stay.
- `NyrexVJ --reset-interface` also resets the keys, the interface size, the contrast and the window position. The theme and all other settings stay.
- `NyrexVJ --fresh` starts without the last session.

## What this does not cover {#accessibility-limits}

- **Screen readers do not work with NyrexVJ.** The interface does not offer the information that a screen reader needs. The web interface uses ordinary page controls, but nobody has checked it with a screen reader.
- The thickness of the ring in keyboard navigation cannot be changed.
- A few windows and buttons do not grow with the interface size.
- Touch input has not been looked at.

# Languages {#languages}

NyrexVJ speaks 45 languages. This chapter shows how to switch, which languages there are, what stays English and how to add a language of your own. The manual itself exists in English and German.

Related: [Interface, workspaces and accessibility](#interface), [Settings reference](#settings)

## Choosing the language {#lang-choose}

The change applies at once and is saved. You find the list in three places:

1. Settings, General, the box under Language.
2. Help, Language.
3. The box at the top right of the welcome window.

Every list has a search field. Type a part of the name in its own letters, the English name or the code, for example `German`, `Suomi` or `ja`. `Enter` takes the first hit.

`--lang de` starts NyrexVJ in German for one run, see [Start options](#cli/cli-common). The web interface takes its language from your browser. With a German interface the manual is German, with every other language it is English.

## Built-in languages {#lang-built-in}

English and German are looked after by the project itself. All other languages were translated with machine help and have not been checked by native speakers. If a text sounds wrong in your language, please tell us on [NyrexVJ on GitHub](https://github.com/MarlonXDev/NyrexVJ) and send the better wording along.

| Code | Language | Font |
| --- | --- | --- |
| `en`, `de` | English, Deutsch | Built in |
| `es`, `fr`, `it`, `pt`, `nl` | Español, Français, Italiano, Português, Nederlands | Built in |
| `sv`, `da` | Svenska, Dansk | Built in |
| `pl`, `cs`, `tr` | Polski, Czech, Türkçe | Needs a font of your system with the letters |
| `ru` | Russian | Needs a font of your system with Cyrillic |
| `ja`, `ko`, `zh` | Japanese, Korean, Chinese (simplified) | Needs a font of your system for the language |

## More languages {#lang-more}

| Code | Language | Font |
| --- | --- | --- |
| `fi`, `nb`, `is`, `ca`, `af`, `sq` | Suomi, Norsk bokmål, Íslenska, Català, Afrikaans, Shqip | Built in |
| `id`, `ms`, `fil`, `sw` | Bahasa Indonesia, Bahasa Melayu, Filipino, Kiswahili | Built in |
| `hu`, `ro`, `sk`, `sl`, `hr` | Magyar, Română, Slovenčina, Slovenščina, Hrvatski | Needs a font of your system with the letters |
| `lt`, `lv`, `et`, `vi`, `az` | Lietuvių, Latviešu, Eesti, Tiếng Việt, Azərbaycan | Needs a font of your system with the letters |
| `uk`, `bg`, `sr`, `be`, `kk` | Українська, Български, Српски, Беларуская, Қазақ | Needs a font of your system with Cyrillic |
| `el`, `hy`, `ka` | Ελληνικά, Հայերեն, ქართული | Needs a font of your system with these letters |
| `zh-tw` | 繁體中文 (Chinese, traditional) | Needs a font of your system for the language |

Arabic, Hebrew, Persian, Hindi and Thai are not offered. The interface cannot draw text from right to left or joined letters, and a half working translation would be hard to read.

## What always stays English {#lang-english}

- Names of clips and effects, so that they match other VJ programs
- Names of nodes, their groups, pins and options in the node editor. Their descriptions are translated
- Names of audio devices, MIDI ports and cameras, they come from your system
- Technical details in messages about shaders, 3D files and plugins
- The log file
- OSC addresses and control names such as `layer/1/opacity`
- The list of changes, except in German

## Japanese, Korean, Chinese and the extra letters {#japanese}

Windows, macOS and most Linux systems already have a font for these languages. NyrexVJ finds it by itself and downloads nothing. If letters are missing, Settings, General says so. Install one of these fonts for all users then and start NyrexVJ again:

| Language | Windows | macOS | Linux |
| --- | --- | --- | --- |
| Japanese | Yu Gothic, Meiryo, MS Gothic | Hiragino | Noto Sans CJK, IPAGothic, Takao Gothic |
| Korean | Malgun Gothic, Gulim, Batang | Apple SD Gothic Neo | Noto Sans CJK, NanumGothic, UnDotum |
| Chinese | Microsoft YaHei, SimSun, SimHei, DengXian | PingFang, Heiti | Noto Sans CJK, WenQuanYi |
| Others | Segoe UI, Tahoma, Arial | Arial, Helvetica | DejaVu Sans, Liberation Sans, Noto Sans |

If you switch between Japanese, Korean and Chinese, restart NyrexVJ once. Some characters look different in each language and keep the shape of the first one until then.

## Your own language {#own-language}

A language is one `.json` file. You can start small: a text that you leave out stays English.

1. In Settings, General press Export translation template. Open languages folder shows the file `template.json`.
2. Copy it to a new name, for example `mylanguage.json`. Change the code and the name at the top.
3. Translate the texts on the right. The texts on the left must stay exactly as they are.
4. Press Reload languages. It tells you how many languages it found and the first problem.
5. Choose the language in the list.

```json
{
  "code": "xx",
  "name": "My language",
  "translations": {
    "Save": "...",
    "Layer ": "... ",
    "Update available: ": "... "
  }
}
```

- Keep placeholders such as `%d` and `%.2f`.
- A text on the left that ends with a space goes on with a name or a number. End yours with a space too.
- Letters outside the Latin alphabet of Western Europe are skipped in your own files.
- A file can have 4 MiB and 16000 texts, and there is room for 16 files. That is enough for every text of the program. Translate the ones you see most first.

To make a language part of NyrexVJ itself, see docs/LANGUAGES.md of the project.

<!-- part: Reference {#reference} -->

# Keyboard shortcuts and mouse {#shortcuts}

This is the complete list of keys and mouse actions, sorted by window. For the show you need only a few: they are on the [cheat sheet](#cheat-sheet). Most keys can be changed in Settings, Shortcuts, see [Your own shortcuts](#interface/own-shortcuts).

Related: [Cheat sheet](#cheat-sheet), [Keys on controls](#show-tools/keys), [Interface, workspaces and accessibility](#interface)

## Keyboard {#keys}

These keys work in the whole program and in the output windows, except while you type in a text field. While an editor is in front, the keys without `Ctrl` or `Alt` do nothing to the show, see [Safe during a show](#interface/live-safety).

### Playing {#keys-play}

| Key | Action |
| --- | --- |
| `1` to `8` | Trigger column 1 to 8 |
| `Ctrl+Right`, `Ctrl+Left` | Trigger the next or the previous column. Empty columns are skipped |
| `Space` | Tap tempo |
| `Ctrl+B` | Resync the beat, see [Tap, Resync and the tempo limits](#modulation/tempo-details) |
| `B` | Blackout |
| `Ctrl+Shift+B` | Blackout in every window, also in an output window and while you type |
| `Ctrl+Shift+E` | [Emergency picture](#master/emergency-picture) in every window, also in an output window and while you type |
| `Ctrl+Shift+F` | [Still picture](#master/still-picture) |
| `Ctrl+Delete` | Stop the clip of the selected layer |
| `Ctrl+Shift+Delete` | Stop the clips of all layers |
| `Ctrl+Shift+M` | Mute or unmute the clip sound |
| `Ctrl+Shift+Left`, `Ctrl+Shift+Down`, `Ctrl+Shift+Right` | Crossfader to A, to the middle, to B |

### Decks {#keys-decks}

| Key | Action |
| --- | --- |
| `Page Down`, `Page Up` | Next and previous deck |
| `Ctrl+1` to `Ctrl+8` | Deck 1 to 8 |
| `Ctrl+Shift+1` to `Ctrl+Shift+8` | Deck 9 to 16 |
| `Ctrl+Page Down`, `Ctrl+Page Up` | Next and previous DJ of the [line-up](#line-up) |
| `Ctrl+E` | [Prepare a deck](#line-up/prepare-deck), or stop preparing |
| `Ctrl+Shift+T` | Take the prepared deck on air |

### Outputs and recording {#keys-output}

| Key | Action |
| --- | --- |
| `F8` | Open the output windows, or close them after a question |
| `F11` | Fullscreen for the output windows |
| `Ctrl+Shift+D` | Close all output windows after a question |
| `Ctrl+Shift+I` | Show the number of each output |
| `Ctrl+Shift+R` | Start or stop recording |

### Windows {#keys-windows}

| Key | Action |
| --- | --- |
| `F1` | This manual |
| `F2` | Clip Creator |
| `F3` | Shader editor |
| `F4` | Timeline |
| `F6` | Media manager |
| `F7` | Node effect editor |
| `F9` | Multiview |
| `Ctrl+Shift+L` | [Line-up](#line-up) |
| `Ctrl+,` | Settings |
| `Ctrl+Shift+P` | Find an action |
| `Esc` | Close the tool window in front |
| `Ctrl+=`, `Ctrl+-`, `Ctrl+0` | Larger, smaller and normal interface size |

### Editing {#keys-edit}

| Key | Action |
| --- | --- |
| `Ctrl+Z` | Undo |
| `Ctrl+Y` or `Ctrl+Shift+Z` | Redo |
| `Ctrl+C`, `Ctrl+V` | Copy and paste the selected cells, a layer or an effect |
| `Ctrl+X` | Cut the selected cells |
| `Delete` | Clear the selected cells |
| `Ctrl+S` | Save the show. In the Clip Creator, the shader editor and the node effect editor it saves what is open there |

`Ctrl+X` and `Delete` work on cells while the clip grid has the focus, so click into the grid first.

## Other keys {#keys-other}

- **In an output window:** `F11` switches this window to fullscreen and back. `Esc` leaves fullscreen, and closes the window when it is not fullscreen.
- **In this manual and in the settings:** `Ctrl+F` jumps to the search field.
- **In an editor:** the timeline, the node editor and the Clip Creator have their own Undo, Redo, Copy and Paste. In the timeline `Space` plays and pauses.
- **With Keyboard navigation:** as long as you see the ring around a control, `Space`, `Enter`, `Tab`, the arrow keys and `Page Down` belong to the navigation, see [Keyboard navigation](#interface/keyboard-nav).

## Keys in the editors {#keys-editors}

| Editor | Where the keys are listed |
| --- | --- |
| Timeline | [Mouse and keys](#timeline/timeline-keys) |
| Node effect editor | [Keys](#nodes/nodes-keys) |
| Clip Creator | [Tools and keys for objects](#creator/creator-tools) |
| Shader editor | [Find, replace, lines and snippets](#shaders/shader-editor-tools) |

| Event graph and geometry graph | Action |
| --- | --- |
| `Ctrl+Z`, `Ctrl+Y` | Undo, redo |
| `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` | Copy, cut, paste, duplicate |
| `Ctrl+A`, `Delete` or `Backspace` | Select all, delete |
| `=`, `-`, `0`, `F` | Zoom in, zoom out, 100 percent, fit to view |

| Pixel mapping | Action |
| --- | --- |
| Arrow keys | Move the picked points |
| `Delete` | Remove them |
| `Ctrl+A` | Pick all points |

## Changing keys {#keys-change}

Settings, Shortcuts: click the key of an action, press the new one, done. The keys for columns and decks are in the section Columns and decks. Only `Ctrl+Shift+Z` is fixed. Details and whole sets of keys are in [Your own shortcuts](#interface/own-shortcuts). Every key, slider or switch without an action of its own can be reached with [Keys on controls](#show-tools/keys).

## Mouse {#mouse}

### Clip grid {#mouse-grid}

| Action | Result |
| --- | --- |
| Click a cell | Play that clip on its layer |
| Ctrl+click a cell | Show it in the Preview without playing |
| Shift+click a cell | Select a range of cells |
| Ctrl+Shift+click a cell | Add one cell to the selection |
| Drag a cell onto an empty one | Copy the clip |
| Drag a cell onto a filled one | Swap both cells with everything that belongs to them |
| Ctrl and drag onto a filled one | Copy the clip over the other one |
| Shift and drag a cell | Move the cell with its settings |
| Drag onto the left edge of a filled cell | Push the clips of the row one column to the right and insert the clip |
| Alt and drag a clip from the Library onto a filled cell | Change only the clip, the settings of the cell stay |
| Right click a cell | Everything else about the cell |
| Click a column header | Trigger the whole column |
| Drop a clip on a column header | Put it into the selected layer of that column |

### Layers, effects and decks {#mouse-layers}

| Action | Result |
| --- | --- |
| X, B and S on a layer | Stop, bypass and solo |
| Double click a fader of the layer strip | Reset it |
| Right click a fader of the layer strip | Enter a value..., Reset and MIDI learn |
| Right click the name of a layer | Copy, paste and more |
| Right click an effect | Copy, paste, move or remove it |
| Drag the tick box of an effect onto another one | Change the order |
| Right click a deck tab | Rename, copy, fill, clear or remove the deck |
| Drag in the picture of the transform controls | Move, scale or turn. Shift snaps the rotation, a double click resets |

### Library {#mouse-library}

| Action | Result |
| --- | --- |
| Click a clip | Select it |
| Double click a clip | Put it into the selected cell and play it |
| Drag a clip to a cell | Put it there |
| Ctrl+click or Shift+click | Select several clips |
| Right click a clip | Put it into the next free cell of a layer, and more |
| Click or drag an effect | Add it to the selected layer |

### Sliders {#mouse-sliders}

| Action | Result |
| --- | --- |
| Drag | Change the value |
| Double click, or click while holding Ctrl | Type a value or a [formula](#interface/slider-formulas) |
| Right click | Reset, and on many sliders more |

## The timeline {#mouse-timeline}

All mouse actions of the timeline are in [Mouse and keys](#timeline/timeline-keys).

## The node editor {#mouse-nodes}

All mouse actions of the node editor are in [Working in the graph](#nodes/nodes-graph). They are the same in the event graph and the geometry graph.

# Files and the data folder {#files}

NyrexVJ keeps everything it saves in one folder, the data folder. You need this chapter when you want to make a backup, move to another computer, find a file, or start again from a clean state.

Related: [Move a show to another computer](#move-show), [Show packages](#presets/show-packages), [After a crash](#interface/crash-recovery), [Troubleshooting and FAQ](#troubleshooting)

## Where it is {#data-where}

The quickest way: File, Open data folder.

| System | Folder |
| --- | --- |
| Windows | `%APPDATA%\NyrexVJ` |
| macOS | `~/Library/Application Support/NyrexVJ` |
| Linux | `~/.config/NyrexVJ`, or `$XDG_CONFIG_HOME/NyrexVJ` |

The environment variable `NYREXVJ_DATA_DIR` points NyrexVJ to another folder. With an empty folder you can try things without touching your own settings.

## Backing up and moving {#data-backup}

1. Close NyrexVJ. Only then is every file complete.
2. Copy the whole data folder to a safe place, for example a USB stick.
3. On another computer copy it to the same place there, before you start NyrexVJ.

To move only one show, a [show package](#presets/show-packages) is easier. If the folder is too big, leave these out: `cache`, `ffmpeg`, `recovery`, the logs and `Recordings`. The keys `netsync_key`, `api_token` and `collab_users.json` belong to one computer, make new ones on the other.

> Warning: Keep file names. Presets and sessions remember clips by their names, so do not rename shaders, models and media that a show uses.

## What is in it {#data-contents}

### Your content {#data-content}

| Folder | What it holds |
| --- | --- |
| `presets` | Your presets. Deleted ones wait in `presets/trash`, the 200 newest are kept, see [The trash](#presets/preset-trash) |
| `media` | Images, videos and sound |
| `clips` | Scenes from the Clip Creator |
| `models`, `textures` | 3D models and their pictures |
| `shaders`, `nodes`, `transitions` | Shader files, node effects, your own transitions and video transitions |
| `texts`, `particles`, `chains`, `fonts` | Text clips, particle clips, effect chains and fonts, see [Text, particles and effect chains](#generators) |
| `effect_presets`, `animation_presets` | Presets of single effects, saved animations of effect values |
| `saved_cells`, `saved_columns` | Cells and columns that you saved as a file |
| `snapshots` | Snapshots of the output |
| `luts`, `masks` | Colour tables and pictures used as masks |
| `subtitles` | Subtitle files for text clips |
| `venues` | Output setups for a place |
| `Recordings`, `offline` | Your recordings and offline renders |
| `shows`, `packages_out`, `exports` | Show packages, community packages and show overviews that you exported |

### Settings {#data-settings}

| File or folder | What it holds |
| --- | --- |
| `settings.json` | All settings of the program |
| `controls.json`, `midi_profiles` | MIDI mappings and controller profiles |
| `shortcuts.json`, `shortcut-presets` | Your keys |
| `cues.json`, `timeline.json`, `events.json`, `djshow.json` | Cue list, timeline, event rules and DJ show |
| `dmxinput.json`, `pixelmap.json`, `fixtures.json` | DMX input, LED pixel mapping and fixture types |
| `stagesim.json`, `stageprofiles.json` | Stage simulator and VRChat stage toolkit |
| `slicelayouts.json` | Saved slice layouts |
| `library_meta.json` | Tags and ratings of the Library |
| `layout_v9.ini`, `workspaces` | The arrangement of the windows |
| `languages`, `plugins`, `ffgl`, `clap`, `vst3` | Your language files and plugins |

### Secrets {#data-secrets}

Never send these files to anybody. No package contains them.

| File | What it holds |
| --- | --- |
| `stream_secrets.json` | Passwords and stream keys |
| `api_token` | The token of the web interface |
| `netsync_key` | The key of the network sync |
| `collab_users.json` | Invitations of the collaboration |

### Made by the program {#data-made}

| File or folder | What it holds |
| --- | --- |
| `autosave.json`, `recovery` | The last session, dated copies and the crash report |
| `nyrexvj.log`, `nyrexvj.previous.log` | The log of this run and of the run before |
| `nyrexvj.earlier.log` | The older part of the log when a run writes more than 16 MiB |
| `ffmpeg` | FFmpeg, if NyrexVJ set it up |
| `cache`, `thumbnails` | HAP copies of converted videos, small pictures of clips. Can be made again |
| `models/person`, `models/depth` | The AI models, only if you downloaded them |
| `offline_queue.json` | The queue of render jobs |
| `show_backups`, `package_backups` | Your files that an import replaced |
| `packages` | A record of each installed community package |

## Autosave and recovery {#data-autosave}

NyrexVJ saves the session to `autosave.json` every 30 seconds when something changed, and about every 2 minutes a dated copy into `recovery`. The last ten are kept. With Restore last session on start (Settings, General) the next start opens the session again.

When the program did not close properly, it does not load the session by itself, because a faulty clip could crash it again. You choose in the window Recover your work, see [After a crash](#interface/crash-recovery).

## Log, crash report and what to send {#data-logs}

The log says what was loaded, which devices were found and what failed. It starts new with every start. After a crash the log you need is `nyrexvj.previous.log`. When a very long run fills 16 MiB, this part moves to `nyrexvj.earlier.log` and a new log starts. Send both then.

The easy way to send everything is Settings, Problem report, see [Collecting a report](#troubleshooting/trouble-report). NyrexVJ sends nothing by itself.

Passwords, tokens and keys are replaced by `[hidden]` in the log and the crash report. Names of files and folders are not, so look through the text before you post it.

## Starting from a clean state {#data-reset}

Close NyrexVJ first. Rename instead of deleting, so you can go back. Begin at the top and stop when the problem is gone:

| What | How |
| --- | --- |
| Windows are a mess | View, Reset window layout, or start with `--reset-layout` |
| The last session makes trouble | Start once with `--fresh` |
| Keys | Rename `shortcuts.json` |
| MIDI and OSC mappings | Rename `controls.json` |
| All settings | Rename `settings.json`. Presets, media and shaders stay |
| Everything | Rename the whole data folder. NyrexVJ makes a new one |

To free space you can delete `cache`, `ffmpeg` and `models/person`. NyrexVJ makes or loads them again.

## What you can edit by hand {#data-edit}

Most files are plain text (JSON). Close NyrexVJ and keep a copy before you change one, because the program writes its files again.

| Files | By hand |
| --- | --- |
| `shaders`, `languages` | Made for it. Shader files are reloaded while NyrexVJ runs |
| `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json`, presets, venues | Possible. A wrong value is replaced by the start value |
| `workspaces`, `layout_v9.ini` | Better in the program |
| `recovery`, `packages`, `plugins/config.json`, `cache` | No |
| The files with secrets | No. The settings have buttons for new ones |

## Copies the program makes {#data-copies}

NyrexVJ first writes a new file completely and then replaces the old one. If the computer stops in the middle, the old file is still whole. A file that cannot be read is never deleted, it gets a new ending:

| Ending | Meaning |
| --- | --- |
| `.bad`, `.damaged`, `.broken.json` | Could not be read and was set aside. You can repair it and rename it back |
| `.newer`, `settings.json.from-<version>` | Written by a newer version of NyrexVJ and kept |
| `settings.json.bak`, `.old` | The state before |
| `.tmp`, `.part`, `.nyxshow-part` | Being written or downloaded. If one is left after a crash, you can delete it |

During an update you may also see `<program>.new` and `<program>.old` next to the program itself, see [Updates](#install/updates-intro).

# The command line {#cli}

You can start NyrexVJ with options, from a terminal or from a shortcut. Most people never need this. It is useful when a shortcut on the desktop should open your show in a fixed state, or when NyrexVJ does not start properly. The second half of the chapter is for people who test and develop NyrexVJ.

Related: [Files and the data folder](#files), [Troubleshooting and FAQ](#troubleshooting), [Checklists: before and during the event](#event-checklists)

## Useful in daily work {#cli-daily}

| You want to | Options |
| --- | --- |
| Start with the output window open and a venue loaded | `--output --venue "Club"` |
| Start with a preset | `--preset "Starfield"` |
| Start without the last session, because it makes trouble | `--fresh` |
| Get the windows back in order | `--reset-layout` |
| Start without plugins, because one makes trouble | `--no-plugins` |
| Skip the update check at an event | `--no-update-check` |

On Windows make a shortcut: right click `NyrexVJ.exe`, Show more options, Create shortcut. Then right click the shortcut, Properties, and write the options behind the name in the field Target:

```
"C:\NyrexVJ\NyrexVJ.exe" --output --venue "Club" --no-update-check
```

## How options work {#cli-how}

Write the options after the program name, separated by spaces. An option with a value takes the next word, so put a name with spaces in quotes. A few options have an optional value, for example `--manual` or `--creator`. They take the next word only when it does not start with a minus sign.

An option the program does not know is ignored, and so is an option that needs a value but stands last on the line. There are two exceptions, `--library-kind` and `--stress`: a wrong value stops the start with a line in the log and exit code 2. A file name without an option is opened as a ResoPort archive, see [ResoPort](#presets/resoport).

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
| `--preset NAME` | Load a factory look or one of your presets on start. A name that is not found is written to the log |
| `--fresh` | Ignore the saved session and start with the default show |
| `--decks A,B,C` | Fill decks 1, 2, 3 and so on (up to 16) with these factory looks. The first one also fills the layers and the master. A name that is not found is skipped and written to the log |
| `--clip NAME` | Start with an empty deck that plays only this clip |
| `--effect NAME` | Put this effect into the first master effect slot |
| `--column N` | Trigger column N (1 to 32) after the start |
| `--transition NAME` | Transition type for deck changes. A transition file of your own is given as `Transition: <file name without extension>` |
| `--transition-seconds S` | Length of that transition in seconds |
| `--resolution IDX` | Picture resolution: 0 is 960 x 540, 1 is 1280 x 720, 2 is 1920 x 1080, 3 is 2560 x 1440, 4 is 3840 x 2160. Every other size is written out, for example `--resolution 1536x384`, from 16 to 16384 pixels on each side |
| `--quality 0\|1\|2\|3` | Layer resolution for this run: 0 Full quality, 1 Balanced, 2 Performance, 3 Automatic |
| `--lang CODE` | Start in this language, for example `de`. The codes are in [Languages](#languages) |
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
| `--settings IDX` | Open Settings on a page. The numbers are fixed and do not follow the list in the window: 0 General, 1 Appearance, 2 Audio, 3 Output, 4 Recording, 5 Control, 6 Stage, 7 Sync, 8 Updates, 9 Shortcuts, 10 Performance, 11 Plugins, 12 About, 13 Problem report, 14 Stream, 15 Video |
| `--tab IDX` | Bring a tab or window to the front: 0 Presets, 1 Library, 2 the Audio window, 3 the Master window, 4 the Status window |
| `--trigger-tab` | Bring the Trigger window to the front |
| `--select-layer N` | Select layer N (1 to 16) |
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

From here on the chapter is for testing. None of these options belongs in a show.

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
- 2: an option value was refused (`--library-kind`, `--stress`), `--bench-budget` was exceeded, `--soak-watch strict` raised an alarm, or `--resoport-inspect` read a file it could not list.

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

The video benchmarks and `--video-selftest` read four more options for the run: `--video-mode auto\|hardware\|software` picks the video decoder, `--no-hap-direct` switches off the compressed HAP upload, `--no-gpu-convert` switches off the colour conversion on the graphics card and `--no-prewarm` stops preparing the next clip of each layer. They are the same switches as in Settings, Video, and they apply to the run only.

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

### Everything at once {#cli-stress}

The soak run drives the engine alone. `--stress SECONDS[,SEED]` drives the whole program with its window: about three times a second it does one thing at random, for example it switches decks, starts clips, sets effects, changes the resolution, starts and stops a recording, saves and loads a show or opens and closes the output windows. The same SEED gives the same choices. It changes shows and settings, so it runs only when `NYREXVJ_DATA_DIR` points to a scratch folder. The exit code is 0 when there was no error and, from 120 seconds on, no steady growth of the memory.

### A whole night with one command {#cli-long-run}

Before a long event you can let NyrexVJ work alone over night and read in the morning whether it held. The script is in the source folder of the project and needs Python:

```
python scripts\long_run.py NyrexVJ.exe --minutes 480 --media D:\clips
python3 scripts/long_run.py build/NyrexVJ --minutes 480 --media /path/to/clips
```

| Option | Effect |
| --- | --- |
| `--minutes N` | Length of the whole run, 120 minutes if you give none |
| `--media FOLDER` | A folder with your videos, pictures and models. A part of the run plays them |
| `--out FOLDER` | Where the logs and reports go, `long-run` if you give none |
| `--seed N` | Start value of the random choices |
| `--silence SECONDS` | How long the program may write nothing before it counts as hung, 300 if you give none |

It runs a soak, a soak with your media and a stress run one after the other. It uses empty data folders of its own, so your shows and settings are not touched. At the end it prints the result of every part and writes `long-run.json`. Details are in docs/TESTING.md.

> Warning: `--soak-fault` and `--crash-test` break things on purpose, and `--stress` changes everything it finds. Use them only on a computer that is not running a show.

# What came with which version {#versions}

What the last versions brought, each with the page that explains it. Look here when you come back after a while, or when you wonder whether your version can already do something. Every single change is in the program under Help, What's new. Related: [Updates](#install/updates-intro), [Go back to an older version](#install/updates-versions).

## 0.137 {#versions-137}

| Topic | New | Where it is explained |
| --- | --- | --- |
| Music | The sound of one program only, for example the browser | [Only the sound of one program](#one-program-sound) |
| Music | Snare, hi-hat, build-up, breakdown and drop, automatic gain, a delay for streams | [Snare, hi-hat, build-up, breakdown and drop](#audio/music-events), [Automatic gain](#audio/analysis-gain), [Delay for a stream that arrives later](#audio/audio-delay) |
| Stream | Straight into VRChat, Twitch and other services, with sound and up to four targets | [Straight from NyrexVJ](#stream-to-vrchat/direct-way) |
| Evening | The line-up, the next DJ with one press, a deck that you prepare unseen | [The line-up: next DJ with one press](#line-up), [Prepare a deck while another one plays](#line-up/prepare-deck) |
| Evening | Still picture, emergency picture, a recording with the name of every DJ | [Still picture and emergency picture](#master/cover), [File names](#recording/record-names) |
| Show | Looks that you fade to, more than 200 transitions, videos as transitions | [Looks](#show-tools/looks), [The window Transitions](#decks/transition-window), [A video as a transition](#decks/video-transitions) |
| Grid | Dragging swaps two clips, several cells go to another deck, a folder becomes a deck | [Dragging cells](#clip-grid/drag-cells), [Copy cells to another deck](#clip-grid/cell-copy), [A whole folder as a deck](#clip-grid/drop-folder) |
| Grid | One click only selects, a double click plays, deleted presets wait in the trash | [Using a clip](#library/using-clips), [The trash](#presets/preset-trash) |
| Light | A light program straight into the VRSL strip, light master, nine universes | [Input from a light program](#stage/light-input), [Light master and light blackout](#stage/light-master) |
| Control | Faders that pick up the value first, body motion and OSC as sources | [Nothing jumps](#control/midi-pickup), [OSC and body motion as sources](#control/remote-sources) |
| 3D | Smooth edges, glow, fog, light beams, LED walls that show your layers, 3D text | [Look of the scene](#creator/creator-look), [Build an LED wall](#creator/creator-screens), [3D text](#creator/creator-text) |
| Nodes | Nodes with memory, fifteen examples, live numbers at every wire | [Examples](#nodes/nodes-examples), [Nodes with memory](#nodes/nodes-memory) |
| Text | Colour, outline and glow, lyrics on the beat | [Lyrics on the beat](#generators/text-lyrics) |
| Outputs | Slices with the mouse, any picture size, names on the test pattern | [Exact work in the picture area](#outputs/slice-picture), [Resolution](#master/resolution) |
| Timeline | Clips follow the playhead, a grid in bars and beats, fades, the offline render shows everything | [Blocks follow the playhead](#timeline/timeline-follow), [Offline render](#recording/record-offline) |
| Program | A search in the settings, the menu Window, messages that stay until you close them | [Finding a setting](#settings/settings-search), [Where a setting has moved to](#settings/settings-moved) |
| Program | Room for VRChat in the graphics memory, no sleep during the show | [Keep free for other programs](#performance/perf-free), [What NyrexVJ does by itself](#performance/perf-self) |

You come from an older version? [After an update something works differently](#troubleshooting/after-update) lists what a click does now.

## 0.133 to 0.136 {#versions-133}

| Version | New | Where it is explained |
| --- | --- | --- |
| 0.136 | 3D material presets in the tab Presets of the Browser | [Glass and materials of your own](#creator/creator-glass) |
| 0.135 | Glass that bends the video below, material shaders of your own | [Glass and materials of your own](#creator/creator-glass) |
| 0.134 | Half and double time for Ableton Link and sync plugins, the Link bridge for macOS | [Ableton Link](#sync/ableton-link), [The Link bridge](#sync/link-bridge) |
| 0.133 | Timeline with Library, sound tracks and Inspector | [Tracks and blocks](#timeline/timeline-tracks) |
| 0.133 | More nodes and tools in the node effect editor | [Working in the graph](#nodes/nodes-graph) |
| 0.133 | More shapes, views and keys in the Clip Creator | [Tools and keys for objects](#creator/creator-tools) |
| 0.133 | Five more official plugins, presets for the batch converter | [Official plugins](#plugins/official-plugins), [Batch converter](#video/batch-converter) |

## 0.130 to 0.132 {#versions-130}

| Version | New | Where it is explained |
| --- | --- | --- |
| 0.132 | Laser output for Ether Dream and Helios | [Laser output](#stage/laser) |
| 0.132 | OMT, Stream Deck without the Elgato software, more sound outputs | [OMT](#outputs/omt), [Stream Deck](#control/stream-deck), [More sound outputs](#video/sound-outputs) |
| 0.131 | 45 effects and 24 clips, effect racks, clip lists | [Effect racks](#effects/effect-racks), [Clip lists](#library/clip-lists) |
| 0.131 | Show schedule, multiview, pre-show check, find an action, lock, drawing on the output | [Windows for the show](#show-tools/show-windows), [Show schedule](#show-tools/show-schedule) |
| 0.131 | Locked cells, notes, saved cells and columns, any colour | [What the menus can do](#clip-grid/grid-menus) |
| 0.131 | MIDI pages, gamepads, Twitch chat, OSCQuery | [Pages, curves and gamepads](#control/midi-pages), [Twitch chat](#control/twitch-chat) |
| 0.131 | Freeze and brightness limit for outputs, slice groups, dome | [More tools in the output editor](#outputs/output-editor), [Dome](#outputs/dome) |
| 0.131 | Restart after a crash, proxy copies, eight audio inputs | [After a crash](#interface/crash-recovery), [Proxy copies](#video/proxy-copies), [More inputs and a mix](#audio/multi-input) |
| 0.130 | macOS app, problem report | [macOS](#install/macos), [Collecting a report](#troubleshooting/trouble-report) |

## 0.126 to 0.129 {#versions-126}

| Version | New | Where it is explained |
| --- | --- | --- |
| 0.129 | 31 effects, 6 clips, sources and mixers made from nodes | [Sources, mixers, passes and collections](#nodes/nodes-sources) |
| 0.129 | Virtual screens, polygon slices, preview monitors | [Polygon slices and virtual screens](#outputs/polygon-slices), [Monitors](#show-tools/monitors) |
| 0.129 | Recording an output or a side of the crossfader, cue output for clip sound | [What is recorded](#recording/record-what), [More sound outputs](#video/sound-outputs) |
| 0.128 | 73 clips, most of them 3D, 35 effects and ten looks | [The other effects](#effects/effects-more), [Factory looks](#presets/factory-looks) |
| 0.127 | Shows with up to 16 layers, 32 columns and 8 groups | [Bigger grids](#clip-grid/grid-size) |
| 0.127 | Effects of single clips, up to 32 effects in a chain, 64 knobs | [Effects of one clip](#clip-window/clip-effects), [Dashboard](#modulation/dashboard) |
| 0.127 | Undo, guide image, more masks and slice tools in the output editor | [More tools in the output editor](#outputs/output-editor) |
| 0.126 | Tracks on the timeline, cue points, column autopilot, animations on any control | [More control for big shows](#show-tools) |

> Tip: To see your version look at the right end of the status bar.

# Glossary {#glossary}

Words that VJs, DJs and light people use as if everybody knew them, each in one or two sentences. A click on a word opens the section that explains it.

## Terms {#terms}

| Term | Meaning |
| --- | --- |
| [Ableton Link](#sync/ableton-link) | Keeps tempo and beat in time between programs in one network. The normal download uses it through the Link bridge. |
| [Alpha](#effects/effect-alpha) | The transparency of a picture. Where it is 0, the layer below shows through. |
| [Art-Net](#stage/artnet) | Sends DMX channels over the network to a lamp, a lighting node or a desk. |
| [Auto cycle](#decks/auto-cycle) | Steps through the used decks by itself. |
| [Automatic gain](#audio/analysis-gain) | Brings quiet and loud music to the same level for the visuals. The audience hears nothing of it. |
| [Autopilot](#clip-window/clip-autopilot) | A layer, a group or all columns play one clip after another without you. |
| [Band](#audio/how-it-hears) | One of the audio values from 0 to 1 that effects can follow: Bass, Mid, High, Level or Kick. |
| [Beat clock](#sync/sync-clock) | The one clock that everything on the beat reads. Settings, Sync chooses where it gets its tempo. |
| [Bit rate](#stream-to-vrchat) | How much data a stream sends per second. Too much and it stutters, too little and it gets blocky. |
| [Blackout](#master/level-blackout) | Turns the final picture black at once and back again, also with the key B. |
| [Blend mode](#layers/opacity-blend) | How a layer mixes with what lies below it, for example Add or Screen. |
| [Build-up and breakdown](#audio/music-events) | The part of a track that rises before the drop, and the quiet part in between. NyrexVJ finds both. |
| [Bus](#layers/crossfader-mixer) | Bus A or Bus B, the two sides that the crossfader blends. |
| [Bypass](#layers/bypass-solo) | Skips a layer or an effect as if it were not there. Nothing gets lost. |
| [Cell](#clip-grid/cells) | One place in the grid, on one layer and in one column. It holds a clip. |
| [Chroma key](#effects/chroma-key-edge-mask) | Makes one colour transparent, for example a green wall behind a dancer. |
| [Clip](#library/library-modes) | Anything that draws a picture and sits in a cell: a video, an image, a model, a shader, a text, particles or a live source. |
| [Codec](#video/formats) | The way a video is packed, for example H.264 or HAP. It decides how hard your computer has to work. |
| [Collaboration](#sync/sync-collab) | Several people edit one project from their own computers. |
| [Column](#clip-grid/cells) | One cell per layer, one below the other. A click on its header or the key 1 to 8 plays them all at once. |
| [Community package](#presets/community-packages) | A .nyxpack file with looks, shaders, effects or a plugin of somebody else. |
| [Composition](#presets/own-presets) | All decks with their layers, clips, effects and colours. A preset saves it. |
| [Control target](#modulation/control-targets) | Something that can be moved from outside, such as `master/level`. MIDI, OSC, the web page and the timeline use the same names. |
| [Crossfader](#layers/crossfader-mixer) | The fader in the Master window that blends Bus A and Bus B. |
| [Cue](#sync/cues) | An action that fires at a fixed time. |
| [Dashboard](#modulation/dashboard) | A window with your own knobs. One knob moves up to 16 controls. |
| [Data folder](#files/data-where) | The one folder where NyrexVJ keeps everything it saves. |
| [Deck](#decks/sixteen) | A complete grid of layers and columns. There are 16, for example one for each DJ. |
| [DMX](#stage/stage-what) | The signal that controls stage light: channels with values from 0 to 255. |
| [DMX strip](#stage/strip) | Grey blocks at the edge of the picture. Each block carries one DMX channel into a VRChat world. |
| [Drop](#audio/music-events) | The moment in a track when the beat comes back with full power. NyrexVJ finds it, and a slider or a rule can react to it. |
| [DXV](#video/dxv) | A video format of Resolume. NyrexVJ makes HAP copies of it, because it is hard to play. |
| [Edge blending](#outputs/blending) | A soft fade where two projectors overlap, so you do not see a bright stripe. |
| [Effect](#effects/slots) | A change to the picture of a clip, a layer, a group or the master. |
| [Effect chain](#generators/effect-chains) | All effects of a layer saved under one name. |
| [Emergency picture](#master/emergency-picture) | A picture that you choose at home and that one key puts over everything. |
| [Feedback](#effects/feedback-effects) | The last picture is mixed into the next one. That makes trails, echoes and tunnels. |
| [FFGL](#shaders/ffgl-plugins) | The format of effect plugins that Resolume and other VJ programs use. |
| [FFmpeg](#video/ffmpeg) | The free libraries that play and record video files. |
| [Frame lock](#outputs/frame-lock) | Shows the same frame on all output windows at almost the same moment. It is software, not a genlock. |
| [Frame rate](#performance/perf-why) | How many pictures per second are drawn. 60 looks smooth. |
| [Gate](#effects/effect-react) | The effect shows only while the chosen band is loud. |
| [Genlock](#sync/genlock) | Hardware that keeps several screens exactly in step. NyrexVJ does not have it. |
| [GL Transitions](#decks/transition-window) | A free collection of transitions. More than 200 of them come with NyrexVJ. |
| [Group](#clip-grid/groups-four) | Layers that act as one, with an opacity, a blend mode and effects of their own. |
| [HAP](#video/formats) | A video format that costs the processor almost nothing. The safest choice for a show. |
| [HDR and tone mapping](#color/color-hdr) | HDR videos look flat on an ordinary screen. Tone mapping turns them into a normal picture. |
| [HLS](#live-sources/network-streams) | A stream behind a link that ends in `.m3u8`. It arrives 5 to 30 seconds late. |
| [HNode](#hnode) | A program that plays light in a VRChat world. NyrexVJ can send it what it needs. |
| [Hot standby](#sync/sync-failover) | A second PC that follows the show in the dark and can take over when the first one fails. |
| [ISF](#shaders/isf) | Interactive Shader Format, a common file format for shaders and effects. |
| [Keyframe (stream)](#stream-to-vrchat) | A complete picture in a stream. A new viewer sees nothing before the next one, so send one every two seconds. |
| [Keyframe (timeline)](#timeline/timeline-lanes) | A point on a lane with a time and a value. |
| [Kick](#audio/how-it-hears) | A short pulse that jumps to 1 when the bass drum hits. |
| [Layer](#layers/stack) | One level of the picture. Layer 1 lies at the bottom, higher layers are drawn over it. A deck has up to 16. |
| [LFO](#modulation/lfos) | A movement that repeats in time with the beat, for example a slow wave. |
| [Light master](#stage/light-master) | One fader that dims all DMX light and leaves the picture alone. |
| [Line-up](#line-up) | The list of the DJs of the evening. One press changes deck, name, logo and colours. |
| [Linear light](#color/color-linear) | Blends the layers the way real light adds up. Experimental, off at the start. |
| [Look](#show-tools/looks) | The values of all layers, effects and the master under a name. You fade to it, and the clips go on. A factory look is a ready preset. |
| [LTC](#sync/timecode) | Timecode that arrives as sound on an audio input. |
| [Luma matte](#decks/video-transitions) | A video in greys that decides where the new picture appears first in a change. |
| [LUT](#color/color-lut) | A table that turns every colour into another one, a ready colour look. |
| [Macro](#modulation/macros) | A knob that moves many values at once. |
| [Mask](#outputs/warp-masks) | A shape that hides a part of the output, for example beside a round screen. |
| [MIDI clock](#sync/midi-clock) | A tempo signal over MIDI, for example from a mixer or a DAW. |
| [Mixxx](#sync/mixxx) | A free DJ program. A small script in it sends tempo and beat to NyrexVJ. |
| [NDI](#live-sources/ndi-input) | Sends a picture over the network from one program or computer to another. |
| [Network sync](#sync/sync-network) | Several PCs follow one: beat, tempo, clips and timecode. |
| [Node](#nodes/nodes-what) | A block of the node editor. Connected nodes become an effect. |
| [Offline render](#recording/record-offline) | A video of the show made picture by picture, without dropped frames. |
| [OMT](#outputs/omt) | A free way to send video over the network, as an alternative to NDI. |
| [Optical flow](#video/video-flow) | Calculates pictures between two frames of a video, for smooth slow motion. |
| [OSC](#control/osc) | A message format for remote control over the network. VRChat and many tablets speak it. |
| [Patch](#vrsl-light) | The list that says which lamp listens to which DMX channels. |
| [Piano](#clip-window/clip-transport) | A clip plays only while you hold the key or the mouse. |
| [Pick up](#control/midi-pickup) | A fader of the controller takes over only when it reaches the value on the screen, so nothing jumps. |
| [Plugin](#plugins/plugin-what) | An addition from yourself or others: an effect, a source or a connection to another program. |
| [Prepared deck](#line-up/prepare-deck) | A deck that you change while the audience still sees another one. |
| [Preset](#presets/own-presets) | A saved look. A preset of yours holds all 16 decks. |
| [Pro DJ Link](#sync/prodjlink) | The network signal of Pioneer and AlphaTheta players. NyrexVJ listens to beat and tempo. |
| [Proxy](#video) | A smaller copy of a large video, for editing on a weak computer. |
| [Quantize](#clip-grid/quantize) | Holds a start back until the next beat or bar, so it always lands in time. |
| [ResoPort](#presets/resoport) | Reads a Resolume composition (.avc) and builds a NyrexVJ composition from it. |
| [Route](#outputs/video-routing) | A place in the picture chain that you can use again, for example one layer as a clip on another. |
| [RTMP](#stream-to-vrchat) | The way most streaming services take your video. It needs a server address and a stream key. |
| [sACN](#stage/sacn) | DMX over the network like Art-Net, common on larger lighting desks. |
| [Sample and hold](#nodes/nodes-memory) | A node with memory. It keeps a value until the next signal, for example until the next kick. |
| [Shader](#shaders) | A small program on the graphics card that draws or changes a picture. |
| [Show package](#presets/show-packages) | One .nyxshow file with your show and every file it uses. |
| [Slice](#outputs/slices) | A part of an output that shows a part of the picture, for example one of three LED walls. |
| [Solo](#layers/bypass-solo) | Shows only this layer. |
| [Spout](#live-sources/spout-input) | Hands a picture from one program to another on the same Windows computer, without delay. OBS can use it. |
| [SRT and RTSP](#live-sources/network-streams) | Two ways to send a video stream over the network, SRT also over a bad line. `rtspt://` is the form of RTSP that VRChat uses. |
| [StageLinq](#sync/stagelinq) | The network signal of Denon DJ devices. NyrexVJ lists the devices it hears. |
| [Still picture](#master/still-picture) | The audience keeps the picture of this moment while you rebuild the show. |
| [Stinger](#decks/video-transitions) | A short video with transparency, for example a flying logo, that runs over a change. |
| [Stream key](#stream-to-vrchat) | The secret that lets you stream to your channel. Whoever has it can stream as you. |
| [Strobe](#effects/strobe) | Flashing light. New ones together flash at most 3 times a second, because faster flashes can harm guests with epilepsy. |
| [Tap tempo](#modulation/tempo-details) | You tap the space bar on the beat, and NyrexVJ takes over the tempo. |
| [Timecode](#sync/timecode) | A signal that says where in the show you are, down to the frame. It comes as LTC or MTC. |
| [Token](#control/web) | The key that opens the web interface. It is shown in the settings. |
| [Transition](#decks/transitions) | The change from one deck to the next, for example a fade or a wipe. |
| [Translucent object](#models/translucent-objects) | A 3D object that you can partly see through. |
| [Universe](#stage/channels) | A block of 512 DMX channels. |
| [UV layout](#world-screens) | The plan that says which part of the video appears on which screen of a world. |
| [Venue setup](#outputs/venues) | The saved settings of all outputs of one room. |
| [Virtual screen](#outputs/virtual-screens) | An output without a window, for a stream or a recording. |
| [VMC](#control/remote-sources) | A message format for body tracking, for example from SlimeVR. A hand can then move a slider. |
| [VRSL](#vrsl-light) | VR Stage Lighting, stage light in VRChat worlds. It reads DMX from a part of the video. |
| [VSync](#performance/perf-frame) | Waits for the display before a new picture is shown, so the picture does not tear. |
| [Warp](#outputs/warp-masks) | Bends the picture so that it fits a wall that is not straight. |
| [Web interface](#control/web) | A control page for your phone or tablet, in the browser. |
