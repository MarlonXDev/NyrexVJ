# Known issues and open risks

Problems that are known today, how to see each one, and how it is known. This page lists what was found by reading the code, by a test, or by an earlier run. It does not list wishes (see [ROADMAP.md](ROADMAP.md)) and it does not list hardware that was never tried; that is in [COMPATIBILITY.md](COMPATIBILITY.md) and [TESTING.md](TESTING.md).

Checked at version: 0.50.0

KI-9 to KI-11 were added at 0.51.0, and KI-1 to KI-8 were not walked through again at that version; the release did not change the areas they name. KI-15 and KI-16 were added and KI-8 was changed at 0.53.0; KI-17 and KI-18 were added at 0.54.0; KI-19 to KI-23 were added at 0.55.0; KI-24 to KI-27 were added at 0.56.0; KI-28 was added at 0.57.0; KI-29 was added at 0.58.0; KI-27 was changed and KI-30 was added at 0.92.0; KI-31 was added at 0.93.0; KI-15 was changed and KI-32 was added at 0.94.0; KI-37 was added at 0.99.0 and changed at 0.100.0; KI-38 was added at 0.101.0; KI-39 was added at 0.102.0 and changed at 0.102.1; KI-4 and KI-41 were changed and KI-43 to KI-45 were added at 0.105.0; KI-37 was changed and KI-46 and KI-48 were added at 0.106.0; the other entries were not walked through again.

How to read an entry: **Known by** says whether it was seen running, found in a test, or read from the source. A problem that was only read from the source says so, because nobody has watched it happen.

Before a release, walk through the list ([RELEASE.md](RELEASE.md), step 12): try the steps of every entry in an area the release touched, correct the entry, and set the version line above.

## Open

### KI-1 A video cut short stays silent without a message

- **Area:** video clips
- **Known by:** a test that ran (`nvj_media_tests`, `testMediaOutage`, see [TESTING.md](TESTING.md))
- **What happens:** a video file cut to a tenth of its size opens, shows no pictures and gives no error message within a second. Half of the file plays. An empty file is refused with a message.
- **Steps:** `head -c 1819 tests/data/test_h264.mp4 > cut.mp4`, put `cut.mp4` into the media folder, drop it into a cell and trigger it. (The size is a tenth of the 18,194 bytes of the test file. The test cuts its own files; this exact command was not run.)
- **Impact:** a show with a damaged file shows an empty layer and the person is not told why.
- **Workaround:** none in the program. Check files before the show; `NyrexVJ --video-selftest FOLDER` decodes the clips of a folder.

### KI-2 No reaction to a monitor being unplugged

- **Area:** outputs and projectors
- **Known by:** read from the source. `src/render/output_window.cpp` asks GLFW for the monitor list when it needs it and registers no monitor callback. Nobody has unplugged a monitor during a run.
- **What happens:** unknown. The list is read again only when the program needs it, so an output window on a monitor that went away is not handled at the moment of unplugging.
- **Steps:** open an output window on a second display, unplug the display and watch the output window, the status bar and the log. This is the manual test `M-DISP-1`.
- **Impact:** a projector that loses power or a cable that falls out may leave a window on a monitor that no longer exists.
- **Workaround:** none known.

### KI-3 A reset of the graphics driver is not handled

- **Area:** rendering
- **Known by:** read from the source. A search of `src` for a robust context, `glGetGraphicsResetStatus` and a lost-context error finds nothing. Out of memory is checked only when shader buffers and 3D meshes are created (`src/render/engine.cpp`, `src/render/scene_player.cpp`). Nobody has made a driver reset happen during a run.
- **What happens:** unknown: the program may crash, freeze or go on with a black picture. [SHADERS.md](SHADERS.md) already says that a very heavy shader can make the driver reset and on Windows can close the program.
- **Steps:** on Windows start a show with an output window and press Win+Ctrl+Shift+B once, which makes Windows restart the graphics driver; watch the picture and the log for a minute. This is the manual test `M-RQ-3`.
- **Impact:** a driver timeout during a show is the usual way a Windows show ends without warning.
- **Workaround:** keep shaders light, keep the driver up to date, keep a hot standby PC ([SYNC.md](SYNC.md)).

### KI-4 The program has never been run on Windows by a test

- **Area:** everything that is Windows only
- **Known by:** the workflow. The `windows` job builds the program, runs `ctest` and the Python checks. It has an informational step (`continue-on-error`) that starts `NyrexVJ.exe` through `scripts/smoke_run.py`, but no run of that step has been looked at, so nobody has seen `NyrexVJ.exe` start in a test. A hosted Windows runner has no graphics card and may give no OpenGL 3.3 core context at all; then the step ends with the status `no-context` and says nothing about the program.
- **What happens:** the Windows code of the system information in the run reports (`src/platform/platform_win.cpp`: processor name from the registry, memory, system version through `RtlGetVersion`) compiles but has never run. The same holds for Spout, the Windows updater, hot plugging and the driver counters of `scripts/measure_live.py`.
- **Steps:** on a Windows PC run `NyrexVJ.exe --fresh --no-update-check --no-welcome --soak 10 --bench-out soak.json` and open `soak.json`: `conditions.system` should name the system, the processor, the cores and the memory, `conditions.graphics` the card and the driver. Or run `python scripts/smoke_run.py --binary NyrexVJ.exe --work smoke --out smoke-report.json --crash-control`, which does this and more (manual test `M-LIVE-1`; the release program has no console, the script reads `nyrexvj.log`).
- **To close it:** a build log of the Windows job whose smoke step shows the status `passed` with an OpenGL context, or a recorded `M-LIVE-1` on a real PC, linked here. Until then this entry stays open.
- **Impact:** a hardware gate report from Windows could carry empty or wrong system information. The gate refuses an empty operating system, but nothing in the build would notice a wrong processor name or memory size.
- **Workaround:** fill the system information by hand in the measurement template ([templates/measurement-report.json](templates/measurement-report.json)).

### KI-5 `--soak-media` copies files into the data folder

- **Area:** test tooling
- **Known by:** read from the source and run. `importAsset` copies each file into the media or model folder of the data folder.
- **What happens:** the media of the folder you give stay in that data folder after the run. To protect a real show, the option refuses to run unless `NYREXVJ_DATA_DIR` is set to a scratch folder.
- **Steps:** run `NyrexVJ --fresh --soak 5 --soak-media FOLDER` without `NYREXVJ_DATA_DIR`: exit code 1 and a message. With the variable set it runs and the files are in `$NYREXVJ_DATA_DIR/media` and `models`.
- **Impact:** none when the variable is set. Shader files in the folder are imported too and are not used by the run.
- **Workaround:** always use a scratch data folder for soak runs.

### KI-6 Presets and settings have no checked version

- **Area:** file formats
- **Known by:** a test that ran (`nvj_compat_tests`) and [INTERFACES.md](INTERFACES.md)
- **What happens:** a preset or a settings file written by a newer version loads in an older one. What the older version does not know is ignored, without a message, and is gone when the file is saved again. The same holds for cue lists and timelines: their version number is written, not checked. Venue setups and controller profiles from a newer version are refused with a message.
- **Steps:** add a key to a copy of `tests/data/compat/composition_v0.50.0.json` and load it as a preset: it loads, and the key is not in the file when the preset is saved again (the load is tested in `nvj_compat_tests`; the save was read from the code).
- **Impact:** going back to an older release with a data folder that a newer release has written can lose settings and the newer parts of presets.
- **Workaround:** keep a copy of the data folder before updating ([RELEASE.md](RELEASE.md), rollback).

### KI-7 `--library-kind 11` selects Favorites instead of Routing

- **Area:** a test option
- **Known by:** read from the source, not run. `src/app/app.cpp` limits the value to 0 to 10 while the library has twelve kinds (0 to 11); kind 11 is Routing.
- **Steps:** `NyrexVJ --library-kind 11` and look at the library buttons.
- **Impact:** only screenshots and tests that want the Routing list at start. The option is internal.
- **Workaround:** click the button.

### KI-8 HDR video is shown without tone mapping unless you switch it on

- **Area:** video clips, colour
- **Known by:** a test that ran: `--color-selftest` plays `test_hdr_pq.mp4` and `test_hdr_hlg.mp4` with the option off and on ([COLOR.md](COLOR.md))
- **What happens:** since 0.53.0 PQ and HLG files can be tone mapped to SDR (Settings, Performance, Colour, **Tone map HDR videos to SDR**), but the option is off by default, so a default show still shows them flat. It acts only while the graphics card converts the colours; videos that the processor converts and HAP videos stay flat even with the option on.
- **Steps:** play `tests/data/test_hdr_pq.mp4`, then switch the option on.
- **Workaround:** switch the option on and keep **Convert video colours on the graphics card** on, or convert HDR material to SDR before the show.

### KI-9 Screen readers do not work with the interface

