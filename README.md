<p align="center">
  <img src="docs/icon.png" alt="NyrexVJ" width="128">
</p>

<h1 align="center">NyrexVJ</h1>

<p align="center">
  Live visuals for parties, club nights and VRChat events.<br>
  For Windows, macOS and Linux. Nothing to install.<br>
  <a href="README.de.md">Deutsch</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://github.com/MarlonXDev/NyrexVJ/releases">Download</a>
</p>

<p align="center">
  <img src="docs/screenshot-main.png" alt="The NyrexVJ main window with the clip grid, the output and the effects" width="100%">
</p>

NyrexVJ plays visual clips on layers, puts effects on top, moves with your music and sends the picture to OBS, a projector or a second screen. If you know Resolume Arena, the layout will feel familiar. It starts in a second and brings 162 generated clips, 237 effects and 42 ready-made looks, so you can play right away.

> Status: v0.135.0. The [changelog](CHANGELOG.md) lists everything that changed in every version.

## Download

**Windows:** get `NyrexVJ.exe` from the [Releases page](https://github.com/MarlonXDev/NyrexVJ/releases) and start it. It is a single file, there is no installer. Windows SmartScreen may warn because the file is not code-signed: choose "More info", then "Run anyway". To get it into the Start menu or onto the taskbar, right-click the file (or its taskbar icon while it runs) and choose Pin.

**macOS:** get `NyrexVJ-macos.zip` from the same page, unpack it and drag NyrexVJ into Applications. It is one app for Apple silicon and Intel Macs with macOS 11 or newer, and the FFmpeg libraries for video clips are inside. The app is not signed by Apple, so macOS blocks the first start: open System Settings, Privacy & Security and choose "Open Anyway". Audio comes from any input; for system audio use a loopback device such as BlackHole. Send the picture to OBS with Syphon. No test on a real Mac is recorded yet.

**Linux:** get `NyrexVJ-linux-x64` from the same page, run `chmod +x NyrexVJ-linux-x64` and start it. It needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora, Arch), an X11 or XWayland session and a graphics driver with OpenGL 3.3. Audio works through PulseAudio or PipeWire. Video clips need the FFmpeg libraries, see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).

The release page also has `SHA256SUMS.txt` to check your download. NyrexVJ updates itself: it checks GitHub on start, prepares a new version in the background and shows a card at the top right with Restart now or Later. Settings, Updates lets you choose between the latest build (the default) and stable releases only.

## First steps

