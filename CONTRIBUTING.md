# Contributing

Thanks for helping with NyrexVJ.

## Setup

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
python scripts/check_i18n.py
```

Before opening a pull request run `build/NyrexVJ --check-shaders`. It must exit with code 0.

### Build from source

Requirements: CMake 3.21 or newer, a C++20 compiler and a GPU with OpenGL 3.3.

Windows with Visual Studio:

```
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```

Linux needs the X11 development packages that GLFW requires and an OpenGL development package (on Debian and Ubuntu `sudo apt install ninja-build libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libgl1-mesa-dev`):

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
```

GLFW, Dear ImGui and Spout2 (Windows) are downloaded by CMake during configuration. Spout is Windows only. Audio capture, MIDI and the updater work on Linux through PulseAudio (or PipeWire), ALSA and libcurl, which are opened at run time, so nothing else is needed to build. Without a capture device the audio demo signal is used. Add `-DGLFW_BUILD_WAYLAND=OFF` to build for X11 and XWayland only, which is what the Linux release does. The list of everything the program needs is in [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).

### Tests

```
ctest --test-dir build
python scripts/check_i18n.py
python scripts/build_manual_site.py --check
NyrexVJ --check-shaders
```

`build_manual_site.py --check` checks that the website pages made from the manual are up to date and that the manual and the website keep their rules (see [docs/MANUAL.md](docs/MANUAL.md)). `check_i18n.py` makes sure every UI string has a German translation and that the Spanish and French tables match the German one. `--check-shaders` compiles every clip and effect (and 129 node graphs) and exits with code 1 on any failure. `--plugin-selftest build/plugins/nyrexvj-example` loads the example plugin. CI runs all of it on Windows and on Linux (Ubuntu 22.04, with a short start of the program on a virtual display) for every push and pull request.

### Releasing

1. Bump the version in `CMakeLists.txt` (`project(NyrexVJ VERSION x.y.z)`) and add a section to `CHANGELOG.md` and `CHANGELOG.de.md`.
2. Commit, then tag and push: `git tag vx.y.z && git push origin vx.y.z`.
3. GitHub Actions builds and tests on Windows and Linux and publishes the Release with `NyrexVJ.exe`, the zip, `NyrexVJ-linux-x64`, the tar.gz and `SHA256SUMS.txt` (one line per program). A release is only published when both builds succeed. The release text comes from the matching `CHANGELOG.md` section.

Every push to `main` also refreshes the `nightly` pre-release that the default update channel follows. When the Linux build fails, the nightly still gets the Windows files.

For the evidence that a release needs, see [docs/RELEASE.md](docs/RELEASE.md).

## Project layout

```
NyrexVJ/
├── src/
│   ├── app/        Dear ImGui interface: deck, panels, browser, settings window, node effect editor, status bar, update card, welcome screen, theme
│   ├── audio/      WASAPI and PulseAudio capture and loopback, FFT analysis, beat and tempo detection
│   ├── control/    OSC parser, UDP input and output, the web interface and REST API (HTTP server, router, security, page), OSC sender, Art-Net and VRChat sender, MIDI input (WinMM, ALSA), learn mapping, control targets, sync system, Pro DJ Link listener
│   ├── core/       Composition model, presets, settings, i18n, log, SHA-256, beat clock, timecode, LTC, MIDI clock, Pro DJ Link, cue list, show timeline model, frame lock logic, node graph, node compiler and effect files, plugin host, manifest and settings
│   ├── render/     OpenGL engine, clip and effect libraries, shader parser and ISF translator, 3D scene player, output windows with mapping, Spout and NDI output, DMX strip, Spout input, NDI and camera input
│   ├── scene3d/    glTF/GLB loader with safety limits, scene model, scene documents and .nyxclip packs, built-in 3D scenes, GLB writer
│   ├── update/     Update check, installer, changelog parser
│   ├── platform/   Windows code, Linux updater, fallback platform code (everything that depends on the operating system lives in `*_win.cpp`, `*_linux.cpp` and `*_other.cpp` files)
│   └── main.cpp
├── tests/          Unit tests for core, audio, control, i18n and update logic
├── scripts/        Repository checks (translation coverage, test matrix, website), video and render benchmark helpers, the generators for the website pages and the manual pictures
├── integrations/   Experimental Unreal Engine plugin (source only)
├── plugins/        Plugin header (`include/nyrexvj_plugin.h`) and the example plugin
├── resources/      Windows icon and resource template
├── docs/           Guides, the manual sources (`docs/manual/`), decisions (ADRs), the interface list and images used by this readme
├── site/           The website for GitHub Pages, with the manual as web pages (mostly generated)
├── third_party/    Vendored glad and nlohmann/json
└── .github/        CI, issue templates
```

## Rules

- Keep the code free of comments, names and structure carry the meaning.
- Every UI text goes through `tr()` and needs a German entry in `src/core/i18n_de.cpp`. `scripts/check_i18n.py` fails otherwise.
- New clips and effects live in `src/render/clips_extra.cpp` and `src/render/effects_extra.cpp` (or the matching library file). Use the helpers in the shader headers and keep names in English.
- Add a line to `CHANGELOG.md` and `CHANGELOG.de.md` for every user-visible change. Both files must have the same number of items per version, and every line starts with a kind: `New`, `Change`, `Fix`, `Removed` or `Note` in English and `Neu`, `Änderung`, `Fix`, `Entfernt` or `Hinweis` in German, the same kind at the same place in both files, and the lines of a version come in exactly that order. The program shows the kind in colour; the tests and `scripts/check_release.py` check all of it.
- Code that depends on the operating system stays in `*_win.cpp` and `*_linux.cpp` files with a fallback (`*_other.cpp`) next to it. New optional libraries are opened at run time, see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).

## Issues

Use the bug report or feature request form. For bugs include the version and the end of the log file.