- **Area:** accessibility
- **Known by:** the documentation of the interface library says that accessibility features are not supported; nothing was run with a screen reader
- **What happens:** the library draws every control itself and offers no accessibility tree, so a screen reader sees one window and no controls.
- **Steps:** start a screen reader and open NyrexVJ.
- **Impact:** people who rely on a screen reader cannot use the program. Keyboard navigation, high contrast and scaling help people who see the screen; they do not replace this.
- **Workaround:** none. A different toolkit would be a rewrite and is not proposed.

### KI-10 About 80 sizes stay fixed in pixels

- **Area:** interface scaling
- **Known by:** counted in the source (82 places that write `ImVec2(width, height)` with numbers outside the two helpers and the theme, `grep`, 0.51.0); the self test checks that the seven main panels, the Settings window and the manual window fit at 100, 125, 150 and 200 percent on windows from 1024x600 to 2560x1440, and it has not looked at every other window
- **What happens:** most spacing follows the Interface size through the style, and windows that open at a fixed size are scaled and kept inside the main window. Some small paddings and button widths are written as pixels and stay the same. At 150 or 200 percent such a button can look small next to the text.
- **Steps:** set Interface size to 2.00 and open the windows one after another.
- **Impact:** looks, not function; a very small or very large window may not look balanced.
- **Workaround:** none needed for use.

### KI-11 The keys inside the editors cannot be changed

- **Area:** shortcuts
- **Known by:** read from the source: the Clip Creator, node editor, timeline and shader editor read `Ctrl+Z`, `Ctrl+Y`, `Delete`, `Space` and similar keys directly
- **What happens:** Settings, Shortcuts changes the thirteen global actions only. The keys of the editors and the number keys 1 to 8 stay as they are.
- **Steps:** try to give the node editor another undo key.
- **Impact:** a person who needs different keys in an editor cannot have them.
- **Workaround:** none.

### KI-12 Two Fullscreen buttons on the output page share one ID

- **Area:** interface, outputs
- **Known by:** seen running. Dear ImGui reports an ID conflict for the two buttons with the text Fullscreen or Windowed: the one next to Open all (`drawOutputControls`) and the one of the selected output. The code is the same in the 0.51.0 release; it was found while the 3D mapping block was checked on screen and was not changed by it.
- **What happens:** both buttons have the same ID because neither is inside its own ID scope, so the library shows its ID conflict warning when the mouse is over either button, and a click may reach the other button.
- **Steps:** open Settings, Output, hold the mouse over one of the two Fullscreen buttons and read the ID conflict warning of the library; click the lower one with an output window open and see which window changes.
- **Impact:** a click on one of the two buttons may act on the other. Nobody has seen it do so; it was read from the library's warning.
- **Workaround:** use the window of the output itself (`F11` in an output window, or the shortcut list) instead of the two buttons.

### KI-13 3D mapping has only been tested against a computer model

- **Area:** 3D mapping
- **Known by:** tests that ran (`nvj_spatial_tests`, `--output-selftest`, [ADR 0045](adr/0045-spatial-mapping.md)). The pixels of the real output window agree with a CPU model of the same camera, and the calibration finds a pose that was used to make the points. No real projector, room or measuring tape was involved.
- **What happens:** unknown on real hardware. The lens model is an ideal pinhole with a lens shift; it has no lens distortion, no focus and no keystone from the projector's own correction. Points measured by hand carry errors that the test points do not, and the calibration reports the error it finds, but it cannot tell a wrong measurement from a wrong lens.
- **Steps:** this is the manual test `M-SPATIAL-1` and `M-SPATIAL-2` in [TESTING.md](TESTING.md): measure four to six points in a real room, calibrate and look at the picture on the wall.
- **Impact:** a person may need more points, a better measurement or a projector without its own keystone correction before the picture lands within a few pixels.
- **Workaround:** use the error per point to find the point that is wrong, and switch off the projector's own keystone correction.

### KI-14 Without a depth buffer surfaces do not hide each other

- **Area:** 3D mapping, outputs
- **Known by:** read from the source and covered by a test with a forced setting. The output window asks for its depth bits when it is opened; a window without them draws the surfaces in list order and the interface says so. No real driver was seen to give a window without a depth buffer.
- **What happens:** a pillar in front of a wall does not hide the wall unless the pillar comes later in the list.
- **Steps:** open an output with a wall and a pillar behind it in the list and check the orange line in the 3D mapping block.
- **Impact:** a wrong picture where surfaces overlap in the view of the projector, on a driver that gives no depth buffer.
- **Workaround:** put the nearer surface later in the list.

### KI-15 There is no 10 bit or HDR output

- **Area:** colour, outputs, recording
- **Known by:** read from the source and measured with software OpenGL ([COLOR.md](COLOR.md)). The master picture and the layers are 8 bit integer; the output window is made without a colour depth hint and was measured as 8/8/8/8 on a virtual screen (since 0.94.0 every output window reports its own format, the Output page shows it and the extensions that the driver lists, and a hidden test window that asked for 10 bits per channel also got 8/8/8/8); NDI is sent as 8 bit RGBX; the recorder reads an 8 bit picture. A real graphics card, a 10 bit screen and an HDR chain were not used.
- **What happens:** a 10 bit video is reduced to 8 bit when it is converted, HDR is tone mapped to SDR (if switched on) and never sent as PQ or HLG, no HDR metadata is written anywhere, and a 10 bit pixel format of the recorder (ProRes) holds an 8 bit picture. Gradients can show banding on a screen that could show more.
- **Steps:** run `NyrexVJ --color-selftest` and read the first three checks (frame buffer, master and float target depth) and `displayPath` and `tenBitRequest` in the report; the settings page shows the master depth the graphics card reports and the Output page the format of each output window. A reported depth of 10 or more is the format of the window's frame buffer, not proof of what a screen shows.
- **Impact:** an event that needs a true 10 bit or HDR chain cannot be done with this program.
- **Workaround:** none. Dither or add a little grain to gradients that band.

### KI-16 Tone mapping and display conversion were compared with a computer model only

- **Area:** colour
- **Known by:** tests that ran (`nvj_color_tests`, `--color-selftest`, `--output-selftest`). The shaders match the model, the model matches the published curves and matrices, but nothing was compared with a reference player, a measuring device or a real wide gamut screen.
- **What happens:** unknown: the HDR picture is a sensible conversion, not a calibrated one; the display setting assumes that the screen really is in the gamut and curve you choose.
- **Steps:** manual tests `M-COLOR-1` to `M-COLOR-4` in [TESTING.md](TESTING.md).
- **Impact:** an HDR file may look too dark or too bright against another player; a wrong display setting makes colours dull or too strong.
- **Workaround:** set **Reference white (nits)** and **Video peak (nits)** by eye, and leave the display of an output at Rec. 709 and sRGB unless a screen is known to be set differently.

### KI-17 Optical flow was tested on generated clips and software OpenGL only

- **Area:** video, optical flow
- **Known by:** tests that ran (`nvj_flow_tests`, `--flow-selftest`; [FLOW.md](FLOW.md)). The four test clips are made from a moving synthetic picture; nothing was run on a real graphics card, on Windows, with real footage or next to VRChat.
- **What happens:** unknown for real material: faces, water, smoke, fine particles, repeating patterns and strobing light may show halos, wobble or smearing; the analysis cost at 1080p and 4K on real hardware and the effect of another program using the processor are not measured.
- **Steps:** manual tests `M-FLOW-1` to `M-FLOW-4` in [TESTING.md](TESTING.md).
- **Impact:** with **Optical flow mode** on, a video may look worse than the plain picture, or the analysis may fall back to the plain picture more often than in the tests.
- **Workaround:** leave **Optical flow mode** on Off (the default), or use Motion blur or the vector view only to check a clip; lower the quality tier or the memory limit if the video monitor shows late or dropped frames.

### KI-18 A fast fade to black can be read as a scene cut, and borders can show a halo

- **Area:** video, optical flow
- **Known by:** a test that ran (`nvj_flow_tests`: layers moving apart, hard cuts) and read from the source. A scene cut is declared when most textured blocks have no good match. In `nvj_flow_tests` a fade to black over 4 frames (a quarter of the brightness per frame) was flagged in all 4 pairs at all three tiers, a fade over 15 frames and a dissolve between two textured shots over 8 frames were not flagged. Where the flow is not trustworthy the picture falls back to the nearer real picture, which leaves a soft halo at the border of a moving object over another background (28.3 dB against 26.5 dB for a plain blend in the layers test).
- **What happens:** during such a fast fade the current picture is held (the same as without the feature), and the border of a moving object can look soft.
- **Steps:** play a clip with a quick fade to black in the Interpolate mode and look at the video list on the Performance page: the picture counts show held pictures during the fade, and the tooltip of the Pictures column shows the hard cuts found.
- **Impact:** no wrong picture, only less smoothness at those places.
- **Workaround:** none needed; switch the mode off for a clip that is made of quick fades.

