# ADR 0143: Chroma Key and Edge Mask as the last effects of the library, an exact fade by time for Trails and Hue Feedback behind a switch that is off, a measured table of the feedback effects against the frame rate, a Slit Scan check at full size, and the Resolume comparison with depth effects and plug-in formats left unbuilt

- **Status:** Accepted for the two mask effects, the switch **Exact fade by time** (off by default), the tests and the documents (prompt 14 of block 8, KI-33, KI-57, KI-66). **No depth effect, no FFGL, VST3 or CLAP code was built.** Nothing was run on a graphics card, on Windows or with a Resolume program; every number is from Mesa llvmpipe, a software renderer, and says what the code does, not what a card does.
- **Date:** 2026-12-04
- **Owners:** Maintainers (pending assignment)
- **Related:** [EFFECT_CATALOG.md](../EFFECT_CATALOG.md), [EFFECT_PLUGIN_FORMATS.md](../EFFECT_PLUGIN_FORMATS.md), [PERFORMANCE.md](../PERFORMANCE.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-33, KI-57, KI-66, KI-67), [ADR 0060](0060-gpu-feedback-lab-budget-pool-freeze-reset-and-feedback-effects.md), [ADR 0086](0086-optional-local-ai-model-for-person-segmentation.md), [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md), [ADR 0118](0118-media-failures-time-based-trails-and-effect-bound-feedback.md), [ADR 0119](0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md), [ADR 0120](0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md), [ADR 0127](0127-fades-quality-measure-and-ghost-removal.md), [ADR 0128](0128-frame-rate-independence-proof-performance-matrix-program-and-open-decisions.md), [ADR 0129](0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md), [ADR 0136](0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md)

## Context

The task was to compare the effect list with what Resolume documents in public, to build what can be checked here, to test the feedback effects against the frame rate with long frames, to check Slit Scan at the full picture size, and to write down what the three plug-in formats FFGL, VST3 and CLAP would mean. The rules were: no duplicate of Vibrance, Smooth Transform, Slit Scan, Channel Mask or Person Cutout, new effects only at the end of the library (the name and the position of the parameters are the file format), nothing reported as passed that did not run, nothing built that cannot be tested.

No complete list of the Resolume effects could be read. The sources of the comparison, the pages read and the day they were read (2026-12-04) are in [EFFECT_CATALOG.md](../EFFECT_CATALOG.md); a function that no public page describes is listed as "not verified".

## Findings (status matrix, source of the state at 0.111.0)

- **Existed and was verified, not rebuilt:** Vibrance, Channel Mask, Slit Scan, Smooth Transform ([ADR 0119](0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md)), Person Key and Person Cutout ([ADR 0127](0127-fades-quality-measure-and-ghost-removal.md)), the fade by time of Trails and Hue Feedback behind `feedbackRateIndependent` ([ADR 0118](0118-media-failures-time-based-trails-and-effect-bound-feedback.md)) with its proof at ten frame rates and pacings ([ADR 0128](0128-frame-rate-independence-proof-performance-matrix-program-and-open-decisions.md)), the premultiplied alpha rules and the standard end of an effect shader ([ADR 0129](0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md)).
- **Partly there:** a colour key (Person Key puts the person on a backdrop colour, Channel Mask cuts by the brightness or one channel of the picture, but no effect cuts by a chosen hue), and a mask from the edges of the picture; the time based feedback effects were measured only for gaps of up to the clamp of 0.1 s per frame and only for Trails and Hue Feedback.
- **Missing:** an effect that cuts by hue; an effect that keeps only the edges; a table that says for each feedback effect whether it fades by time or by frame, with numbers for 30, 60 and 144 frames per second and for a frame of 0.1 to 0.5 s; a Slit Scan check at 1080p and 4K with the default budget and a memory number; a reading of the plug-in formats.
- **Not buildable here:** depth effects (see below) and anything that loads a file into an effect slot (Strokes with a brush picture, a LUT effect), because a file in an effect slot changes the file format.

## Decision

