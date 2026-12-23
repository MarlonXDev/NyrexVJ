# Dependencies

This page lists what NyrexVJ needs to be built, what the release files contain and which libraries the program opens at run time. The licenses are in [THIRD_PARTY_LICENSES.md](../THIRD_PARTY_LICENSES.md).

## What a release file needs

| File | Platform | Needs |
| --- | --- | --- |
| `NyrexVJ.exe` | Windows 10 or newer, 64 bit | A graphics driver with OpenGL 3.3. Nothing else, the C++ runtime is linked in |
| `NyrexVJ-linux-x64` | Linux, 64 bit | glibc 2.35 or newer, an X11 or XWayland session and a driver with OpenGL 3.3. libstdc++ and libgcc are linked in |
| `NyrexVJ-linux-x64.tar.gz` | Linux, 64 bit | The same program with licenses, changelogs and a list of its libraries |
| `NyrexVJ-macos.zip` | macOS 11 or newer, Apple silicon and Intel | `NyrexVJ.app`, one universal program (arm64 and x86_64) with the FFmpeg libraries in `Contents/Frameworks`. A graphics driver with OpenGL 3.3 core (every Mac that runs macOS 11 has one) |

The Linux program is linked against libc, libm and the dynamic loader only. GLFW opens the X11 libraries and the OpenGL driver itself when the window is created. CI runs `scripts/check_linux_deps.sh` on every build: it fails when the program needs any other shared library or a glibc newer than 2.35 (Ubuntu 22.04). The tar.gz contains `DEPENDENCIES-ldd.txt`, the `ldd` output of the shipped binary.

To check a binary yourself:

```
scripts/check_linux_deps.sh NyrexVJ-linux-x64 2.35
```

## Optional libraries opened at run time

Every library below is optional. When one is missing, only the matching feature is off and the program tells you which file it could not find. Nothing here has to be installed to start NyrexVJ.