### KI-19 Network streams were tested with generated senders on one machine only

- **Area:** live inputs, network streams
- **Known by:** tests that ran (`nvj_stream_tests`, `scripts/test_stream_input.py`, `--stream-selftest`; [STREAMS.md](STREAMS.md)). Every sender was `ffmpeg` or a small RTSP server written for the test, on the loopback address of the same computer, with software OpenGL; nothing ran with a real RTSP camera, a real network, Windows, H.264 or H.265 over RTSP, multicast, SRT encryption or next to VRChat.
- **What happens:** unknown for real conditions: lost and reordered packets, Wi-Fi, a camera that sends B-frames or odd time stamps, a server that asks for a login in a way the test server did not, many streams at once, and the processor and graphics memory of four 1080p or 4K streams.
- **Steps:** manual tests `M-STREAM-1` to `M-STREAM-5` in [TESTING.md](TESTING.md).
- **Impact:** with **Allow network stream inputs** on, a stream may start slower, stutter, jump to the next key frame more often than in the tests, or not open at all; the details of the clip show the reason from FFmpeg.
- **Workaround:** leave the setting off (the default) when the show must not depend on it; use the **Smooth** profile on a bad network; send from a source that you tested before the show.

### KI-20 A stream address is saved with its password in settings.json

- **Area:** live inputs, network streams, settings
- **Known by:** read from the code (`src/core/settings.cpp`, key `streamInputs`) and a test that ran (`nvj_stream_tests`: the saved address is the typed one). The interface and the log show the address with the password and secret option values hidden (`maskUrl`); the file does not.
- **What happens:** anyone who can read `settings.json` can read the password of an RTSP camera or an SRT `passphrase` that was typed into the address.
- **Steps:** type an address with a password, open `settings.json` in the user data folder.
- **Impact:** a password in a file of the user's own profile, the same place as the other settings.
- **Workaround:** use a camera account that only has the right to view, do not reuse a password, and do not share the settings file or a screenshot of the folder.

### KI-21 A listener opens a port on all network addresses

- **Area:** live inputs, network streams, security
- **Known by:** read from the code (`makeOpenPlan` in `src/core/stream_url.cpp`) and the scenarios that ran: a `udp://` address and an `srt://` address with `mode=listener` open a port on `0.0.0.0` unless the address names one. The page shows the port in orange.
- **What happens:** anyone who can reach this computer on that port can send a picture, and the program decodes it. The decoding is limited (codecs, size, number of streams, time, see [STREAMS.md](STREAMS.md)) but is done by FFmpeg's demuxers and decoders, which were not fuzzed in this project.
- **Steps:** enter `udp://@:5000` in a Stream Input clip and look at the page.
- **Impact:** an unwanted sender on the same network can show a picture in the show, or send damaged data to the decoders.
- **Workaround:** use the listener only on a network you trust, allow the port in the firewall for that network only, name the address of the network card in the address (`udp://@192.168.1.5:5000`), or let the program connect to the sender instead (`srt://host:9000` without `mode=listener`, RTSP).

### KI-22 The real NDI runtime was never loaded, and NDI 6 is not proven

- **Area:** live inputs, NDI
- **Known by:** tests that ran (`nvj_ndi_receive_tests`, `nvj_ndi_v3_tests`, `--output-selftest`, all against the stand-in library `tests/fake_ndi.cpp`) and read from the code ([STREAMS.md](STREAMS.md)). The program looks for `libndi.so.6` before `libndi.so.5` and reads the version from the runtime that it finds; nothing was run with a vendor library.
- **What happens:** unknown: whether the six functions the program calls behave like the stand-in on a real runtime, whether `NDIlib_version` returns text on every version, whether a real source with alpha, a changing size or a high frame rate is received correctly, and what NDI 6 adds that the program does not use.
- **Steps:** manual tests `M-STREAM-4` and `M-STREAM-5` in [TESTING.md](TESTING.md); the line "NDI runtime:" in the NDI output settings shows what the runtime reports.
- **Impact:** an NDI problem on a real machine would be a first finding, not a regression.
- **Workaround:** check NDI with the free NDI Tools before the show; use Spout on Windows for a program on the same computer.

### KI-23 The picture conversion wrote up to 28 bytes past the end of its buffer (found and fixed at 0.55.0)

- **Area:** live inputs (network streams and cameras), continuous build
- **Known by:** the Linux job of the continuous build, two builds in a row: the scenario `survive-corruption` of `scripts/test_stream_input.py` (damaged MPEG-TS data over UDP) ended with `malloc(): corrupted top size` (the C library found damaged memory) in the thread that receives and decodes the stream, and the program then hung, because the crash handler wrote its report with `fopen` and `fprintf`, which wait for the memory manager that the aborting thread still held. After that, `valgrind` on a clean 854x480 MPEG-2 stream reported `Invalid write of size 8` in `sws_scale`, called from the conversion in `src/media/live_convert.cpp`, at the end of the buffer of the picture. A test (`nvj_picture_convert_tests`) that puts a marker behind the buffer found 307 of 1960 pictures with 4:2:0 or 4:2:2 sources that were written up to 28 bytes past their end, all with a width that is no multiple of 16 (for example 854, 1366 or 18).
- **What happened:** FFmpeg's converter from planar YUV to UYVY writes in blocks and may write a few bytes behind the last row. The buffer had exactly the size of the picture, so the bytes landed in the next block of memory. The same code was used for cameras before this version (it moved to `live_convert.cpp` at 0.55.0), so a camera with such a width and a planar YUV format was affected in the same way; no such report exists, and it was not tested with a real camera. That the damaged streams of the continuous build reached such widths (a damaged header can change the picture size) is probable, because the damage was in the memory of the converting thread, but it was not seen there directly.
- **What was changed:** the buffer is now 128 bytes larger while the converter works (the most written past the end was 28 bytes) and is cut back to the size of the picture afterwards. `nvj_picture_convert_tests` fails if more than half of the padding is used, and the Linux build also runs it under `valgrind`. The crash handler writes its report with plain system calls and no memory allocation (Linux and macOS), so a program with damaged memory now ends at once and leaves its report (`nvj_plugin_tests`, `testCrashInsideTheMemoryManager`, which hung before the change). A stream input that does not end within 3 seconds is left behind ([STREAMS.md](STREAMS.md)). The scenario driver runs a crashed scenario again under `gdb`.
- **Evidence after the fix:** in the continuous build of the commit with the padding all four jobs passed: the nine stream scenarios (`survive-corruption` among them), `nvj_picture_convert_tests` (28 bytes was the most written past the end of a picture, the padding is 128) and the run of that test under `valgrind` on Linux, and the same test on Windows. That is one build.
- **Not shown:** that nothing else damages memory. Valgrind found nothing else in nine runs with damaged data and in the runs with a clean 854x480 stream, on the development computer.
- **Steps:** `NYREXVJ_REQUIRE_VIDEO=1 valgrind -q --error-exitcode=9 build/nvj_picture_convert_tests` with the FFmpeg libraries on `LD_LIBRARY_PATH`.
- **Impact:** before this version, a stream or a camera with such a width could damage memory, which is a security risk for streams from outside. Network streams are off by default.
- **Workaround:** none needed at this version; older versions: use cameras and senders with a width that is a multiple of 16.

### KI-24 A person who is in the picture while the background is learned, or who stands still for minutes, becomes part of the background

- **Area:** person detection
- **Known by:** a test that ran for the first case (`nvj_person_tests`, `testSceneChange`: a person who is in the picture when the picture changes completely and learning starts again is learned as background) and read from the constants for the second (`kForegroundSeconds = 300` in `src/core/person_mask.cpp`; nobody stood still in front of a camera for minutes).
- **What happens:** the method learns "the empty scene" from the first 12 analysed pictures after it starts, after **Learn background now**, after a change of the picture size and after a complete change of the picture. Whoever is in the picture then is part of the background and is not found; when that person leaves, the place where they stood is reported as a person until the background has followed (time constant 20 seconds). A person who stands completely still is faded into the background slowly (time constant 300 seconds).
- **Steps:** stand in front of the camera when you press **Learn background now**, then step out; or run `nvj_person_tests`.
- **Impact:** a ghost where the person stood, or a person who is not found.
- **Workaround:** start the module and press **Learn background now** while the stage is empty, and again after the camera, the light or the stage has changed. During a show let the module run; do not restart it with people in the picture.

### KI-25 The method finds everything that differs from the background, not people, and a camera that sees changing light is a problem