1. **Two effects are appended after Person Cutout** (the 91st and 92nd effect, no earlier effect moves, no preset changes):
   - **Chroma Key** (Hue 0.33, Tolerance 0.40, Softness 0.20, Invert 0.00). The key colour is taken from the hue at full saturation. The picture is judged in the colour plane (the two colour differences, weighted like the video colour space), so a dark and a bright green are at the same distance from the key; the distance is cut with a smooth step from tolerance minus softness to tolerance plus softness. Invert keeps only the keyed colours. The premultiplied picture is divided by its alpha before it is judged and multiplied by the mask afterwards, so a half transparent red is cut or kept by its colour, not by its dimmed value. No spill removal and no edge clean-up.
   - **Edge Mask** (Threshold 0.25, Softness 0.30, Width 0.30, Invert 0.00). A Sobel filter on the brightness of the eight neighbours; the picture shows only where the edge is above the threshold. The distance of the neighbours is scaled with the picture height so that the width of an edge looks the same at 540p, 1080p and 4K.
   - Both write their own alpha (`writesAlpha`), like Channel Mask, Slit Scan and Person Cutout: the output is the premultiplied picture times the mask, so the layers below show through. Opacity and blend of the effect are applied as for every effect. Both need no second picture, no file and no model.
2. **Exact fade by time** (`feedbackExactFade`, Settings, Performance, Feedback, off by default, written to `settings.json` only when on, only active when the fade by time is on): for the two programs of Trails and Hue Feedback that fade by time, the frame time handed to the fade is the real step of the show clock up to 0.5 s instead of the clamp of 0.1 s, and the rounding to the 8 bit buffer uses a small noise at every rate (the plain fade by time uses it only above 60 frames per second). The geometry (zoom, rotation) and the add term keep the clamped time, so a hitch does not throw the picture. With the switch off the factor is clamped to the old range and the rounding is the old one. With the switch on and the fade by time off the original Trails is unchanged: 0 of 2,073,600 values (960 x 540 pixels, four bytes each) differ from the picture with the switch off.
3. **Nothing was changed for Time Echo, Motion Smear, Feedback Transform, Accumulate and Slit Scan.** They already fade or move by time. The measurement shows the same clamp for them (a frame of 0.5 s counts as 0.1 s), which is recorded in KI-66; an exact variant for them is an open decision, because their half life and their distance terms use the same time value and a change would move the picture, not only the length of the trail.
4. **Slit Scan was checked, not changed:** at the default budget of 256 MB the feedback picture has the full size at 1080p and at 4K, no half tone appears, and the effect scrolls in whole pixels. KI-57 is rewritten from these numbers.
5. **Depth effects are not built.** The scene player has a depth buffer but only as a renderbuffer of the scene pass, not as a texture of a layer; the person mask is a matte, not a depth; the model reader ([ADR 0086](0086-optional-local-ai-model-for-person-segmentation.md)) runs 12 operator types and no depth network is part of the program. Image Terrain, Relief Light, Tilt Shift and Parallax Stack use the brightness as height, which is not depth, and they are not presented as depth effects.
6. **FFGL, VST3 and CLAP are written down, not built.** [EFFECT_PLUGIN_FORMATS.md](../EFFECT_PLUGIN_FORMATS.md) lists, with the page and the day each source was read, the licence as the page states it, the API and platform limits that a source gives, what a host would have to do and what stays open. It is not legal advice, and no SDK, header or code was added.
7. **Tests.** The tests of 0.112.0 are in `NyrexVJ --shader-selftest` (section `effect-completeness`, `NYREXVJ_SHADER_ONLY=effect-completeness`; with `NYREXVJ_SHADER_HEAVY=1` the table adds the gaps 0.1 and 0.25 s and the tail of three seconds) and in `nvj_effect_catalog_tests`, `nvj_feedback_tests`; the selftest compares both effects with a CPU reference computed from the same picture and the same formulas, at 540p, 1080p and 4K, with alpha, with the master chain, at 30, 60 and 144 frames per second and after a frame of 0.5 s.

## Alternatives considered