1. **Start NyrexVJ.** The welcome screen shows what is new. Close it and you see the clip grid.
2. **Play a clip.** Click a cell to play its clip on that layer, click a column header or press `1` to `8` to start a whole column. The Library tab on the right lists every clip and effect, a click puts a clip into the selected cell.
3. **Let it follow the music.** Open Settings (`Ctrl+,`), Audio and choose what to listen to: system audio (whatever your PC plays, for example a DJ program), a microphone or a line-in. The demo signal is a built-in beat for trying things without music. Layers, the master and every effect value can then follow Bass, Mid, High, Level or Kick.
4. **Show it.** Output, Open output windows opens a normal window that you can drag to a projector or a second screen. `F11` in that window makes it fullscreen on the screen where it is, `Esc` leaves fullscreen. For OBS on Windows tick "Send to OBS via Spout" in Settings, Output and add the source "Spout2 Capture" in OBS (it needs the [obs-spout2-plugin](https://github.com/Off-World-Live/obs-spout2-plugin)). On macOS the same switch sends over Syphon, and OBS has the source "Syphon Client" built in.
5. **Keep your look.** The Presets tab saves everything you set up, and the last session comes back when you start the program again.

<p align="center">
  <img src="docs/screenshot-audio.png" alt="The Settings window on the Audio page" width="100%">
</p>

## What it can do

- **Clips and effects.** 162 generated clips (fractals, raymarched 3D worlds, neon scenes, laser webs, particles, text), 237 effects, 42 factory looks. Your own videos and images play too, with a play head, in and out points, loops and speed.
- **16 decks.** Each deck is a full set of layers and columns. Switch with one of 20 transitions, timed in seconds or beats.
- **Music and tempo.** Tap the tempo, let it follow the audio, or take it from DJ programs and other tools (Settings, Sync). Eight macro knobs and four tempo-synced LFOs move values in time.
- **Outputs.** A fullscreen output window, up to four outputs with slices, warping and edge blending for projectors, Spout to OBS (Windows), Syphon (macOS), NDI, OMT, network streams (SRT, RTSP) and lasers through an Ether Dream or a Helios DAC.
- **Live sources.** Show the picture of another program (Spout on Windows, Syphon on macOS), another computer (NDI or OMT), a webcam or a capture card.
- **Control.** Play it from a MIDI controller, over OSC from TouchDesigner, Max or Python, from a web page on your phone, or from an Elgato Stream Deck without the Elgato software.
- **Recording.** Record the show to a video file while it plays.
- **Make your own.** Build 3D scenes in the Clip Creator, effects from nodes, or shader clips (GLSL, Shadertoy, ISF). Load your own 3D models (`.glb`, `.gltf`) and add plugins. Official plugins (Beat Patterns, Countdown, VHS) from [NyrexVJ-Plugins](https://github.com/MarlonXDev/NyrexVJ-Plugins) install from Settings, Plugins.
- **Shows and VJ tools.** A show timeline with keyframes, DMX and VRChat stage control, show packages to move a show to another computer, and an import for Resolume compositions.
- **Your language.** 45 fully translated interface languages, from English, German, Spanish and French to Ukrainian, Greek, Vietnamese and Icelandic, and 11 colour themes. The website is available in all of them. The default theme is Arena.

<p align="center">
  <img src="docs/screenshot-creator.png" alt="The Clip Creator with a glowing sphere" width="100%">
</p>

<p align="center">
  <img src="docs/screenshot-nodes.png" alt="The node effect editor" width="100%">
</p>

## Keys and mouse

| Input | Action |
| --- | --- |
| Click a cell | Play that clip on its layer |
| Click a column header, or `1` to `8` | Start the whole column |
| Right-click a cell | Choose or clear a clip |
| `Space` | Tap tempo |
| `Page Up` / `Page Down` | Previous or next used deck |
| `Ctrl+1` to `8` | Deck 1 to 8 (with `Shift`: deck 9 to 16) |
| `B` | Blackout |
| `F11` / `Esc` | Open or leave the fullscreen output |
| `Ctrl+,` | Settings |
| `F1` | User manual |
| Right-click a slider | Reset it to its default |

## Help

The user manual is part of the program: **Help, User manual** or `F1`. It has 40 chapters, from the first start to shows, outputs and troubleshooting, with search and pictures, and it works offline. It comes in English and German. Guides for single topics, such as OSC, NDI or the web interface, are in the [docs](docs/) folder. A bug or a wish? Settings, Problem report makes a text file with the version, the system and the end of the log, and opens a filled-in issue on GitHub where you drop the file.

## For developers

How to build NyrexVJ, run the tests and where things are is in [CONTRIBUTING.md](CONTRIBUTING.md).

## Third-party software

NyrexVJ uses [GLFW](https://www.glfw.org/), [Dear ImGui](https://github.com/ocornut/imgui), [Spout2](https://github.com/leadedge/Spout2) (Windows), [Syphon](https://github.com/Syphon/Syphon-Framework) and [miniaudio](https://github.com/mackron/miniaudio) (macOS), [glad](https://github.com/Dav1dde/glad), [stb](https://github.com/nothings/stb) and [nlohmann/json](https://github.com/nlohmann/json). NDI is loaded from the runtime you install yourself and is not part of NyrexVJ. The macOS app carries LGPL builds of FFmpeg. The license texts are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## License

MIT, see [LICENSE](LICENSE).