- **Area:** person detection
- **Known by:** read from the method and from tests with computer-made pictures (`nvj_person_tests`: slow light drift by 60 percent, four colour and brightness changes and a strobe that doubles the light every second picture were absorbed with 0.2 to 2.2 percent false foreground). A camera that looks at the projected show or at stage lights that change quickly was **not** tried.
- **What happens:** a carried object, a moved chair, an opened door, a shadow and a changing projection are foreground. A moved object needs about 20 seconds (time constant) to become background. When 85 percent of the picture changes for three analyses in a row, the program decides that the scene changed and learns again, during which nobody is found.
- **Steps:** point a camera at a screen that shows the show and watch the mask on the page; or move a chair in front of the camera.
- **Impact:** false people and a mask that jumps on stages with strong moving light.
- **Workaround:** a fixed camera, locked exposure and white balance if the camera allows it, a view that the projection does not reach, a lower **Sensitivity**, and the source **Person present** as a gate for the other values. A model (not part of this version) is the real answer for recognising people.

### KI-26 The mask follows the camera picture, not the layer, and there is no real transparency

- **Area:** person detection, effects
- **Known by:** read from the code (`personMask` in `src/render/effect_library.cpp` maps the whole picture that the effect sees to the camera picture with an aspect fit; the footer of the effect library keeps the alpha of the picture). The selftest checks a 16:9 and a 4:3 camera picture shown unscaled on a 16:9 output; a scaled, moved or rotated camera layer was not tried.
- **What happens:** when the layer that shows the camera is scaled, moved or rotated, or when other layers are under the effect, the mask stays where the unscaled camera picture would be. On the master the mask covers the whole output. **Person Key** shows the person on a backdrop colour (black or a dark tint); the area outside the person is not transparent.
- **Steps:** put **Person Key** on a layer with a camera clip, set the layer scale to 50 percent and look at the output.
- **Impact:** the mask does not fit a scaled or moved camera clip; the person cannot be laid over other layers except with a blend mode.
- **Workaround:** leave the camera layer unscaled, use **Add** or **Screen** with a black backdrop to put the person over other layers.

### KI-27 Person detection was only run with computer-made pictures

- **Area:** person detection
- **Known by:** what ran: `nvj_person_tests`, `--person-selftest` and the whole suite on Linux with software OpenGL, 2 cores, no graphics card, no camera.
- **What happens:** unknown with a real camera (auto exposure, compression noise, flicker, rolling shutter, a camera that moves), with a real graphics card, on Windows and next to VRChat. Background difference has no model, so it cannot separate a person from a busy background, find hands or hair, or work with a moving camera. The optional AI model (0.92.0) is described in KI-30.
- **Steps:** manual tests `M-PERSON-1` to `M-PERSON-4` in [TESTING.md](TESTING.md).
- **Impact:** a first real run may show problems that the synthetic tests cannot show.
- **Workaround:** try it with your camera and your lights before a show; the module is off by default.

### KI-30 The AI model finds the most prominent object, not people, and it was only run on one Linux machine with computer-made pictures

- **Area:** person detection, AI model
- **Known by:** what ran: `nvj_person_model_tests` (1,395 checks with the real file) and the whole suite on Linux, 2 cores with AVX2, no graphics card, no camera. The own ONNX executor was compared with ONNX Runtime 1.32 on the same pictures.
- **What happens:** the network U²-Net-P is a salient object model. A large prop, a chair or a plant in front of the camera can be marked as well as a person, and a small, distant or half hidden person can be missed. One analysis takes about 150 to 160 ms at 160 pixels width on the test machine (2 cores); a computer that is slower than that gets 2 analyses per second, and one that is much slower switches to Background difference by itself. The mask lags the person by up to about 200 ms plus the analysis time and is not moved between two analyses. Not run: Windows, a graphics card, a real camera, stage light, VRChat on the same computer, a processor without AVX2 as the normal path, and the download through the program on a normal connection. The weights file has no licence text of its own that was found (see [ADR 0086](adr/0086-optional-local-ai-model-for-person-segmentation.md)).
- **Steps:** manual tests `M-PERSON-5` to `M-PERSON-7` in [TESTING.md](TESTING.md).
- **Impact:** the result with a real show may be worse than the numbers in [PERSON.md](PERSON.md); the model uses processor time on the computer that also runs the show.
- **Workaround:** the AI model is off by default and downloads nothing until you ask. Try it with your camera and your lights before a show, watch the analysis time on the page, and switch back to Background difference if the picture or the frame rate suffers.

### KI-28 Hardware frame lock and genlock are only detected, never used, and the detection was only run on a software renderer

- **Area:** outputs, frame lock
- **Known by:** what ran: `nvj_hardware_sync_tests`, `--gpu-diag-selftest`, `--output-selftest` and the whole suite on Linux with software OpenGL, 2 cores, no graphics card. The behaviour of real drivers was read from public documents only (see [GENLOCK.md](GENLOCK.md)).
- **What happens:** the status line in Settings, Output lists the swap group and genlock extension names the driver reports. It cannot see a sync board, a cable, a house signal or a locked state, so "Offered by the driver" can appear on a card without a board. NyrexVJ does not join a swap group, so with a sync board the outputs are still not hardware locked by NyrexVJ; they are locked only as far as the driver's own settings do it. The names are read from the main window's context, and under Wayland or EGL none of the names appear. Unknown: what a GeForce, a professional card, an AMD card or an Intel card lists on Windows and on Linux.
- **Steps:** manual tests `M-GENLOCK-1` to `M-GENLOCK-4` in [TESTING.md](TESTING.md).
- **Impact:** the line can be too optimistic ("offered") or too pessimistic (Wayland, another card for the output windows). It never changes how the output is drawn or swapped.
- **Workaround:** use the sync bars with a camera to see what your hardware does, and set up a sync board in the driver's own tool. The software frame lock stays on as before.

### KI-29 The Unreal plugin has never been compiled, and the round trip was only measured on loopback

- **Area:** Unreal integration
- **Known by:** what ran: `nvj_unreal_core_tests`, `nvj_unreal_link_tests`, `nvj_control_tests` and `scripts/test_unreal_link.py` on Linux with software OpenGL, 2 cores, no graphics card, no Unreal Engine. The Unreal-facing files were read, not built.
- **What happens:** the plugin files that use Unreal types (subsystem, runtime, settings, Blueprint library, the link status struct, Build.cs) can contain compile errors or wrong API use for any engine version. Nothing is known about how the plugin behaves in the editor, in a packaged game, or with several game instances. The round trip number from NyrexVJ's side includes up to one NyrexVJ frame, so on a slow machine it is large and says little about the network.
- **Steps:** manual tests `M-UNREAL-1` to `M-UNREAL-5` in [TESTING.md](TESTING.md).
- **Impact:** a user who copies the plugin into a project may have to fix compile errors first. The documents say so, and no engine version is promised.
- **Workaround:** use Unreal's own OSC plugin and the addresses in [UNREAL.md](UNREAL.md), or run the Python example client to check that NyrexVJ's output and the ping work on your network before you debug Unreal.

### KI-31 The network output was only run against FFmpeg and a test server on one computer, SDI has no output and NDI was never run with the real runtime

- **Area:** network output, NDI, SDI
- **Known by:** what ran: `nvj_stream_output_tests`, `scripts/test_stream_output.py` (SRT caller and listener, an RTSP publisher against a small RTSP record server written for the test, reconnecting, a receiver that stops reading, the delay per profile, NyrexVJ sending to NyrexVJ) and the whole suite on Linux with software OpenGL, 2 cores, no graphics card, loopback only. Read from the source: the Windows branches.
- **What happens:** unknown with a real network (loss, jitter, a firewall, Wi-Fi), a real streaming server such as MediaMTX, OBS or vMix as the receiver, a real graphics card with its hardware encoders, Windows and next to VRChat. SRT notices a receiver that disappeared without closing the connection only after about 5 seconds (the idle time of the SRT library; FFmpeg has no option for it). The delay numbers in [STREAM_OUTPUT.md](STREAM_OUTPUT.md) were measured with software OpenGL at about 10 rendered pictures per second and include the three readback slots; a real card is expected to give lower numbers, which was not measured. Under the encoder's bit rate control openh264 skips pictures, so the pictures encoded and the pictures on the wire differ. There is no SDI output: it needs the Blackmagic SDK, whose licence does not allow shipping it, an FFmpeg with DeckLink support and a DeckLink card, none of which was available. NDI was only checked against a stand-in library (KI-22).
- **Steps:** manual tests `M-STREAMOUT-1` to `M-STREAMOUT-4` in [TESTING.md](TESTING.md).
- **Impact:** a first real run may show problems that loopback cannot show: an RTSP server that wants another transport or authentication scheme, a receiver that needs other SRT options, a slower hardware encoder start, or more delay than measured here.
- **Workaround:** the output is off until you start it. Test your receiver and your network before a show, choose Smooth on a weak link, and keep Spout or NDI for a receiver on the same computer.

### KI-32 Linear light composition changes the look, covers only the layers of a deck, and was measured on a software renderer only