- **A full chroma keyer with spill suppression, edge feather and a key from a picked pixel.** More options than any public page could be compared with; every extra option is one more parameter of an effect that has four, and an eyedropper needs a picture in the interface that was not looked at. Left for a later request.
- **A mask from a second layer (the Mask of Resolume) or a Mask Blend.** Needs a second picture in the effect slot, which the chain has no place for ([ADR 0119](0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md)).
- **Make the exact fade the default.** It changes the picture of every show that uses Trails or Hue Feedback with the fade by time, at 60 frames per second too (largest difference 4 levels in the test with zoom and rotation). Off, as every earlier switch of this kind.
- **Raise the clamp of 0.1 s for every effect.** The clamp protects the geometry, the particles and the generators from a jump after a hitch. Only the fade of the two programs was released.
- **A depth effect from the brightness of the picture, called Depth Blur or Depth Displace.** It would look like an effect Resolume names and would not be what Resolume does. Rejected as a false claim.
- **Write an FFGL host as a trial.** A plug-in that draws with OpenGL collides with the rules of the plug-in system ([ADR 0136](0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md)); nothing could be run against a real FFGL plug-in here.

## Consequences

- The library has **92 effects**. A preset that holds an effect by name and position loads as before; an older program that meets Chroma Key or Edge Mask in a preset treats it as an unknown effect, like every effect added at the end earlier.
- A show that wants the trail of Trails or Hue Feedback to follow the clock at every rate, also after a long frame, can switch the exact fade on. The cost is a different picture (see the numbers), a stochastic rounding that moves the grey of the tail by up to one level from frame to frame, and a program that is not the one that was proven at ten pacings; the proof was repeated for the exact fade only at 30, 60 and 144 frames per second and with gaps of 0.1 to 0.5 s.
- KI-33, KI-57 and KI-66 are rewritten from the numbers below. KI-67 (which effects fill a transparent area) names 90 effects; the two new effects write their own alpha and keep or cut the transparent area by their mask, so its counts were not redone.
- Both new effects add no pass and no picture: Chroma Key reads the layer picture once, Edge Mask nine times. Over three runs on llvmpipe, with other work running on the machine, Chroma Key took 18 to 60 ms per frame at 540p and 278 to 538 ms at 4K, Edge Mask 19 to 52 ms at 540p, 88 to 104 ms at 1080p and 366 to 513 ms at 4K; that shows that they run and how much the load of the machine moves the number, and the timing of a graphics card is not known.

## Numbers

All values are the mean of a block of 41 x 41 pixels of the 8 bit picture after a cut from grey 204 (Hue Feedback: 255) to black, one second after the cut unless stated. "Clock" is the value the exponential of the clock gives. "Clamp" is what a model that counts every frame as at most 0.1 s gives; the measured values lie within 0.6 levels of that model for Time Echo, Motion Smear, Feedback Transform and Accumulate, within 2.6 for Trails and within 3.0 for Hue Feedback. Run on llvmpipe at 960 x 540.

| Effect | Fades | 30 / 60 / 144 fps, no gap | One frame of 0.1 s | One frame of 0.25 s | One frame of 0.5 s | Clock |
|---|---|---|---|---|---|---|
| Time Echo | by time | 102 / 102 / 102 | 102 | 112 to 113 | 135 | 102 |
| Motion Smear | by time | 102 / 102 / 102 | 102 | 112 to 113 | 134 | 102 |
| Feedback Transform | by time | 102 / 102 / 102 | 102 | 112 to 113 | 135 | 102 |
| Accumulate | by time | 102 / 102 / 102 | 102 | 112 to 113 | 135 | 102 |
| Trails, switch off | by frame | 131 / 85 / 33 | 135 / 90 / 33 | 143 / 99 / 36 | 159 / 129 / 72 | 82 |
| Trails, fade by time | by time | 81 / 85 / 82 | 81 / 85 / 82 | 93 / 94 / 94 | 118 / 119 / 119 | 82 |
| Trails, exact fade | by time | 82 / 82 / 83 | 82 / 82 / 82 | 81 / 82 / 82 | 82 / 82 / 82 | 82 |
| Hue Feedback, switch off | by frame | 149 / 85 / 27 | 155 / 95 / 27 | 167 / 113 / 35 | 191 / 146 / 71 | 86 |
| Hue Feedback, fade by time | by time | 86 / 85 / 86 | 86 / 86 / 86 | 99 / 104 / 101 | 133 / 134 / 133 | 86 |
| Hue Feedback, exact fade | by time | 86 / 86 / 86 | 86 / 86 / 86 | 84 / 86 / 86 | 86 / 86 / 86 | 86 |

