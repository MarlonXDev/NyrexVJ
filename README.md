<p align="center">
  <img src="docs/icon.png" alt="NyrexVJ" width="112">
</p>

<h1 align="center">NyrexVJ</h1>

<p align="center">
  A free VJ program for VRChat events and parties.<br>
  For Windows, macOS and Linux.
</p>

<p align="center">
  <a href="https://marlonxdev.github.io/NyrexVJ/">Website</a> ·
  <a href="https://marlonxdev.github.io/NyrexVJ/manual/">Manual</a> ·
  <a href="#download">Download</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="README.de.md">Deutsch</a>
</p>

<p align="center">
  <img src="site/assets/pictures/en/main-window.webp" alt="The main window of NyrexVJ: the clip grid on top, below it the preview, the output, the settings and the library" width="100%">
</p>

NyrexVJ plays clips on layers, puts effects on top, follows your music and sends the picture to OBS, to a stream or to a projector. 162 clips, 237 effects and 42 ready-made looks are built in. Your own videos, images, shaders and 3D models play next to them. The program is open source and free of charge, and you need no account.

> Status: v0.137.0. The [changelog](CHANGELOG.md) lists what changed in every version.

## What it can do

- **Evenings with several DJs.** The line-up holds every DJ with time, deck, logo and colours. You prepare the next deck unseen, and *Next DJ* changes everything with one press. A still picture or an emergency picture covers what the guests should not see.
- **Straight to a streaming service.** Picture and sound go to VRCDN, TopazChat, Twitch or your own server without OBS, and to up to four of them at once. The video player of a VRChat world plays the stream from there.
- **Only the music.** The visuals can follow the sound of one program, for example the browser, so voices and message sounds stay out. This works on Windows 10 from version 2004 and on Linux, not on macOS. They can also follow the stream of a DJ who plays at home.
- **Light for VRChat worlds.** NyrexVJ draws the strip that VRSL reads into the video. The channels come from the program itself or, over Art-Net or sACN, from a light program such as QLC+.
- **A stage in 3D.** The Clip Creator builds scenes from shapes, lights and `.glb` models. LED walls in a scene can show a video, a camera or the layers below.
- **Effects of your own.** The node editor makes effects, sources and transitions without code. If you do write code, there is an editor for GLSL, Shadertoy and ISF shaders.
- **Transitions.** 20 built-in transitions, 215 from the free project GL Transitions and your own videos change decks, layers and single clips.
- **Music and tempo.** Bass, mid, high and kick move any value of an effect, a layer or the master. The tempo comes from tapping, from the sound or from the DJ: Pro DJ Link, Ableton Link, Mixxx, MIDI clock or timecode.
- **Outputs.** Up to four outputs for projectors and screens have slices, masks, warping and edge blending. The picture also goes to other programs and computers over Spout, Syphon, NDI and OMT, to a laser, and into a video file.
- **Control.** MIDI, OSC, Stream Deck, gamepad, a lighting desk over Art-Net, and a web page for your phone.
- **Languages.** 45 interface languages and 11 colour themes.

