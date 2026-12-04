# Effect and source catalog

This page lists every effect and every built-in source of NyrexVJ and compares the function areas with what Resolume documents publicly. The two inventory tables at the end are checked against the program by `nvj_effect_catalog_tests`: a renamed, added or removed effect or source, a changed parameter or a changed default fails the test until this page is updated.

It is a comparison of functions, not of pictures. NyrexVJ has its own shaders. No shader, preset or file of Resolume is used, and nothing here claims that a NyrexVJ effect looks like the effect of the same or a similar name somewhere else.

Counts at version 0.109.0: **90 effects** and **92 built-in source entries** (43 generators, 7 built-in 3D mesh scenes, 9 particle sources, 20 live inputs and 13 route and feedback sources). Files you add yourself (images, videos, shader files, ISF filters, node graphs, text clips, models, audio) come on top and are not part of this list.

## Controls every effect has

- **Bypass.** The on and off switch of the effect. It has a control target `fx/N/enable`, so it can be played from MIDI, OSC, the API and the timeline.
- **Opacity** and **Blend**, new in 0.98.0. Opacity (0 to 1, default 1) says how much of the effect shows over the picture before it. Blend (14 modes, the same list as the layer blend modes, default Normal) says how the effect is laid over that picture before opacity is applied. Opacity has the control target `fx/N/opacity`. Both are done inside the shader of the effect: there is no extra render pass and no extra picture. They are not shown for the three transform effects (Transform, Slice Transform and Smooth Transform), which cut and place the picture instead of recolouring it; a value set for such a slot through a control is ignored.
- **Audio reaction.** Parameter mode moves one parameter with a band, Gate mode lets the effect show only while the band is loud. Gate and opacity multiply.
- **Up to four parameters,** each from 0 to 1 with a default, and a right click that sets the default.
- **Copy and paste** of a single effect (clipboard text, since 0.96.0), and chains: a whole chain is saved as a `.nyxchain` file and can be loaded into any layer, group or the master.

## Limits

The test enforces these for the 90 built-in effects:

- the name is not empty and unique,
- at most four parameters, filled from the first slot without gaps,
- every parameter has a non-empty name, unique within the effect, and a default between 0 and 1,
- an effect marked as feedback holds one picture per slot, which is released when it is not needed (see [PERFORMANCE.md](PERFORMANCE.md)),
- the three transform effects are the only ones with a transform kind,
- Channel Mask, Slit Scan and Person Cutout (new in 0.109.0) are the only ones that write their own alpha (the `alpha` flag in the effect table), and every other effect keeps the standard end of the shader unchanged.

User-made ISF filters and node graph effects follow their own limits (see [SHADERS.md](SHADERS.md) and [NODES.md](NODES.md)).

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

## Reference images

![Blend modes and opacity of one effect](images/effect-blend-modes.png)

One test picture (grey at the bottom, a full colour ramp at the top) with the effect Invert on top, rendered by the program itself. Row by row, left to right:

1. the picture without the effect, then Invert with the blend modes Normal, Add, Screen and Multiply,
2. Subtract, Difference, Exclusion, Overlay and Soft Light,
3. Hard Light, Lighten, Darken, Color Dodge and Linear Burn,
4. Invert at Normal blend with opacity 0, 25, 50, 75 and 100 %.

The image comes from `NyrexVJ --shader-selftest` with the environment variable `NYREXVJ_REFERENCE_DIR` set to the target folder. It was rendered with a software renderer (llvmpipe), so it shows the maths of the modes and not how a graphics card looks. It is a picture to compare your own results with, not a reference of another program.

## Function areas compared with Resolume