- **Area:** colour, composition
- **Known by:** a processor model of the blend and `--color-selftest` on Linux with software OpenGL, 2 cores, no graphics card: nine scenes match the model to 0 levels, the off state is bit identical, the memory equals the plan ([COLOR.md](COLOR.md), [ADR 0088](adr/0088-optional-linear-light-composition-and-display-path-probe.md)). The limits below are read from the source and shown by the counters.
- **What happens:** with the option on, the layers of a deck are blended in linear light, so fades, overlaps and the modes Add, Screen and Multiply look different from the normal blending (a fade to half opacity is lighter, an Add of bright layers keeps colour). The mixer (crossfader, groups, A and B buses), the transition between decks, a route that needs a picture from the middle of the layer stack, the effects of a layer and the shader blend modes from Subtract upward are not computed in linear light: the first three are made the normal way and counted, the last two work on values between 0 and 1. A show may therefore mix two behaviours. The option costs two more pictures of graphics memory (31.6 MiB at 1920x1080) and, on the software renderer, about 60 ms more per picture with four layers at 1920x1080 (72 ms to 132 ms); the cost on a real graphics card was not measured. Nothing above white leaves the composition: the picture is 8 bit.
- **Steps:** switch on Linear light composition (experimental) in Settings, Performance, Colour, compare a fade and an Add of two bright layers with it off, and watch the counters of linear and normal pictures; `NyrexVJ --color-selftest` writes the scenes and the frame times in `linearScenes` and `linearBenchmark`.
- **Impact:** a look that was built with the option on is different with it off, and a show that mixes with the crossfader or groups does not get linear light while it mixes. A weak graphics card or a full graphics memory may not take the extra targets; the option then switches itself off and says why.
- **Workaround:** leave it off (the default) or decide before building a look; use Clip when the normal look of values above white is wanted; keep the crossfader and groups out of a show that needs linear light.

### KI-33 Trails and Hue Feedback fade by a number per frame, so their trails are four times shorter at 144 than at 60 frames per second

- **Area:** effects, feedback
- **Known by:** `NyrexVJ --shader-selftest` on Linux with software OpenGL, no graphics card: after one second of black from a grey of 204 Trails shows 131 at 30, 85 at 60 and 33 at 144 frames per second, Hue Feedback 149, 85 and 27; Time Echo (103 at 60, 104 at 144) and Accumulate (100 at 60, 101 at 144) stay near 102 ([ADR 0060](adr/0060-gpu-feedback-lab-budget-pool-freeze-reset-and-feedback-effects.md), [ADR 0089](adr/0089-live-stability-matrix-4k-composition-and-schedule-drift.md)).
- **What happens:** both effects multiply the previous picture by a fixed number (up to 0.985 for Trails) on every frame. A show that was built at 60 frames per second shows trails that hang about as long as before at 30 frames per second and vanish in a quarter of the time at 144. The four newer feedback effects fade by time and look the same at every rate.
- **Steps:** put Trails (Feedback at the top) on a layer, cut a bright clip to black and time how long the trail takes to vanish at a frame limit of 60 and of 144 (`M-FBK-2` in [TESTING.md](TESTING.md)).
- **Impact:** a show moved to a screen or a limit with another frame rate changes its look. Nothing breaks. On a real graphics card at 144 frames per second the difference was not looked at, only the numbers above exist.
- **Workaround:** keep the frame limit of the show the same as the one it was built with, or use Time Echo or Accumulate. The effects are not changed until the maintainer decides (open question 1 in ADR 0089: a time constant for these two, or an exact variant next to them).

### KI-34 Undo covers the composition only, is forgotten when the program closes, and moving an effect keeps the feedback of its slot

- **Area:** editing, undo and redo
- **Known by:** [ADR 0090](adr/0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md), `nvj_edit_history_tests` (what is recorded and what is not) and the code of `src/core/edit_history.cpp`.
- **What happens:** Edit, Undo and Redo take back changes of the master, the layers with their cells, settings and effects, the groups, the LFOs, the deck settings, the deck names and the decks in use. A change of a MIDI, OSC or DMX mapping, a preset, an entry of the library and a setting is not a step. The history is not saved, so closing the program or the project empties it. A part that was changed later is kept and counted, so one Ctrl+Z can do less than the person expects. A layer is one part: when two people change two fields of the same layer, the later change keeps the whole layer from being put back. A new order of the effects moves the slots but not their feedback pictures, so a feedback effect shows the picture of the slot it moved to until it has faded.
- **Steps:** change a layer, move another computer's value in a shared session, press Ctrl+Z (the message says how many parts were kept); move a Trails effect from slot 1 to slot 3 while the picture is moving.
- **Impact:** a person can expect an undo to restore a mapping or a library entry and find that it does not. Nothing is deleted: the history never touches a media file or an entry of the library.
- **Workaround:** save the project before a large change and keep copies of mapping profiles (Settings, Control) and presets as files. After moving a feedback effect, use Reset feedback.

### KI-35 The WebSocket stream is not encrypted, a web page of another address cannot use it, and it was only run against its own test client

- **Area:** web interface, REST API and WebSocket stream
- **Known by:** [ADR 0091](adr/0091-websocket-stream-on-the-existing-web-interface.md), [API.md](API.md), `nvj_ws_tests` and the code of `src/control/api_ws.cpp`.
- **What happens:** the stream (`ws://`) carries the token and the state in plain text, like the rest of the interface; there is no `wss://`. Behind a reverse proxy with TLS only clients that send no `Origin` header work, because the program accepts only the Origin of its own address, so a web app served from another address (including the proxy) is refused with 403. The stream was run against the client written for the tests and the self test, which follow the standard; no browser, no library of another language and no second computer was used. A client that keeps sending more than 50 messages a second is closed with 1008, and a client that does not read is closed with 1013 after 10 seconds. The updates are the state at the time of a snapshot (every 50 ms while a stream is open), so a change that is over within 50 ms, such as a short trigger, is not seen in the stream. The page of the web interface does not use the stream.
- **Steps:** connect with `ws://<IP address>:<port>/api/v1/ws` from a second computer; connect from a page of another site in a browser; trigger a clip for 20 ms and follow `layers`.
- **Impact:** on a network that is not trusted the token can be read; an app that needs `wss://` or runs in a browser from another address cannot connect; a client may find that a very short change is missing.
- **Workaround:** use the stream only on the same computer or in a network you trust, put a reverse proxy with TLS in front of it for clients that send no `Origin`, and read triggers from the result of the command that sent them.

### KI-36 The blend of an effect was only checked with a software renderer, the opacity of a transform effect does nothing, and two computers need the same version

- **Area:** effects, controls and network sync
- **Known by:** [ADR 0092](adr/0092-effect-opacity-and-blend-in-the-shader.md), [EFFECT_CATALOG.md](EFFECT_CATALOG.md), `NyrexVJ --shader-selftest` and `nvj_effect_catalog_tests`.
- **What happens:** the opacity and blend of an effect were checked on pixels with Mesa llvmpipe only (ten blend modes on a standard effect and on an ISF filter, opacity at 100, 50, 25 and 0 %, the master, and a blend that does not reach the next effect). The four modes Overlay, Soft Light, Hard Light and Color Dodge were rendered for the reference picture but not checked on a pixel against a formula. No graphics card was used, so rounding and the speed of the extra branch on a real card are not known. A slot that holds a transform effect keeps an `fx/N/opacity` value that can be set by MIDI, OSC or the API and is ignored. Effects made by node graphs got the blend through the same footer but were not each tested. A project saved with opacity or blend and opened in an older version shows the effect at full strength. The control list has one more id per slot, so the schema of the network sync differs between this and an older version, and the sync falls back to the clock only.
- **Steps:** put an effect in a slot, set Blend to Multiply and Opacity to 50 % on a graphics card and compare with the picture of the reference sheet; map `fx/1/opacity` of a slot with a transform effect; start two computers with different versions in a network sync and look at what the second one follows.
- **Impact:** a blend can look slightly different on a card than on the reference sheet; a mapped opacity on a transform slot looks dead; two computers with different versions follow only the clock of each other, not the controls and clips, until both have the same version.
- **Workaround:** compare the look on the real card before a show, map opacity only to slots with a colour effect, and update both computers together.

### KI-37 ResoPort lists what it does not understand, but it was read from two real Resolume files only and never run on a real show composition