| Feature | Windows | Linux | Override |
| --- | --- | --- | --- |
| Video clips (FFmpeg 8.x, LGPL build) | `avutil-60.dll`, `swscale-9.dll`, `avcodec-62.dll`, `avformat-62.dll`, `swresample-6.dll` in `ffmpeg\` next to the program or in the user data folder | `libavutil.so.60`, `libswscale.so.9`, `libavcodec.so.62`, `libavformat.so.62`, `libswresample.so.6` in `ffmpeg/` next to the program, in the user data folder `ffmpeg/`, or on the system library path | `NYREXVJ_FFMPEG_DIR` (Linux), `NYREXVJ_NO_FFMPEG=1` switches video off |
| Cameras and capture cards (FFmpeg device library, needs the video libraries above) | `avdevice-62.dll` and `avfilter-11.dll` next to the other FFmpeg DLLs | `libavdevice.so.62` and `libavfilter.so.11` next to the other FFmpeg libraries | the same as for video, `NYREXVJ_FFMPEG_DIR` (Linux) |
| Network stream inputs (needs the video libraries above; the protocols `rtsp`, `srt`, `udp`, `tcp` and `rtp` must be in that FFmpeg build) | the same FFmpeg DLLs, nothing else | the same FFmpeg libraries, nothing else | `NYREXVJ_NO_FFMPEG=1` switches it off together with video |
| NDI input and output | NDI runtime (`Processing.NDI.Lib.x64.dll`, found in the folder `NDILIB_REDIST_FOLDER` names first, then by the normal DLL search) | `libndi.so.6`, `libndi.so.5` or `libndi.so`, also from `NDI_RUNTIME_DIR_V6` and `NDI_RUNTIME_DIR_V5` (searched first, `.so.6` before `.so.5`); macOS: `libndi.dylib`, also `/usr/local/lib/libndi.dylib` | `NYREXVJ_NDI_LIB` (one file; when it is set nothing else is tried) |
| OMT input and output (v0.132.0) | `libomt.dll` and `libvmx.dll` from the release page of Open Media Transport (MIT), in the folder `omt` of the user data folder or next to the program | `libomt.so` and `libvmx.so` in the folder `omt` of the user data folder, next to the program, on the system library path or in `/usr/local/lib` | `NYREXVJ_OMT_LIB` (one file; when it is set nothing else is tried) |
| Helios laser DAC (v0.132.0) | `libusb-1.0.dll` (LGPL 2.1, not shipped) next to the program, and the WinUSB driver for the Helios | `libusb-1.0.so.0` from the distribution | `NYREXVJ_LIBUSB_LIB` |
| Ether Dream laser DAC and Stream Deck (v0.132.0) | nothing to install: the Ether Dream is reached over the network, the Stream Deck through the HID functions of Windows (`hid.dll`, `setupapi.dll`) | nothing to install: the Stream Deck is opened through `/dev/hidraw*`, which needs a udev rule that gives the user access to vendor `0fd9` | none |
| Audio capture | Windows audio (WASAPI), part of Windows | `libpulse-simple.so.0` and `libpulse.so.0` (PulseAudio, or PipeWire with its PulseAudio server) | `NYREXVJ_PULSE_LIB` |
| MIDI input, MIDI clock and MTC | Windows multimedia (WinMM), part of Windows | `libasound.so.2` (ALSA sequencer) | `NYREXVJ_ALSA_LIB` |
| LTC timecode input | Windows audio (WASAPI), part of Windows | the same PulseAudio libraries as audio capture | `NYREXVJ_PULSE_LIB` |
| Update download and FFmpeg setup download (v0.28.0) | WinHTTP, part of Windows | `libcurl.so.4` | none |
| Unpacking the FFmpeg download (v0.28.0) | NyrexVJ's own zip reader, nothing to install | NyrexVJ's own zip reader, and `liblzma.so.5` for the `tar.xz` archive | none |
| Plugins (v0.26.0) | the library of each plugin, loaded with `LoadLibrary` | the library of each plugin, loaded with `dlopen` | none |
| Open a web page or folder | Windows shell | `xdg-open` | none |

The device library number is the same as the number of `avformat`. `libavdevice` itself needs `libavfilter`, so both files have to be in the same folder; the LGPL shared builds of FFmpeg contain them. Cameras need the device library on top of the video libraries; without it video clips still work.

The exact FFmpeg file names that your build looks for are listed in the clip details when a video clip cannot be loaded, together with a button that opens the folder. They depend on the FFmpeg headers the program was built with, so a program built with other headers asks for other numbers.

### FFmpeg on Linux

Download an LGPL shared build of FFmpeg 8.x (for example the `linux64-lgpl-shared` archive of the BtbN builds), and copy the `.so` files from its `lib` folder into an `ffmpeg` folder next to `NyrexVJ-linux-x64`. A distribution package works as well when it provides the same major versions.

### macOS

The app does not need anything installed next to it. What it uses:

| Feature | macOS |
| --- | --- |
| Video clips, cameras and network streams | LGPL shared builds of FFmpeg 8.1 (`libavutil.60.dylib`, `libswscale.9.dylib`, `libswresample.6.dylib`, `libavcodec.62.dylib`, `libavformat.62.dylib`, `libavdevice.62.dylib`) inside the app in `Contents/Frameworks`, made by `scripts/build_ffmpeg_macos.sh` with VideoToolbox, AudioToolbox, AVFoundation and Snappy (BSD, linked into libavcodec for the HAP encoder). No libavfilter. `NYREXVJ_FFMPEG_DIR` points to other libraries |
| Audio capture and clip sound | Core Audio through miniaudio 0.11.26 (public domain or MIT-0), compiled in. System audio needs a loopback device such as BlackHole, which then shows up as an input |
| MIDI input, output and clock | Core MIDI, part of macOS |
| Sending and receiving pictures between programs | Syphon (BSD 2-clause, the OpenGL part of Syphon-Framework at commit f476167), compiled in, instead of Spout |
| NDI input and output | `libndi.dylib`, `/usr/local/lib/libndi.dylib` or the NDI SDK for Apple |
| OMT input and output | `libomt.dylib` and `libvmx.dylib` in the folder `omt` of the user data folder, next to the program, in `/usr/local/lib` or in `/opt/homebrew/lib` |
| Helios laser DAC | `libusb-1.0.0.dylib` from Homebrew or `/usr/local/lib` |
| Stream Deck | IOKit, part of macOS |
| Updates and downloads | the `libcurl.4.dylib` of macOS |
| Encrypted collaboration (built-in TLS) | OpenSSL 3 from Homebrew (`openssl@3`) or MacPorts; the `libcrypto.dylib` of macOS is never opened |
| File windows, clipboard pictures, opening folders and links | AppKit, part of macOS |

The data folder is `~/Library/Application Support/NyrexVJ`. The app is signed ad hoc and not notarized; `scripts/package_macos.sh` signs with a real identity when `MACOS_SIGN_IDENTITY` is set.

## Building

| Needed | Why |
| --- | --- |
| CMake 3.21 or newer, a C++20 compiler | GCC 11 or newer, Clang or Visual Studio 2022 |
| Git and network access during configuration | GLFW 3.4, Dear ImGui 1.93.0 and, on Windows, Spout2 2.007.017 are downloaded by CMake. CMake changes one line of the downloaded `imgui_widgets.cpp` (the clip rectangle of the tab label, so the labels sit in the middle of their tabs, see [ADR 0057](adr/0057-resolume-look-for-section-bands-tabs-effect-rows-and-grid.md)); configuring stops with an error if that line is not found |
| macOS: Xcode command line tools, Ninja | Apple Clang with Objective-C++, the macOS SDK; miniaudio 0.11.26 and the Syphon sources are downloaded by CMake. For video run `scripts/build_ffmpeg_macos.sh <prefix>` (needs `nasm` on Intel Macs) and pass `-DNYREXVJ_FFMPEG_ROOT=<prefix>` |
| Linux: X11 development packages | `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev` and an OpenGL development package such as `libgl1-mesa-dev` |
| FFmpeg headers (optional) | Only for video clips. Pass `-DNYREXVJ_FFMPEG_ROOT=<folder with include/>`, or `-DNYREXVJ_VIDEO=OFF` to build without |

The Linux release is built with Wayland support switched off (`-DGLFW_BUILD_WAYLAND=OFF`), so it runs through X11 or XWayland. This keeps window placement for the output windows predictable.

Bundled in the repository: glad (OpenGL loader), stb_image, stb_image_write, nlohmann/json and the shader files of GL Transitions (`third_party/gl-transitions`, packed into the program).

Fetched by CMake for 3D model compression (v0.32.0), both compiled into the program and not loaded at run time:

| Library | Option | Default | Size of the program | Used for |
| --- | --- | --- | --- | --- |
| meshoptimizer 1.3 (decoder sources only, MIT) | `NYREXVJ_MESHOPT` | on | about +160 KiB (the same change also adds skinning and morph targets) | glTF files with `EXT_meshopt_compression` |
| Draco 1.5.7 (decoder, Apache 2.0) | `NYREXVJ_DRACO` | **off** | about +356 KiB more and a long compile | glTF files with `KHR_draco_mesh_compression` |

Without the options a file that needs the missing decoder is refused with a message that names the option, other files are not affected, and no download happens for a library that is switched off. Neither library adds a shared library to the program, `scripts/check_linux_deps.sh` is unchanged. The sizes are for a stripped Linux Release build.

Optional and not part of any release (v0.80.0):

| Library | Option | Default | Used for |
| --- | --- | --- | --- |
| Ableton Link SDK (4.1.1 and 5.0 beta 3 tried; GPL v2 or later, or a licence from Ableton) | `NYREXVJ_ABLETON_LINK` with `NYREXVJ_ABLETON_LINK_DIR=<your clone>` | **off** | Ableton Link as a beat source (Settings, Sync). The SDK is not in the repository and not downloaded: clone `https://github.com/Ableton/link` with `--recurse-submodules` yourself. **A program built with it is GPL.** [ADR 0074](adr/0074-optional-ableton-link-beat-source.md) |
| Ableton Link SDK in the separate Link bridge program (4.1.1 as a submodule of its repository; GPL v2 or later, or a licence from Ableton) | the repository https://github.com/MarlonXDev/nyrexvj-link-bridge | **not part of the NyrexVJ build** | The bridge program that NyrexVJ downloads on request after the user has accepted the GPL, checks against a built-in SHA-256 and starts as a separate process; the adapter plugin `plugins/link-bridge-adapter` (MIT, built into the program) talks to it over `127.0.0.1`, so that the NyrexVJ program contains no Link code. [ADR 0104](adr/0104-ableton-link-through-a-separate-bridge-program.md), [ADR 0152](adr/0152-the-link-bridge-in-its-own-repository-downloaded-on-request.md), [LINK_BRIDGE.md](LINK_BRIDGE.md) |