The [features page](https://marlonxdev.github.io/NyrexVJ/features.html) has the whole list with its limits. Two more pages go through [a club night in VRChat](https://marlonxdev.github.io/NyrexVJ/vrchat.html) and [an event](https://marlonxdev.github.io/NyrexVJ/events.html) step by step.

## Download

- **Windows:** [NyrexVJ.exe](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ.exe) for Windows 10 or newer, 64 bit. It is a single file without an installer. Windows SmartScreen may warn because the program is not signed. Choose *More info*, then *Run anyway*.
- **macOS:** [NyrexVJ-macos.zip](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ-macos.zip) for macOS 11 or newer, on Apple silicon and Intel. Unpack it and drag NyrexVJ into Applications. The app is not signed by Apple, so macOS blocks the first start. Open *System Settings, Privacy & Security*, and choose *Open Anyway*.
- **Linux:** [NyrexVJ-linux-x64](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ-linux-x64) for 64 bit systems with glibc 2.35 or newer, for example Ubuntu 22.04 or Debian 12. Make it executable with `chmod +x NyrexVJ-linux-x64`. It needs an X11 or XWayland session, and PulseAudio or PipeWire for sound.

You need a graphics card with a driver for OpenGL 3.3. Videos, cameras, streams and recordings use the FFmpeg libraries. The macOS app has them inside. On Windows and Linux the button *Download and set up FFmpeg* in *Settings, Video* fetches them.

These links lead to the newest finished version. The file for macOS can come a little later than the others. Until then, take the one of the version before from the [releases page](https://github.com/MarlonXDev/NyrexVJ/releases). The latest build and the checksums are there too.

NyrexVJ looks for updates when it starts, loads them in the background and asks for a restart. At first it follows the latest build, which is made again with every change. For events choose *Stable releases* in *Settings, Updates*.

## First steps

1. **Start NyrexVJ.** A look is loaded, so you see a picture right away. Close the welcome window.
2. **Play a clip.** Click a cell in the grid. The keys `1` to `8` start a whole column.
3. **Choose the sound.** Open the tab *Audio* and click the list *Source*. On Windows and Linux choose your player or browser under *One program, for example the browser*. On a Mac take an input. Without music take *Demo signal*.
4. **Tap the beat.** Press `Space` a few times in time with the music.
5. **Add an effect.** Open the tab *Browser*, then *Library*, then *Effects*, and click *Glow*. It works on the selected layer.
6. **Let it react.** Open the window *Layer*. Under *Audio reactivity* choose *Kick* in the first list and *Brightness* in the second one, and pull the slider to the right.
7. **Send the picture out.** For OBS on Windows tick *Send to OBS via Spout* in the menu *Output*. For a projector open *Outputs and mapping...* in the same menu, choose the screen and press `F11`. For a VRChat world go to *Settings, Stream*.

Everything you change is saved with the session. The [quick start in the manual](https://marlonxdev.github.io/NyrexVJ/manual/first-show.html) explains the same steps in more detail.

## What has been tested and what has not

NyrexVJ is young and changes fast.

**With every change:** the program is built for Windows, Linux and macOS, and its unit tests run on all three. The build then starts the finished program and tests it with software graphics, so without a graphics card: on Windows the shaders, live clips, the API, the outputs, recording, video and four minutes of stress, on Linux also a soak and picture checks.

**With stand-ins:** streams with servers on the same computer. NDI, OMT, MIDI on Linux, Art-Net, the VRSL strip, cameras, DJ players, Stream Deck, laser and the backup PC with programs that take the place of the real device.

**Not recorded yet:** a run on a PC with a real graphics card, in VRChat and with real devices. That means projectors, lighting nodes, lasers and streaming services, and also a run of several hours on such a PC. The sound of a single program was tried on Linux, not on Windows. So rehearse everything before your event.

The details are in [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md), the open problems in [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md).

## Help

- The [manual](https://marlonxdev.github.io/NyrexVJ/manual/) has 61 chapters with pictures, in English and German. It is also part of the program: press `F1`. There it has a search and works offline.
- The website answers [common questions](https://marlonxdev.github.io/NyrexVJ/faq.html).
- A bug or a wish? *Settings, Problem report* writes a text file with the version, the system and the end of the log, and opens a bug report on GitHub where you drop it. NyrexVJ sends nothing by itself.

## For developers

[CONTRIBUTING.md](CONTRIBUTING.md) explains how to build NyrexVJ, how to run the tests and where things are. Guides for single topics, such as OSC, NDI and the web interface, are in the folder [docs](docs/).

## Third-party software

NyrexVJ uses [GLFW](https://www.glfw.org/), [Dear ImGui](https://github.com/ocornut/imgui), [glad](https://github.com/Dav1dde/glad), [stb](https://github.com/nothings/stb), [nlohmann/json](https://github.com/nlohmann/json), [NanoSVG](https://github.com/memononen/nanosvg), [QR Code generator](https://github.com/nayuki/QR-Code-generator), [meshoptimizer](https://github.com/zeux/meshoptimizer), the shaders of [GL Transitions](https://github.com/gl-transitions/gl-transitions) and the interfaces of [CLAP](https://github.com/free-audio/clap) and [VST3](https://github.com/steinbergmedia/vst3_pluginterfaces), on Windows [Spout2](https://github.com/leadedge/Spout2), on macOS [Syphon](https://github.com/Syphon/Syphon-Framework) and [miniaudio](https://github.com/mackron/miniaudio). The macOS app carries LGPL builds of [FFmpeg](https://ffmpeg.org/). NDI is not part of NyrexVJ, it is loaded from the runtime that you install yourself. The licence texts are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Licence

NyrexVJ is under the [MIT licence](LICENSE).