- **Area:** ResoPort (Resolume import)
- **Known by:** [ADR 0093](adr/0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0094](adr/0094-resoport-layer-groups-and-the-first-real-files.md), [ADR 0099](adr/0099-resoport-transactional-import-and-complete-migration-model.md), [ADR 0107](adr/0107-resoport-transform-and-transport-mapping-and-a-complete-undo.md), [ADR 0109](adr/0109-resoport-effect-lists-are-read-and-reported-and-no-effect-is-taken-over-without-evidence.md), [ADR 0110](adr/0110-resoport-automation-is-read-and-reported-and-nothing-is-converted-without-evidence.md), [RESOPORT.md](RESOPORT.md), [RESOPORT_MAPPING.md](RESOPORT_MAPPING.md), [RESOPORT_EFFECTS.md](RESOPORT_EFFECTS.md), [RESOPORT_AUTOMATION.md](RESOPORT_AUTOMATION.md), `nvj_resoport_tests` (649 checks), `nvj_resoport_rollback_tests` (75 checks), `nvj_resoport_fields_tests` (3,400 checks), `nvj_resoport_effects_tests` (895 checks), `nvj_resoport_automation_tests` (698 checks) and the ResoPort steps of `--interface-uitest`, and by the manual tests `M-RP-1` to `M-RP-6` and `M-RP-8`.
- **What happens:** the importer was written from four sample files of Resolume Arena 7.22 of a third-party project, files made for the tests and, since 0.100.0, two real files (a save of Arena 7.22.4 and a script-made file that names 7.29.0, both MIT licensed). Layer groups are read from them. The transform of the composition, groups, layers and clips and the transport of clips are read as typed values (ADR 0107): Position X and Scale can be taken over as approximations when the dialog option is on (off by default) and only where Position Y, rotation and anchors of the same transform are not set, which is the case in neither real file; Position Y, rotation, anchors and the transport values are listed and not taken over, because their meaning cannot be told from the files. The effect lists are read as typed effects with their owner, their position in the list, their mixer and their parameters (ADR 0109): the two real files hold 6 and 2 effects in the list (inserted transforms, a text effect, a text block and two FFGL plugins) and no built-in Resolume effect, so no effect is taken over, and each is listed with the reason. The code that would write an effect into an effect slot when a table row allows it was tried only with a table made for the test. The automation is read and reported and none of it is taken over (ADR 0110): the 7.22.4 file holds two parameter envelopes (8 and 15 points) on parameters of generator clips and three generator clips (a Wire generator that holds its parameters and no patch, a text and a block text generator), the 7.29.0 file holds 13 FFGL generators and no envelope. The points of an envelope are listed one by one, and an envelope is not converted because its parameter has no control id, the unit of its length is not documented while the tempo controller of the file is empty, and its curve codes (1, 4, 8, 9, 12 and 33) are not documented. The speed, the shortcut presets, the notes and the other settings of the composition are read and listed. Ten areas (advanced output, slices, mapping, masks, warping, dashboard content, MIDI, OSC, DMX and a show timeline) are looked for by name and reported as found or not found; neither real file holds any, and a file that does would list them as found and not converted. Triggers, autopilot and fixtures are not searched by name. Every kind of unread element is listed in the report (an earlier version listed only the 64 most frequent kinds and left 107 of the 171 kinds of the 7.22.4 file unnamed). Whether the element names are the same in other versions of Resolume is not known, and the envelope was read from one real save only. `.pack` files, Wire files and export are not built. Since this change Undo of a Replace import also brings back the name, the tempo and the picture size, and the dialog offers a restore point in memory; both were tried on made-up files and in the real window, not with a real show, and a picture size that the engine refuses was tested as a comparison of two compositions, not with a size that a graphics card really refused. Loading the backup preset gives the composition the name of the preset, so it never brought back the name; the backup is saved after the media are copied, with the composition as it was at the click. The merge of equal media and the refusal of symbolic links were tried on Linux only; Windows junctions and shortcut files were not tried. The backup, the report and the merge were not tried with a real show. Since 0.103.0 the same-name choice, the approval for media outside the folder, the placeholders for missing files, the add and new preset modes and the rollback of copied files are tested on made-up files and on a disk, not with a real show. The conversion that the library starts after an import is not followed or reported, and the XML read cannot be cancelled.
- **Steps:** import a composition saved by a Resolume version other than 7.22, read the lines of the report under what was not read and compare them with what the composition does in Resolume; tick the option for approximate values on a composition with a position and no anchor and compare the picture with Resolume (`M-RP-8`); import twice with the backup on and load the newest `ResoPort backup` preset, and press Undo and **Restore the composition from before the import** after an import.
- **Impact:** a composition with effects, groups or generators comes in as media clips only, and the report is the only place that says what is missing. A composition of an older or newer Resolume version may be read with fewer clips than it has, or be refused.
- **Workaround:** read the report before relying on the import, keep the Resolume file, leave the option for approximate values off unless you check the picture, and use Undo, the restore point or the backup preset to go back.

### KI-38 The StageLinq listener was never run against a real Denon device

- **Area:** StageLinq discovery listener (Settings, Sync, StageLinq)
- **Known by:** [ADR 0095](adr/0095-stagelinq-passive-discovery-listener.md), [STAGELINQ.md](STAGELINQ.md), `nvj_stagelinq_tests` (6,468 checks), the StageLinq steps of `--interface-uitest`, and the manual tests `M-STAGELINQ-1` and `M-STAGELINQ-2`.
- **What happens:** the parser was written from the public description of the announcement of one device (a Denon Prime Go). No real frame has been read. Whether current devices and firmware announce themselves like this, in the same byte order, with the length of a string counted in bytes and with the same strings, is not known. A device may not show up, may show wrong text, or the page may count its frames as malformed or ignored. The listener opens UDP port 51337 shared; whether another program on that port can run next to it was not tried on Windows or Linux. A device on another subnet, or behind a router, is not heard, and NyrexVJ changes no network setting.
- **Steps:** tick Listen for StageLinq devices next to a Denon player or mixer and compare the list with a Wireshark capture of port 51337 (`M-STAGELINQ-2`).
- **Impact:** the list may be empty or wrong. Nothing else is affected: the listener sends nothing, reads no beats, does not feed the beat clock and costs nothing when it is off.
- **Workaround:** leave it off; use MIDI clock or the audio analysis for the tempo of Denon equipment.

### KI-39 A video decoded in software on a computer whose test table shows hardware decoding (fixed at 0.102.1, not confirmed on a graphics card)

- **Area:** hardware video decoding (Settings, Performance, Video playback; the clip panel)
- **Known by:** a screenshot of NyrexVJ 0.90.0-dev (build 227) on Windows: the table of Test hardware decoding showed D3D11VA and DXVA2 working for H.264 and AV1, NVDEC (CUDA) working for H.264, HEVC and AV1, and a real H.264 clip said "Decoding: software (processor)" with the reason "no hardware decoder worked on this computer". A screenshot of 0.102.0 on an NVIDIA GeForce RTX 5060 with an 8 bit 4:2:0 1920 x 1080 H.264 clip listed "the graphics card did not take over the decoding" for D3D11VA and for NVDEC (CUDA). [ADR 0096](adr/0096-decoder-graphics-card-choice-and-failure-reasons.md), `src/media/video_decoder.cpp`, `src/media/video_hardware.cpp`.
- **What happened:** the check at the start of every real video (`probeHardware`, since the hardware decoder was added) compared the picture format that came out of the decoder with a member of the decoder that was set only after the check had passed. The member was still "none", so every picture of a graphics card counted as "not taken over" and every video went to the processor, on every interface and card. The table of Test hardware decoding has its own check that does not use that member, which is why it said "works".
- **What changed at 0.102.0:** the clip panel and the video monitor show the video format and one line for every interface and graphics card that was tried, with the reason it failed. Automatic tries every graphics card, and the graphics card for decoding can be chosen. These lines are what showed the cause.
- **What changed at 0.102.1:** the check takes the picture format of the interface that is tried as an argument and refuses to run without one. `nvj_media_tests` checks that function with a decoded stream: the right format passes, another format and "none" are refused with their own reasons, and a stream with no picture is refused.
- **Not confirmed:** no graphics card and no hardware decoder exists where this was written. The check was exercised with a software decoder, so the change that a real card, the driver and the copy back to memory work together was not seen. Test `M-FF-7` asks for that on a computer with a card.
- **Steps:** play the video, open the clip panel and read "Decoding". If it still says software, send the lines under "Why", the card and the driver version.
- **Impact before 0.102.1:** every video played on the processor. The picture was the same, the processor load was higher, and a 4K video might not keep its frame rate.
- **Workaround before 0.102.1:** convert the video to HAP.

### KI-40 The layer strip and the layer transition were only seen with software OpenGL

- **Area:** layer strip next to the clip grid, transition per layer, the M fader
- **Known by:** [ADR 0098](adr/0098-compact-layer-and-composition-controls.md), [MIXER.md](MIXER.md), `nvj_layer_controls_tests`, the layer transition cases of `--mix-selftest`, the strip steps of `--interface-uitest`, and the manual test `M-LS-1`.
- **What happens:** the strip, its faders and its menus were drawn and used by the interface test on a virtual screen with software OpenGL. The picture of a transition between two clips was read back pixel by pixel on the same renderer. No real display, graphics card, MIDI controller, OSC client or web client has used the new controls. The cost of the extra pass and of the two pictures per layer was not measured on a graphics card, and a deck switch while a layer transition runs was not tested.
- **Steps:** set a transition length of 1 second on every layer, trigger clips on all four layers one after another at the show resolution and read the frame time in the performance window (`M-LS-1`).
- **Impact:** the strip may look different at an unusual scale or on a high-density display, and four layers in a transition may cost more on a weak graphics card than expected. Nothing else is affected: a layer with length 0 allocates nothing and runs no extra pass.
- **Workaround:** leave the transition at 0 (the default), make the strip narrow or smaller in its menu.