Without the option no Link code is compiled, the Sync page says that the build has none, and nothing about Link is opened or sent. The SDK is header only and brings the standalone asio library (a submodule of the SDK) and its own threads for the discovery of peers (UDP multicast to 224.76.78.75, port 20808, and UDP between the peers). Build example: `cmake -S . -B build -G Ninja -DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=/path/to/link`.

The Link bridge adds no library to the NyrexVJ build and is not in the release files. NyrexVJ downloads its release zip (about 220 KB) only when the user asks and has accepted the GPL, from the releases of https://github.com/MarlonXDev/nyrexvj-link-bridge, and refuses any other address and any file whose size or SHA-256 differs from the values built into NyrexVJ. The bridge's own CMake project needs its `external/link` submodule (the SDK with the standalone asio library, Boost Software License 1.0), CMake 3.16 and a C++17 compiler; `-DLINK_BRIDGE_NO_SDK=ON` builds only the bridge server and its test.

The Mixxx bridge (v0.81.0) adds no library: the two files for Mixxx are a mapping file and a script that Mixxx runs itself, and NyrexVJ reads a MIDI port with the MIDI input it already has. The CTest `nvj_mixxx_bridge_script` runs the script with Node.js (any current version) when `node` is found at configure time; without Node.js that one test is not registered and nothing else changes.

