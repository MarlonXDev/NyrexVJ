# ADR 0111: HDR metadata is read from the video file and shown, the peak and primaries from the file are an option, and the 10 bit and HDR output steps stay open decisions

- **Status:** Accepted for reading the HDR metadata of a video file (MaxCLL, MaxFALL, mastering display, primaries code), for showing it with the real state of the tone mapping, and for the optional setting `hdrPeakAuto` (off by default, written only when on). The four steps in "Open decisions" (a request for a 10 bit window, a float master with a 10 bit recorder, HDR output, linear light for the mixer and the transitions) are proposals for the maintainer and are **not** built and **not** accepted.
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [COLOR.md](../COLOR.md), [MEDIA.md](../MEDIA.md), [INTERFACES.md](../INTERFACES.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-8, KI-15, KI-16, KI-32, KI-49), [TESTING.md](../TESTING.md), [ADR 0046](0046-color-management.md), [ADR 0088](0088-optional-linear-light-composition-and-display-path-probe.md)

## Context
State of the working tree at 0.106.0, read in `src/core/color_model.*`, `src/media/video_decoder.cpp`, `src/media/ffmpeg_api.hpp`, `src/render/video_gpu.cpp`, `src/app/ui_video.cpp`, `src/app/ui_browser.cpp` and `tests/test_color.cpp`. The earlier decisions (ADR 0046, ADR 0088) delivered the part of "HDR and 10 bit" that a machine without a graphics card and a screen can show; this decision adds what is still checkable in the same way.

- **What was found.** The decoder looked at the transfer code and the matrix of a frame and nothing else: no side data, so no MaxCLL and no mastering display. The peak of the tone mapping was a slider (default 1000 nits) and the primaries were Rec. 2020 unless the code said Display P3, which means a BT.709 file with the PQ curve was converted with the wrong primaries. The Video monitor and the Library tooltip said "Shown without tone mapping" for every HDR video, also while the tone mapping was on and working. The curves had published reference points for PQ but none for HLG.
- **What was asked.** Read what the file says about its own light level, show it, let the conversion use it, keep everything as it was when the option is off, correct the false line, and write down honestly what of the rest (10 bit window, float master, HDR output, linear light for the whole show) is not built.
- **What cannot be shown here.** A graphics card, a 10 bit or HDR screen, Windows at run time, real camera or streaming files, a reference player.

### Function matrix (before and after)

| Function | Before | After | Code |
| --- | --- | --- | --- |
| Transfer, primaries code and matrix of a frame | read | unchanged | `src/media/video_decoder.cpp` |
| MaxCLL, MaxFALL, mastering display luminance and primaries | not read | read from the side data of the frame, judged by pure code | `readHdrSideData`, `src/core/hdr_metadata.cpp` |
| Peak of the tone mapping | slider only | slider, or MaxCLL / mastering maximum with `hdrPeakAuto` | `applyHdrMetadata`, `VideoGpu::beginConversion` |
| Primaries of the tone mapping | Rec. 2020, Display P3 for code 12 | the same by default; with `hdrPeakAuto` BT.709, BT.2020 and Display P3 by the code of the file | `hdrPrimariesFromCode` |
| Status text of an HDR video | "HDR video" and a fixed line "Shown without tone mapping" | headline `PQ, BT.2020, 900 nit`, the light level and mastering display lines, and one of three lines for what happens to the video | `src/app/ui_hdr.cpp`, `hdrHandling` |
| HLG reference point | none | signal 0.75 at 1000 nits is 203 nits within half a nit (BT.2408) | `tests/test_color.cpp` |
| 10 bit window request, float master, HDR output, linear light for the mixer | not built | not built, see "Open decisions" | none |

