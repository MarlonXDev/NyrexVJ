# Effect and source catalog

This page lists every effect and every built-in source of NyrexVJ and compares the function areas with what Resolume documents publicly. The two inventory tables at the end are checked against the program by `nvj_effect_catalog_tests`: a renamed, added or removed effect or source, a changed parameter or a changed default fails the test until this page is updated.

It is a comparison of functions, not of pictures. NyrexVJ has its own shaders. No shader, preset or file of Resolume is used, and nothing here claims that a NyrexVJ effect looks like the effect of the same or a similar name somewhere else.

Counts at version 0.137.0: **237 effects** and **271 built-in source entries** (162 generators, 9 built-in 3D mesh scenes, 9 particle sources, 20 live inputs and 71 route and feedback sources). Files you add yourself (images, videos, shader files, ISF filters, node graphs, text clips, models, audio) come on top and are not part of this list.

## Controls every effect has

- **Bypass.** The on and off switch of the effect. It has a control target `fx/N/enable`, so it can be played from MIDI, OSC, the API and the timeline.
- **Opacity** and **Blend**, new in 0.98.0. Opacity (0 to 1, default 1) says how much of the effect shows over the picture before it. Blend (16 modes, the layer blend modes up to Difference I, default Normal) says how the effect is laid over that picture before opacity is applied. Opacity has the control target `fx/N/opacity`. Both are done inside the shader of the effect: there is no extra render pass and no extra picture. For the three transform effects (Transform, Slice Transform and Smooth Transform) the moved picture is mixed with the picture before it, which takes one more pass, and only while the opacity is below 1 or the blend is not Normal ([TRANSFORM.md](TRANSFORM.md)).
- **Audio reaction.** Parameter mode moves one parameter with a band, Gate mode lets the effect show only while the band is loud. Gate and opacity multiply.
- **Up to sixteen parameters** (most effects have four, the transform effects eight, Smooth Transform nine), each from 0 to 1 with a default, and a right click that sets the default. Each has a control target, `fx/N/param/1` to `param/16`.
- **Copy and paste** of a single effect (clipboard text, since 0.96.0), and chains: a whole chain is saved as a `.nyxchain` file and can be loaded into any layer, group or the master.

## Limits

The test enforces these for the built-in effects:

- the name is not empty and unique,
- at most sixteen parameters, filled from the first slot without gaps,
- every parameter has a non-empty name, unique within the effect, and a default between 0 and 1,
- an effect marked as feedback holds one picture per slot, which is released when it is not needed (see [PERFORMANCE.md](PERFORMANCE.md)),
- the three transform effects are the only ones with a transform kind,
- the effects with the `alpha` flag in the effect table (Channel Mask, Slit Scan, Person Cutout, Chroma Key and Edge Mask among them, Drop Shadow since 0.129.0) are the only ones that write their own alpha, and every other effect keeps the standard end of the shader unchanged.

User-made ISF filters and node graph effects follow their own limits (see [SHADERS.md](SHADERS.md) and [NODES.md](NODES.md)).

**Flashing light.** `Most flashes per second` of the Strobe effect and of the Strobe clip counts for all Strobes that reach the output together, in any running second (`src/core/strobe_budget.hpp`). It is 3 for a new Strobe, 0 switches it off, and an effect saved before 0.137.0 loads with 0. It does not cover other effects that flash (`Beat Flash`, `Flicker`, `Kick Pulse`), the Gate of the audio reaction, videos, shaders, transitions and lights. `nvj_strobe_tests` checks the count, `NYREXVJ_SHADER_ONLY=strobe NyrexVJ --shader-selftest` measures it in the picture of the real engine.

## GPU cost

Measured on the build server (Linux, 2 cores, Mesa llvmpipe, a software renderer, no graphics card), so the numbers show the size of the change and not what a graphics card does. Every figure is from one or two runs, and the run to run spread of this machine is about 1.5 ms for a single effect and 5 ms for a whole frame at 960 x 540.

- **No extra pass and no extra picture.** Opacity is a number that the effect shader already multiplied in, and the blend is a function call at the end of the same shader. The estimated graphics memory of the heavy test project is 18,892,128 bytes with the old build, with the new build and with Soft Light at 50 % on every effect.
- **Unchanged effects cost the same.** `NyrexVJ --bench-shaders 40` at 1920 x 1080, all 85 effects, old and new build one after the other: the median of the ratio of the effect times is 1.005 and the mean 0.992, the sum of all effect times 3,379 ms against 3,325 ms. The single differences go both ways (Glow 6.6 ms faster, Frosted Glass 15.4 ms slower on a 223 ms effect), which is the spread of the machine.
- **The four effects of 0.108.0.** `NyrexVJ --bench-shaders 20 --resolution 0`, 960 x 540, one run on the same machine while other work ran on it: Vibrance 7.6 ms, Channel Mask 4.7 ms, Slit Scan 5.9 ms (one feedback picture, no extra pass) and Smooth Transform 0.0 ms, because neutral values draw no pass; the same run gives Invert 6.0 ms, Trails 5.8 ms, Time Echo 12.2 ms and a median of 8.5 ms for all 89 effects. Moving values cost one transform pass, which was not measured. These numbers say nothing about a graphics card.
- **A blend costs a little on a processor renderer.** Invert at 1920 x 1080, a 10 to 11 ms effect: Normal 11.8 ms, Normal at 50 % opacity 12.2 ms, Add 13.3 ms, Multiply 14.2 ms, Color Dodge 15.5 ms, Soft Light 17.3 ms, Soft Light at 50 % 15.9 ms. Opacity alone does not show above the spread. A blend adds about 1.5 to 5.5 ms, the most for the modes with the most arithmetic. On a graphics card the branch on one value for the whole picture is far cheaper, but that was not measured.
- **A whole chain.** Project `Bench Heavy Chain` (five effects), `--bench-comp 300`, 960 x 540, two runs each. Graphics time per frame, average, p95 and p99:

| Build | Run 1 | Run 2 |
| --- | --- | --- |
| 0.97.0, effects as they are | 163.5 / 185.7 / 202.3 ms | 158.9 / 173.5 / 193.1 ms |
| 0.98.0, effects as they are | 158.2 / 177.7 / 200.4 ms | 156.6 / 171.9 / 187.7 ms |
| 0.98.0, Soft Light at 50 % on all five | 160.4 / 179.9 / 191.3 ms | 163.9 / 182.2 / 200.5 ms |

The new build with the defaults is not slower than the old one. Five blended effects add 2 to 7 ms on average, which is about the spread of two runs of the same build.

Not measured: a graphics card (time, p95 and p99 per effect, and video memory read from the driver), the processor use of a long show, and the cost at 4K. M-FX-2 in [TESTING.md](TESTING.md) asks for them.

## Feedback effects and the frame rate

