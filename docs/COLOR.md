# Colour management, LUTs and HDR

Version 0.108.0. [ADR 0046](adr/0046-color-management.md) and, for the optional linear light composition and the display path probe, [ADR 0088](adr/0088-optional-linear-light-composition-and-display-path-probe.md) have the reasons, [ADR 0111](adr/0111-hdr-metadata-from-the-video-file.md) the reasons for reading the HDR metadata of a video file and the decisions that are still open, [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-8, KI-15, KI-16, KI-32), [TESTING.md](TESTING.md) the tests.

## What this version gives you

Nothing changes until you switch something on. The show, the layers, the mixing, the master picture, every output window, NDI, Spout and the recorder look and behave exactly as before. Five optional things exist (the first three since 0.53.0, the fourth since 0.94.0, the fifth since 0.106.0):

| Feature | Where | Default | What it does |
| --- | --- | --- | --- |
| Colour stage with a LUT (experimental) | Settings, Performance, Colour | off | One extra pass over the finished master picture with a 3D `.cube` look-up table and a strength from 0 to 1. |
| Tone map HDR videos to SDR | Settings, Performance, Colour | on for a new install (no `settings.json` yet), off for every existing `settings.json` without the key | Turns videos that are marked PQ or HLG into the normal SDR picture inside the graphics card conversion of the video. |
| Display of an output | Settings, Output, below the colour of an output | Rec. 709 and sRGB (changes nothing) | Converts the picture of one output window for a screen or projector with another gamut (Display P3, Rec. 2020) or another curve (gamma 2.2, 2.4, 2.6). |
| Linear light composition (experimental) | Settings, Performance, Colour | off | Blends the layers of a deck in linear light in two 16 bit float pictures and turns the result into the normal 8 bit composition picture, with a choice of clip, soft shoulder or filmic for values above white. |
| Peak and primaries from the video file | Settings, Performance, Colour, below the video peak | off | With tone mapping on, takes the peak (brightest value of the file, MaxCLL, or the mastering display) and the primaries of an HDR video from the file instead of the two sliders and the guess. Only changes the picture of HDR videos that carry such data. |

What is **not** here: a 10 bit picture, a 10 bit output to a screen or SDI card, HDR output to a screen, HDR metadata written to a file, NDI, Spout or a screen, a floating point master picture (the linear composition keeps its float pictures inside the composition and hands an 8 bit picture on), automatic detection of the screen. HDR metadata is only read from a video file (see "HDR videos to SDR") and shown. These are explained in the matrix below and in "Not built and not claimed".

## The colour model

The picture inside NyrexVJ is written down like this, so that every conversion has a defined meaning:

- **Working picture:** 8 bit RGBA, display-referred, encoded with the sRGB curve, Rec. 709 primaries (the same as sRGB), white is 1.0. Layers, the composition and the master picture are made like this, and the blend modes work on these encoded values. This was always so; it is now written down, and `--color-selftest` measures it (8/8/8/8 bit integer, 256 distinct levels on a full width ramp).
- **Primaries** are defined by their chromaticities in `src/core/color_model.cpp` (white point D65 0.3127 / 0.3290; Rec. 709 R 0.640 0.330, G 0.300 0.600, B 0.150 0.060; Display P3 R 0.680 0.320, G 0.265 0.690, B 0.150 0.060; Rec. 2020 R 0.708 0.292, G 0.170 0.797, B 0.131 0.046). The conversion matrices are computed from them, not typed in; the tests check that white stays white, that the matrices are inverse to each other and that they match the published Rec. 709 values to four decimals.
- **Transfer curves:** sRGB, gamma 2.2, 2.4, 2.6, linear, PQ (SMPTE ST 2084, 10000 nits peak) and HLG (ARIB STD-B67). The tests check the round trip and published reference points (100 nits is the PQ value 0.5081, 10000 nits is 1.0).
- **Linear light** is used inside a conversion (the converted value is decoded, the matrix applied in linear light and the result encoded again) and, only when it is switched on, for the blending of the layers of a deck (see "Linear light composition").

## Before and after: what really keeps what

"Before" cites the code of 0.52.0 (commit `ab3b34e`), "after" the code of this version. The line numbers in the "Before" column are those of that commit and are not the lines of today; the "After" column gives the places in the code of 0.106.0, read from the working tree, and the function names are the part that survives edits (line numbers move with every change in those files). "Measured" means `NyrexVJ --color-selftest` or `--output-selftest` on Linux with Mesa llvmpipe; nothing was measured on a graphics card.