Three seconds after the cut, where the 8 bit buffer decides (the clock gives 13.4 for Trails and 9.7 for Hue Feedback): Trails with the fade by time 16 / 33 / 13 at 30 / 60 / 144 frames per second, with the exact fade 13 / 13 / 14; Hue Feedback with the fade by time 14 / 27 / 10, with the exact fade 10 / 10 / 10. The picture of the exact fade against the plain fade by time (Trails with zoom and rotation, 20 frames of a bar and 40 of black at 60 frames per second): 1,264,437 of 2,073,600 values (960 x 540 pixels, four bytes each) differ, largest difference 4 levels.

Chroma Key and Edge Mask against the CPU reference: 0 sample pixels more than 4 levels off in every case (largest difference 1 level), 10,336 sample pixels at 540p and 2,268 at 4K for Chroma Key, 20,437 at 540p, 7,232 at 1080p and 2,268 at 4K for Edge Mask; the picture is the same (0 values differ) at 30, 60 and 144 frames per second and after a frame of 0.5 s; no OpenGL error at 540p, 1080p and 4K.

Slit Scan at the default budget of 256 MB: the feedback picture is 8,294,400 bytes at 1920 x 1080 and 33,177,600 bytes at 3840 x 2160, exactly width times height times four, with 0 reduced and 0 refused buffers, 0 columns with a half tone and 21 (1080p) and 9 (4K) sharp edges in three rows; the program held 714 to 868 MB of memory at 1080p and 806 to 931 MB at 4K in the runs, and 45 to 143 ms (1080p) and 260 to 566 ms (4K) per frame on llvmpipe, with other work running on the machine.

## Open decisions and what is not done

1. Whether the exact fade should be on by default (it changes the picture of existing shows slightly), and whether it should reach Time Echo, Motion Smear, Feedback Transform and Accumulate (a frame of 0.5 s leaves them at 135 where the clock says 102).
2. The options of Resolume's Chroma Key and of its Mask Blend were not read; "present, options not compared" in the catalog means exactly that.
3. Depth effects need a depth source that does not exist here: a depth texture of the scene player, or a depth network that the model reader can run (a MatMul, Softmax or grouped convolution would have to be added to it). The maintainers have to decide whether either is wanted.
4. Strokes (a brush picture) and an effect that loads a LUT file need a file reference in the effect slot, a change of the file format.
5. FFGL, VST3 and CLAP: whether any is hosted, which first, and who reads the licence texts. See the list in [EFFECT_PLUGIN_FORMATS.md](../EFFECT_PLUGIN_FORMATS.md).
6. The performance matrix (`--soak`, [ADR 0128](0128-frame-rate-independence-proof-performance-matrix-program-and-open-decisions.md)) has a scenario for the fade by time and none for the exact fade, because the soak builds its own engine and never reads the setting; a cell with the exact fade needs a new scenario.
7. Everything on a graphics card: frame time of the two new effects at 4K, the exact fade at 144 Hz, the memory of the feedback pictures from the driver, Slit Scan on a card with little memory.

## Validation

- `NyrexVJ --shader-selftest` with `NYREXVJ_SHADER_ONLY=effect-completeness`, own `TMPDIR` and `NYREXVJ_DATA_DIR`, under `xvfb-run` with `LIBGL_ALWAYS_SOFTWARE=1`: 43 checks, 0 failed (about 110 s); with `NYREXVJ_SHADER_HEAVY=1`: 45 checks, 0 failed (about 264 s). The full self test and the full interface test were not run by this task.
- `NyrexVJ --check-shaders`: all shaders compiled.
- `nvj_effect_catalog_tests` (2,685 checks), `nvj_feedback_tests` (4,663), `nvj_fade_independence_tests` (2,686), `nvj_i18n_tests` (285,520), `nvj_tests` (22,197) and the related `nvj_alpha3d_tests`, `nvj_creative_tests`, `nvj_transform_tests`, `nvj_edit_clipboard_tests`, `nvj_show_workflow_tests`, `nvj_resoport_effects_tests`, `nvj_compat_formats_tests` and `nvj_plugin_tests`: all passed.
- Not run: any graphics card, Windows, the interface (the new switch and its tooltip were not seen on a screen), a Resolume program, a real FFGL, VST3 or CLAP plug-in.