## Decision
1. **The side data is read through the FFmpeg that is loaded at run time, and nothing is assumed about the layout of `AVFrame`.** `av_frame_get_side_data` is one more function of the table in `src/media/ffmpeg_api.hpp`. The result is accepted only when its size is at least that of the public structures `AVMasteringDisplayMetadata` and `AVContentLightMetadata`, and is copied out with `memcpy`. A library without the function, or a frame without the data, gives "no metadata". The library is loaded by the major version of the headers the program was built with, so the two public structures match.
2. **The judging is pure code in `src/core/hdr_metadata.{hpp,cpp}`** and is unit tested without FFmpeg. Rationals are converted there; a zero denominator or a value that is not finite is "not present". The declared peak is MaxCLL when it is from 1 to 10000 nits, otherwise the maximum of the mastering display when it is from 1 to 10000 nits and above its minimum. The peak that the conversion uses is the declared peak limited to 400 to 10000 nits (the lower limit of the slider). MaxFALL is kept only from 1 to MaxCLL. Mastering primaries are kept only when all eight coordinates are between 0 and 1, and are classified as Rec. 709, Display P3 or Rec. 2020 within 0.01 (shown, not used).
3. **Reading costs almost nothing and happens only for HDR videos.** Only a frame whose transfer is PQ or HLG is asked for side data; the new value is stored (under the lock that the status already uses) only when it differs from the last one. An SDR video is never asked.
4. **Showing is always on; using is an option.** The status shows the numbers for every HDR video that has them. `HdrToSdr::followMetadata` (the setting `hdrPeakAuto`, default false, written to `settings.json` only when true) is the only thing that lets the numbers into the picture. With it off the function `VideoGpu::beginConversion` runs the code it ran before, so the picture is bit identical to the picture of the version before. The option does nothing while tone mapping is off, on the processor conversion path or for HAP videos, and the status says so.
5. **The primaries rule belongs to the same option.** With the option on, the code of the file decides: 1 is BT.709, 9 is BT.2020, 12 is Display P3, anything else keeps the old guess. This corrects the BT.709 with PQ case without changing a show that exists. `sanitized(HdrToSdr)` now keeps Rec. 709, because the model has to be able to describe that file.
6. **The line under "HDR video" is derived from the real state** (`hdrHandling(toneMapOn, routeKnown, graphicsCardConverts)`): shown without tone mapping because the option is off, tone mapped on the graphics card (with the peak and where it comes from), tone mapping on but converted by the processor and therefore flat, or nothing when the route is not known yet. The same function serves the Video monitor and the Library tooltip.
7. **The test clips are small and in the repository.** `test_hdr_pq_meta.mp4`, `test_hdr_hlg_meta.mp4` and `test_hdr_pq_709.mp4` are 128x72 pixels, one second, 10.8, 10.6 and 13.5 kB, made with ffmpeg and x265 with `master-display` and `max-cll` set by hand. The two metadata clips carry a brightness ramp because a flat picture shows no difference between two peaks.
8. **The HLG reference point is a test, not a feature.** BT.2408 puts reference white (signal 0.75) at 203 nits on a 1000 nit display; `nvj_color_tests` checks the decode against it.

## Alternatives considered
- **Read the side data array of `AVFrame` directly by field offset.** `AVFrame` is read directly elsewhere in the decoder, but the side data array and its element type are not needed for anything else, and a wrong offset would read garbage from a library that the program does not control at build time. Rejected for the function call with a size check.
- **Read the stream level data of the codec parameters.** It would need the layout of another structure (`AVCodecParameters`) for the same reason, and the frame level data follows the file when it changes in the middle. Not chosen.
- **Make taking the peak and the primaries from the file the default.** For PQ the 8 bit picture hardly changes (1 level between a 900 nit peak from the file and 4000 on the slider in the test clip), but for HLG the peak sets the system gamma and the picture changes strongly (50 levels between 500 and 1000), and a BT.709 file with PQ changes completely. A show that was tuned by eye would look different after an update. Not chosen; this is an open decision.
- **Change the primaries rule for everyone and keep the peak as an option.** Same objection for the BT.709 case. Not chosen.
- **Trust any MaxCLL.** Files with a wrong or zero value exist; the limits in Decision 2 and the option being off keep a bad number out of the picture by default.
- **Make the status line a setting-free fixed sentence again.** That is what was wrong.
- **Generate the test clips when the test runs.** It needs ffmpeg and x265 on the test machine; the clips are under 14 kB, so they are committed.

## Measured
Linux x86-64 container, two cores, software OpenGL (Mesa llvmpipe 4.5), a virtual screen, no graphics card, FFmpeg 8.1 libraries loaded, 2026-12-03, one run per row.