| Path | Before (0.52.0) | After (0.53.0) | Evidence |
| --- | --- | --- | --- |
| Layer, composition and master targets | RGBA8: `RenderTarget::create` is `GL_RGBA8`, `GL_UNSIGNED_BYTE` (`src/render/gl_util.cpp:93`), used for the layer, composition and master targets (`src/render/engine.cpp:1878`) | the same: `RenderTarget::create` is `GL_RGBA8`, `GL_UNSIGNED_BYTE` (`src/render/gl_util.cpp:93`), used by `Engine::createTargets` for the layer, composition and master targets (`src/render/engine.cpp:2402` to `:2409`) | measured 8/8/8/8 bit integer (`masterDepth` in the report) |
| Floating point targets | RGBA16F only where `createFloat` is called: the feedback buffers of node effects (`src/render/engine.cpp:2761`) and float routing captures (`src/render/routing_engine.cpp:19`); never the master | the same, plus the two linear light targets (`linA_`, `linB_`, `src/render/engine.cpp:1272`): `createFloat` for the feedback buffers of node effects (`Engine::allocateShaderState`, `src/render/engine.cpp:4038`) and float routing captures (`src/render/routing_engine.cpp:19`); never the master | measured 16/16/16/16 bit float for a `createFloat` target (`floatTargetDepth`) |
| Blending and transitions | on the encoded 8 bit values, in the layer shaders and in `transitionPass` (`src/render/engine.cpp:3434`) | the same by default (`transitionPass` is now `src/render/engine.cpp:5243`); with linear light composition the layers of a deck are blended in linear light (next rows), the transition, the mixer and the crossfader still work on the encoded 8 bit values; the colour stage comes after the transition | measured: with a LUT on, a deck transition fades first and the LUT is applied to the faded picture (`the colour stage is applied after the deck transition`) |
| Master grade | `finalPass` (`src/render/engine.cpp:3421`) | the same (`finalPass` is now `src/render/engine.cpp:5221`) | not changed |
| Linear light composition | none: the layers were blended in the encoded values into the two RGBA8 targets `compA_` and `compB_` (`compositeLayer`, `kCompositeBody`, `kBlendBody` in `src/render/engine.cpp`) | with the option on, `Engine::renderDeck` decodes every layer result with the extended sRGB curve (values above 1 stay above 1, negative values become 0), blends it in linear light into two `GL_RGBA16F` targets (`linA_`, `linB_`) and one pass (`kLinearEncodeBody`) turns the result into the 8 bit composition target; the shaders are `kLinearCompositeBody` and `kLinearBlendMain`, built only when the option is switched on | measured against the processor model `compositeOnto` and `encodeForOutput` in `src/core/linear_compose.cpp`: nine scenes with Normal, opacity, Add, Screen, Multiply and the three choices for values above white, largest difference 0 levels (`linearScenes` in the report) |
| Linear light composition off | the pass does not exist | the pass does not exist: no program, no texture; `Engine::setLinearCompose` with the option off destroys them | measured: after switching on and off the whole master picture is bit identical to the picture before, and the memory is 0 bytes |
| Linear light composition, frames it cannot take | not applicable | a deck that is mixed (crossfader, groups, A and B buses) or a frame in which a route needs a picture of part of the layer stack is composited the normal way and counted (`framesFallback`); the master transition, the master effects and everything after stay as they were | measured: with a layer on bus A the picture is bit identical to the normal path and the three pictures are counted as normal path |
| Colour stage with LUT | none | one pass from the master to a scratch target and back (`Engine::applyColorStage`, `src/render/engine.cpp:1167`, with `Engine::applyColorStageFrom` at `:1150`, called after the master or transition pass from `src/render/engine.cpp:5424` to `:5464`), shader in `src/render/color_stage.cpp`; alpha is copied unchanged | measured against the processor model of the same `.cube` file (largest difference 1 level for a 33 point table with crossing channels) |
| Colour stage off | the pass does not exist | the pass does not exist: no program, no texture, no scratch target (`Engine::setColorStage(false,...)` destroys them) | measured: after switching on and off, or with no LUT, or with strength 0, the whole master picture is bit identical to the picture before (0 differing values), and the memory is 0 bytes |
| Output window frame buffer | `glfwCreateWindow` with no colour or depth hint (`src/render/output_window.cpp:231`; the only hints in the program are the context version in `src/main.cpp:495`), so the system default frame buffer | the same: `glfwCreateWindow` without a colour or depth hint in `OutputWindow::open` (`src/render/output_window.cpp:274`); the main window is made in `src/main.cpp:587` after the context hints only (`src/main.cpp:582` to `:585`) | measured 8/8/8/8 for the frame buffer of the main window on the virtual screen (`windowDepth`); output windows are made with the same defaults, but their own frame buffer was not measured and no real screen was used |
| Depth and extensions of every window | only the main window was measured | `readDisplayPath` (`src/render/display_probe.cpp`) measures the frame buffer of each output window when it is opened (`OutputWindow::displayPath`) and lists the pixel format, float format, sRGB frame buffer and colour space extensions that the driver reports; the Output page shows both for each output | measured: main window and an output window 8/8/8/8 bit, a hidden window that asked for 10 bits per channel also got 8/8/8/8 on the virtual screen (`tenBitRequest` in the report); the driver lists pixel format, float format and sRGB frame buffer extensions, which proves nothing about a screen |
| Per output colour correction (Prompt 02) | gain, saturation, contrast, gamma, black lift in the output shader | the same, untouched | not changed |
| Output display conversion | none | in the output shader, after the colour correction and before edge blending, brightness and black lift, flat and spatial program alike (`flatFragmentSource`, `src/render/output_window.cpp:182`); skipped while the display is Rec. 709 with sRGB; not applied to the test pattern or sync bars | measured in the real window against the processor model: 0 levels difference for 8 display settings on 5 source colours, order after the colour correction, mask respected, spatial program converts too |
| NDI output | RGBX, 8 bit, read back from the output pass (`src/core/ndi_sender.cpp:111`) | the same, so it contains the display conversion | measured with the fake NDI library: the NDI frame equals the window picture with a display conversion on and differs from the picture without it |
| Spout output | `SendTexture` without a format of its own (`src/render/spout_output_win.cpp:49`), Windows only | the same | **not run**: Windows only, no Spout here |
| Master NDI, Spout, recorder source | the master picture `out_` (8 bit) | the master picture after the colour stage | the master is bit identical with the stage off |
| Recorder | 8 bit RGBA read back (`src/render/recorder.cpp:257`), converted to the pixel format of the encoder; ProRes uses 10 bit pixel formats (`src/media/video_recorder.cpp:65`) but its source is 8 bit; tagged Rec. 709 (`src/media/video_recorder.cpp:94`) | the same: `Recorder::captureExact` and `Recorder::capture` read 8 bit RGBA (`src/render/recorder.cpp:172`, `:407`); the 10 bit pixel formats of ProRes are in `src/media/video_recorder.cpp:70` to `:72`; the file is tagged BT.709 for primaries, transfer and matrix (`src/media/video_recorder.cpp:99` to `:101`) although the working picture is sRGB encoded (documented only, a change would alter every old recording) | read from the code; a ProRes 10 bit file holds an 8 bit picture and is not a 10 bit recording |
| Video decode 8 to 16 bit | planes keep their depth up to the conversion (`src/media/video_decoder.cpp:208`, `src/render/video_gpu.cpp:254`), the converted picture is RGBA8 (`:571`) | the same (`src/media/video_decoder.cpp:207` to `:216`, plane formats `src/render/video_gpu.cpp:581` to `:585`, converted picture `GL_RGBA8` at `:597`) | `--video-selftest` (GPU conversion against FFmpeg's own, all clips pass); a 10 bit video is reduced to 8 bit by the conversion, there is no 10 bit picture path |
| Video matrix and range | 601, 709, 2020, YCoCg, limited and full range | the same | `nvj_media_tests`, `--video-selftest` |
| HDR video (PQ, HLG) | detected only (`videoTransferName`, `src/media/video_decoder.cpp:30`), converted with the matrix and range of the file, looks flat (KI-8) | optional tone mapping in the same conversion shader (`src/render/video_gpu.cpp:66`, `:245`), on the graphics card path only; processor conversion (`sws`) and HAP are not changed; the status of the video says what happens to it (next row) | measured: the shader matches the processor model to 0.0005 for six parameter sets; both test clips match the model on all locally flat samples (mean error 0.19 and 0.13 levels); an SDR clip stays bit identical; on the processor path the option changes nothing (difference 0) |
| HDR metadata of a video file | not read: no side data of the frame was looked at (`grep` for `side_data`, `MaxCLL` in `src/` found nothing), the peak was the setting and the primaries were Rec. 2020 unless the file said Display P3 | read from the side data of the decoded frame (`readHdrSideData`, `src/media/video_decoder.cpp:142`; MaxCLL, MaxFALL, mastering luminance and mastering primaries), judged by pure code (`src/core/hdr_metadata.cpp`) and shown in the Video monitor and the Library tooltip; used for the picture only with **Take peak and primaries from the video file** (default off) | measured: `nvj_hdr_meta_tests` reads the three test clips through the real decoder (72 checks), `nvj_color_tests` checks the judging code with normal, missing, zero, negative, not-a-number, huge and inconsistent values and a 20 000 round fuzz; the picture with the option off is bit identical (code path unchanged), with it on the real shader matches the processor model (see "What was measured") |
| 3D LUT import | none | `.cube` files in the folder `luts` of the data folder | `nvj_color_tests`, 446 026 checks: the colour model, the curves, tone mapping, gamut mapping, the HDR metadata judging code, the `.cube` parser and sampler, damaged files and limits, and the JSON of settings and venues
| 10 bit display, 10 bit SDI, HDR output, HDR metadata written to a file, NDI, Spout or a screen | not present | not present | **not built**, see below |

## Status: what is there for HDR and 10 bit

The state of the goal "HDR and 10 bit from the video to the screen", item by item. *Present* means built and tested as far as this machine can test it, *partial* means a part is there, *missing* means not built, *unclear* means nobody has looked or measured. Nothing in this table was run on a graphics card, a real screen or Windows.

| Item | State | What is there and what is not |
| --- | --- | --- |
| HDR video input | partial | PQ and HLG are recognised by the transfer code of the file (`videoTransferName`, `src/media/video_decoder.cpp:31`). Tone mapping exists only in the graphics card conversion (`src/render/video_gpu.cpp:66`, `:245`) and is on for a new install and off for an existing `settings.json` that has no `hdrToSdr` key (KI-8, [ADR 0118](adr/0118-media-failures-time-based-trails-and-effect-bound-feedback.md)); the processor conversion and HAP stay flat. The converted picture is RGBA8, so values above white never reach the composition. |
| Colour metadata of a video | partial | Since 0.106.0: MaxCLL, MaxFALL, mastering display luminance and mastering primaries are read from the side data of the frame, the primaries code of the file (BT.709, BT.2020, Display P3) steers the conversion when **Take peak and primaries from the video file** is on, and the BT.709 with PQ case is no longer treated as Rec. 2020 then. Dolby Vision (profile 5 has no usable transfer code), HDR10+ dynamic metadata and the BT.2020 10 and 12 bit transfer codes are not handled and not checked. The sliders for peak and reference white stay the default. |
| Curves, primaries, matrices | present | sRGB, gamma 2.2, 2.4, 2.6, PQ, HLG, Display P3 and Rec. 2020 from their chromaticities (`src/core/color_model.cpp`; shader `src/render/color_gpu.cpp`), tested in `tests/test_color.cpp` with published reference points (PQ 100 nits is 0.5081; HLG signal 0.75 at 1000 nits is about 203 nits, BT.2408, since 0.106.0). Missing: PQ and HLG as the curve of a display (the display setting knows four SDR curves). |
| HDR to SDR tone mapping and gamut mapping | present | Soft shoulder and Filmic, gamut mapping into Rec. 709, shader against the processor model within 0.0005 for six parameter sets, and the real test clips through the real player against the model. Missing: SDR to HDR (inverse mapping) and the BT.2390 roll-off. |
| Linear light composition (opt-in, KI-32) | partial | The layers of a deck are blended in two RGBA16F pictures (`linA_`, `linB_`). The mixer (crossfader, groups, A and B buses), the deck transition, layer effects and the blend modes from Subtract on are not linear; the layer targets are RGBA8. Linear light for groups, A and B buses and transitions is missing and is an open decision (C5 below). |
| 10 bit or float master | missing | The layer, composition and master targets are RGBA8 (`Engine::createTargets`). `createFloat` is used for the linear light pictures, feedback and routing only. The recorder reads 8 bit (`src/render/recorder.cpp:172`, `:407`) and a ProRes 10 bit file holds an 8 bit picture. NDI is RGBX 8 bit, Spout takes no format of its own (Windows only). |
| 10 bit display | partial | Only measured and shown: `readDisplayPath` reads the frame buffer of each output window when it is opened; the verdict comes from the measurement only. Windows are made without a depth hint; only the test probe asks for 10 bits and got 8/8/8/8 on the virtual screen. A window request for 10 bits does not exist (C2 below). |
| HDR output (PQ, HLG, scRGB, metadata to screen, NDI, Spout, recorder) | missing | Not built on purpose (ADR 0046 and 0088 number 8). GLFW 3.4 has no HDR interface and the program has no swap chain of its own; DXGI is used only for the adapter list. Screen capabilities (EDID, ICC, DXGI) are not read; gamut and curve of an output are set by hand. |
| Display of the real format | partial | The measured depth is shown. The note in the video monitor and the Library about tone mapping used to claim "Shown without tone mapping" always; since 0.106.0 it depends on the real state: tone mapping off, tone mapped on the graphics card, or converted by the processor and therefore flat. |
| Reference tests | partial | The shaders and the model are compared on 8 bit levels, with the option off bit identical. Missing: a 10 bit reference (there is no 10 bit path), a colour difference in dE (only level differences are measured), and a reference player (`M-COLOR-1` is open). |
| Old projects and settings | present | New keys are written only when they differ from the default (`hdrPeakAuto` included); the frozen 0.50.0 files are tested in `nvj_compat_tests`; the linear light option is never read from a project or a venue. |

## The colour stage and LUTs

Put `.cube` files into the folder `luts` of the data folder (Windows `%APPDATA%\NyrexVJ\luts`, elsewhere `~/.config/NyrexVJ/luts`; `NYREXVJ_DATA_DIR` replaces the data folder; the button **Open LUT folder** creates and opens it). Switch on **Colour stage with LUT (experimental)** in Settings, Performance, Colour, choose the file and the strength.

- **Format.** Only 3D tables. `LUT_3D_SIZE` from 2 to 65, `DOMAIN_MIN`, `DOMAIN_MAX` and `LUT_3D_INPUT_RANGE` are read, `TITLE` is kept, comments with `#` and a byte order mark are accepted. 1D tables (`LUT_1D_SIZE`) are refused with a message. The first table line is red = 0, green = 0, blue = 0 and red changes fastest, as in the Adobe and Resolve files. A file larger than 64 MB, a table with the wrong number of lines, a value outside -16 to 16, an unknown line or a damaged number is refused with the line number; nothing is applied, and the picture is untouched.
- **Names.** A file name with `/`, `\`, `:` or `..`, or longer than 120 bytes, is never opened.
- **Sampling.** The table is a 3D texture (RGB, 16 bit float) read with trilinear filtering at texel centres. This is the usual way; a table with few points gives a coarser curve than one with 33 points. The processor model in the tests samples the same way.
- **Strength.** 0 is the original picture, 1 the table; in between the two are mixed. At strength 0 the pass is skipped.
- **Alpha** is copied through.
- **Cost.** One more picture of graphics memory (width x height x 4 bytes) plus the table (size cubed x 6 bytes; 33 points are 216 kB, 65 points 1.6 MB). The settings show it; `--color-selftest` checks that the reported memory equals the planned memory and that it is freed again.
- **Where it sits.** After the master and deck transition, before the outputs, NDI, Spout, the recorder and the previews. It is therefore also in what the recorder and the master senders see.

## HDR videos to SDR

**Tone map HDR videos to SDR** in the same section is on after a new install and stays off for a settings file that was written before and does not have it; **Tone mapping** chooses between Soft shoulder and Filmic. It acts only on videos whose file says PQ (SMPTE ST 2084) or HLG (ARIB STD-B67) and only while **Convert video colours on the graphics card** is on. Videos that the processor converts (the setting off, or a video the graphics card path cannot take) and HAP videos are not changed; the settings text says so.

The steps, in the shader of the video conversion and in `hdrToSdr` of `src/core/color_model.cpp`, which the tests compare against each other:

1. The video is converted from YCbCr to RGB with its own matrix and range, as before. The result is the non-linear signal of the file.
2. **PQ:** decoded to nits with the PQ curve. **HLG:** decoded with the inverse HLG curve to scene light and shaped with the HLG system gamma 1.2 + 0.42 log10(peak / 1000) (peak limited to 400 to 2000 for this), as BT.2100 describes.
3. Divided by the **reference white** (**Reference white (nits)**, 203 by default, 80 to 400), so that normal white is 1.0.
4. The **luminance** is tone mapped and the colour is scaled by the same factor, so hue and saturation are kept. *Soft shoulder* (default): identity up to 0.8 and then a smooth roll-off that reaches exactly 1.0 at the video peak (**Video peak (nits)**, 1000 by default, 400 to 4000 on the settings page, up to 10000 in `settings.json`). *Filmic*: the Hable curve with exposure 2, scaled to reach 1.0 at the peak.
5. The primaries are converted from Rec. 2020 (or Display P3 if the file says so) to Rec. 709 in linear light. With **Take peak and primaries from the video file** on, a file that says BT.709 is converted as BT.709 (a BT.709 file with the PQ curve exists, and the old rule would have treated it as Rec. 2020).
6. **Gamut mapping:** a colour that falls outside Rec. 709 is moved towards its own luminance until no channel is negative, and scaled down if a channel is above 1. No channel is simply clipped.
7. Encoded with the sRGB curve into the normal picture.

This is a sensible, documented conversion; it is not the only one and it is not calibrated against a reference monitor. The value of the two settings (reference white and peak) depends on how the video was mastered; `--bench-video` and the video monitor show the transfer name of a video.

### What the file says: HDR metadata

An HDR file can carry numbers about how it was mastered. NyrexVJ reads them from the side data of the decoded frame, once per change and not for SDR videos, and shows them in the Video monitor (Performance page) and in the tooltip of a clip in the Library:

- **The headline** is the transfer, the primaries and the declared peak, for example `PQ, BT.2020, 900 nit`.
- **Brightest pixel (MaxCLL)** and **average picture (MaxFALL)** of the content light level; **mastering display** luminance (minimum to maximum nits) and, when the three primaries and the white point are valid, the gamut of the mastering display if it is Rec. 709, Display P3 or Rec. 2020 within 0.01.
- **What happens to the video** is one of three lines: tone mapping is off and the video is shown without tone mapping; it is tone mapped to SDR on the graphics card (with the peak in nits and whether it comes from the file or from the setting); or tone mapping is on but the processor converts this video, so it is shown without tone mapping. The last line used to be a fixed sentence that was wrong while tone mapping was on.

Reading and showing change nothing in the picture. Only **Take peak and primaries from the video file** (`hdrPeakAuto` in `settings.json`, default off, written only when on) uses the numbers, and only for the graphics card conversion of an HDR video:

- **The peak** is MaxCLL when it is between 1 and 10000 nits, otherwise the maximum luminance of the mastering display when it is between 1 and 10000 nits and above the minimum. It is limited to 400 to 10000 nits, the same lower limit as the slider. A file with none of the two, or with values that make no sense (zero, negative, not a number, above 10000, a minimum above the maximum, a MaxFALL above MaxCLL), keeps the peak of the slider. MaxFALL below 1 or above MaxCLL is dropped, not used.
- **The primaries** come from the primaries code of the file (BT.709, BT.2020, Display P3); any other code keeps the old rule (Display P3 for code 12, else Rec. 2020). The gamut of the mastering display is shown and not used.
- **With the option off** the conversion is exactly the code of before: the extra step is not executed, so the picture is bit identical.
- **How much it matters.** For PQ the peak only moves the shoulder of the tone mapper, so the 8 bit picture changes by about one level between 900 and 4000 nits in the test clip. For HLG the peak sets the system gamma, so the change is large (500 nit against 1000 nit moves the test clip by several levels). Metadata is only as good as the tool that wrote it; a file with a wrong MaxCLL gets a wrong peak, which is why the option is off.

The side data is read through the FFmpeg that is loaded at run time (`av_frame_get_side_data`), only when its size is at least that of the public structures, and copied out; no field of the loaded library is assumed at a fixed offset. A frame without side data, or a library that does not have the function, gives "no metadata" and the old behaviour.

#### The HLG reference point

BT.2408 puts HLG reference white (signal 0.75) at 203 nits on a 1000 nit display. `nvj_color_tests` checks that the decode with the HLG curve and the system gamma for 1000 nits gives 203 nits within half a nit for the signal 0.75, that signal 1.0 gives 1000 nits and signal 0 gives 0, that the 0.75 result is the same PQ signal as 203 nits within 0.002, and that the result never decreases over a thousand steps. It is a check of the formula against a published number, not of a video.

## The display of an output

For every output, **Display of this output** has a colour gamut (Rec. 709, Display P3, Rec. 2020) and a transfer curve (sRGB, gamma 2.2, 2.4, 2.6). The default is Rec. 709 with sRGB and changes nothing: the shader does not run the conversion. For anything else the picture is decoded with the sRGB curve, converted from Rec. 709 to the chosen primaries in linear light and encoded with the chosen curve. The signal stays 8 bit and SDR: this is not an HDR output. It is meant for a projector or screen that you have set to a wide gamut or to a gamma of 2.4, and it assumes the picture is correct on a Rec. 709 sRGB screen. It is saved in the venue file under `display` and only when it differs from the default, so a venue without it is the same file as before.

## What was measured

All numbers are from runs on Linux with Mesa llvmpipe (software OpenGL 4.5), a virtual screen and no graphics card. The rows about HDR metadata and the HLG reference point are from 2026-12-03: `--color-selftest` (78 checks, 0 failed; 51 checks when FFmpeg is not available, because the video checks are then skipped, or a failure when `NYREXVJ_REQUIRE_VIDEO` is set), `nvj_color_tests` (446 026 checks, 0 failed) and `nvj_hdr_meta_tests` (72 checks, 0 failed). The other rows are the numbers written down at 0.53.0 and 0.94.0 (and `--output-selftest`, 635 checks with the fake NDI library); they were not copied again from the newer runs. All of it is an example, not a promise for other machines.

| What | Result |
| --- | --- |
| Window frame buffer, master target, float target | 8/8/8/8 bit, 8/8/8/8 bit integer, 16/16/16/16 bit float |
| Distinct levels of a full width ramp in the master picture | 256 (at 960 pixels wide) |
| Identity LUT (17 points) | no pixel differs from the picture without LUT, 256 levels kept |
| Inverting LUT | the whole ramp is inverted within 0 levels |
| 33 point LUT with crossing channels against the processor model | largest difference 1 level, mean 0.02 over 192 pixels |
| LUT with a smaller input domain against the model | 0 levels |
| Strength 0.5 with an inverting LUT | 128 +- 1 everywhere |
| Display conversion in the output window against the model | 0 levels (8 settings x 5 colours) |
| HDR shader against the model, 6 parameter sets, 35 colours each | largest difference 0.00049 (half float precision of the test target) |
| HDR test clips `test_hdr_pq.mp4`, `test_hdr_hlg.mp4`, flat samples | 100 % inside the quantisation band, mean error 0.19 and 0.13 levels, 3894 flat samples of 9216 |
| HLG reference point (BT.2408), `nvj_color_tests` | signal 0.75 at a 1000 nit peak decodes to 203 nits within half a nit, signal 1.0 to 1000 nits |
| HDR metadata read by the real decoder, `test_hdr_pq_meta.mp4` (10 771 bytes) | MaxCLL 900, MaxFALL 300, mastering display 0.005 to 4000 nits, status text `PQ, BT.2020, 900 nit`; the same through the graphics card options and the processor options of the decoder |
| HDR metadata, `test_hdr_hlg_meta.mp4` (10 606 bytes) | MaxCLL 500, MaxFALL 200, no mastering display, status text `HLG, BT.2020, 500 nit` |
| `test_hdr_pq_709.mp4` (13 479 bytes), PQ curve with BT.709 primaries | primaries code 1 and no metadata are reported; with **Take peak and primaries from the video file** off it is converted as BT.2020 as before (mean error 0.14 levels against that model), with it on it matches the BT.709 model (0.14 levels); against the BT.2020 model the mean error is 15.5 levels and the largest difference between the two pictures 145 levels |
| Peak from the file, option off, against the model with the slider peak | 100 % of the flat samples inside the band, mean error 0.86 levels (PQ clip, 5929 samples) and 0.33 levels (HLG clip, 5836 samples); this is the old behaviour |
| Peak from the file, option on, against the model with MaxCLL as the peak | 100 % inside the band, mean error 0.86 and 0.31 levels; the picture equals the one made by typing that peak into the slider (largest difference 0 levels) |
| How much the peak from the file changes the picture | PQ clip, 900 nits from the file against 4000 on the slider: largest difference 1 level; HLG clip, 500 against 1000: 50 levels |
| Peak from the file on the processor conversion path | no change (largest difference 0 levels), as for the tone mapping itself |
| Frame time with four ramp layers at 960x540, software OpenGL, 40 frames per state | 24.9 ms without the colour stage, 29.3 ms with a 33 point LUT (+5.2 ms), 23.3 ms without again. The check only requires that the cost stays bounded; the numbers move by a few milliseconds from run to run. They are software numbers; no graphics card was used |
| Memory of the stage with a 33 point LUT at 960x540 | 2 289 222 bytes, equal to the plan |
| Linear light composition, one opaque ramp layer, at 960x540 | within 0 levels of the normal path (the decode and encode round trip through the 16 bit float picture is exact for 8 bit values) |
| Linear light composition, nine scenes against the processor model | largest difference 0 levels over the three channels, with Normal over Normal at 50 percent, a fade to 50 percent, Add, Add above white (clip, soft shoulder, filmic), Screen, Multiply and three mixed layers |
| What linear light changes in the picture (colours 51/153/204 and 102/51/153) | a fade to 50 percent over black 35/111/149 instead of 26/76/102; Normal over Normal at 50 percent 81/116/181 instead of 76/102/178; Add of a layer to itself 73/209/255 (clip), 66/192/255 (soft shoulder, white point 4) instead of 102/255/255 |
| Memory of linear light | two RGBA16F pictures: 8 294 400 bytes at 960x540, 33 177 600 bytes (31.6 MiB) at 1920x1080, equal to the plan (`linearComposeBytes`) and 0 after switching off |
| Frame time with four ramp layers (opacity 0.7, one Add), software OpenGL, 40 frames per state, whole program | 960x540: mean 19.8 ms without (p95 22.7, p99 22.7), 31.8 ms with linear light and clip (p95 34.8, p99 36.4), 34.5 ms with filmic (p95 38.4, p99 38.6), 22.5 ms without again. 1920x1080: 72.1 ms without (p95 89.6, p99 96.0), 131.7 ms clip (p95 146.1, p99 151.0), 139.8 ms filmic (p95 178.9, p99 184.7), 75.7 ms without again. These are processor times of a software renderer; no graphics card was used, and the graphics time and the use of graphics memory could not be measured on it |

The report of `--color-selftest --bench-out report.json` contains all of these as `checks`, `summary` and `benchmark`.

## Linear light composition

What it does, in the order of one picture: every layer is rendered as before into its 8 bit layer picture (its effects, scale, colours and the layer grade are unchanged). When that picture is read for the composition it is decoded with the sRGB curve to linear light (`pow((v + 0.055) / 1.055, 2.4)`, and also above 1.0, which the grade of a layer can produce with brightness, contrast or saturation; negative values become 0), multiplied by its alpha and blended into the float picture with the blend of its mode and its opacity:

| Mode | In linear light (`s` is the decoded colour times alpha) |
| --- | --- |
| Normal | `s * opacity + back * (1 - alpha * opacity)` |
| Add | `back + s * opacity` |
| Screen | `t = min(s * opacity, 1)`, `t + back * (1 - t)` |
| Multiply | `back * ((1 - alpha * opacity) + s * opacity)` |
| Subtract, Difference, Overlay and the other shader modes | computed by the same shader as before, but on the decoded values clamped to 0..1 and written without values above 1 (documented limit) |

Because a 16 bit float picture does not clamp, one pass at the end clamps the alpha, takes the colour out of the premultiplied form, and applies the choice for values above white: **Clip** cuts every channel at 1.0 and encodes with the sRGB curve; **Soft shoulder** and **Filmic** map the luminance (Rec. 709 weights) with the tone mapper of `toneMap` and the chosen white point (1.5 to 16 times white, 4 by default), scale the colour with the mapped luminance, divide by the largest channel if it is still above 1 so that the hue is kept, and encode. The processor model of the same steps is `compositeOnto` and `encodeForOutput` in `src/core/linear_compose.cpp`; `nvj_color_tests` checks it, and `--color-selftest` compares the real shaders with it.

What it changes: the look. A fade, an overlap and every Add, Screen and Multiply give a different picture than the normal blending, as the measured pixels above show. This is the point of the option, and it is why it is off by default and why `settings.json` holds the keys `linearCompose`, `linearTone` and `linearPeak` only when they are not the defaults.

What it does not change: the transition between decks, the mixer (crossfader, groups, A and B buses), the master transform, effects and grade, the colour stage, the outputs, NDI, Spout, the recorder and the video decoder. The picture that leaves the composition is 8 bit.

What it cannot do yet: keep values above white inside a layer (the layer pictures are 8 bit; an HDR video is tone mapped or clipped before it reaches the composition), blend the mixer and the transitions in linear light, and keep values above white after the composition (the master is 8 bit). A real HDR or 10 bit output is not built (see below).

## The path to the screen

`readDisplayPath` measures what the graphics card reports for the frame buffer of a window that is current (the main window and, when it is opened, every output window) and lists the platform extensions for pixel formats, float formats, sRGB frame buffers and colour spaces. The page does not call that a 10 bit or HDR output: a reported depth is the depth of the window's frame buffer, not what the cable, the screen or the projector does with it, and an extension in the list means the driver knows the word, not that a window with that format was made. `--color-selftest` also opens a hidden window that asks for 10 bits per channel and records what it got (`tenBitRequest`); on the virtual screen of the tests it got 8/8/8/8. NyrexVJ does not ask for a 10 bit or float window itself, because the context of the output windows is shared with the main window and nothing here could show that a different format keeps working on a real graphics card.

## Fallbacks

| Situation | What happens |
| --- | --- |
| The colour stage shader or the LUT texture cannot be made | the stage stays off, the picture is untouched, the settings show the reason |
| The `.cube` file is damaged, too big, 1D or has an unsafe name | refused with the reason and the line number; the stage has no LUT and does not change the picture |
| Strength 0 or no LUT chosen | the pass is skipped |
| The scratch target cannot be made (out of graphics memory) | the stage switches itself off and shows the reason |
| The linear light shaders cannot be made | the option stays off, the picture is the normal one, the settings show the reason |
| The two float pictures cannot be made (out of graphics memory, or no RGBA16F target) | linear light switches itself off for the rest of the session, the picture is the normal one, the settings show the reason; switching the option off and on again tries again |
| A mixed deck, or a route that needs part of the layer stack | that picture is made the normal way and counted as normal path |
| The picture size changes | the float pictures are made again at the new size when the next picture needs them |
| An unknown or damaged value in `settings.json` or a venue (`colorStage`, `colorLut`, `hdrTone`, `hdrPeakAuto`, `linearCompose`, `linearTone`, `linearPeak`, `display`) | read as the default; a `colorLut` that is not a safe file name is dropped |
| The video goes through the processor conversion or is a HAP video | no tone mapping, the picture is as before |
| The video is SDR | the option changes nothing (bit identical, tested) |
| The HDR video has no MaxCLL and no mastering display, or values that make no sense (zero, negative, not a number, above 10000 nits, a minimum above the maximum) | the peak stays the slider, with **Take peak and primaries from the video file** on or off; the status shows only what is valid |
| **Take peak and primaries from the video file** is on, but tone mapping is off, or the processor converts the video | nothing changes in the picture; the status still shows the metadata and says the video is shown without tone mapping |
| The FFmpeg that is loaded does not have `av_frame_get_side_data`, or the side data is smaller than the public structure | no metadata, the old behaviour |
| The display conversion is not wanted | choose Rec. 709 and sRGB, or press Reset display |

## Reproduce

```
cd build
ctest -R nvj_color_tests
ctest -R nvj_hdr_meta_tests
xvfb-run -a -s "-screen 0 1280x720x24" env LIBGL_ALWAYS_SOFTWARE=1 \
  ./NyrexVJ --fresh --no-update-check --no-welcome --color-selftest ../tests/data --bench-out color.json
xvfb-run -a -s "-screen 0 1280x720x24" env LIBGL_ALWAYS_SOFTWARE=1 \
  NYREXVJ_NDI_LIB=./fake_ndi.so ./NyrexVJ --fresh --no-update-check --no-welcome --output-selftest
```

`--color-selftest [FOLDER]` reads `test_hdr_pq.mp4`, `test_hdr_hlg.mp4`, `test_hdr_pq_meta.mp4`, `test_hdr_hlg_meta.mp4`, `test_hdr_pq_709.mp4` and `test_h264.mp4` from the folder (default `tests/data`). `nvj_hdr_meta_tests` reads the same three metadata clips through the real decoder and skips without FFmpeg (a failure when `NYREXVJ_REQUIRE_VIDEO` is set). The clips are 128x72 pixels and made with ffmpeg and x265, for example `ffmpeg -f lavfi -i testsrc2=size=128x36:rate=25:duration=1 ... -c:v libx265 -x265-params colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(40000000,50):max-cll=900,300:repeat-headers=1`; the brightness ramp in the top half is what lets the peak show in the picture. The JSON has the measured depths, the LUT and shader differences, the clip agreement and a `benchmark` block that says it was measured on software OpenGL.

## Not built and not claimed

- **10 bit output.** The master picture is 8 bit. A 10 bit video is converted to 8 bit; a 10 bit pixel format of the recorder holds an 8 bit picture. NDI is sent as 8 bit RGBX, Spout as the Spout library does it by default. A graphics card that offers a 10 bit window or an SDI card that takes 10 bit was not used and the program does not ask for it.
- **HDR output and HDR metadata written out.** Nothing is sent as PQ or HLG to a screen, NDI, Spout, the recorder or an SDI card, and no static or dynamic HDR metadata is written. The metadata of a video file is read and shown (see "HDR videos to SDR"), never passed on. HDR input is turned into SDR (if switched on) and shown as SDR.
- **A floating point master.** Node feedback, float routing and the optional linear light composition use RGBA16F; the composition result, the master and everything that leaves the program are 8 bit.
- **Colour management of the screen.** NyrexVJ does not read ICC profiles or the EDID of a screen; the display setting is chosen by hand.
- **Colour management of layers.** Layers are blended in the encoded sRGB values unless the optional linear light composition is on; it applies to the layers of a deck only (not to the mixer, the transitions or the video decoder) and changes the look.
- **LUTs per layer, per output or per slice, 1D tables, `.3dl` and `.look` files.** Per slice colour correction stays with the output colour controls.
- **A request for a 10 bit, float or HDR window.** Only measured and reported (see "The path to the screen"), not asked for.
- **Dolby Vision, HDR10+ and the BT.2020 10 and 12 bit transfer codes.** Not handled and not checked (KI-49).
- **Real hardware.** A real screen or projector with another gamut, a 10 bit or HDR chain, a capture card and a real graphics card were not used. The manual tests `M-COLOR-1` to `M-COLOR-4` and `M-LINEAR-1` to `M-LINEAR-3` in [TESTING.md](TESTING.md) describe how to try them.

## Open decisions

These four steps were not built, because each one changes how the program asks the system for a window, what it keeps in graphics memory or what it writes out, and none of them can be shown to work without a graphics card and a screen. [ADR 0111](adr/0111-hdr-metadata-from-the-video-file.md) lists the options and the open questions for the maintainer. Until that is decided, this page and KI-15, KI-16 and KI-32 describe the program as it is.

| Step | What it would be | What has to be decided or found out first |
| --- | --- | --- |
| 10 bit window request | An output window asks for 10 bits per channel, per output, opt in, with a fall back to 8 bit when the driver does not give it | Whether the program may ask at all (`glfwDefaultWindowHints` in the probe resets the context hints; a shared context with another pixel format can fail); what the Output page says when it got 8 bit. Without a float master a 10 bit window shows hardly more levels, so it must not be called a 10 bit output |
| Float master and 10 bit recorder | `out_`, the composition targets, the colour stage and the transition as RGBA16F (about 8 MiB more per 1080p picture), the recorder reading 16 bit and writing 10 bit | The memory and time cost on a real graphics card, whether every effect and every blend mode keeps its look, and whether old recordings may change |
| HDR output | PQ, HLG or scRGB to a screen, NDI, Spout, the recorder | The way: a GLFW fork with a float pixel format, an own window and context on Windows, a DXGI swap chain with the OpenGL interop, Wayland colour management. A real HDR screen is needed to try any of them |
| Linear light for the mixer, groups, A and B buses and transitions | The rest of the composition in linear light | About six more RGBA16F pictures (95 MiB at 1920x1080, 380 MiB at 3840x2160, arithmetic only), the look change for existing shows, and that custom shaders stay encoded |

One more question concerns what is built: the primaries rule of **Take peak and primaries from the video file** (a BT.709 file with the PQ curve is converted as BT.709) is the more correct one, but it changes the picture of such a file only when tone mapping and this option are both on, so that shows that exist keep their look. Whether it should be the default is for the maintainer to decide.