The node effect editor (v0.25.0) adds no dependency: the editor is drawn with the Dear ImGui draw list, the document uses the bundled nlohmann/json, and the graph is compiled to GLSL by the program itself. Node effect files are data and need no library to read.

The plugin system (v0.26.0) adds no dependency either: a plugin library is opened with the system's own `LoadLibrary` or `dlopen`, the interface is a C header in the repository (`plugins/include/nyrexvj_plugin.h`, MIT like the rest) and the example plugin needs only a C compiler and the math library. NyrexVJ ships no plugin and no plugin is loaded unless the person enables it; a plugin brings its own licence, see [PLUGINS.md](PLUGINS.md).

The AI model for person detection (v0.92.0) adds no library either. NyrexVJ reads and runs the model with its own small ONNX executor (`src/core/onnx_lite.cpp`, `onnx_lite_kernels.cpp`; protobuf reading by hand, convolutions as matrix multiplications, AVX2 and FMA used only when the processor reports them at run time, plain C++ otherwise), and it adds no DLL or shared library. The model file is data, not a library: `u2netp.onnx` (4,574,861 bytes, Apache-2.0, SHA-256 in `src/core/person_model.cpp`) is **not** in the repository or the release files. It is downloaded once from `github.com` into the user data folder (`models/person/`), only after the person ticked a check box and pressed a button, with the same function as the update download and the FFmpeg setup (`platform::httpDownload`: WinHTTP on Windows, `libcurl.so.4` on Linux, which is optional like everywhere else). Without libcurl on Linux the download button reports the error and the file can be put there by hand. See [PERSON.md](PERSON.md) and [ADR 0086](adr/0086-optional-local-ai-model-for-person-segmentation.md).

The network output (v0.93.0) adds no library either. It uses the FFmpeg libraries that recording and the stream inputs already load at run time (the `srt` and `rtsp` protocols or muxers and the encoders of the recording must be in the build that is found; `libopenh264` in the LGPL test build). It adds one declared function to the run-time interface (`avio_open2`). NyrexVJ does not link or ship the Blackmagic DeckLink SDK and has no SDI output: no FFmpeg with DeckLink support, SDK or card was available. Whether the licence of the SDK allows shipping it or its header with NyrexVJ is an open question for the maintainer; the licence agreement was not read or evaluated here, so this page makes no claim about it. The program only asks the FFmpeg it loaded whether it has the `decklink` muxer (`src/media/sdi_probe.cpp`) and shows the answer. The NDI runtime is the one of the NDI output and input, loaded at run time and not shipped.

## Rules for new dependencies

1. Prefer loading a library at run time with a small self-declared interface over linking it, so the program starts without it.
2. A library that is linked or shipped needs a compatible open source license and an entry in THIRD_PARTY_LICENSES.md.
3. Update this page and `scripts/check_linux_deps.sh` in the same change.