| What | Result |
| --- | --- |
| `nvj_color_tests` | 446 026 checks, 0 failed: the judging code with normal values, only a light level, only a mastering display, MaxCLL below 400, zero, negative, not-a-number, huge and inconsistent values, broken rationals, gamut classification, a fuzz of 20 000 random inputs, the model with BT.709 primaries, the handling decision, the settings key `hdrPeakAuto` with damaged and extreme input and the default staying out of the file, and the HLG reference points |
| `nvj_hdr_meta_tests` | 72 checks, 0 failed: the decoder reads MaxCLL 900, MaxFALL 300 and the mastering display of the PQ clip and MaxCLL 500, MaxFALL 200 of the HLG clip with the options of the graphics card path and of the processor path, reports the primaries code of the BT.709 clip without metadata, reports nothing for an SDR clip, and forgets the data when the next file is opened |
| `--color-selftest` | 78 checks, 0 failed with FFmpeg (51 with `NYREXVJ_NO_FFMPEG=1`, where the video checks are skipped) |
| The picture with the option off | the real shader matches the processor model with the slider peak on 100 % of the flat samples (mean error 0.86 levels for the PQ clip, 0.33 for the HLG clip); the code path is the one of before |
| The picture with the option on | the real shader matches the model with MaxCLL as the peak (mean error 0.86 and 0.31 levels); the picture equals the one made by typing that peak into the slider (0 levels) |
| What the peak from the file changes | PQ clip, 900 nits against 4000 on the slider: largest difference 1 level; HLG clip, 500 against 1000: 50 levels |
| BT.709 primaries with the PQ curve | off: converted as BT.2020 as before (0.14 levels against that model); on: matches the BT.709 model (0.14 levels); the two pictures differ by up to 145 levels and the BT.2020 model is 15.5 levels off for this clip |
| Processor conversion path | the option changes nothing (0 levels) |
| An SDR clip | bit identical with tone mapping on |
| Interface | the Clip window and the Settings page were looked at in a screenshot for tone mapping off, tone mapping on, the option on and the processor path; the table of the Video monitor and the Library tooltip were not seen in a screenshot (they compile and call the same function `drawHdrNote`) |

## Not tested
- A real graphics card: the shader was compared on software OpenGL only.
- Real HDR files from a camera, a streaming source or a mastering tool; the three clips were made with x265 and the numbers set by hand, so they prove that what x265 writes is read back, not that every real file is read right.
- Dolby Vision, HDR10+ dynamic data and the BT.2020 10 and 12 bit transfer codes (KI-49).
- A reference player or a measuring device (`M-COLOR-1` stays open), and a colour difference in dE; only differences in 8 bit levels are counted.
- Windows at run time and FFmpeg builds of another major version; the code has no Windows-only branch and the size check refuses a structure that is too small, but none of it was run.

## Consequences
- Positive: an HDR video says what it is and how bright it declares itself; the line about the tone mapping is true in every state; a BT.709 file with PQ can be converted with the right primaries; the HLG curve has a published reference point in the tests; nothing changes for anyone who does not switch the option on.
- Negative: a file with a wrong MaxCLL gets a wrong peak when the option is on; the option bundles two rules (peak and primaries) under a name that says only "peak" (`hdrPeakAuto`); the metadata clips are three more binary files in the repository (35 kB together).
- Neutral: `settings.json` gets the key `hdrPeakAuto` only when it is true, older programs ignore it, project and venue files do not contain it; one more FFmpeg function is resolved at load (a missing function is not an error); no library was added.

## Open decisions
For the maintainer. None of these was built; each can only be shown to work with hardware that is not available here, and the first, second and fourth change what the program asks for or keeps.

1. **A request for a 10 bit window (per output, opt in).** The proposal: a venue key written only when it differs from the default, the window hints set only around `glfwCreateWindow` and reset afterwards together with the context hints, a retry with the default when the driver refuses, a pure function from wanted and measured format to "active", "fell back to 8 bit" or "unknown", and a line on the Output page such as "asked for 10, got 8/8/8/8, the source stays 8 bit". Risks: the test probe calls `glfwDefaultWindowHints`, which drops the context hints of `main.cpp`; a shared context with another pixel format may fail; without a float master a 10 bit window shows hardly any more levels, so it must not be sold as a 10 bit output. ADR 0088 (open question 4) already names this an architecture decision. Question: may the program ask at all?
2. **A float master and a 10 bit recorder.** The proposal: `out_`, the composition targets, the colour stage and the transition as RGBA16F (about 8 MiB more per 1080p target), a recorder that reads 16 bit and writes 10 bit pixel formats, tests for more than 256 levels in a ramp, bit identical with the option off and a ProRes file decoded back. Questions: the cost on a real card, whether every effect and blend mode keeps its look, whether old recordings may change, and the recorder tag (it writes BT.709 as the transfer although the working picture is sRGB encoded; documented, not changed, because changing it alters every old recording).
3. **HDR output.** Options: a GLFW fork with a float pixel format (the upstream request is not merged), an own window and context on Windows, a DXGI swap chain with the OpenGL interop (`WGL_NV_DX_interop2`), Wayland colour management. Every option needs a real HDR screen to be tried, and the matching test in `tests/hardware/matrix.json` would have to say "device: open". KI-15 stays open.
4. **Linear light for the mixer, groups, A and B buses and transitions.** About six more RGBA16F pictures: 95 MiB at 1920x1080 and 380 MiB at 3840x2160 by arithmetic (not measured), only the built-in transitions, custom shaders stay encoded, and the look of existing shows changes. ADR 0088 (open questions 1 and 7).
5. **The default of `hdrPeakAuto`** and its name, since it also switches the primaries. Should the peak and the primaries of the file be the default, should the option be split in two, and should a project remember it?