Sources of the right column: the public Resolume support pages for [effects](https://resolume.com/support/en/7.16/effects), [sources](https://resolume.com/support/en/sources) and [transform](https://resolume.com/support/en/transform), and the release notes and forum posts of Resolume, read on 2026-12-01. The complete official list of effects was not available to read, so this table covers the effects and sources that Resolume names publicly and nothing else. "Not verified" means that the function of the Resolume effect was not checked, not that NyrexVJ has no counterpart.

| Area | Named by Resolume | In NyrexVJ | Status |
|---|---|---|---|
| Transform: position, scale, rotation, anchor | Transform | Transform | present |
| Transform into a slice of an output | Slice Transform | Slice Transform | present |
| Smoothed transform | Smooth Transform (Wire effect in a forum post) | Smooth Transform: the position, scale and rotation of the effect chase their values with a glide time (half life 0 to 4 seconds, independent of the frame rate), new in 0.108.0 | present |
| Mask from an image (luminance, colour channel, alpha, invert) | Mask | Channel Mask: the picture of the chain cuts itself out by its luminance, red, green, blue or alpha, with threshold, softness and invert, new in 0.108.0; no second picture and no still image, so it is not the Mask of Resolume; masks of output slices as before | partial |
| Cut out a person | Background Removal | Person Key (the picture on a backdrop colour) and Person Cutout (real transparency: the area outside the person shows the layers below, new in 0.109.0) | partial, options not compared |
| Depth from a flat picture | Depth Estimation, Depth Blur, Depth Field | none; Image Terrain, Relief Light, Tilt Shift and Parallax Stack use the brightness of the picture as height, which is not depth | missing, reason: no depth model is part of the program, and the built-in model reader ([ADR 0086](adr/0086-optional-local-ai-model-for-person-segmentation.md)) runs only 12 operator types (no MatMul, Softmax or grouped convolution); which depth network it could run was not evaluated, see [ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md) |
| Vignette | Vignette | Vignette | present |
| Hue rotation | Hue Rotate | Hue Cycle (Offset and Speed) | partial |
| Vibrance | Vibrance | Vibrance with Protect Skin and Mix, new in 0.108.0 | present |
| Feedback | FeedbackPro | Trails, Hue Feedback, Time Echo, Motion Smear, Feedback Transform, Accumulate | present |
| Slit scan | Slit Scanner | Slit Scan: one column or row of the picture is scrolled across it in whole pixels, new in 0.108.0; sharp only while its feedback picture has the full size ([KI-57](KNOWN_ISSUES.md)) | present |
| Shake on the beat | Screen Shake | Camera Shake | present |
| Tape look | VHSifyer | VHS | present |
| Particles | Particle System | 9 particle sources | partial |
| Text | Text Animator, Text Block | text clips | partial, not compared in detail |
| Audio reactive shapes and rings | Spectral Shape, Rings generator | Spectrum Circle, Oscilloscope, Equalizer, Rings Burst | partial |
| Blobs, dots, spheres | Goo, PolkaDot, Stingy Sphere | Metaballs, Halftone, Sphere Map | not verified |
| Keystone and output mask | Keystone Mask | corners, warp and masks of output slices | present |
| Animated bypass | Animate Effect Bypass | control target `fx/N/enable` | present |
| Opacity and blend per effect | not verified | opacity and blend, new in 0.98.0 | present |
| Presets | Presets | chains and copy and paste of one effect, no saved single-effect presets | partial |
| Favorites | Effect Favorites | not verified for effects | not verified |
| Audio effects | Audio Effects with dry and wet | none, the audio mixer has gain, mute and solo only | missing |
| Node patching | Wire | node graph editor (`Edit nodes`), no import of Wire files | partial |
| Third-party plug-ins | FFGL and VST plug-ins | ISF filters, shader files and the plug-in interface for sources, no FFGL | partial |

The opacity and blend row was implemented with 0.98.0 and the rows Smoothed transform, Mask, Vibrance and Slit scan with 0.108.0 ([ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md)). The other missing rows are open questions in [ADR 0092](adr/0092-effect-opacity-and-blend-in-the-shader.md) and [ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md) and are not planned until the maintainer decides.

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
| Strobe | Rate 0.50, Duty 0.30, Mode 0.00 | - |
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
| Floor Reflect | Horizon 0.50, Fade 0.50, Ripple 0.40, Blur 0.40 | 3D |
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
| Parallax Stack | Layers 0.50, Spread 0.50, Sway 0.50, Fade 0.50 | 3D |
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
| Transform | Position X 0.50, Position Y 0.50, Scale 0.50, Rotation 0.50 | transform |
| Slice Transform | Position X 0.50, Position Y 0.50, Scale 0.50, Rotation 0.50 | slice transform |
| Vibrance | Vibrance 0.75, Protect Skin 0.00, Mix 1.00 | - |
| Channel Mask | Channel 0.00, Threshold 0.50, Softness 0.15, Invert 0.00 | alpha |
| Slit Scan | Slit 0.50, Speed 0.50, Direction 0.00 | feedback, alpha |
| Smooth Transform | Glide 0.50 | smooth transform |
| Person Cutout | Softness 0.40, Invert 0.00 | alpha |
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
| Route: Group 1-2 | route or feedback source |
| Route: Group 1-3 | route or feedback source |
| Feedback: Layer 1 | route or feedback source |
| Feedback: Layer 2 | route or feedback source |
| Feedback: Layer 3 | route or feedback source |
| Feedback: Layer 4 | route or feedback source |
| Feedback: Group 1-2 | route or feedback source |
| Feedback: Group 1-3 | route or feedback source |
| Feedback: Group 1-4 | route or feedback source |
| Feedback: Master | route or feedback source |
| Torus Knot Mesh | 3D mesh scene |
| Crystal Cluster Mesh | 3D mesh scene |
| Orbit Rings Mesh | 3D mesh scene |
| Chrome Orbs Mesh | 3D mesh scene |
| Neon Cubes Mesh | 3D mesh scene |
| Gold Knot Mesh | 3D mesh scene |
| Pulse Columns Mesh | 3D mesh scene |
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