The seven effects that keep a picture of the frame before (the flag *feedback* in the table below) do not all measure time the same way. This table was measured on 2026-12-04 by `NyrexVJ --shader-selftest` (section `effect-completeness`, with `NYREXVJ_SHADER_HEAVY=1` for the gaps of 0.1 and 0.25 s) on Linux with Mesa llvmpipe, a software renderer, at 960 x 540, as the mean of a block of 41 x 41 pixels one second after a cut from a grey of 204 (Hue Feedback from 255) to black. "Clock" is the value that real seconds give. Nothing was measured on a graphics card, and the numbers say nothing about one. The reasons and the decisions are in [ADR 0143](adr/0143-chroma-key-edge-mask-exact-fade-and-the-resolume-comparison.md), the open points in KI-33 and KI-66 of [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

| Effect | Fades or moves by | Switch | 30 / 60 / 144 fps, steady | One frame of 0.5 s inside the second | Clock |
|---|---|---|---|---|---|
| Trails | a number per frame | none, this is the original | 131 / 85 / 33 | 159 / 129 / 72 | 82 |
| Trails with **Trails and Hue Feedback fade by time** | real seconds, a frame counts as at most 0.1 s | Settings, Performance, Feedback | 81 / 85 / 82 | 118 / 119 / 119 | 82 |
| Trails with the fade by time and **Exact fade by time** | real seconds, a frame counts up to 0.5 s, rounding with noise at every rate | the same, and Exact fade by time | 82 / 82 / 83 | 82 / 82 / 82 | 82 |
| Hue Feedback | a number per frame | none, this is the original | 149 / 85 / 27 | 191 / 146 / 71 | 86 |
| Hue Feedback with the fade by time | real seconds, a frame counts as at most 0.1 s | the same as Trails | 86 / 85 / 86 | 133 / 134 / 133 | 86 |
| Hue Feedback with the fade by time and the exact fade | real seconds, a frame counts up to 0.5 s | the same as Trails | 86 / 86 / 86 | 86 / 86 / 86 | 86 |
| Time Echo | real seconds (half-life), a frame counts as at most 0.1 s | none | 102 / 102 / 102 | 135 / 135 / 135 | 102 |
| Motion Smear | real seconds (half-life), a frame counts as at most 0.1 s | none | 102 / 102 / 102 | 134 / 134 / 134 | 102 |
| Feedback Transform | real seconds (half-life), a frame counts as at most 0.1 s | none | 102 / 102 / 102 | 135 / 135 / 135 | 102 |
| Accumulate | real seconds (exposure window), a frame counts as at most 0.1 s | none | 102 / 102 / 102 | 135 / 135 / 135 | 102 |
| Slit Scan | whole pixels from the show clock, a frame counts as at most 0.1 s (the scroll of a longer frame is cut) | none | the same distance after one second at every rate (`slit_scan_same_distance_at_30_60_144_fps`: the columns covered after one second differ by at most 4) | not measured | a distance, not a level |

Gaps of 0.1 and 0.25 s: for a frame of 0.1 s every time based effect and Trails and Hue Feedback with the fade by time stay on the values of the steady column (102, 81 to 85 and 86); for a frame of 0.25 s Time Echo, Motion Smear, Feedback Transform and Accumulate show 112 to 113, Trails with the fade by time 93 to 94 (the exact fade 81 to 82) and Hue Feedback with the fade by time 99 to 104 (the exact fade 84 to 86). The original Trails and Hue Feedback show 135 / 90 / 33 and 155 / 95 / 27 after a frame of 0.1 s and 143 / 99 / 36 and 167 / 113 / 35 after a frame of 0.25 s. The measured values lie within 0.6 levels of a model that counts every frame as at most 0.1 s for the first four effects, within 2.6 levels for Trails and within 3.0 for Hue Feedback; with the exact fade the largest distance from the clock is 0.62 levels (Trails) and 0.51 levels (Hue Feedback).

Three seconds after the cut, where the 8 bit buffer decides (the clock gives 13.4 for Trails and 9.7 for Hue Feedback): Trails with the fade by time 16 / 33 / 13, with the exact fade 13 / 13 / 14; Hue Feedback with the fade by time 14 / 27 / 10, with the exact fade 10 / 10 / 10.

What the switch changes: the original Trails with only Exact fade by time on is the same picture as with it off (0 of 2,073,600 values differ); against the plain fade by time the picture of the exact fade differs in 1,264,437 of 2,073,600 values by at most 4 levels (Trails with zoom and rotation, 20 frames of a bar and 40 of black at 60 frames per second), so the switch is off by default.

## Reference images

![Blend modes and opacity of one effect](images/effect-blend-modes.png)

One test picture (grey at the bottom, a full colour ramp at the top) with the effect Invert on top, rendered by the program itself. Row by row, left to right:

1. the picture without the effect, then Invert with the blend modes Normal, Add, Screen and Multiply,
2. Subtract, Difference, Exclusion, Overlay and Soft Light,
3. Hard Light, Lighten, Darken, Color Dodge and Linear Burn,
4. Invert at Normal blend with opacity 0, 25, 50, 75 and 100 %.

The image comes from `NyrexVJ --shader-selftest` with the environment variable `NYREXVJ_REFERENCE_DIR` set to the target folder. It was rendered with a software renderer (llvmpipe), so it shows the maths of the modes and not how a graphics card looks. It is a picture to compare your own results with, not a reference of another program.

## Function areas compared with Resolume

Sources of the middle column, read on 2026-12-04 (the first version of this table was written on 2026-12-01 from the pages for [effects](https://resolume.com/support/en/7.16/effects), [sources](https://resolume.com/support/en/sources) and [transform](https://resolume.com/support/en/transform)): the manual pages for effects of [version 7.7](https://resolume.com/support/en/7.7/effects) and of [version 6](https://resolume.com/support/en/6/effects), and the release posts of Resolume for [7.2.0](https://resolume.com/blog/19880) (Pixel Blur, Bloom), [7.18.2](https://www.resolume.com/blog/23113) ("9 new effects"), [7.20](https://resolume.com/blog/24094) (Strokes), [7.22](https://resolume.com/blog/27125) (LUT), [7.24](https://resolume.com/blog/32999) (CRT, and a fix list that names Chroma Key, Ripple and Mask Blend), [7.28](https://resolume.com/blog?page=1) (Background Removal and the depth effects, also described by [CDM](https://cdm.link/resolume-7-28-computer-vision/) on 2026-09-25) and the list of the 7.29 post on the same blog page (names only). **No complete official list of the effects of the program was available to read**: the public pages name the effects above and describe few of them, so this table covers what Resolume names publicly and nothing else. "Not verified" means that the function of the Resolume effect was not checked, not that NyrexVJ has no counterpart. No effect of Resolume was installed or run, and nothing in NyrexVJ was copied from a description.

| Area | Named by Resolume | In NyrexVJ | Status |
|---|---|---|---|
| Transform: position, scale, rotation, anchor | Transform | Transform | present |
| Transform into a slice of an output | Slice Transform | Slice Transform | present |
| Smoothed transform | Smooth Transform (Wire effect in a forum post) | Smooth Transform: the position, scale and rotation of the effect chase their values with a glide time (half life 0 to 4 seconds, independent of the frame rate), new in 0.108.0 | present |
| Mask from an image (luminance, colour channel, alpha, invert) | Mask: "effects that create transparency in the image", from a still image's luminance, red, green, blue or alpha, can be inverted | Channel Mask: the picture of the chain cuts itself out by its luminance, red, green, blue or alpha, with threshold, softness and invert, new in 0.108.0; no second picture and no still image, so it is not the Mask of Resolume; masks of output slices as before | partial |
| Colour key | Chroma Key (named in the 7.24.2 and 7.24.3 fix list, function not read) | Chroma Key: the colours around a chosen hue are made transparent, judged in the colour plane so that brightness does not matter, with tolerance, softness and invert (invert keeps only that colour range), new in 0.112.0; no spill removal and no edge clean-up | present, options not compared |
| Mask from the edges of the picture | not verified | Edge Mask: the picture shows only where it has edges (Sobel on the brightness), with threshold, softness, width and invert, new in 0.112.0 | present |
| Blend of two pictures by a mask | Mask Blend (named in the 7.24.3 fix list, function not read) | Mask Blend: a black and white image from the masks folder cuts the picture of the chain out, with amount, invert, softness and scale, new in 0.123.0; Mask the layers below and Mask only the layer below use another layer as the mask | present, function of the Resolume effect not verified |
| Cut out a person | Background Removal | Person Key (the picture on a backdrop colour) and Person Cutout (real transparency: the area outside the person shows the layers below, new in 0.109.0) | partial, options not compared |
| Depth from a flat picture | Depth Estimation, Depth Blur, Depth Field (Ghost and Xray), Depth Displace, Depth Pixelation, Depth Shift, all new in Resolume 7.28 and built on its Wire nodes Human Segmentation and Depth Estimation; Depth Blend Mode (a blend mode that mixes two layers by their depth maps) | Depth Blur, Depth Fog, Depth Displace, Depth Mask and Depth View, new in 0.123.0, and Depth Pixelation and Depth Shift, new in 0.125.0. The depth comes from the MiDaS v2.1 small model (MIT), which the program downloads only after the user agrees, and which the built-in model reader runs on the processor in its own thread at a few pictures per second (about 0.46 s per picture at 256 x 256 on the 2-core test machine). No depth blend mode, because there is one depth picture and not one per layer | present in part: seven effects, no depth blend mode; quality and speed in a show not measured |
| Vignette | Vignette | Vignette | present |
| Hue rotation | Hue Rotate | Hue Cycle (Offset and Speed) | partial |
| Vibrance | Vibrance | Vibrance with Protect Skin and Mix, new in 0.108.0 | present |
| Feedback | FeedbackPro | Trails, Hue Feedback, Time Echo, Motion Smear, Feedback Transform, Accumulate | present |
| Slit scan | Slit Scanner | Slit Scan: one column or row of the picture is scrolled across it in whole pixels, new in 0.108.0; sharp while its feedback picture has the full size, which is the case at the default budget at 1080p and 4K ([KI-57](KNOWN_ISSUES.md)) | present |
| Shake on the beat | Screen Shake | Camera Shake | present |
| Tape look | VHSifyer | VHS | present |
| Blur quality and glow | Pixel Blur and Bloom (7.2.0): Pixel Blur is a slower blur "at the pixel level", Bloom a glow built on it | Blur and Glow | present, not compared |
| Painterly brush strokes | Strokes (7.20; takes an image as the brush since 7.24) | Strokes: brush strokes that follow the edges, with brush size, stroke length, direction and detail, new in 0.122.0; a black and white image from the masks folder as the brush since 0.125.0 | present |
| LUT as an effect | LUT (7.22, `.cube` files, ten LUTs included) | LUT: a `.cube` file from the LUT folder on a layer, a clip or the master, new in 0.122.0; ten own looks included since 0.126.0 | present |
| Old monitor look | CRT (7.24) | CRT | present |
| Glitch, warp and reduce | Shifty, Space Warper, Reducto, Total Visual Annihilation (7.18.2: one line each) | Slice Shift, Glitch, Block Glitch, Wave Warp, Swirl, Posterize, Pixelate, Dither; since 0.126.0 also Bit Crush and Meltdown, own effects made after the names | not verified |
| Audio reactive shapes | Spectral Bloom, Spectral Drops, Spectral Eclipse, Spectral Shape (7.29: names only) | Spectrum Warp, since 0.126.0 Audio Bloom, Beat Drops and Eclipse Ring, and the generators Spectrum Circle, Oscilloscope and Equalizer | not verified |
| Slice effects | Slice Snake, Slice Frame (7.29: names only) | Slice Transform, since 0.126.0 Snake Slices and Frame Slices, masks and warps of output slices | not verified |
| Particles | Particle System | 9 particle sources | partial |
| Text | Text Animator, Text Block | text clips; since 0.126.0 also a Text effect, and ResoPort takes the text of TextEffect and TextBlock over | partial, not compared in detail |
| Audio reactive shapes and rings | Spectral Shape, Rings generator | Spectrum Circle, Oscilloscope, Equalizer, Rings Burst | partial |
| Blobs, dots, spheres | Goo, PolkaDot, Stingy Sphere | Metaballs, Halftone, Sphere Map, since 0.126.0 Melt, Spike Sphere and Block Blur | not verified |
| Keystone and output mask | Keystone Mask | corners, warp and masks of output slices | present |
| Animated bypass | Animate Effect Bypass | control target `fx/N/enable` | present |
| Opacity and blend per effect | not verified | opacity and blend, new in 0.98.0 | present |
| Presets | Presets | chains and copy and paste of one effect, no saved single-effect presets | partial |
| Favorites | Effect Favorites | not verified for effects | not verified |
| Audio effects | Audio Effects with dry and wet | clip sound effects with dry and wet, layer sound effects and CLAP plug-ins (0.123.0) | present |
| Node patching | Wire | node graph editor (`Edit nodes`), no import of Wire files | partial |
| Third-party plug-ins | FFGL plug-ins for video, VST plug-ins for audio (64-bit, copied into a folder of the user) | ISF filters, shader files and the plug-in interface for sources and video effects; FFGL 2 video effects and CLAP audio effects since 0.123.0, VST3 audio effects since 0.125.0, all experimental, without plug-in windows | present, see [EFFECT_PLUGIN_FORMATS.md](EFFECT_PLUGIN_FORMATS.md) |

The opacity and blend row was implemented with 0.98.0, the rows Smoothed transform, Mask, Vibrance and Slit scan with 0.108.0 ([ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md)) and the rows Colour key and Mask from the edges with 0.112.0 ([ADR 0143](adr/0143-chroma-key-edge-mask-exact-fade-and-the-resolume-comparison.md)). The other missing rows are open questions in [ADR 0092](adr/0092-effect-opacity-and-blend-in-the-shader.md), [ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md) and ADR 0143 and are not planned until the maintainer decides. The functions that came with Resolume 7.28 and 7.29 were read from release posts and are listed as they are named there; a function that no public page describes is "not verified".

## Effects

<!-- effects:begin -->
| Effect | Parameters and defaults | Flags |
|---|---|---|
| Mirror | Axis 0.00, Center 0.50 | - |
| Kaleidoscope | Segments 0.30, Rotation 0.00, Zoom 0.50, Spin 0.55 | - |
| Pixelate | Size 0.70, Beat Pulse 0.00 | - |
| RGB Split | Amount 0.30, Angle 0.00, Beat Pulse 0.50 | - |
| Invert | Amount 1.00, Beat Flash 0.00 | - |
| Glow | Intensity 0.60, Radius 0.50, Threshold 0.25 | - |
| Blur | Radius 0.50 | - |
| Zoom Pulse | Amount 0.50, Decay 0.40 | - |
| Rotate | Angle 0.00, Spin 0.60, Zoom 0.50 | - |
| Wave Warp | Amount 0.40, Frequency 0.35, Speed 0.30, Direction 0.50 | - |
| Swirl | Amount 0.80, Radius 0.60, Speed 0.30 | - |
| Glitch | Amount 0.35, Block Size 0.50, Rate 0.50, Color Split 0.40 | - |
| Scanlines | Density 0.40, Strength 0.50, Scroll 0.50 | - |
| Vignette | Amount 0.50, Softness 0.50, Beat Pulse 0.00 | - |
| Edge Detect | Strength 0.50, Keep Image 0.00, Source Color 0.50 | - |
| Posterize | Levels 0.30 | - |
| Trails | Feedback 0.70, Zoom 0.55, Rotate 0.50 | feedback |
| Strobe | Rate 0.50, Duty 0.30, Mode 0.00, Hue 0.00, Colour 0.00, Invert 0.00, Random 0.00, Triplets 0.00, Fade out 0.00, Flashes in a row 0.00, Kick 0.00, Snare 0.00, Most flashes per second (0 = no limit) 0.12 | - |
| Perspective Plane | Horizon 0.50, Zoom 0.50, Scroll 0.70, Fog 0.50 | 3D |
| Tunnel Map | Segments 0.35, Depth 0.50, Speed 0.70, Twist 0.50 | 3D |
| Fisheye | Amount 0.75, Zoom 0.50, Chromatic 0.20 | 3D |
| Tile | Count 0.40, Mirror 1.00, Scroll 0.50 | - |
| Hue Cycle | Speed 0.60, Offset 0.00, Beat Step 0.00 | - |
| Radial Blur | Amount 0.45, Center X 0.50, Center Y 0.50, Beat Pulse 0.30 | - |
| Light Rays | Intensity 0.50, Length 0.60, Threshold 0.45, Decay 0.50 | - |
| Chromatic Aberration | Amount 0.40, Falloff 0.60, Beat Pulse 0.30 | - |
| VHS | Distortion 0.50, Noise 0.40, Bleed 0.50, Tracking 0.50 | - |
| CRT | Curvature 0.50, Mask 0.50, Scanlines 0.50, Flicker 0.20 | - |
| Halftone | Size 0.45, Angle 0.25, Softness 0.30, Color 0.70 | - |
| Hex Mosaic | Size 0.45, Gap 0.30, Beat Pulse 0.30 | - |
| Slice Shift | Slices 0.40, Amount 0.50, Speed 0.50, Direction 0.00 | - |
| Shockwave | Strength 0.60, Width 0.40, Speed 0.40, Beat Sync 1.00 | - |
| Ripple | Amount 0.50, Frequency 0.40, Speed 0.40, Decay 0.30 | - |
| Polar Coordinates | Mix 1.00, Zoom 0.50, Rotation 0.00, Repeat 0.20 | - |
| Infinite Zoom | Speed 0.50, Layers 0.60, Rotate 0.50, Overlap 0.40 | - |
| Flow Displace | Amount 0.50, Scale 0.40, Speed 0.40, Detail 0.50 | - |
| Duotone | Shadows 0.75, Highlights 0.12, Contrast 0.60, Mix 1.00 | - |
| Solarize | Threshold 0.50, Mix 1.00, Hue Shift 0.00 | - |
| Neon Edge | Strength 0.50, Glow 0.50, Hue 0.55, Rainbow 0.50 | - |
| Sharpen | Amount 0.50, Radius 0.40 | - |
| Camera Shake | Amount 0.40, Speed 0.50, Beat Kick 0.60, Roll 0.30 | - |
| Film Grain | Amount 0.40, Size 0.30, Color 0.30, Flicker 0.20 | - |
| Threshold | Level 0.20, Softness 0.20, Invert 0.00, Color 0.30 | - |
| Color Echo | Echoes 0.50, Distance 0.50, Angle 0.10, Hue Step 0.50 | - |
| Spectrum Warp | Amount 0.50, Range 0.70, Direction 0.00, Mirror 1.00 | - |
| Oscilloscope | Height 0.50, Thickness 0.40, Glow 0.50, Hue 0.55 | - |
| Pixel Smear | Length 0.50, Angle 0.25, Threshold 0.40, Beat Pulse 0.30 | - |
| Anamorphic Streak | Intensity 0.40, Length 0.60, Threshold 0.50, Tint 0.55 | - |
| Dither | Levels 0.20, Size 0.30, Mono 0.00, Mix 1.00 | - |
| Block Glitch | Amount 0.40, Block Size 0.50, Rate 0.50 | - |
| Prism | Copies 0.40, Spread 0.40, Spin 0.40, Beat Pulse 0.40 | - |
| Sphere Map | Radius 0.50, Rotation 0.00, Spin 0.60, Light 0.70 | 3D |
| Cube Spin | Size 0.50, Spin 0.50, Tilt 0.40, Edges 0.60 | 3D |
| Cylinder Wrap | Radius 0.50, Spin 0.60, Tilt 0.40, Height 0.50 | 3D |
| Floor Reflect | Horizon 0.50, Fade out 0.50, Ripple 0.40, Blur 0.40 | 3D |
| Plane 3D | Tilt X 0.50, Tilt Y 0.50, Perspective 0.40, Swing 0.60 | 3D |
| Line Art | Sensitivity 0.55, Thickness 0.30, Glow 0.50, Source Color 0.00 | - |
| Mirror Fold | Folds 0.45, Angle 0.30, Zoom 0.45, Drift 0.60 | - |
| Crystal Tunnel | Facets 0.45, Depth 0.50, Speed 0.55, Shine 0.55 | 3D |
| Mirror Corridor | Width 0.50, Height 0.45, Speed 0.55, Fog 0.50 | 3D |
| Frame Tunnel | Frames 0.50, Speed 0.45, Twist 0.40, Glow 0.55 | 3D |
| Crystal Facets | Cells 0.40, Refraction 0.55, Edge 0.50, Spin 0.55 | 3D |
| Relief Light | Height 0.60, Light Angle 0.20, Shine 0.55, Spin 0.60 | 3D |
| Glass Orb | Size 0.50, Refraction 0.60, Move 0.50, Shine 0.60 | 3D |
| Wormhole | Twist 0.60, Depth 0.50, Speed 0.55, Glow 0.55 | 3D |
| Carousel | Cards 0.40, Spin 0.60, Radius 0.45, Tilt 0.62 | 3D |
| Tilt Shift | Focus 0.50, Blur 0.60, Band 0.25, Saturate 0.50 | 3D |
| Parallax Stack | Layers 0.50, Spread 0.50, Sway 0.50, Fade out 0.50 | 3D |
| Kaleido Neon | Segments 0.35, Edge Glow 0.70, Hue 0.00, Zoom 0.50 | - |
| Mandala Fold | Folds 0.55, Offset 0.40, Rotate 0.30, Glow 0.60 | - |
| Hue Feedback | Feedback 0.75, Zoom 0.55, Twist 0.55, Hue Drift 0.40 | feedback |
| Star Burst | Rays 0.50, Length 0.70, Threshold 0.45, Tint 0.55 | - |
| Chrome Liquid | Height 0.30, Env 0.45, Shine 0.65, Flow 0.40 | 3D |
| Image Terrain | Height 0.55, Tilt 0.50, Fly 0.70, Fog 0.40 | 3D |
| Hyperspace | Speed 0.60, Streaks 0.55, Chroma 0.40, Flash 0.40 | 3D |
| Shatter | Shards 0.50, Explode 0.40, Edge 0.60, Spin 0.30 | - |
| Person Key | Mode 0.00, Softness 0.40, Backdrop 0.00, Color 0.55 | - |
| Frosted Glass | Frost 0.50, Grain 0.50, Milk 0.35, Beat Pulse 0.30 | - |
| Prism Glass | Facets 0.40, Refraction 0.35, Dispersion 0.40, Shine 0.35 | - |
| Time Echo | Half-life 0.45, Distance 0.35, Angle 0.00, Softness 0.30 | feedback |
| Motion Smear | Smear 0.40, Slide 0.20, Angle 0.25, Detail 0.40 | feedback |
| Feedback Transform | Half-life 0.60, Zoom 0.55, Rotate 0.50, Drift 0.50 | feedback |
| Accumulate | Exposure 0.40, Mode 0.00, Gain 0.30, Kick Flush 0.00 | feedback |
| Transform | Position X 0.50, Position Y 0.50, Scale 0.50, Rotation 0.50, Scale X 0.50, Scale Y 0.50, Rotation X 0.50, Rotation Y 0.50 | transform |
| Slice Transform | Position X 0.50, Position Y 0.50, Scale 0.50, Rotation 0.50, Scale X 0.50, Scale Y 0.50, Rotation X 0.50, Rotation Y 0.50 | slice transform |
| Vibrance | Vibrance 0.75, Protect Skin 0.00, Mix 1.00 | - |
| Channel Mask | Channel 0.00, Threshold 0.50, Softness 0.15, Invert 0.00 | alpha |
| Slit Scan | Slit 0.50, Speed 0.50, Direction 0.00 | feedback, alpha |
| Smooth Transform | Glide 0.50, Position X 0.50, Position Y 0.50, Scale 0.50, Rotation 0.50, Scale X 0.50, Scale Y 0.50, Rotation X 0.50, Rotation Y 0.50 | smooth transform |
| Person Cutout | Softness 0.40, Invert 0.00, Mask 0.00, Shrink 0.50, Smooth 0.00 | alpha |
| Chroma Key | Hue 0.33, Tolerance 0.40, Softness 0.20, Invert 0.00 | alpha |
| Edge Mask | Threshold 0.25, Softness 0.30, Width 0.30, Invert 0.00 | alpha |
| LUT | Amount 1.00 | - |
| Strokes | Brush Size 0.40, Stroke Length 0.50, Direction 0.50, Detail 0.50 | - |
| Mask Blend | Amount 1.00, Invert 0.00, Softness 0.00, Scale 0.50 | alpha |
| Depth Blur | Focus 0.60, Range 0.15, Amount 0.50, Quality 0.50 | - |
| Depth Fog | Distance 0.40, Density 0.60, Hue 0.60, Brightness 0.70 | - |
| Depth Displace | Amount 0.30, Direction 0.25, Center 0.50, Smooth 0.30 | - |
| Depth Mask | Near 1.00, Far 0.50, Softness 0.10, Invert 0.00 | alpha |
| Depth View | Contrast 0.50, Colors 0.00, Mix 1.00 | - |
| Auto Mask | Threshold 0.10, Softness 0.30, Invert 0.00, Keep Colour 1.00 | alpha |
| Depth Pixelation | Cells Near 0.15, Cells Far 0.80, Center 0.50, Smooth 0.30 | - |
| Depth Shift | Amount 0.30, Direction 0.00, Split 0.50, Colour Split 0.00 | - |
| Text | Size 0.35, Position X 0.50, Position Y 0.50, Color 0.00 | alpha |
| Audio Bloom | Amount 0.60, Radius 0.50, Threshold 0.55, Tint 0.15 | - |
| Beat Drops | Amount 0.50, Drops 0.40, Size 0.50, Speed 0.50 | - |
| Eclipse Ring | Size 0.45, Glow 0.60, Darkness 0.80, Color 0.08 | - |
| Snake Slices | Slices 0.40, Length 0.50, Speed 0.40, Gap 0.20 | - |
| Frame Slices | Frames 0.40, Shrink 0.50, Spin 0.20, Beat Push 0.40 | - |
| Melt | Amount 0.50, Drip 0.50, Speed 0.40, Shine 0.30 | - |
| Spike Sphere | Size 0.45, Spikes 0.50, Length 0.50, Spin 0.30 | - |
| Bit Crush | Resolution 0.40, Colors 0.40, Jitter 0.20, Beat 0.30 | - |
| Meltdown | Chaos 0.50, Blocks 0.50, Color Burn 0.50, Beat 0.50 | - |
| Block Blur | Block Size 0.40, Blur 0.60, Edges 0.20, Beat 0.00 | - |
| Neon Contour | Threshold 0.35, Thickness 0.35, Glow 0.60, Hue 0.85, Hue Speed 0.30, Beat Flash 0.50, Keep Image 0.00, Saturation 1.00 | - |
| Glitch Riot | Amount 0.50, Block Size 0.50, Rate 0.50, RGB Split 0.50, Colour Flip 0.30, Scan Lines 0.30, Beat Burst 0.60, Noise 0.20 | - |
| Reactor Glow | Threshold 0.55, Intensity 0.60, Radius 0.50, Warmth 0.70, Kick Pulse 0.50, Flicker 0.20 | - |
| Voxelize | Size 0.40, Depth 0.50, Light Angle 0.30, Edges 0.50, Beat Push 0.40, Colour Steps 0.00 | - |
| Hologram | Hue 0.52, Scan Lines 0.60, Flicker 0.30, Jitter 0.30, Edge Glow 0.60, See-through 0.40, Noise 0.20 | - |
| Square Tunnel Map | Depth 0.50, Speed 0.50, Rotation 0.50, Sides 0.00, Fog 0.50, Beat Jump 0.30 | - |
| Laser Grid | Density 0.50, Speed 0.50, Hue 0.85, Width 0.30, Horizon 0.45, Glow 0.60, Beat Flash 0.50 | - |
| Light Sweep | Angle 0.15, Speed 0.50, Width 0.30, Intensity 0.60, Hue 0.08, Beat Sync 0.00 | - |
| Sci-Fi HUD | Size 0.50, Hue 0.52, Rings 0.70, Ticks 0.50, Data Bars 0.60, Crosshair 0.50, Spin 0.40, Opacity 0.80 | - |
| Prism Shards | Shards 0.40, Offset 0.40, Rotation 0.30, Rainbow 0.50, Beat Shuffle 0.50, Mix 1.00 | - |
| Neon Bloom | Threshold 0.45, Radius 0.50, Intensity 0.60, Tint 0.00, Saturation 0.60, Streaks 0.20, Beat Pulse 0.40 | - |
| Cube Screen 3D | Size 0.50, Speed 0.40, Tilt 0.40, Distance 0.50, Glow 0.50, Beat Kick 0.40, Backdrop 0.25 | 3D |
| Sphere Screen 3D | Size 0.50, Speed 0.35, Tilt 0.40, Glow 0.50, Backdrop 0.20, Beat Push 0.40 | 3D |
| Voxel City 3D | Height 0.50, Size 0.40, Tilt 0.55, Rotation 0.30, Glow 0.50, Beat Push 0.40 | 3D |
| Flip Tiles 3D | Cells 0.40, Rotation 1.00, Speed 0.40, Spread 0.50, Beat Flash 0.40, Depth 0.50 | 3D |
| Cloth Wave 3D | Amount 0.50, Frequency 0.40, Speed 0.40, Light 0.60, Tilt 0.40, Beat Push 0.30 | 3D |
| Screen Tunnel 3D | Speed 0.40, Size 0.50, Gap 0.30, Glow 0.50, Fog 0.50, Twist 0.20 | 3D |
| Hologram Stage 3D | Hue 0.52, Scan Lines 0.60, Flicker 0.30, Tilt 0.45, Glow 0.60, Jitter 0.30 | 3D |
| Point Cloud 3D | Density 0.50, Depth 0.50, Spin 0.35, Tilt 0.45, Size 0.40, Beat Push 0.40, Glow 0.50 | 3D |
| Mirror Ball 3D | Size 0.45, Facets 0.50, Spin 0.40, Spots 0.60, Shine 0.50, Beat Flash 0.40 | 3D |
| Crystal Prism 3D | Size 0.50, Refraction 0.50, Dispersion 0.50, Spin 0.40, Shine 0.50, Beat Push 0.30 | 3D |
| Shard Burst 3D | Shards 0.40, Explode 0.40, Spin 0.50, Depth 0.50, Beat Kick 0.60, Edge Glow 0.40 | 3D |
| Ribbon Twist 3D | Twist 0.50, Speed 0.40, Width 0.70, Shine 0.50, Backdrop 0.15, Beat Push 0.30 | 3D |
| Glass Orbs 3D | Count 0.40, Size 0.50, Refraction 0.50, Speed 0.40, Shine 0.60, Beat Push 0.30 | 3D |
| Pixel Explode 3D | Blocks 0.40, Explode 0.30, Depth 0.50, Spin 0.30, Beat Kick 0.60, Gap 0.20 | 3D |
| Accordion Fold 3D | Folds 0.40, Angle 0.50, Speed 0.30, Shadows 0.60, Beat Push 0.40 | 3D |
| Mirror Floor 3D | Size 0.55, Tilt 0.40, Reflection 0.50, Horizon 0.45, Glow 0.50, Spin 0.20 | 3D |
| Fractal Kaleido | Folds 0.50, Zoom 0.40, Rotation 0.30, Speed 0.30, Offset 0.50, Beat Push 0.30 | - |
| Slice Depth 3D | Slices 0.40, Depth 0.50, Speed 0.40, Tilt 0.40, Beat Kick 0.50, Colour Split 0.30 | 3D |
| Vortex Funnel 3D | Twist 0.50, Speed 0.40, Depth 0.50, Repeat 0.30, Glow 0.40, Beat Push 0.30 | 3D |
| Luma Mesh 3D | Height 0.50, Density 0.50, Tilt 0.55, Spin 0.30, Glow 0.60, Keep Image 0.00 | 3D |
| Tiny Planet | Zoom 0.50, Spin 0.30, Center 0.50, Twist 0.00, Beat Push 0.30 | - |
| Droste Spiral | Zoom 0.50, Speed 0.40, Twist 0.50, Repeat 0.30, Rotation 0.30 | - |
| Rain Glass | Drops 0.50, Size 0.40, Speed 0.40, Refraction 0.50, Fog 0.30, Shine 0.40 | - |
| Anaglyph Depth 3D | Depth 0.50, Offset 0.50, Mono 0.00, Beat Push 0.30, Contrast 0.50 | 3D |
| Hex Bevel Pixels | Size 0.65, Bevel 0.50, Light Angle 0.30, Gap 0.20, Beat Flash 0.30 | - |
| Video Wall 3D | Cells 0.40, Tilt 0.50, Gap 0.30, Flicker 0.30, Hue Shift 0.30, Beat Flash 0.40 | 3D |
| Torus Screen 3D | Size 0.50, Speed 0.40, Tilt 0.50, Repeat 0.30, Glow 0.40, Backdrop 0.15 | 3D |
| Twisted Pillar 3D | Twist 0.50, Speed 0.40, Width 0.50, Glow 0.40, Backdrop 0.20 | 3D |
| Shattered Pane | Cells 0.40, Offset 0.40, Edge Glow 0.50, Colour shift 0.30, Beat Kick 0.50 | - |
| Layer Dive 3D | Layers 0.50, Speed 0.40, Spread 0.50, Fade out 0.50, Spin 0.20, Beat Push 0.30 | 3D |
| Kick Shockwave | Strength 0.50, Width 0.40, Speed 0.50, Colour Split 0.40, Center X 0.50, Center Y 0.50 | - |
| Echo Zoom Burst | Echoes 0.50, Zoom 0.40, Decay 0.50, Spin 0.20, Hue Shift 0.30, Beat Kick 0.60 | - |
| Sphere Dots 3D | Size 0.68, Light Angle 0.30, Shine 0.50, Gap 0.20, Beat Pulse 0.30 | 3D |
| Water Mirror 3D | Horizon 0.45, Ripple 0.40, Speed 0.40, Reflection 0.70, Tint 0.55 | 3D |
| Add Subtract | Red 0.50, Green 0.50, Blue 0.50, Mix 1.00 | - |
| Bendoscope | Segments 0.35, Twist 0.60, Rotation 0.50, Zoom 0.50, Spin 0.20 | - |
| Blow | Amount 0.30, Direction 0.00, Beat Push 0.00 | - |
| Circles | Rings 0.35, Gap 0.25, Center X 0.50, Center Y 0.50, Spin 0.00 | - |
| Colorize | Hue 0.60, Saturation 0.80, Mix 1.00 | - |
| Colour Pass | Hue 0.00, Tolerance 0.12, Softness 0.08, Invert 0.00 | - |
| Cube Tiles | Count 0.25, Zoom 0.50, Tilt X 0.55, Tilt Y 0.60, Spin 0.25, Beat Shuffle 0.00 | 3D |
| Delay RGB | Red 0.00, Green 0.30, Blue 0.60, Mix 1.00 | feedback |
| Drop Shadow | Distance 0.30, Angle 0.62, Softness 0.40, Darkness 0.75 | alpha |
| Fragment | Copies 0.40, Radius 0.50, Size 0.40, Tilt 0.60, Spin 0.30 | 3D |
| Freeze | Amount 1.00, Block Size 0.00, Rate 0.25 | feedback |
| Goo | Strength 0.35, Speed 0.35, Size 0.40, Detail 0.50 | - |
| Heat | Contrast 0.60, Offset 0.60, Mix 1.00 | - |
| Iterate | Copies 0.40, Zoom 0.40, Rotate 0.55, Position X 0.50, Position Y 0.50, Fade out 0.40 | 3D |
| Snow | Density 0.50, Size 0.40, Speed 0.35, Keep Image 0.15, Sway 0.40 | - |
| Static | Amount 0.60, Size 0.10, Roll 0.30, Mono 1.00 | - |
| Stop Motion | Rate 0.30, Beat Sync 0.00, Jitter 0.00 | feedback |
| Suckr | Strength 0.50, Radius 0.60, Center X 0.50, Center Y 0.50, Twist 0.30, Beat Pulse 0.00 | - |
| Pixel High Pass | Red 0.20, Green 0.40, Blue 0.60, Gain 0.40, Mix 1.00 | - |
| Kuwahara | Size 0.20, Mix 1.00 | - |
| Dilate | Size 0.30, Mode 0.00, Mix 1.00 | - |
| Grid Cloner | Count 0.25, Gap 0.10, Zoom 0.50, Rotation 0.50, Offset 0.00, Beat Shuffle 0.00 | - |
| SearchLight | Count 0.30, Size 0.35, Speed 0.35, Darkness 0.80, Softness 0.40, Tint 0.00 | - |
| Warp Stars | Speed 0.50, Density 0.50, Zoom 0.40, Mix 1.00, Kick Pulse 0.30 | - |
| UV Offset | Position X 0.50, Position Y 0.50, Channel 0.00, Amount 1.00 | - |
| Slice Delay | Slices 0.30, Decay 0.50, Direction 0.00 | feedback |
| Depth Field | Mode 0.00, Distance 0.50, Thickness 0.15, Darkness 0.70, Glow 0.60, Hue 0.55, Invert 0.00 | - |
| Recolour | Palette 0.00, Cycle 0.00, Speed 0.20, Contrast 0.50, Mix 1.00 | - |
| Point Grid | Density 0.45, Size 0.60, Depth 0.50, Tilt 0.55, Spin 0.15, Keep Image 0.00 | 3D |
| Luma Waves | Height 0.75, Lines 0.35, Tilt 0.60, Thickness 0.45, Keep Image 0.00, Speed 0.00 | 3D |
| Pixels In Space | Size 0.35, Height 0.50, Tilt 0.60, Spin 0.20, Light Angle 0.30, Gap 0.15 | 3D |
| Soft Crop | Left 0.10, Right 0.10, Top 0.10, Bottom 0.10, Softness 0.20, Roundness 0.00 | alpha |
| Shape Mask | Shape 0.00, Size 0.50, Softness 0.20, Position X 0.50, Position Y 0.50, Width 0.50, Angle 0.00, Invert 0.00 | alpha |
| Bokeh | Size 0.40, Highlights 0.60, Threshold 0.60, Mix 1.00 | - |
| Keystone | Top Left X 0.50, Top Left Y 0.50, Top Right X 0.50, Top Right Y 0.50, Bottom Left X 0.50, Bottom Left Y 0.50, Bottom Right X 0.50, Bottom Right Y 0.50 | alpha |
| Emboss | Strength 0.50, Angle 0.12, Colour 0.00, Mix 1.00 | - |
| Triangle Mosaic | Size 0.45, Edges 0.20, Beat Pulse 0.00 | - |
| Datamosh | Hold 0.60, Block Size 0.40, Drift 0.50, Beat Reset 0.50 | feedback |
| Old Film | Scratches 0.40, Dust 0.40, Flicker 0.30, Sepia 0.60, Jitter 0.20, Vignette 0.50 | - |
| LED Screen | Pitch 0.35, Dot Size 0.70, Gap Darkness 0.90, Glow 0.30 | - |
| Lens Flare | Intensity 0.60, Threshold 0.45, Ghosts 0.50, Tint 0.10, Streak 0.40 | - |
| ASCII | Size 0.30, Colour 1.00, Contrast 0.50, Background 0.00 | - |
| Night Vision | Gain 0.60, Noise 0.40, Scanlines 0.30, Vignette 0.60 | - |
| Rolling Shutter | Amount 0.30, Speed 0.40, Shake 0.30, Beat Push 0.00 | - |
| Temperature | Warmth 0.50, Tint 0.50, Strength 1.00 | - |
| Pixel Sort | Threshold 0.50, Length 0.40, Direction 0.75, Reverse 0.00 | - |
| Haze | Amount 0.40, Height 0.50, Colour 0.60, Glow 0.30 | - |
| Bulge Pinch | Amount 0.70, Radius 0.50, Position X 0.50, Position Y 0.50, Beat Push 0.00 | - |
| Watercolour | Flow 0.50, Edges 0.50, Paper 0.40, Bleed 0.40 | - |
| Crosshatch | Spacing 0.40, Line Width 0.40, Colour 0.00, Paper 1.00 | - |
| Guide Grid | Grid 0.30, Safe Area 1.00, Centre 1.00, Circle 0.00, Brightness 0.80, Hue 0.30 | - |
| Letterbox | Aspect 0.00, Position 0.50, Softness 0.00, Vertical 0.00 | - |
| Alpha Outline | Width 0.30, Hue 0.55, Brightness 1.00, Only Outline 0.00 | alpha |
| Alpha Glow | Size 0.40, Intensity 0.70, Hue 0.55, Saturation 0.80 | alpha |
| Alpha Feather | Softness 0.30, Shrink 0.00 | alpha |
| Interlace | Lines 0.50, Offset 0.30, Darkness 0.40, Speed 0.50 | - |
| Wipe Mask | Progress 0.50, Shape 0.00, Softness 0.10, Angle 0.00, Beat Sync 0.00, Invert 0.00 | alpha |
| Cartoon | Levels 0.40, Edges 0.70, Edge Width 0.30, Saturation 0.60 | - |
| Split Flap | Columns 0.40, Rows 0.30, Flip Every 0.30, Shading 0.60 | - |
| Edge Blur | Amount 0.50, Focus Size 0.40, Shape 0.00, Darken 0.00 | - |
| Reeded Glass | Ribs 0.40, Refraction 0.50, Blur 0.30, Highlight 0.30, Angle 0.00 | - |
| Long Shadow | Length 0.40, Angle 0.88, Darkness 0.60, Fade out 0.50 | alpha |
| Sparkle | Amount 0.60, Threshold 0.45, Size 0.40, Speed 0.50, Hue 0.00 | - |
| Frame | Thickness 0.20, Margin 0.10, Roundness 0.30, Hue 0.00, Brightness 1.00, Light Run 0.50, Light Speed 0.40 | - |
| Linear Cloner | Count 0.25, Spacing 0.50, Size 0.35, Angle 0.00, Scroll 0.50 | alpha |
| Radial Cloner | Count 0.30, Radius 0.50, Size 0.30, Spin 0.55, Face Centre 0.00 | alpha |
| Twist | Amount 0.60, Axis 0.00, Speed 0.50, Beat Push 0.00 | - |
| X-Ray | Contrast 0.60, Hue 0.58, Edges 0.50, Mix 1.00 | - |
| Bounce | Size 0.35, Speed 0.40, Colour Change 1.00, Trail 0.00 | feedback, alpha |
| Flag Wave | Amount 0.50, Waves 0.40, Speed 0.50, Shading 0.60, Pole 1.00 | alpha |
| Flash Guard | Max Change 0.30, Max Brightness 1.00, Red Flash Limit 0.50 | feedback |
| Displace Map | Amount 0.30, Direction 0.00, Scale 0.50, Scroll 0.00 | - |
| Colour Match | Strength 0.80, Contrast Match 0.50, Keep Brightness 0.00 | - |
| Image Mosaic | Tiles 0.40, Tint 0.80, Gap 0.10, Variation 0.30 | - |
| Beat Stutter | Grid 0.33, Hold 0.50, Every Bar 0.00 | feedback, alpha |
| Levels | Black 0.00, White 1.00, Gamma 0.50, Out Black 0.00, Out White 1.00, Channel 0.00 | - |
| Exposure | Exposure 0.50, Highlights 0.00, Gamma 0.50 | - |
| Motion Mask | Learn 0.15, Threshold 0.12, Softness 0.30, Show mask 0.00 | alpha |
<!-- effects:end -->

## Sources

<!-- sources:begin -->
| Source | Kind |
|---|---|
| Plasma | generator |
| Tunnel | generator |
| Grid Pulse | generator |
| Kaleido | generator |
| Bars | generator |
| Noise Flow | generator |
| Strobe | generator |
| Pulse | generator |
| Cube Field 3D | generator, 3D |
| Torus 3D | generator, 3D |
| Sphere Grid 3D | generator, 3D |
| Synthwave | generator, 3D |
| Starfield | generator, 3D |
| Laser Fan | generator |
| Equalizer | generator |
| Julia | generator |
| Mandelbrot | generator |
| Metaballs | generator |
| Voronoi | generator |
| Lightning | generator |
| Fire | generator |
| Rings Burst | generator |
| Hex Grid | generator |
| Warp Speed | generator |
| Oscilloscope | generator |
| Spectrum Circle | generator |
| Liquid Marble | generator |
| Cube Tunnel 3D | generator, 3D |
| Gyroid 3D | generator, 3D |
| Terrain 3D | generator, 3D |
| Sunburst | generator |
| Digital Rain | generator |
| Milky Wave | generator |
| Crystal Cavern | generator |
| Crystal Lines | generator |
| Neon Sigil | generator |
| Neon Lattice | generator |
| Neon Corridor | generator |
| Chaos Smoke | generator |
| Tesseract | generator, 3D |
| Laser Web | generator |
| Mandelbox Fly | generator, 3D |
| Prism Bloom | generator |
| Reactor Core 3D | generator, 3D |
| Reactor Monitors | generator |
| Riot Glitch | generator |
| Brick Voxel Wall 3D | generator, 3D |
| Brick Light Scan | generator |
| Neon Square Tunnel 3D | generator, 3D |
| Neon Glyphs | generator |
| Primal Cave 3D | generator, 3D |
| Primal Skies | generator |
| Sci-Fi Hangar 3D | generator, 3D |
| Hologram Globe 3D | generator, 3D |
| Hex Columns 3D | generator, 3D |
| Circuit Pulse | generator |
| Warp Gate 3D | generator, 3D |
| Orbit Rings 3D | generator, 3D |
| Data Monolith 3D | generator, 3D |
| Mandelbulb Pulse 3D | generator, 3D |
| Menger Flight 3D | generator, 3D |
| Gyroid Cathedral 3D | generator, 3D |
| Volumetric Stage Beams | generator, 3D |
| Chrome Blob Club 3D | generator, 3D |
| Black Hole Lens | generator, 3D |
| Crystal Kaleido Tunnel 3D | generator, 3D |
| Laser Cathedral | generator |
| Synth Canyon Flight 3D | generator, 3D |
| Apollonian Dream 3D | generator, 3D |
| Neon Rain City 3D | generator, 3D |
| Plasma Orb Storm | generator |
| Infinite Mirror Room 3D | generator, 3D |
| DNA Helix Flight 3D | generator, 3D |
| Hex Pillar Field 3D | generator, 3D |
| Aurora Peaks | generator |
| Fire Vortex | generator |
| Torus Swarm 3D | generator, 3D |
| Wormhole Flight 3D | generator, 3D |
| Liquid Metal Ocean 3D | generator, 3D |
| Sacred Geometry Bloom | generator |
| Neon Polyhedra 3D | generator, 3D |
| Code Rain Tunnel 3D | generator, 3D |
| Spectrum Skyline 3D | generator, 3D |
| Truchet Tube Maze 3D | generator, 3D |
| Spiral Galaxy | generator |
| Electric Grid Storm | generator |
| Crystal Cave 3D | generator, 3D |
| Speaker Wall 3D | generator, 3D |
| Domino Cube Wave 3D | generator, 3D |
| Neon Gate Run 3D | generator, 3D |
| Chrome Tunnel Rush 3D | generator, 3D |
| Lava Planet | generator |
| Kaleido Mandala Machine | generator |
| Moire Pulse | generator |
| Torus Knot Flow 3D | generator, 3D |
| Pyramid Laser Temple 3D | generator, 3D |
| Nebula Flight | generator, 3D |
| Solar Surface | generator |
| Hyperbolic Neon Tiling | generator |
| Shockwave Floor 3D | generator, 3D |
| Glow Mushroom Forest 3D | generator, 3D |
| Quantum Foam 3D | generator, 3D |
| Warp Drive | generator |
| Control Room Reactor 3D | generator, 3D |
| Orbital Mechanics 3D | generator, 3D |
| Riot Glitch Storm | generator |
| Neon Keys 3D | generator, 3D |
| Neon Garage 3D | generator, 3D |
| Anti Gravity Race 3D | generator, 3D |
| Hyper Lines 3D | generator, 3D |
| Into The Glow | generator |
| Particle Party 3D | generator, 3D |
| Neon Tube Flow 3D | generator, 3D |
| Square Pulse Tunnel | generator |
| Sci-Fi Neon Frames 3D | generator, 3D |
| Flicker Strobe Bars 3D | generator, 3D |
| Storm Light | generator |
| Lights Up Rig 3D | generator |
| Splines And Cubes 3D | generator, 3D |
| Floating Polygons 3D | generator, 3D |
| Creature Feature 3D | generator, 3D |
| Ultra Bursts | generator |
| Hidden Sun | generator |
| Neon Structures 3D | generator, 3D |
| Tesla Arcs | generator |
| Hologram Interface 3D | generator, 3D |
| Subatomic Fields | generator |
| Monumental Arches 3D | generator, 3D |
| Techno Trip Grid | generator |
| Tunnelled Frames 3D | generator, 3D |
| Liquid Grid 3D | generator, 3D |
| Fiber Glitch | generator |
| Shape Circle | generator |
| Shape Rectangle | generator |
| Shape Polygon | generator |
| Shape Star | generator |
| Spectral Shape | generator |
| Test Card | generator |
| Ridgelines | generator |
| Clock | generator |
| Countdown | generator |
| BPM Counter | generator |
| Gradient | generator |
| Solid Colour | generator |
| Stripes And Checks | generator |
| Lissajous | generator |
| Game Of Life | generator |
| Reaction Diffusion | generator |
| Caustics | generator |
| Fireworks | generator |
| Radar | generator |
| Spirograph | generator |
| Truchet | generator |
| Clouds | generator |
| Pendulum Wave | generator |
| Fractal Tree | generator |
| Spectrogram | generator |
| Plexus | generator |
| Hypno Spiral | generator |
| Cellular Automaton | generator |
| Ground Fog | generator |
| Swarm | generator |
| Spout Input 1 | Spout input |
| Spout Input 2 | Spout input |
| Spout Input 3 | Spout input |
| Spout Input 4 | Spout input |
| NDI Input 1 | NDI input |
| NDI Input 2 | NDI input |
| NDI Input 3 | NDI input |
| NDI Input 4 | NDI input |
| Camera 1 | camera input |
| Camera 2 | camera input |
| Camera 3 | camera input |
| Camera 4 | camera input |
| Plugin Source 1 | plugin input |
| Plugin Source 2 | plugin input |
| Plugin Source 3 | plugin input |
| Plugin Source 4 | plugin input |
| Stream Input 1 | stream input |
| Stream Input 2 | stream input |
| Stream Input 3 | stream input |
| Stream Input 4 | stream input |
| Route: Layer 1 | route or feedback source |
| Route: Layer 2 | route or feedback source |
| Route: Layer 3 | route or feedback source |
| Route: Layer 4 | route or feedback source |
| Route: Layer 5 | route or feedback source |
| Route: Layer 6 | route or feedback source |
| Route: Layer 7 | route or feedback source |
| Route: Layer 8 | route or feedback source |
| Route: Layer 9 | route or feedback source |
| Route: Layer 10 | route or feedback source |
| Route: Layer 11 | route or feedback source |
| Route: Layer 12 | route or feedback source |
| Route: Layer 13 | route or feedback source |
| Route: Layer 14 | route or feedback source |
| Route: Layer 15 | route or feedback source |
| Route: Group 1-2 | route or feedback source |
| Route: Group 1-3 | route or feedback source |
| Route: Group 1-4 | route or feedback source |
| Route: Group 1-5 | route or feedback source |
| Route: Group 1-6 | route or feedback source |
| Route: Group 1-7 | route or feedback source |
| Route: Group 1-8 | route or feedback source |
| Route: Group 1-9 | route or feedback source |
| Route: Group 1-10 | route or feedback source |
| Route: Group 1-11 | route or feedback source |
| Route: Group 1-12 | route or feedback source |
| Route: Group 1-13 | route or feedback source |
| Route: Group 1-14 | route or feedback source |
| Route: Group 1-15 | route or feedback source |
| Feedback: Layer 1 | route or feedback source |
| Feedback: Layer 2 | route or feedback source |
| Feedback: Layer 3 | route or feedback source |
| Feedback: Layer 4 | route or feedback source |
| Feedback: Layer 5 | route or feedback source |
| Feedback: Layer 6 | route or feedback source |
| Feedback: Layer 7 | route or feedback source |
| Feedback: Layer 8 | route or feedback source |
| Feedback: Layer 9 | route or feedback source |
| Feedback: Layer 10 | route or feedback source |
| Feedback: Layer 11 | route or feedback source |
| Feedback: Layer 12 | route or feedback source |
| Feedback: Layer 13 | route or feedback source |
| Feedback: Layer 14 | route or feedback source |
| Feedback: Layer 15 | route or feedback source |
| Feedback: Layer 16 | route or feedback source |
| Feedback: Group 1-2 | route or feedback source |
| Feedback: Group 1-3 | route or feedback source |
| Feedback: Group 1-4 | route or feedback source |
| Feedback: Group 1-5 | route or feedback source |
| Feedback: Group 1-6 | route or feedback source |
| Feedback: Group 1-7 | route or feedback source |
| Feedback: Group 1-8 | route or feedback source |
| Feedback: Group 1-9 | route or feedback source |
| Feedback: Group 1-10 | route or feedback source |
| Feedback: Group 1-11 | route or feedback source |
| Feedback: Group 1-12 | route or feedback source |
| Feedback: Group 1-13 | route or feedback source |
| Feedback: Group 1-14 | route or feedback source |
| Feedback: Group 1-15 | route or feedback source |
| Feedback: Group 1-16 | route or feedback source |
| Feedback: Master | route or feedback source |
| Feedback: Layer group 1 | route or feedback source |
| Feedback: Layer group 2 | route or feedback source |
| Feedback: Layer group 3 | route or feedback source |
| Feedback: Layer group 4 | route or feedback source |
| Feedback: Layer group 5 | route or feedback source |
| Feedback: Layer group 6 | route or feedback source |
| Feedback: Layer group 7 | route or feedback source |
| Feedback: Layer group 8 | route or feedback source |
| Effect clip: Layers below | route or feedback source |
| Route: Selected layer | route or feedback source |
| Torus Knot Mesh | 3D mesh scene |
| Crystal Cluster Mesh | 3D mesh scene |
| Orbit Rings Mesh | 3D mesh scene |
| Chrome Orbs Mesh | 3D mesh scene |
| Neon Cubes Mesh | 3D mesh scene |
| Gold Knot Mesh | 3D mesh scene |
| Pulse Columns Mesh | 3D mesh scene |
| Glass Prism Mesh | 3D mesh scene |
| Club Stage Mesh | 3D mesh scene |
| Particles: Sparks | particles |
| Particles: Snow | particles |
| Particles: Embers | particles |
| Particles: Fountain | particles |
| Particles: Confetti | particles |
| Particles: Bubbles | particles |
| Particles: GPU Nebula | particles |
| Particles: GPU Beat Burst | particles |
| Particles: GPU Rain | particles |
<!-- sources:end -->
