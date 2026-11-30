# ADR 0088: Optional composition of the layers in linear light with 16 bit float targets, and a probe of the depth and the extensions of every window

- **Status:** Accepted for an optional, experimental composition of the layers of a deck in linear light (off by default, nothing allocated while off) and for a measurement of the format of the main window and of every output window. A 10 bit output, an HDR output and HDR metadata are **not built** and not claimed: no 10 bit or HDR screen, capture device, real graphics card or Windows machine was available.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [COLOR.md](../COLOR.md), [OUTPUTS.md](../OUTPUTS.md), [INTERFACES.md](../INTERFACES.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-15, KI-32), [TESTING.md](../TESTING.md), [ADR 0046](0046-color-management.md), [ADR 0078](0078-ab-buses-groups-and-a-crossfader.md)
- **Issue:** [#208](https://github.com/MarlonXDev/NyrexVJ/issues/208)

## Context
- State at main `1c19c48` (0.93.0), as an inventory. The prompt names 0.78.0 as its base; the code was read again.
  - **VORHANDEN:** the colour model (transfer functions sRGB, gamma 2.2, 2.4, 2.6, linear, PQ, HLG; the primaries Rec. 709, Display P3, Rec. 2020 with matrices computed from the chromaticities), two tone mappers, gamut mapping, HDR to SDR for videos, the `.cube` LUT stage and the display conversion of an output (ADR 0046, `src/core/color_model.cpp`, `src/render/color_gpu.cpp`, `src/render/color_stage.cpp`); `RenderTarget::create` is RGBA8 and `createFloat` is RGBA16F (`src/render/gl_util.cpp`), the latter used for feedback buffers and float route captures.
  - **TEILWEISE:** the depth of the frame buffer was measured for the main window only (`measureDefaultFramebuffer`); output windows are created with the same default hints (`src/render/output_window.cpp`) but their depth was never read, and the page said so.
  - **FEHLEND:** a continuous optional linear float path (the layers were blended in the encoded 8 bit values into the two RGBA8 targets `compA_` and `compB_`, so an Add or Screen of bright layers clipped at 1.0 in every pass); a way to keep values above white until a tone mapping; a probe of the pixel formats, float formats, sRGB frame buffers and colour spaces that the driver lists.
  - **NICHT VERIFIZIERT:** 10 bit and HDR output on a real screen, HDR metadata, a real graphics card, Windows at run time.
- The prompt asks to check a continuous optional linear float path, transfer functions, primaries, tone mapping and the output of the OS and the driver, to leave SDR unchanged, to show test pictures and numerical references, and to claim a real 10 bit or HDR output only with a measurement.

### Function matrix (before and after)

| Function | Before (0.93.0) | After (0.94.0) | Code |
| --- | --- | --- | --- |
| Transfer functions, primaries, matrices | VORHANDEN | unchanged | `src/core/color_model.cpp` |
| Tone mapping and gamut mapping | VORHANDEN for HDR video to SDR only | the same `toneMap` is also used for the values above white of the linear composition | `src/core/color_model.cpp`, `src/core/linear_compose.cpp` |
| LUT and display conversion | VORHANDEN | unchanged | `src/render/color_stage.cpp` |
| Layers blended in linear light | FEHLEND | VORHANDEN as an option (off), for a deck that is not mixed | `Engine::renderDeck`, `compositeLayerLinear`, `kLinearCompositeBody`, `kLinearBlendMain` |
| Values above white kept until a tone mapping | FEHLEND | VORHANDEN in the float pictures of the composition: Clip, Soft shoulder, Filmic with a white point | `kLinearEncodeBody`, `encodeForOutput` |
| Float master picture, float outputs | FEHLEND | **not built**: the composition result, the master and everything that leaves the program are 8 bit (open question 2) | none |
| The mixer, groups, crossfader and transitions in linear light | FEHLEND | **not built**: they step aside to the normal path and are counted (open question 1) | `Engine::linearComposeStatus` |
| Depth of the main window | VORHANDEN | unchanged, now also in the report as `displayPath` | `readDisplayPath` |
| Depth of each output window | FEHLEND | VORHANDEN: measured when the window opens, shown for each output | `OutputWindow::displayPath`, `OutputManager::displayPath` |
| Pixel format, float format, sRGB frame buffer and colour space extensions | FEHLEND | VORHANDEN as a list; the page says that a listed extension is no proof of a 10 bit or HDR picture on a screen | `src/render/display_probe.cpp` |
| A window that asks for 10 bits per channel | FEHLEND | measured in the self test only (what the driver gave); NyrexVJ itself does not ask | `requestDisplayDepth` |
| 10 bit or HDR output, HDR metadata | FEHLEND | **not built, not claimed** | none |
| Settings | no key | `linearCompose`, `linearTone`, `linearPeak`, written only when not the default; an older program ignores them | `src/core/settings.cpp` |
| Tests | colour tests of 0.53.0 | `nvj_color_tests` (352 843 checks), `--color-selftest` (60 checks), `--output-selftest` (635 checks) | see Measured |

## Decision
1. **Linear composition is an option of the deck composition and nothing else.** `Engine::setLinearCompose` builds three small programs when the option is switched on; the two RGBA16F targets are made when the first picture needs them and follow the size of the composition. Switched off, the programs and the targets are destroyed and no pass runs: the picture is bit identical to a picture that never had the option, and the memory is 0 bytes (both measured).
2. **The decode is applied where a layer picture is read, not stored.** Layers still render into their 8 bit pictures with their effects and grade. When a layer picture is composited, `kLinearCompositeBody` decodes it with the extended sRGB curve (the same curve above 1.0, which a layer grade can produce; negative values become 0), multiplies by alpha and blends it with the fixed function blend of its mode on the float target. The reference formulas are in COLOR.md and in `compositeOnto`.
3. **One encode pass writes the 8 bit composition target.** It clamps the alpha, un-premultiplies, applies Clip, Soft shoulder or Filmic with a white point (1.5 to 16, default 4) on the Rec. 709 luminance, divides by the largest channel if it is still above 1 so that the hue is kept, and encodes with the sRGB curve. Everything after it (the master transform, effects and grade, the transition, the colour stage, the outputs, NDI, Spout, the recorder) is as before.
4. **The shader blend modes (Subtract and above) keep their clamps to 0..1.** They are computed by the same functions as before on the decoded values and cannot carry values above white. This is a limit that is written down, not hidden. Making each of them float-safe would need a decision on what Overlay, Difference and the others mean above 1.
5. **A frame that needs a partial stack or a mix is made the normal way and counted.** The crossfader, groups and the A and B buses (`mixIsActive`) have their own targets and passes (ADR 0078); a route that wants the picture of a group slot in the middle of the layer stack needs the 8 bit picture of that moment. Both are counted as `framesFallback` and shown, so a person can see why a frame was not made in linear light. No picture is ever wrong or skipped because of this.
6. **A failure leaves the normal picture.** If a shader or the float targets cannot be made, the option switches itself off for the session, the message is shown, and switching the option off and on tries again.
7. **The display path is measured and reported, not changed.** `readDisplayPath` reads the depth of the current frame buffer with the function that measured the main window and the platform extension list through `glfwExtensionSupported`. The result is stored for each output window when it is opened and shown on the Output page with the sentence that it is what the graphics card reports for the window and not what the screen shows. NyrexVJ does not ask for a 10 bit or float window: the output windows share their context with the main window, a different pixel format could break that sharing on some drivers, and nothing here can show the opposite on a real graphics card. The self test opens one hidden window with a request for 10 bits per channel and records what it got, as a measurement.
8. **No claim about 10 bit or HDR.** The verdict text is derived only from a measured depth (`displayPathVerdict`: "8 bit", "10 bit picture reported", "float picture reported") and is unit tested; an extension is never turned into a verdict.

## Alternatives considered
- **Make the master and the layer targets RGBA16F for everyone.** The cleanest linear pipeline, but it doubles the memory of every target, changes the look of every existing show, and touches the recorder, NDI, Spout and the outputs, which all expect 8 bit. Rejected as the first step; the option leaves them alone.
- **Use sRGB textures (`GL_SRGB8_ALPHA8`) so that the hardware decodes and encodes.** The stored precision stays 8 bit, so dark linear values would band, and the blending of an sRGB target is hardware dependent. Rejected.
- **Blend in linear light inside the fragment shader of each layer with 8 bit targets.** Needs a read of the destination in every layer (a second target and a copy per layer) and gives the banding of the previous point. Rejected.
- **A 10 bit or float window format for the main picture and the outputs** (WGL/GLX pixel format attributes, a DXGI swap chain for HDR on Windows, a vendor API). It needs a real card and a real screen to be shown to work, may break context sharing, and is an architecture decision for the maintainer. Not built.
- **Showing the extension list as "10 bit supported".** Rejected: a driver that lists a pixel format extension does not say that a window with that format was made, and a window with that format does not say what the cable, the screen or the projector does with it.
- **Float-safe versions of all blend modes.** See Decision 4.
- **Defaulting the option on.** It changes the look of every show. Rejected; open question 3.

## Measured
All values come from one shared Linux container with two processor cores, software OpenGL (Mesa llvmpipe 4.5), a virtual screen and no graphics card, one run per row. Frame times are processor times of the whole program on a software renderer; they say nothing about a graphics card, and the graphics time and the use of graphics memory could not be measured on it. The memory of the targets is exact (the plan equals what is held).

| What | Result |
| --- | --- |
| `nvj_color_tests` | 352 843 checks, 0 failed: names, the extended decode (curve, monotonic, above 1, negative and not-a-number), the encode for the three choices, the model of the composition in each blend mode, the settings keys with damaged and extreme values, and the verdict of the display path |
| `--color-selftest` | 60 checks, 0 failed (with FFmpeg, `NYREXVJ_REQUIRE_VIDEO=1`) |
| Off state | 0 bytes, no program; the picture after switching on and off is bit identical to the picture before (largest difference 0) |
| One opaque ramp layer | within 0 levels of the normal path |
| Nine scenes against the processor model | largest difference 0 levels: Normal over Normal at 50 percent, a fade to 50 percent, Add at 50 percent, Add above white with Clip, Soft shoulder and Filmic, Screen at 70 percent, Multiply at 60 percent, three mixed layers |
| What changes in the picture (layers 51/153/204 and 102/51/153) | fade to 50 percent: 35/111/149 with linear light, 26/76/102 normal; Normal over Normal at 50 percent 81/116/181 and 76/102/178; Add of a layer to itself 73/209/255 (Clip), 66/192/255 (Soft shoulder), 102/255/255 normal; the soft shoulder keeps the balance that clipping destroys |
| Fallback | with a layer on bus A the picture is bit identical to the normal path and the three pictures are counted as normal path; without a mix three of three pictures are counted as linear light |
| Memory | 8 294 400 bytes at 960x540, 33 177 600 bytes (31.6 MiB) at 1920x1080 (2 pictures of 8 bytes per pixel), equal to `linearComposeBytes`; 0 after switching off; the targets follow a change of the picture size |
| Frame time at 960x540 (4 layers, opacity 0.7, one Add, 40 frames per state) | without: mean 19.8 ms, p95 22.7, p99 22.7; linear light with Clip: 31.8 ms, p95 34.8, p99 36.4; with Filmic: 34.5 ms, p95 38.4, p99 38.6; without again 22.5 ms |
| Frame time at 1920x1080 (the same) | without: mean 72.1 ms, p95 89.6, p99 96.0; Clip: 131.7 ms, p95 146.1, p99 151.0; Filmic: 139.8 ms, p95 178.9, p99 184.7; without again 75.7 ms |
| Window format | main window and an output window 8/8/8/8 bit; a hidden window that asked for 10 bits per channel got 8/8/8/8 bit; the driver lists the pixel format, float format and sRGB frame buffer extensions and no colour space extension |
| Whole suite | `ctest` 97 of 97 passed; `--output-selftest` 635 checks, 0 failed |

The cost on the software renderer is large (about 60 ms more per picture at 1920x1080 with four layers) because every blend reads and writes a 64 bit pixel. Whether a real graphics card needs a few tenths of a millisecond or more for the same work was not measured and is the first thing `M-LINEAR-1` has to show.

## Not tested
- A real graphics card: the frame time, the graphics time, p95 and p99 on hardware, and the graphics memory in use (VRAM). Only the size of the targets is known exactly.
- A 10 bit or HDR screen, a projector, a capture card, a cable, and any driver that offers a 10 bit or float window; every reported format here is 8 bit on a virtual screen.
- Windows at run time (the code has no Windows-only branch, but nothing of it was run on Windows before the continuous build of the pull request).
- The look on a real screen: the model proves that the pictures are what the formulas say, not that the result is better for a show.
- Linear composition together with the optical flow, the 3D scenes, the video decoder and the feedback effects at the same time in a long run (the soak test was not repeated with the option on).
- Several output windows with different graphics cards.

## Consequences
- Positive: a person can compose in linear light and choose how values above white are brought back, with the look that Add, Screen and fades have in real light; the option can be switched on during a show without a restart and off again with a bit identical result; nothing changes for anyone who does not switch it on; the Output page now says what each window really got instead of "unknown".
- Negative: the option costs two more pictures of graphics memory and, on the software renderer, about 60 percent more frame time; the shader blend modes, the mixer and the transitions are not in linear light, so the look inside one show can mix two behaviours; a show built with the option on looks different when it is off.
- Neutral: the settings keys are ignored by older programs; project files do not contain them; the release files, the packages and the updater do not change; no library was added.

## Open questions
1. **Mixer, groups, crossfader and transitions in linear light.** Should they be made float too (more memory, the same code twice), or is the deck composition enough?
2. **A float master picture** (and a conversion to 8 bit only at the outputs, NDI, Spout and the recorder). Memory, the recorder and 10 bit pixel formats (ProRes holds an 8 bit picture today), and every consumer of the master are affected.
3. **Defaults.** Should linear composition ever be the default for new projects, and should a project remember it (it changes the look, so it may belong to the project and not to the program settings)?
4. **A request for a 10 bit or float window format, HDR metadata, and the way an HDR picture reaches a Windows screen.** This needs a decision on the technique (pixel format attributes, a DXGI swap chain, a vendor interface), a real graphics card, a real 10 bit or HDR screen and a measuring device; `M-LINEAR-2` describes the test.
5. **The white point.** Is 4 a good start value and 1.5 to 16 the right range?
6. **Limits of the budget.** The targets are not part of the output memory budget (`drawOutputBudget`); whether they should be, and what the limit for VRAM is, needs a real card.
7. **Float-safe shader blend modes.** What should Difference, Overlay and the other modes do with values above 1?