### KI-41 The sync plugin interface was never run against a real peer

- **Area:** plugins (API 1.2), Settings, Sync, Plugin sync, the Link bridge (`integrations/link-bridge`, `plugins/link-bridge-adapter`)
- **Known by:** [ADR 0097](adr/0097-plugin-api-1-2-sync-providers-and-typed-parameters.md), [ADR 0103](adr/0103-plugin-sync-timing-transport-answers-and-process-peer-tests.md), [ADR 0104](adr/0104-ableton-link-through-a-separate-bridge-program.md), [PLUGINS.md](PLUGINS.md), [LINK_BRIDGE.md](LINK_BRIDGE.md), `nvj_plugin_tests`, `nvj_plugin_sync_tests`, `nvj_plugin_peer_tests`, `nvj_link_bridge_tests`, `nvj_link_bridge_isolated_tests`, `--plugin-selftest` and the manual tests `M-PLG-1`, `M-LB-1` and `M-LB-2`.
- **What happens:** the example sync plugin is a simulation. The interface was run on Linux against a peer program with its own clock that sends datagrams over loopback (`nvj_plugin_peer_tests`, in the program and in a process of its own, with loss, delay, duplicates, a stopped, killed and replaced peer and a killed plugin process), and against a simulated peer in `nvj_plugin_sync_tests`. That is a process peer over loopback and no real peer: its time stamps come from the clock of the same computer, so the data age is exact. The adapter for Ableton Link and the separate GPL bridge exist and were run on Linux with the Link SDK itself as the only peer (the adapter in the plugin host, the bridge and a second SDK instance in other processes). No plugin was run against Ableton Live, a phone app, Mixxx, a DAW, hardware, another computer or a real network, so how a real peer behaves through this interface (a clock offset that has to be estimated, jitter and reordering on a real network, start and stop, a peer that leaves without a goodbye and returns, a firewall that blocks multicast) was not seen. A source that keeps counting while its beat stands still is not detected as stale. The bridge and the adapter contain Windows code that was never compiled or run, and the process peer tests are built on Linux only. A sync plugin in its own process was run on Linux only. The processor cost of a sync plugin next to a full show and a run of hours were not measured. Whether the separation of the GPL bridge from the MIT program is enough for the GPL has not been judged by anyone qualified, and the bridge sources have no per-file licence headers.
- **Steps:** build the bridge with your own copy of the SDK, copy the adapter into the plugins folder, select it in Settings, Sync, Plugin sync, and compare the tempo and the phase with the peer (`M-LB-1`, `M-LB-2`; `M-PLG-1` for other providers).
- **Impact:** a real sync plugin may need changes to the interface or to how the age of its data is estimated, and the bridge may need changes on Windows or on a real network. The built-in sync sources are not affected. Any program on the same computer can connect to the bridge port and, when the bridge was started with `--allow-tempo` or `--start-stop`, change the tempo and the transport of the Link session; there is no authentication.
- **Workaround:** use the built-in Ableton Link (a build with `NYREXVJ_ABLETON_LINK=ON`, which is GPL), Mixxx or MIDI clock sources. Do not run the built-in Link source and a Link bridge plugin together; both stop sending while both are on.

### KI-43 Zero-copy hardware video is not built, and the new copy counters never ran on a graphics card

- **Area:** hardware video decoding and upload (Settings, Performance, Video playback and Videos; `--bench-video`)
- **Known by:** read from the source, [ADR 0076](adr/0076-gpu-zero-copy-audit-and-transfer-counters.md), [ADR 0102](adr/0102-copy-bookkeeping-upload-percentiles-and-video-memory-delta.md), [MEDIA.md](MEDIA.md) (Zero copy: status), `nvj_zero_copy_tests`, `nvj_media_tests`, the counter checks of `--video-selftest`, and the manual tests `M-FF-2`, `M-FF-8` and `M-FF-9`.
- **What happens:** a picture from a hardware decoder is copied from the graphics card to memory, copied into the upload buffer, uploaded to the graphics card again and converted by a shader: three copies, two with a processor decoder. No hand-over of a decoded surface to OpenGL exists (no `WGL_NV_DX_interop2`, no CUDA, no VA-API with EGL), and nothing in the program calls any route zero copy. The counters that show the copies per picture, the upload percentiles and the video memory change while a video opens are checked with the software decoder, the uploader on software OpenGL and made-up values only. They never ran with a hardware decoder, and the video memory values were never read from a real driver (read for NVIDIA and AMD only; other drivers give no value and show "not measured"; Mesa's software renderer gives meaningless values).
- **Steps:** run `NyrexVJ --bench-video 20:h264_4k --video-mode hardware --bench-out hw.json` on a computer with a graphics card and compare `copyRoute`, `copiesPerPicture`, `downloadMs`, `uploadP99Ms` and `videoMemoryDelta` with the software run (`M-FF-8`, `M-FF-9`).
- **Impact:** a 4K picture of 8 bit `NV12` is about 12.4 MB, so one copy at 60 pictures a second moves about 750 MB a second (arithmetic from the picture size, not a measurement). With a hardware decoder that happens three times, which can cost frame time on a weak card or next to VRChat. How much it costs on a real card is not known.
- **Workaround:** use HAP for heavy videos (compressed upload, two copies of compressed data, no decoder work on the graphics card). Where a hardware decoded video drops pictures, `--video-mode software` is the comparison: it makes two copies instead of three.

### KI-44 A soak run cannot tell a black or frozen picture from a good one

- **Area:** soak runs, the release gates, long shows
- **Known by:** read from the source. `src/app/soak.cpp` renders, waits with `glFinish` and samples times, memory, threads and handles; it reads no pixel of the output. `scripts/release_gate.py` has no gate on the picture. The smoke run (`scripts/smoke_run.py`) reads back one screenshot near the start and fails on a black one. Nobody has made a long run turn black on purpose.
- **What happens:** a run whose output goes black or stands still, for example after a driver reset (KI-3) or because a shader writes nothing, keeps drawing frames at its usual speed, so it ends with no OpenGL error and passes every gate, `hardware-release` included.
- **Steps:** search `src/app/soak.cpp` for a read of the output (`readOutput`): there is none. A black run was not made on purpose; the report of such a run would say `passed`.
- **Impact:** a run on a graphics card can report success while the projector shows black. Black is also legitimate in a soak (a media run starts from an empty composition and clears a layer every 9 seconds), so a plain "black means failure" gate would raise false alarms.
- **Workaround:** look at the output during a manual run or record it (`M-LIVE-2` to `M-LIVE-5`), and read the gates as a check of crash freedom, growth and stalls only. A gate `G-BLACK` that judges a mean brightness per sample was left out: it needs one read of the output per sample and a rule for legitimate black that the maintainer has to decide.

### KI-45 Video effects from plugins never ran on a graphics card, and the delay is a design value

- **Area:** plugins (API 1.3), Settings, Plugins, the effect list, the render thread (`effect.video`)
- **Known by:** read from the source, [ADR 0105](adr/0105-plugin-api-1-3-video-effects.md), [PLUGINS.md](PLUGINS.md), `nvj_plugin_tests`, `--plugin-selftest` on `plugins/example-effect` (plain and `--plugin-isolated`) and the manual test `M-PLG-2`.
- **What happens:** a plugin effect gets the picture of its slot as 8 bit RGBA on the processor. The engine reads the picture back with a buffer and a fence, the plugin works on it, and the result is uploaded the same way, so the effect is one to three frames late by design. Until the first result, with a failed or stopped plugin, with a picture larger than 1920 x 1080 and in the offline render, the picture passes through unchanged. The engine test ran with Mesa's software renderer over Xvfb on Linux only: it proves that the path works and that the picture changes, bypass restores it and a plugin that is stopped from outside comes back. It says nothing about the cost of the read back and the upload at 1920 x 1080 and 60 frames a second on a graphics card, about the real delay in frames, or about Windows. No plugin from outside the repository and no plugin that does real work was run.
- **Steps:** build `plugins/example-effect`, add the effect Tone to a layer or the master in Settings, Plugins, and compare the delay shown there and the frame time with and without the effect on a computer with a graphics card at the output resolution of a show (`M-PLG-2`).
- **Impact:** a plugin effect can cost frame time on a weak card or next to VRChat, and a moving picture can show the delay of one to three frames against the music. How much is not known. A plugin that is slower than 100 ms for a picture, or that fails, stops for the session and its slot passes the picture through.
- **Workaround:** use a built-in effect or an ISF effect where the effect has to be exact in time; leave plugin effects out of the master of a show that was not tried with them.
- **Not built (open, not a defect):** audio effects, control output, audio sources and background services stay reserved and are refused by the program. Plugin presets are not built (settings are stored per plugin in `plugins/config.json`). The four sliders of a slot drive the first four number parameters of a plugin effect; automation of more parameters is not built.

### KI-46 The Mixxx bridge never ran with a real Mixxx

- **Area:** Mixxx bridge (`integrations/mixxx`, `src/core/mixxx_bridge.*`, `src/control/mixxx_input.*`), Settings, Sync, Mixxx
- **Known by:** read from the source, [ADR 0075](adr/0075-mixxx-bridge-over-a-midi-port-as-a-beat-source.md) and its addendum, [MIXXX.md](MIXXX.md), `nvj_mixxx_tests`, `nvj_mixxx_bridge_script`, `nvj_mixxx_scenarios`, `nvj_mixxx_sim_selftest`, `nvj_mixxx_e2e_tests`, `nvj_mixxx_diag_tests`, `nvj_linux_midi_tests` and the manual tests `M-MIX-1` (Windows), `M-MIX-2` (Linux), `M-MIX-3` (four decks, cue preview, empty track, tempo ramp) and `M-MIX-4` (delay, jitter under load, diagnostics export). None of them was run. The Mixxx 2.4.0 package was unpacked and read, not run.
- **What happens:** the script and the mapping file were written from the documentation of Mixxx and run only against an emulator that was written from the same documentation. The emulator refuses controls the script does not use and has scenarios for four decks, a tempo ramp, an empty track, a deck in cue preview, a controller reload, jitter and loss, and the bridge decodes all of them as expected. That shows the code does what the emulator says. It does not show that Mixxx behaves like the emulator: the name and the behavior of a control in a given version, how often a connection fires, what a missing control returns, the timer resolution and the format of the mapping file are unchecked. In the Mixxx 2.4.0 package the control names are present and its shipped scripts read `[App],num_decks`, which is static evidence for the names only. The phase error and the intervals that the tests print are labeled emulated and are not measurements of Mixxx. No loopback port (loopMIDI, Midi Through, `snd-virmidi`) was used with a real Mixxx on the other end, and the Windows backend (WinMM) was never run (KI-4).
- **Steps:** follow [MIXXX.md](MIXXX.md) on a computer with Mixxx 2.4 or newer and a virtual MIDI port, copy the two files, enable the mapping, switch Follow Mixxx on in NyrexVJ and fill in the log sheet [templates/mixxx-test-log.md](templates/mixxx-test-log.md). Everything on the sheet that was not run says "nicht ausgeführt". Then read the line of advice and the block Mixxx diagnostics on the page and copy the diagnostics into the sheet.
- **Impact:** the first person who uses the bridge with a real Mixxx may find that nothing connects, that a deck is missing or that the picture is off by the audio buffer of Mixxx. Weak points that the emulation showed and that apply to a real Mixxx as well: when only the middle control change of a tempo update (CC 21) is lost, the tempo decodes to a wrong value (123.904 instead of 128.000 BPM in the test) until the next complete update or the full state every 2 seconds; the script reads `[App],num_decks` only when it starts, so a changed deck count needs a reload of the controller; a deck in cue preview takes the clock when it is the only deck that runs; and with the ALSA backend a vanished port is noticed only through the missing heartbeat, and reopening it blocks the frame thread for up to 20 ms (p50 9.2 ms and p95 15.1 ms with a fake library, a real sequencer was not measured).
- **Workaround:** choose a port of its own, read the hint on the page, and use Copy diagnostics when something does not connect. For a show, fix Timecode or Network as the source if the picture must not depend on the bridge, and reload the controller in Mixxx after changing the number of decks.

### KI-48 ResoPort has a safe unpacking unit for plain archives, but it is not connected, no .pack or .avc2 format is known, and it never ran on Windows

- **Area:** ResoPort (Resolume import), `src/core/resoport_pack.*`
- **Known by:** read from the source, [ADR 0108](adr/0108-resoport-safe-archive-unpacking-without-a-pack-format.md), [RESOPORT_PACK.md](RESOPORT_PACK.md), `nvj_resoport_pack_tests` (65,506 checks, with made-up archives only), and the manual tests `M-RPK-1` to `M-RPK-3`.
- **What happens:** the import dialog, the file drop and the command line read `.avc` files only; a `.pack`, `.avc2` or archive given to them is handled as before. The unit that unpacks a `.zip`, `.tar` or `.tar.xz` into a staging folder is built and tested, but nothing calls it. `.pack` and `.avc2` are refused by name in that unit as "not supported: the format is not documented and was never checked against a real file", because the repository has no such file and no description of the format was found. It is not known whether a pack is a zip, where its composition lies or how it writes media paths. The unit was only run on Linux, with archives made for the tests (and the deflate, tar and tar.xz files that were already in the test data). Windows rules (device names, trailing dots, 259 characters) are applied on every system but no archive from Windows was tried; the unpacking code of `archive.cpp` converts UTF-8 names with the narrow conversion, so names with accents may be spelled differently on Windows (not tested). The limits on the ratio (200 to 1 above 16 MiB) and on the total (1 GiB) are guesses, not taken from a real pack. For a tar.xz the ratio is checked after the unpack, and the positive tests used xz data made by hand (stored chunks), not by an `xz` tool. An archive that changes while it is unpacked is not locked. Tar entries of types the archive unit does not know (sparse files) are skipped without a message.
- **Steps:** with a real `.pack`, copy it to a name that ends in `.zip` (the extension `.pack` is refused on purpose), call `nvj::resoport_pack::inspect` or `unpack` on it from a test program and read the container, the entries, the `.avc` files and the media paths; build zips with Explorer and 7-Zip on Windows with accented names, a very long path and a junction and unpack them (`M-RPK-1`, `M-RPK-2`); unpack an archive of several gigabytes from a slow disk and cancel it (`M-RPK-3`).
- **Impact:** a person who drops a Resolume `.pack` on the window gets no import and, until the unit is connected, no explanation either. Once it is connected, a valid archive with a name that Windows cannot hold, a pack larger than 1 GiB or a pack that compresses more than 200 to 1 is refused as a whole. Nothing here makes an import of a Resolume pack work.
- **Workaround:** if a tool of your own can open the pack, put the `.avc` and the media in one folder and import the `.avc` as before; raise `Limits` in a build if a legitimate archive is refused.

## Limits of the evidence, not of the program

These are not bugs. They are what the numbers cannot tell you.

- **Software OpenGL says nothing about speed.** The continuous build renders at a few frames per second on llvmpipe. Its frame times and "over budget" counts are not judged and mean nothing for a graphics card. The `hardware-release` profile of the release gate is the only place with limits for frame times, and it has never been run on a graphics card.
- **The limits of the gates are proposals.** The numbers in `tests/hardware/gates.json` were chosen as reasonable starting points, not measured on any card. The maintainer decides.
- **The estimate of graphics memory counts what the program allocates.** The driver can use more. `scripts/measure_live.py` reads the card itself and is the check against that; it has never been run against a card in this project.
- **The renderer class is a guess from a name.** A software renderer whose name is not in the list of `src/core/run_conditions.cpp` would be called `gpu-reported`. A hardware result also needs a named tester and machine for that reason.
- **The old-format fixtures were written by hand.** They show what the loaders accept today, not what an older release wrote. No file of an older release has been collected.
- **Codec runs are on a software decoder.** The 20 clips passed on FFmpeg's decoders in software. No hardware decoder was exercised.
- **The display scale was tested with injected values.** `--interface-uitest` sets 1.25, 1.5 and 2.0 by hand; the value that the operating system reports for a real monitor was never read from a real 125 to 200 percent display, and the high contrast and focus colours were judged by calculation and by screenshots, not by people.
- **Two real PCs have not been used for sync or hot standby.** The tests use two processes on one PC ([SYNC.md](SYNC.md)).
- **The edge blend of two projectors in space is the flat model.** Each output blends in its own picture; it does not know which surface the light hits. The test shows that two overlapping projectors add up to one picture in the model; no two real projectors were overlapped.
- **Undo, the clipboard and the shortcut presets were run by tests, not by a person with a controller.** The unit tests and the interface self test cover the history, the clipboard, the focus rules and the preset files. The drag of a slot, the menus and the toasts were not clicked through, no MIDI or OSC controller was moving while an undo ran, no shared session of two computers was used during an undo, and Windows with its stack was not run ([ADR 0090](adr/0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md), `M-EDIT-1` to `M-EDIT-5`).
- **4K and 144 frames per second were only run on a software renderer.** The 3840 x 2160 composition, the soak at 60 and 144 frames per second, the drift value, the draw call cost of geometry graphs and the decoders NVDEC, D3D11VA and VA-API have tests in the matrix (`M-SOAK-2` to `M-SOAK-5`, `M-FF-3` to `M-FF-5`, `M-GEO-2`) and no run on a real graphics card; the only numbers are from llvmpipe ([ADR 0089](adr/0089-live-stability-matrix-4k-composition-and-schedule-drift.md)).
