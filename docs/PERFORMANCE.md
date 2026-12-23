# Render performance

NyrexVJ often runs next to VRChat on the same computer and the same graphics card. Every millisecond and every megabyte it does not use is left to VRChat. This page describes what the renderer skips, how to see where the time goes, the optional reduced resolution, and what was measured. The decision is in [ADR 0011](adr/0011-render-pipeline-optimisation.md).

## What the renderer already skipped (unchanged)

- Effects that are switched off and layers that have no active clip, are bypassed or are not soloed.
- Gated effects (React mode Gate) while their gate is closed, and since 0.98.0 effects whose Opacity is 0 (the gate and the opacity are multiplied). A closed feedback effect still copies its input into its feedback picture. Blend and Opacity cost no extra pass and no extra picture, see [EFFECT_CATALOG.md](EFFECT_CATALOG.md#gpu-cost).
- Feedback pictures only exist while a feedback effect needs them. Until 0.65.0 they were freed in the same frame when it did not; since 0.66.0 a released one waits up to five seconds in a small pool for reuse (see below).
- Shader programs are compiled once, when a clip or effect is first used, and then reused.
- The picture of the cue preview is only drawn while a clip is waiting in it.

## What is new in 0.19.0

### Hidden layers are not drawn
A layer whose effective opacity is 0.1 percent or lower (the Opacity slider plus any audio modulation of the opacity) adds nothing visible to the picture. At opacity 0 every blend mode returns the picture below bit for bit, between 0 and 0.1 percent the difference is at most one step of the 8 bit colour. Its clip, its effects and its blend pass are skipped. Three rules keep everything else as it was:

- **Previews.** The layer preview in the layer strip is still updated, but at one eighth of the rate (every 8th frame, about 7.5 times a second at 60 FPS) instead of every frame. A hidden layer therefore costs about one eighth of what it cost before, and its thumbnail stays alive.
- **Feedback.** A layer with an enabled feedback effect (Trails, Hue Feedback and the like) in its chain is never skipped, because its picture builds on the previous frame and would be reset.
- **Transitions.** The outgoing deck of a transition follows the same rule, and the result of a transition is identical to before.

A layer that fades in starts drawing in the frame in which its opacity passes the threshold. Its shader is already compiled by then, so there is no pause.

### Layer resolution (Settings, Performance, Render quality)
| Setting | Layers and their effects are drawn at | Effect |
| --- | --- | --- |
| Full quality (default) | 100 % | Nothing changes. The output is identical to 0.18.0. |
| Balanced | 75 % of the width and height | About 44 % fewer pixels in clips and layer effects |
| Performance | 50 % | 75 % fewer pixels |
| Automatic | 100 % down to 50 % in steps of 12.5 % | Lowers the resolution only while the average graphics time of a frame stays above 92 % of the frame budget for 20 frames, raises it again after 180 frames below 60 % of the budget if the predicted time stays below 85 % |

The reduced picture is scaled up with linear filtering when the layer is mixed into the composition. Master effects, the colour and level stage, the transition, the preview of the cue and every output (window, Spout, NDI, DMX strip) stay at the full output resolution. The frame budget is the target frame rate of Settings, Performance, Frame budget.

What reduced resolution changes: sharp edges soften, and effects that work with the pixel grid (Pixelate, Halftone, Scanlines, CRT, Dither, Film Grain, Hex Mosaic and similar) get coarser, because they see a smaller picture. Feedback pictures are recreated when the resolution changes, so trails restart once. With a lower setting the full-size layer pictures are freed, so video memory falls too. Automatic needs the GPU timer, which exists on every OpenGL 3.3 card; without it Automatic stays at 100 %.

### Video memory
- A render target that was created for deck transitions and never used was removed (one full-size picture, 7.9 MiB at 1080p).
- The two pictures of a transition (15.8 MiB at 1080p) are freed 300 frames (5 seconds at 60 FPS) after the last transition and created again at the next one, so a show that does not use transitions does not carry them, and one that does only creates them once per use.
- Reduced layer resolution frees the full-size layer pictures (see above).
- Preparing the next clip of every layer (Settings, Video, Video playback) keeps one extra decoder and one picture per layer: about 14.5 MB for each prepared 1080p clip. Turn it off if video memory is tight. Backwards playback of video buffers up to 16 pictures per clip (about 96 MiB at most for 1080p, see [MEDIA.md](MEDIA.md)).

### Seeing where the time goes (Settings, Performance, Where the GPU time goes)
Tick **Measure every render pass**. Every pass (clip, each effect of each layer and of the master, preview, blend, the final stage, transition) gets its own GPU timer, and the table shows the average time, the share and a warning for a single pass that takes a quarter or more of the total. The setting is not saved and is off at start. The results come a few frames late so the program never waits for them, and while it is on the total GPU time of the status bar is the sum of the passes. It costs one timer query per pass, which is small, but leave it off during a show.

Command line:
- `--profile` with `--bench-comp FRAMES`: adds the per-pass table (`passes`) to the JSON result.
- `--bench-shaders FRAMES`: measures every clip (alone on one layer) and every effect (alone on the cheapest clip, default parameters) and prints the most expensive ten of each, with `--bench-out FILE.json` the complete lists.
- `--bench-memory`: reports the size of the render targets while idle, during and after a deck transition and for each render quality.
- `--soak SECONDS[,FPS]`: a real-time run that changes looks, decks and quality on a timer and samples frame time, CPU, memory, graphics estimate, threads and handles; it reports growth over the run. See [TESTING.md](TESTING.md). The outside view (other processes, the graphics card) is `scripts/measure_live.py`.
- `--quality N`: 0 Full, 1 Balanced, 2 Performance, 3 Automatic for this run.
- `--bench-switch SECONDS:clip1,clip2,...`: switches between video clips and counts empty frames and the time to the first picture (see [MEDIA.md](MEDIA.md)); `--no-prewarm` turns the background preparation of the next clip off for the run.
- `scripts/make_bench_presets.py DIR`: writes the five scenario presets used below (`Bench Four Visible`, `Bench Three Hidden`, `Bench Hidden Feedback`, `Bench Heavy Chain`, `Bench Fade Mix`) into a presets folder, so the same files can be run with any version through `--preset`.

## What is new in 0.22.0: live sources

NDI inputs and cameras ([LIVE.md](LIVE.md), [ADR 0014](adr/0014-live-sources.md)) are built to cost nothing when unused and little when used:

- **No cost when unused.** A source starts when a layer shows its clip and is released three seconds after the last use. An unused slot has no thread, no texture, no buffer and no open device. `--live-selftest` checks that graphics memory of the slot and the thread count return to their start values.
- **Half the bytes.** Pictures travel as packed UYVY (2 bytes per pixel) and are converted on the graphics card, so the processor converts nothing and the upload is half of an RGBA upload.
- **Newest picture only.** There is no queue; a slow render drops older pictures (counted and shown), and the picture on screen is never older than the last one received.
- **No waiting on the render thread.** Capture, discovery and closing a device run on their own threads; a device that hangs is cut off by a deadline.
- **Render loop.** The only additions are a check of eight idle timestamps per frame and, for a live clip, one textured quad like the one used for video. Layers without live clips are unchanged: the default composition (`--bench-comp 25`, 960 x 540, llvmpipe, three runs each, `main` and this version alternating) took 124.6, 126.7 and 127.8 ms per frame on `main` and 120.6, 134.8 and 121.2 ms with live sources, which is no difference outside the run to run spread of about 10 percent of this software renderer.

Measured with FFmpeg's test source and software OpenGL (see [LIVE.md](LIVE.md) for the table): a 1080p60 source needs 3.1 ms of upload per picture, 12.5 ms from arrival to the end of the upload on average (95th percentile 14.4 ms), 16.6 MB of video memory and 16.5 % of one processor core including the generation of the test picture; 720p30 needs 2.3 ms, 7.4 MB and 6.9 %. No real camera, capture card, NDI runtime or graphics card was available.

Command line: `--bench-live SECONDS:camera:SOURCE` and `SECONDS:ndi:NAME` measure one source; `--live-selftest` runs the end to end check.

## What is new in 0.23.0: advanced output

The output window ([OUTPUTS.md](OUTPUTS.md), [ADR 0015](adr/0015-advanced-output.md)) is the only part of the render loop that changed. Everything new costs nothing while it is not used:

- **One default slice is unchanged.** One plain slice is drawn with blending off, without a mask texture and with the colour block switched off by one uniform. It uses 42 KB of video memory (vertex and index buffers), the same as before, and `--output-selftest` checks that the memory returns to that value after slices and masks are removed.
- **Slices cost what they cover.** Each extra slice is one more textured mesh over the output window, with alpha blending. In a software rasteriser a full-window slice costs about 5 to 7 ms, so eight full-window slices are not a use case for a processor renderer; a graphics card does the same work in a small fraction of that. A slice that is hidden or removed releases its buffers and mask.
- **Masks are built once.** A change of the polygon builds an 8 bit coverage image on the processor (2.3 ms hard at 1024 x 576, 2.1 to 2.2 ms soft at 512 x 288) and uploads it; drawing only samples it. A hard mask holds 590 KB of video memory, a soft one 147 KB. A soft mask at 1024 x 576 would take 30 ms per change, which is why it is not used.
- **Colour is a few operations in the existing shader.** Gain, saturation, contrast, gamma and black lift cost about 2.5 to 2.8 ms more per full-window frame in the software rasteriser when switched on (a default slice with saturation 0.8 and gamma 1.2: 4.2 to 4.7 ms became 7.0 to 7.2 ms; the power function for gamma is expensive on a processor), and nothing when everything is at the default.
- **Larger warp grids cost more vertices, not more passes.** The mesh follows the grid (32 divisions up to 9 x 9 points, 4 cells per grid cell above, at most 128), and buffers are rebuilt only when the grid or the mapping changes.
- **Memory.** Eight soft masked slices with 17 x 17 warp together use 2.5 MB of video memory.

Measured with `--output-selftest` (software OpenGL, llvmpipe, 1280 x 720 window, three runs in a row; earlier runs on the same computer were up to 20 percent faster): one default slice 4.2 to 4.7 ms, hard mask 6.6 to 7.1, soft mask 6.5 to 6.9, colour 7.0 to 7.2, four masked slices 21.4 to 22.5, eight soft masked 17 x 17 slices 61 to 63 ms. The slower machine of the Linux CI job gave 14.1 ms for the default slice, 16.2 for a hard mask, 13.6 with colour, 62 for four masked slices and 155 ms for eight soft masked 17 x 17 slices, and 18 ms for a soft mask built at 1024 x 576. There the colour correction is not measurable, so the 2.5 ms above is a result of one computer and not a rule. These show the relative cost of the features within one run, not what a graphics card needs. The composition renderer (`--bench-comp`) is not touched by this change, and the default output path was not compared with 0.22.0 under identical conditions.

Command line: `--output-selftest` runs the check and prints the numbers above.

## What is new in 0.30.0: advanced output 2.0

Everything new costs nothing while it is not used ([ADR 0023](adr/0023-advanced-output-2.md), [OUTPUTS.md](OUTPUTS.md)). Measured with `--output-selftest` on the same software renderer (llvmpipe, 1280 x 720 window, three runs in a row, spread up to 25 percent):

- **Colour per slice** is a second pass of the same few operations in the shader when it is not at its default: slice and output colour together 10.3 to 12.0 ms per frame, against 7.5 to 9.2 ms with the output colour alone. At default it costs one uniform check.
- **Curved masks** cost the same per frame as polygon masks (7.3 to 8.6 ms against 7.4 to 8.3), because the texture is built once when the mask changes. Building a 32 point curved mask takes 7.0 to 7.2 ms at 1024 x 576 (a polygon of 4 points 2.2 to 2.9 ms, the work grows with the number of edges crossing each row).
- **Picture masks** are decoded on a thread of their own. Turning a 1024 x 576 picture into a mask texture takes 2.2 to 3.1 ms hard and 3.0 to 3.6 ms soft at 512 x 288; the decoder reduces any picture to 1024 x 576 once and keeps that copy (590 KB of normal memory per picture, in addition to the texture).
- **NDI of an output** reads the back buffer into two pixel buffers only while a receiver is connected: 7.3 to 9.6 ms per frame with one receiver (including the flip and the copy into the sender) against 4.5 to 6.0 ms without NDI, and no measurable cost with NDI on and no receiver. Since 0.137.0 the readback has three buffers and needs `3 x width x height x 4` bytes of video memory (11 MB at 1280 x 720, 100 MB at 3840 x 2160, twice that in 16 bit) and counts against the budget.
- **Output budget.** All of it, meshes, masks, delay ring and NDI readback, is estimated by `estimateOutputBudget` and measured by `OutputManager::gpuBytes`; the self test checks that both give the same number (2,506,880 B for eight soft masked 17 x 17 slices, 42,000 B for one plain slice). The limit is 384 MiB and only the NDI readback is refused when it does not fit; four 4K outputs with NDI and a delay of 8 frames would need about 540 MiB (a delay ring of 285 MiB and 253 MiB of readback buffers), one 1080p output with NDI and a delay of 2 needs 23.7 MiB for the delay ring and 15.8 MiB for the readback.

## What is new in 0.24.0: show sync

The sync system ([SYNC.md](SYNC.md), [ADR 0016](adr/0016-show-sync.md)) is built so that a show that uses none of it pays almost nothing, and one that uses it pays in small steps:

- **No cost when unused.** Every source is off by default. The timecode audio input is opened only while an input device is chosen, the Pro DJ Link socket (UDP 50001) only while Listen for Pro DJ Link beats is on, the StageLinq socket (UDP 51337) and its 64 KB receive buffer only while Listen for StageLinq devices is on, and all of them are closed again when switched off. MIDI clock uses the MIDI input of the Control page and adds no device of its own. An unused source has no socket, no audio device and no buffer.
- **One small update a frame.** The beat clock takes the observations that arrived since the last frame, merges them and advances the beat. Measured with a micro benchmark over two million frames (optimised build, one core): 0.04 microseconds a frame while no source delivers anything, 0.08 microseconds with eight MIDI clock ticks arriving every frame. That is well below a hundred-thousandth of a frame at 60 Hz.
- **Time stamps and threads.** MIDI clock ticks are time stamped in the MIDI input thread, so the frame rate adds no jitter to them. Pro DJ Link needs no thread: a non-blocking socket is read once a frame (at most 256 datagrams), and a beat is stamped when it is read, so its time is accurate to one frame. A decoded timecode frame is placed by the number of samples that followed it in the same block, not by the time of the read.
- **Timecode decoding is a small loop over the new samples.** The audio input collects samples in its own capture thread; the sync update drains them once a frame and decodes them in the same call, so the render thread does the decoding. One block of 800 samples (one frame at 60 Hz and 48 kHz) takes 4 microseconds, which is 0.25 ms of processor time for each second of audio (a 25 fps signal, 600 s measured twice, optimised build). The audio input runs only while a timecode device is chosen.
- **Cues are scanned, not indexed.** With no cue list, nothing runs. With a list (at most 512 cues, sorted when it changes) a frame compares the time window since the last frame with every cue, at most 512 comparisons, and only while a timecode source is valid.
- **Output frame lock.** With frame lock on and two or more outputs open, the outputs are drawn first and swapped together afterwards. Swapping one by one cost 4.5 to 5.1 ms of CPU time between the first and the last swap of two 1280 x 720 windows, with the frame lock it is 0.34 to 0.35 ms (software OpenGL, three runs). With a single output, or with the lock off, the path is as before.
- **Output delay costs memory only while used.** The delay ring is shared by all outputs and exists only while at least one open output has a delay above 0. At 1920 x 1080 with a delay of 2 it holds three pictures, 23.7 MiB of video memory, and costs 0.57 to 0.62 ms a frame for the copy (software OpenGL). With no delay set, nothing is allocated and nothing is copied.
- **Render loop.** Layers, effects and compositing are not touched. The default composition is unchanged.

Not measured: the cost of the sync system while VRChat runs, any real timecode source, DJ player or projector, and the swap skew on real graphics cards.

Command line: `--output-selftest` checks the frame lock, the delay and the sync bars and prints the numbers above for the output side.

## What is new in 0.25.0: node effects

A graph of nodes is compiled into one fragment shader ([NODES.md](NODES.md), [ADR 0017](adr/0017-node-effect-editor.md)) and runs like a hand written effect: one draw for the effect, the same header and footer, the same four parameters. A show that uses no node effect pays nothing for them.

- **No cost when unused.** With no `.nyxfx` file there is no node effect in the library and no program. The folder is scanned at start and when the editor saves or imports, at most 64 files, and a file is read only when its size or time stamp changed. The editor itself draws only while its window is open.
- **Compiling the text is cheap.** Turning a graph into GLSL took 8 to 24 microseconds for the four example graphs (7 to 13 nodes, medians of three runs). The driver then compiles the shader once; a graph that gives the same text reuses the cached source. Moving nodes, renaming and unused nodes change nothing in the text and cause no rebuild; typing a number into an unlinked input does, so values that move belong in Control, Macro or LFO nodes, which are uniforms.
- **Same speed as written by hand.** Four example graphs were run against hand written GLSL of the same effect (`--bench-nodes`, Mesa llvmpipe, 1920 x 1080, clip Plasma, effect time only). The ratio graph divided by hand was 0.92 to 1.17 in a run of 30 frames, 0.96 to 1.04 in a run of 60 and 0.91 to 1.07 in a run of 5, with no pair always on one side. The largest value, 1.17 for Mirror Swirl in the run of 30 frames, was 0.99 in the run of 60 and 0.96 in the run of 5, so the runs differ more from each other than graph and hand written effect differ (a short run on a software rasteriser is noisy, which is why three runs are given). The three pairs without feedback produce exactly the same picture (largest pixel difference 0); the Trails pair reads the previous picture and was timed, not compared pixel by pixel. Effect times were 12 to 21 ms for the four effects on this machine.
- **Picture reads are limited.** A graph may read the incoming picture up to 64 times a pixel. Blur counts its samples (2 to 16) and Edges counts 4. The status line of the editor shows the number. The limit protects against a graph that makes one frame take seconds; it does not make a graph cheap on a slow card.
- **The previous picture costs memory only when used.** A graph with a Previous Picture node needs a second picture buffer for that effect, the same as the built-in feedback effects. No other node allocates anything.
- **Modulation costs nothing extra.** The LFO is computed in the shader from the beat uniform, macros, MIDI, OSC, program values and the clock are one array of uniforms that is declared only when a node uses it, and Control nodes are the effect parameters that every effect has.
- **Nodes with memory** cost one draw into a texture of one pixel for each of them, per place where the effect is used. The monitor of the editor draws 480 x 270 pixels and reads one pixel back through three buffers with fences, only while its window is open; the live numbers are calculated once per frame, only while the editor is open.
- **Render loop.** Layers, effects and compositing are not touched. The default composition is unchanged.

Not measured: node effects next to VRChat, on a real graphics card, the driver compile time of a large graph (96 nodes) and of any graph on Windows.

Command line: `--bench-nodes FRAMES` runs the comparison and prints the numbers (`--bench-out` writes JSON); `--check-shaders` compiles the examples and a graph for every node in every kind of graph with the driver as well.

## What is new in 0.26.0: plugins

Plugins ([PLUGINS.md](PLUGINS.md), [ADR 0018](adr/0018-plugin-system.md)) are native code that gives modulation values or pictures. A show that uses no plugin pays nothing for them.

- **No cost when unused.** Plugins are off until the person enables one. A plugin that is not enabled is never opened, no thread exists for it, and no code of it runs. The folder is scanned at start and on request (at most 16 manifests of at most 16 KiB).
- **The render thread never runs plugin code.** Per frame it publishes a snapshot of audio and beat (a copy under a mutex), reads one atomic value for each plugin band that is used, takes the last picture of an image source the way it does for a camera, and runs a check of the clocks. A program that calls exactly this 200,000 times (not part of the repository, Linux, release build, five runs) needed 0.05 to 0.06 microseconds a frame with plugins off, 0.07 to 0.08 with all 8 slots read, 0.06 to 0.08 with plugins allowed and nothing enabled, and 0.16 to 0.21 with the example plugin running in two slots.
- **A plugin that hangs does not stop the picture.** Every call has a time budget (modulation 20 ms, image 100 ms, create and destroy 500 ms, loading 1 s). A call that is over its budget is abandoned and the plugin is switched off for the session. The tests measure the longest `update()` plus `modulation()` call on the calling thread during a hang and during a slow load, and it stayed below 100 ms.
- **Modulation sources run only when read.** A modulation plugin runs at about 60 calls a second and stops 3 seconds after the last read. The example plugin took 0.013 to 0.05 ms a call, so about 0.1 to 0.3 % of one core.
- **Image sources are 1280 x 720 at 30 frames a second.** A running image source holds about four to five frame buffers of 3.5 MiB in system memory and one texture of the same size on the graphics card, and goes through the existing live path (upload on the graphics card, release after the idle time). The example plasma runs at the full 30 frames a second (30.5 reported by the runner under software OpenGL).
- **Nothing else changes.** Layers, effects, compositing and the default composition are not touched.

Not measured: a plugin that does real work, plugin sources next to VRChat, timings on Windows (the plugin tests pass there), and the processor time of the example image source on its own.

Command line: `--plugin-selftest FOLDER` loads a plugin through the real engine and checks both source kinds (`--bench-out` writes JSON); `--no-plugins` switches plugins off for a run.

## What is new in 0.29.0: Shader 2.0

Shader clips with a `#pragma nyrexvj` line can write alpha and use Buffer A to D ([SHADERS.md](SHADERS.md), [ADR 0022](adr/0022-glsl-shader-2.md)). A shader file without such a line is compiled exactly as before and costs nothing extra.

- **A buffer is one more full-screen pass and 16 bytes per pixel.** Each buffer is a pair of 16 bit floating point pictures (current and previous). At 1920 x 1080 that is about 33 MB for one buffer and 133 MB for four, for every layer that shows such a shader. All shader buffers together stay inside 512 MiB; a buffer that does not fit runs at a smaller scale (down to a quarter) before it is refused.
- **Buffers exist only while they are used.** They are freed after 240 frames without drawing (about four seconds at 60 fps), on a reload and when the picture size changes, so a deck that is not shown does not keep video memory. The old deck keeps its buffers while a transition fades it out.
- **Alpha costs nothing measurable.** The same single pass shader took 12.3 ms per frame without and 11.8 ms with `alpha` (software renderer, 1280 x 720, 60 frames, so the difference is noise).
- **Measured** with `NyrexVJ --shader-selftest 60` on the Mesa software renderer (llvmpipe) at 1280 x 720, 60 frames each: a plain shader 12.3 ms (worst 13.3), an alpha shader 11.8 ms (14.1), two buffers 27.3 ms (37.1) with 29.5 MB of buffers, four buffers 49.3 ms (79.4) with 59.0 MB. These numbers show how the cost grows with every pass, they do not say how fast a real graphics card is. The test shaders are simple, a real feedback shader with more maths per pass costs more.
- **Not measured:** a real graphics card, 1920 x 1080 or 4K, a video as an input, and four layers with buffers at once.

Command line: `--shader-selftest [FRAMES]` runs the checks and the timing (`--bench-out` writes JSON).

## What is new in 0.82.0: copies from the graphics card are counted

[ADR 0076](adr/0076-gpu-zero-copy-audit-and-transfer-counters.md). No route of the video pipeline changed, so no video got cheaper or more expensive. What is new is what can be seen: `hardwareDownloads`, `downloadMs`, `downloadBytes` (every `av_hwframe_transfer_data` of a hardware decoded picture), `cpuConversions` (every picture the processor converted to RGBA) and `uploadP99Ms` in the video tooltip and the `--bench-video` JSON.

- **Measured here.** A 1080p test clip with the software decoder on the graphics card route: `hardwareDownloads` 0, `downloadBytes` 0, `cpuConversions` 0. The colour test clips in `nvj_media_tests` show the same, and the processor route counts one conversion per picture.
- **Allocation of a downloaded picture.** A throwaway program measured the allocation and the first write of an NV12 picture (`av_frame_get_buffer`): 0.008 ms for 1080p and 0.030 ms for 4K when allocated each time, 0.004 and 0.018 ms from a pool, on Linux with glibc (mean of three runs of 120). Not a gap there; Windows was not measured.
- **Not measured, because it needs hardware that was not available:** hardware decoding (copy time, bytes, CPU and graphics card load, p95 and p99 with a real card), what decoding on the second graphics card of a laptop costs against the first (the graphics card choice of 0.102.0, `M-FF-6`), 4K at 60 frames a second, next to VRChat. The test `M-FF-2` asks for these numbers.

## What is new in 0.31.0: video pipeline audit

[ADR 0024](adr/0024-video-pipeline-audit-and-measurement.md). The routes of the video pipeline were not changed, so no video got cheaper or more expensive; what is new is what can be seen and how it was checked.

- **First picture.** The time from opening a decoder to its first picture (opening the file, finding the first key frame, decoding it) is shown in the video tooltips and written as `firstPictureMs` by `--bench-video`.
- **Upload spread.** The upload time has a 95th percentile and a largest value over the last 120 uploads (tooltip and `uploadP95Ms`, `uploadMaxMs` in the JSON), because a mean of 3 ms can hide one upload of 30 ms.
- **HDR.** PQ and HLG files are marked in the monitor and tooltips, with the peak the file declares (MaxCLL or the mastering display) when it has one. They are not converted unless **Tone map HDR videos to SDR** is on (Settings, Video, Colour) and the graphics card converts the video; the processor conversion and HAP videos stay as they are, and the monitor says which of the three cases a video is in. See [COLOR.md](COLOR.md).

Measured with `scripts/bench_video.py --seconds 6` (Linux, 2 cores, FFmpeg 6.1, Mesa llvmpipe, 1920 x 1080 output, one run per scenario, **software renderer only, no hardware decoder**):

| Scenario | Decoder | First picture | Upload mean | Upload p95 | Upload max |
| --- | --- | ---: | ---: | ---: | ---: |
| 1x H.264 1080p | h264 (processor) | 35.9 ms | 3.2 ms | 8.9 ms | 32.8 ms |
| 4x H.264 1080p | h264 (processor) | 105.7 ms | 8.4 ms | 39.3 ms | 58.6 ms |
| 1x H.264 4K | h264 (processor) | 94.4 ms | 72.3 ms | 156.6 ms | 167.7 ms |
| 1x HEVC 1080p (10 bit) | hevc (processor) | 65.6 ms | 4.8 ms | 8.1 ms | 32.0 ms |
| 1x AV1 1080p | libdav1d (processor) | 12.5 ms | 4.1 ms | 7.1 ms | 29.5 ms |
| 1x HAP 1080p | HAP direct upload | 1.7 ms | 1.1 ms | 1.4 ms | 1.9 ms |
| 1x HAP Alpha 1080p | HAP direct upload | 2.4 ms | 1.4 ms | 2.6 ms | 4.3 ms |
| 1x HAP Q 1080p | HAP direct upload | 12.8 ms | 1.5 ms | 2.5 ms | 2.9 ms |
| 1x HAP 4K | HAP direct upload | 6.1 ms | 2.9 ms | 4.4 ms | 5.3 ms |
| 4x HAP 1080p | HAP direct upload | 6.8 ms | 1.1 ms | 2.4 ms | 8.9 ms |
| 2x H.264 1080p + 1x H.264 4K | h264 (processor) | 61.4 ms | 11.5 ms | 49.1 ms | 150.1 ms |

The upload times of the decoded video are the time a software rasteriser needs to take the planes, so they say how the figures behave, not what a graphics card does: they grow with the picture size and with the number of videos, the HAP uploads are an order of magnitude smaller than the plane uploads, and the largest value of the plane uploads is several times the mean. Several videos open at the same time slow each other down on two cores, which is why the first picture of the four H.264 videos is later than that of one.

Does the new measuring cost anything? The old build (without these changes) and the new one were measured alternately, three runs each, the processor time of NyrexVJ without the software rasteriser in percent of one core:

| Scenario | Before | After |
| --- | --- | --- |
| 1x HAP 1080p | 4.0 to 4.2 | 4.1 to 4.4 |
| 1x H.264 1080p | 15.5 to 16.5 | 15.9 to 16.8 |
| 1x HEVC 1080p | 30.3 to 30.9 | 30.4 to 31.0 |

No difference outside the spread. Numbers of different sessions on this machine can not be compared: a first set of the same scenarios on the old build gave 2.7, 13.8 and 37.2, the figures of 0.18.0 in [MEDIA.md](MEDIA.md) 5.7, 16.3 and 24.9, and a single run of the full set of scenarios showed 27.7 MB of video memory for HAP 4K once (7.9 MB alone, three times), probably a thumbnail that was being decoded at that moment. Only alternating runs of two builds are a comparison.

Not measured, because it needs hardware that was not available: hardware decoding (decode time, copy back, upload, processor and graphics card load), 4K at 60 frames a second on a real graphics card, the cost next to VRChat and in VR, and the video memory the driver adds. The checklist for a computer with a real graphics card is in [MEDIA.md](MEDIA.md), section Zero copy.

## What is new in 0.32.0: 3D Engine 2.0

[ADR 0025](adr/0025-3d-engine-2.md). Skinning and morph targets are done by the graphics card, so the processor only evaluates the joint matrices of the figures once per frame. Opaque models and the built-in scenes take the same path as before.

- **Old scenes are not slower.** Alternating old and new program, three runs each, `--bench-scene 2:150`, 1920 x 1080, Mesa software renderer: Torus Knot Mesh 142.4 to 149.4 ms per frame (graphics card time) in the old program and 144.3 to 152.1 ms in the new one, Chrome Orbs Mesh 214.2 to 224.1 and 216.9 to 224.4 ms. The differences are inside the spread of the runs. All seven built-in scenes also give the same pixels in both programs (21 pictures compared).
- **Cost of the new features,** one layer at 1920 x 1080, a tube of 64,000 vertices and 127,488 triangles, `--bench-scene 1:60:"Model: bench_..."`, three runs each (graphics card time per frame, software renderer): plain 164.1 to 169.5 ms, skinned with two joints 174.1 to 175.1 ms (about 5 percent more), eight morph targets 180.2 to 186.1 ms (about 9 percent), skinned and morphed 188.9 to 196.9 ms (about 14 percent), blended 167.7 to 169.4 ms (the same as plain: one extra sorted pass of one mesh). The models are made by `scripts/make_bench_models.py`.
- **Memory.** Geometry in video memory for that tube: 6.4 MB plain, 7.9 MB skinned (24 bytes per vertex), 18.7 MB with eight morph targets (24 bytes per vertex and target), 20.2 MB with both. The joint texture is 64 KiB for all figures of a frame (1024 joints at most) and is allocated once with the renderer. Morph data lives per mesh, not per layer: layers that play the same model share it.
- **Limits that protect frame times:** 128 joints per skin, 1024 joints per frame, 32 morph targets per mesh with the eight strongest weights applied per draw, 640 MiB of video memory per scene. 576 figures of a two-joint model draw 512 of them and report the 64 that were skipped.
- **Program size.** The stripped Linux Release program grew from 8,176,272 to 8,340,120 bytes (+160 KiB, with Meshopt), and a build with `-DNYREXVJ_DRACO=ON` is 8,704,664 bytes.
- **Not measured:** a real graphics card (the numbers above show how the cost grows, not how fast a card is, since a software renderer is limited by the processor), 4K, several skinned figures at once on a card, anything on Windows or next to VRChat.

Command line: `--scene-selftest FOLDER` draws the test models through the real renderer and checks the pixels (`--bench-out` writes JSON with `frameMs` per model for a 256 x 256 picture including the read back, which is only a smoke test of the speed).

## What is new in 0.34.0: long run tests

[ADR 0027](adr/0027-live-stability-and-hardware-test-matrix.md), [TESTING.md](TESTING.md). `--soak SECONDS[,FPS]` runs the program like a show for a given time and samples it; `scripts/measure_live.py` samples it from outside, together with other processes and the graphics card. The program itself got nothing new at run time: the option exists only when it is given, and nothing is sent anywhere.

- **Run:** `--soak 300` on the build server (Linux, 2 processor cores, Mesa llvmpipe, 1920 x 1080), 300.5 seconds, 940 frames, 14 look changes, 42 deck switches and 27 quality changes, no OpenGL error. Between the first and the last third of the run after the first quarter: memory of the process 302.2 to 321.6 MiB (+19.5, limit 64), the program's graphics estimate 54.7 to 53.0 MiB (-1.7, limit 16), threads 7 to 7, handles 9 to 9. No growth above the limits was found. `measure_live.py` ran next to it and saw 299 to 322 MiB (+22.7) and 196 percent of one core on average (two cores, the software renderer's threads included).
- **What this does not show.** A software renderer needs about 320 ms for a frame at 1920 x 1080 here (95th percentile 696 ms), so every one of the 940 frames was over the 16.7 ms budget and the frame time numbers say nothing about a real graphics card. The memory rose by about 20 MiB in five minutes: that is within what caches filling look like, and five minutes cannot tell it from a slow leak. A three hour run on real hardware is the open manual test `M-SOAK-1`.
- **Not measured:** a real graphics card, the memory of the graphics driver (the soak run reports the program's own estimate), latency, VRChat running next to the program, and everything on Windows.

## What is new in 0.35.0: recording

[ADR 0028](adr/0028-live-recording.md), [RECORDING.md](RECORDING.md). On the render thread a recording costs one scaled copy on the graphics card (`glBlitFramebuffer`) and the start of an asynchronous read back (`glReadPixels` into one of three pixel buffers, with a fence that is polled without waiting). The colour conversion, the encoding and the writing run on one thread at background priority. A recording that does not run costs nothing.

- **Measured (`--bench-record all:90`)**, Linux, 2 processor cores, Mesa llvmpipe, 1920 x 1080, look "Neon Club", 90 frames per format, 60 frames per second grid, quality 70. The frame time without recording is 173.8 ms on average. With recording: H.264 199.9 ms (+26 ms, no frame dropped), Motion JPEG 193.3 ms, HAP 202.9 ms, HAP Alpha 209.7 ms, HAP Q 207.2 ms, VP9 220.2 ms, FFV1 231.9 ms, ProRes 4444 252.4 ms (34 of 90 frames dropped) and ProRes 422 HQ 262.0 ms (13 of 90 dropped). The full table is in [RECORDING.md](RECORDING.md).
- **What these numbers are.** The graphics work of the copy is done by the processor in a software renderer, on the same two cores as the encoder thread, so the capture call takes about 20 to 34 ms here. On a graphics card the call only queues work. These numbers show that every format runs to the end, which formats the encoder cannot keep up with (the pool fills up and frames are dropped and counted) and that the render loop never waits; they do not show the cost on a real graphics card.
- **Independent of the graphics card (`--record-selftest`):** against an encoder that needs 250 ms per frame, 90 frames pass the render loop in about 7 ms in total, the slowest capture call is below 1 ms, and about 80 frames are dropped and counted.
- **Not measured:** a real graphics card (the cost of the copy, the fences and the read back with real drivers), the hardware encoders, VRChat running next to the program, a recording at 4K, and everything on Windows.

## What is new in 0.43.0: text and particles

Text and particle clips ([GENERATORS.md](GENERATORS.md), [ADR 0036](adr/0036-text-particles-chains.md)) are built so that a clip that is not on a layer costs nothing and one that is costs a bounded amount.

- **No cost when unused.** A text atlas is baked when its clip is first needed, on a worker thread, and freed two minutes after the last use. A particle clip holds its buffer only once it has been drawn. With no text or particle clip in the show, nothing of this exists.
- **Bounded cost when used.** A text is at most one atlas of 4 MiB and one draw call. Particles are simulated on the processor in at most 8 steps of 1/60 s a frame and drawn in one instanced call, and the number alive is capped by Settings, Performance, Text and particles, Particle limit per layer (64 to 16,384, default 2048, 24 bytes each). A step creates at most 256 particles and a burst at most 500.
- **Memory is shown.** The Memory block of the performance page lists Text and particles next to render targets and thumbnails.
- **How to measure it.** `NyrexVJ --generator-selftest 120 --bench-out result.json` times a flat layer, a text layer and particles at 512, 2048, 8192 and 16,384 and writes the milliseconds per frame, the number alive and the graphics memory. On the build machine of this release (Mesa llvmpipe, 960 x 540, no graphics card) the growth was 7.6 ms for the flat layer, 13.9 with text, 13.7 with 512 particles, 15.6 with 2048, 24.0 with 8192 and 33.6 with 16,384. A software renderer draws every sprite on the processor, so these numbers show how the cost grows with the limit and not how a graphics card behaves. A measurement on a real card is an open manual test (M-GN-1).

## What is new in 0.44.0: GPU particles

GPU particles ([GENERATORS.md](GENERATORS.md), [ADR 0037](adr/0037-gpu-particles.md)) move the simulation of a particle clip onto the graphics card. They are off by default, and when they are off nothing of this exists.

- **Bounded memory.** 64 bytes per particle. One budget for all GPU clips together (Settings, Performance, Graphics memory for GPU particles, 8 to 512 MB, default 64). A pool that does not fit is cut, and one that cannot be made at all runs on the processor. The budget is returned when a pool or clip is released, and the memory page of Settings counts the buffers under Text and particles.
- **Bounded work.** One update pass and one instanced draw per place, at most 8 steps of 1/60 s a frame, at most 131,072 births in a step. The update costs the slots in use, not the particles alive.
- **Measured here.** `NyrexVJ --gpu-particle-selftest 8 --bench-out result.json` gave, on a software renderer with no graphics card, an update of 0.44 ms for 16,384 slots up to 32 ms for 1,048,576, and a draw of 23 ms up to 856 ms at 1920 x 1080 and 42 ms up to 1382 ms at 3840 x 2160. The cost is linear in the pool. A software renderer draws every sprite on the processor, so these numbers do not predict a graphics card. A measurement on a real card is an open manual test (M-GP-1).

## What is new in 0.45.0: graphics memory, diagnostics and warnings

Graphics memory diagnostics ([ADR 0038](adr/0038-gpu-diagnostics.md)) extend the Performance page; there is no second profiler. Everything is passive until a threshold is crossed, and the memory budget is **off by default**.

- **Two kinds of numbers, kept apart.** Measured by the graphics driver: total, free and evicted video memory for the whole card, from `GL_NVX_gpu_memory_info` or `GL_ATI_meminfo`, read once a second and shown only if the driver gives usable values. Estimated by NyrexVJ: what it allocated (render targets, thumbnails, images with their mip levels, videos, 3D scenes, effect buffers, text and particles), split into what cannot be released now and what belongs to clips that are not playing. The budget is compared with the estimate only.
- **API limits.** OpenGL has no portable memory query. The two extensions exist on NVIDIA drivers, on AMD drivers and in Mesa, return kilobytes in a `GLint`, and say nothing about which program uses what. A software renderer exposes them with meaningless values (a wrapped negative number was seen on the build machine) and the program rejects them. No DXGI or Vulkan query is built because it could not be run here; it is the proposed way to get the operating system's budget for this process on Windows.
- **Frame time.** The Measured table gains the slowest 1 %. Below the memory block, a 60 second window gives P95 and P99 (histogram buckets of 0.25 ms up to 64 ms, rounded up to a bucket edge, shown after 120 frames), the late frames (more than 1.5 times the budget) and the dropped frames (estimated from the time between frames, since OpenGL gives no present statistics; pauses of two seconds or more are not counted).
- **Upload traffic.** The bytes of every video and live source frame handed to the driver are counted exactly (without row padding): bytes per second, the highest second of the last ten and the total. Images and models load once and are not counted.
- **Warnings.** Slow frames (P99 above 150 % of the budget, critical at 200 %), dropped frames (5 a minute), memory near (85 %) and over the budget, resident memory over the budget, little free driver memory (under 10 % or 256 MiB), driver evictions (any in 30 s, critical from 20) and very high upload (1.5 GB/s). They rise after 2 s and clear after 6 s. The first, second and fourth limits are settings.
- **Budget and release.** With a budget (256 MB to 64 GB) the estimate is checked every 0.25 s. Over it, loaded clips that are not playing and were idle for 5 s are released, prepared videos first, then images, then 3D scenes, longest idle and biggest first, at most 8 per pass, only those of 1 MiB or more, until 85 % of the budget is reached. A playing cell is never released. In this mode only the playing and the next cell of a layer are loaded, so a clip that was not used for a few seconds really is idle. A released image loads again when launched.
- **Pressure steps.** 3 s over the budget raises the step, 12 s under 75 % lowers it: 1 stops preparing the next clips, 2 releases after 1 s instead of 5 s, 3 draws layers at 75 % and 4 at 50 % (the last two only with the extra setting). While a step is raised, idle clips are also released down to 70 % of the budget so that it can come back down.
- **Measured here.** `NyrexVJ --gpu-diag-selftest 5 --bench-out result.json` on a software renderer (Mesa llvmpipe, 1920 x 1080, eight images of 3584 x 3584 pixels of 65 MiB each): the estimate was 570 MiB with every image loaded and 178 MiB after the release against a budget of 256 MiB (6 images released in 6.6 s, the playing and the next image kept), a released image was ready again 5 frames (253 ms) after its launch, four playing images of 300 MiB resident reached step 4 after 22 frames of half a second and layers at 50 %, and after the playing images were removed it came back to step 0 after 47 frames of one second. A frame took 53.7 ms with the budget off (8 images loaded) and 53.3 ms with it on (2 loaded), five frames each, which is within the noise of a software renderer: no speed up is claimed, and the budget is for keeping memory inside a number, not for speed. Real graphics cards are an open manual test (M-GD-1 to M-GD-3).

## What is new in 0.46.0: the shader editor and its preview

The Shader editor window ([ADR 0039](adr/0039-shader-playground.md)) draws a small live preview of the shader being edited. The engine holds nothing for it while the window is closed or Live preview is off.

- **Where the cost goes.** One extra pass per drawn frame at 480 x 270 into its own target, drawn after the main frame's GPU timer ended, so it never counts in the frame time of the Performance page. Its buffers (a shader with `buffer` lines) count in the shader memory and in the 512 MiB budget of Shader 2.0.
- **A cost control.** The preview measures its own GPU time without waiting for the result. A new working version is drawn one frame at a time until three results are in. An average over 20 ms draws only every n-th frame (up to every 15th), an average over 120 ms or one frame over 360 ms stops it until Resume or a new working version. Results of the previous version are dropped after a swap.
- **Compiles.** Typing never compiles: 0.6 s of quiet (at most 2.5 s while typing goes on, 0.35 s between compiles). With `GL_ARB_parallel_shader_compile` or `GL_KHR_parallel_shader_compile` the driver compiles and links in its own threads and the engine checks once per frame without waiting (20 s limit). Without it the driver compiles during the call and the window says so.
- **Measured here.** `NyrexVJ --shader-editor-selftest 60 --bench-out result.json` on a software renderer (Mesa llvmpipe, 960 x 540, two runs): a frame without the playground 2.9 and 3.1 ms, with a light preview 3.1 and 3.0 ms (the wall clock of the whole frame, noise of about 0.2 ms), the GPU time of a two pass preview 1.7 and 1.8 ms per drawn frame, the median compile 0.6 and 0.4 ms and the slowest 1.5 and 0.4 ms. A deliberately heavy shader took 184 and 188 ms per frame for the three frames it was allowed to draw, and after the cost control paused it the frame was back to 2.9 and 2.8 ms. Mesa has a shader cache and the test shaders are tiny, so the compile times say nothing about a real driver, and the numbers of a software renderer do not predict a graphics card.
- **Not measured.** A real graphics card, the compile time of a large shader on NVIDIA, AMD or Intel drivers, the stall of a driver that compiles on the spot, an editor open during a long show.

## What is new in 0.47.0: video routing

Route clips and sender sources ([ADR 0040](adr/0040-video-routing.md)) copy pictures on the card. Nothing is allocated, copied or drawn without a route clip or a chosen sender source, and `--routing-selftest` checks that.

- **Where the cost goes.** One `glBlitFramebuffer` into a copy for every source that is used (the layer after its effect chain, the mix after a layer, the master after its chain), at the size and format of that picture (RGBA8, or RGBA16F for a float chain); one more blit for every layer that plays a route clip; for every sender that runs with a source other than Master, one final pass at the output size into its own target. A source layer that is faded out to opacity 0 is drawn while something uses it. While the Video routing window is open, every source also gets one small downsample (160 x 90) every second frame.
- **Memory.** A copy is width x height x 4 bytes (8 for a float chain), a feedback source holds two, a sender copy is one output picture. Copies are released 90 frames after the last use and when the resolution changes, the sum is limited to 512 MiB (over it a source is not copied and the log says so once), and it counts in the memory estimate of Settings, Performance.
- **Measured here.** `NyrexVJ --routing-selftest 200 --bench-out result.json` on a software renderer (Mesa llvmpipe, 960 x 540, two cores, three runs, wall clock of the whole frame, four ramp shader layers): 24.3 to 25.5 ms per frame. A layer that plays a route clip instead of the fourth shader layer: 24.2 to 24.8 ms, which is -1.3, +0.5 and 0.0 ms against the shader layer (inside the noise). One sender with Layer 1: +2.4, +5.6 and +2.8 ms. Two senders with a group (Layers 1-3 and 1-2): +7.5, +2.1 and +6.5 ms. One routed source costs one picture of memory, 2,073,600 bytes at 960 x 540. The spread from run to run is several milliseconds on this shared container, and a software renderer pays for every full-size pass in a way that a graphics card does not, so no number here predicts a graphics card.
- **Not measured.** A real graphics card, 1080p and 4K, a show with four routed layers for hours, a recording of a routed source, an NDI or Spout receiver on the other side of a routed sender.

## What is new in 0.48.0: network sync

Off by default; with the role Off no socket is opened, no key is made and the sync system does nothing ([ADR 0041](adr/0041-multi-pc-sync.md)).

- **Where the cost goes.** Once per frame the update step of the sync system: on a master it reads 150 control values, builds the state vector of 159 floats and compares it with what each follower knows; on a follower it drains the socket, applies the changes and reports one phase observation to the beat clock. Packets are checked with an HMAC-SHA256 of at most 1200 bytes. There is no thread: the socket is non blocking and polled in the frame.
- **Bandwidth.** About 12 datagrams and 1.1 kB/s from a master to one follower while nothing changes (clock beacons every 0.1 s, a keyframe every 5 s, the manifest every 5 s), and about 38 datagrams and 2.9 kB/s while three controls move continuously (at most 30 deltas a second). A follower sends about a ping a second.
- **Measured here.** `NyrexVJ --netsync-selftest --bench-out result.json` on a software renderer (Mesa llvmpipe, two cores, repeated runs): the update step took 10 to 12 microseconds on average on a follower and 16 to 18 on a master, the worst single call on a master between 0.2 and 2.1 ms (the scheduler of a busy two core machine), and one call on a follower about 8 ms (the first one, which opens the socket and creates the key); the beat of the follower stayed 5.3 to 6.0 ms (mean) and at most 8.7 ms (worst) away from the master over about 970 frames, with 25 percent packet loss in the run. `scripts/test_netsync_two_instances.py` (two real programs at 960 x 540, about 8 to 13 frames a second each): 2 to 12 ms mean in the calm phase, 4 to 12 ms with 25 percent loss and up to 25 ms delay, 5 to 17 ms after a 6 s outage, 31 ms worst of all runs (three runs, three seeds). The frame time of these programs is large, so the error is dominated by it.
- **Not measured.** A real network, 60 frames a second with a full show, three or more PCs, a graphics card, the cost on Windows, and the cost of the sync next to VRChat.

## What is new in 0.49.0: hot standby

Off by default; with Use hot standby off the failover system does nothing, and a PC that is not a follower never holds its output ([ADR 0042](adr/0042-hot-standby.md)).

- **Where the cost goes.** Once per frame the update step of the failover system: it reads the decoder faults of the playing layers, the number of open output windows and the state of the sync follower, builds the readiness report from eleven small checks and moves the state machine. Once a second a follower adds 10 bytes to its Ping and a master adds 13 bytes to each of its ten Clock beacons a second (counted from the encoders). While a PC is a standby its master output is multiplied by zero in the last pass; that is no extra pass.
- **Measured here.** `NyrexVJ --failover-selftest --bench-out result.json` on a software renderer (Mesa llvmpipe, two cores, two runs after the last change): the update step took 12.6 and 13.1 microseconds on average, the worst single call 647 and 131 microseconds. Detection of a lost primary 3.02 s with the lost-after time set to 3 s; the leader answered a probe follower 0.035 s after the decision in the self test and 0.08 to 0.13 s in real programs. These are the numbers of a loopback network and software rendering at 8 to 13 frames per second.
- **Not measured.** A real network, two real PCs, 60 frames a second with a full show, a graphics card, Windows, the cost next to VRChat and the cost of the readiness report with a very large show (the fingerprint walks the used decks and their cells once a second).

## What is new in 0.50.0: release gates and the media churn run

[ADR 0043](adr/0043-release-quality-gates.md), [RELEASE.md](RELEASE.md). The limits for frame times that the soak run never had are written down in `tests/hardware/gates.json` and judged by `scripts/release_gate.py`. Nothing here changes the render loop.

- **Where the cost goes.** A normal run builds the `conditions` block once at the start and once at the end (a few string reads and a call for the system information). A media run (`--soak-media`) imports the files of its folder before the run, launches and clears clips on a timer, and once a second counts the layers whose clip has failed. Nothing is added to a frame.
- **Measured here.** A 30 s media run on a software renderer (Mesa llvmpipe, two cores, 1920 x 1080, six files: two 3D models, an image and three videos): 417 frames, 335 of them over the budget of one frame period, which is what a software renderer does and says nothing about a card; 14 launches, 3 clears, no clip failed, no OpenGL error. A 20 s media run with an image and two 3D models also passed.
- **Limits proposed for a real card** (60 fps target, period 16.7 ms): P95 of the work time within one period, P99 within 1.5 periods, longest frame 100 ms, at most 2 percent of frames over a period, at most 0.5 percent missed frames, at least 97 percent of the target frame rate. They are starting points, not results.
- **Not measured.** Any graphics card, any frame time against these limits, VRAM growth against the card (`scripts/measure_live.py` against `nvidia-smi` or the Windows counters), a run on Windows, a long media run with video decoding through a hardware decoder.

## What is new in 0.66.0: feedback buffers

[ADR 0060](adr/0060-gpu-feedback-lab-budget-pool-freeze-reset-and-feedback-effects.md). The pictures that feedback effects keep (Trails, Hue Feedback, Time Echo, Motion Smear, Feedback Transform, Accumulate and, since 0.108.0, Slit Scan) get a memory budget, a pool for reuse, Freeze and Reset. Nothing here changes a show that has no feedback effect.

- **Where the cost goes.** Each feedback effect keeps one 8 bit picture of the size of its layer (3.7 MB at 1280 x 720, 8.3 MB at 1920 x 1080, 33.2 MB at 3840 x 2160) and copies its output into it once per frame. A buffer is made when the effect starts (one clear), reused from the pool when one of the right size is waiting, and released when the effect stops. The pool holds at most 8 buffers and drops one after 300 frames without use; its memory is part of the estimate under Settings, Performance, Memory (new line Feedback buffers). The budget (Settings, Performance, Feedback, 256 MB at the start, 0 = off) makes a new buffer three quarters, half or a quarter of the picture when the full size does not fit, and refuses it when even that does not fit.
- **Measured here.** Mesa llvmpipe, 1280 x 720, one layer with a grey clip, milliseconds per frame, 60 frames after 6 warm-up frames, final run (the other two runs differ by up to 3 ms): no effect 14.4, Trails 23.5, Time Echo 31.5, Motion Smear 26.8, Feedback Transform 26.3, Accumulate 25.8, Time Echo frozen 30.8; four layers 43.0 without an effect and 110.4 with a Time Echo on each. Feedback memory: 3,686,400 bytes for one picture, 14,745,600 for four. A 1,200 frame run with random changes of resolution, deck, quality, budget, freeze, reset and effects peaked at 12.4 MB of feedback memory and ended at 0 bytes after every effect was switched off.
- **What it costs to be under the budget.** A buffer that runs smaller is filled by taking every n-th pixel and read back with bilinear filtering, so trails get softer and a little rougher. With a half size buffer and a half-life of one second, 8 % of the pixels were still one step above black 15 seconds after the picture went black, where the full size buffer was fully black.
- **Freeze is not a saving.** A frozen effect still reads the old picture; only the copy into the buffer is skipped (30.8 ms frozen against 31.5 ms running).
- **Not measured.** A graphics card, Windows, the cost next to VRChat, a run of hours, the first frame of a new buffer on a real driver, and what the budget does on a 4K output with many layers.

## What is new in 0.67.0: passes that only copy

[ADR 0061](adr/0061-gpu-effect-graph-optimizer-skip-passes-that-only-copy.md). When the master chain is empty and the colour grade, the level, Blackout and the hold change nothing, the last pass of a deck only copies its input, so the last layer is now drawn straight into the picture that pass would have written. With a colour look (LUT) the look reads that picture and writes the output, so the scratch picture and the copy back are gone. During a deck transition the two decks do the same. The switch is Settings, Performance, Render graph, Skip passes that only copy (on at the start, written to `settings.json` only when it is off); the line under it counts the passes and copies that were skipped.

- **The picture is the same.** Every render test draws the same frame with the switch off and on and compares every byte of the output; 0 bytes differ in all of them and in the five benchmark cases. Where a master effect, a grade, a level below full, Blackout or the hold is on, the old path runs, because a master effect can leave an alpha below 1 that the final pass forces to 1.
- **Measured here.** Mesa llvmpipe, 1280 x 720, milliseconds per frame, four alternating rounds with the switch off and on and 200 frames in all per side, average with the median in brackets: one layer 17.05 (16.06) to 10.66 (10.32), -37.5 %; four layers 50.61 (49.16) to 44.50 (43.03), -12.1 %; four layers with a colour look 65.21 (62.58) to 56.74 (54.51), -13.0 %; four layers with a master effect 57.09 (56.02) to 56.86 (54.72), no change, as intended; a fade between two decks 85.47 (83.28) to 71.19 (69.81), -16.7 %. The 99th percentile and the worst frame are in the ADR; they move by -24 % to +14 % in both directions and, because the master effect case (same work in both modes) differs by +14 % at the 99th percentile, they are noise.
- **Memory.** With a colour look the estimate drops by one picture of the output size (3,686,400 bytes at 1280 x 720, 8,294,400 at 1920 x 1080, 33,177,600 at 3840 x 2160): 32,382,246 to 28,695,846 bytes in the benchmark. Without a colour look nothing is allocated in either mode.
- **What carries over to a graphics card.** The number of passes does. The milliseconds do not: a pass costs 6 to 7 ms here because a processor draws every pixel, and on a graphics card a copy of this size is a fraction of a millisecond. Expect a smaller saving in time and the same saving in memory.
- **Not measured.** A graphics card, Windows, 4K output, the cost next to VRChat and a run of hours (`M-GRF-1`).

## What is new in 0.68.0: music on 3D materials

[ADR 0062](adr/0062-audio-reactive-3d-materials-sources-and-targets-for-scene-bindings.md). The bindings of a 3D scene got the beat and eight spectrum bands as sources and six material targets (Colour shift, Roughness, Texture shift X and Y, Inflate, Ripple); an object, a light and a camera now have four rows instead of two. No new audio analysis runs: the bands are means of the bins the analyser already computes and the beat is a function of the beat position.

- **Processor.** The evaluation of a scene adds up the rows once per frame. For 512 instances (64 objects with a ring of 8) it took 70.7 to 77.7 microseconds without bindings and 83.5 to 87.1 with four material bindings on every object (best of three rounds, three runs, llvmpipe machine), so 13 to 16 microseconds more per frame. Eight bands cost eight means of 16 numbers, computed once per frame and only for a scene that is drawn.
- **Graphics card.** No texture, buffer, thread or readback is added, so the graphics memory does not change. Each draw sets six more uniforms (`uHue`, `uRoughAdd`, `uUvShift`, `uInflate`, `uRipple`, `uDeformRadius`); the vertex shader branches on `uInflate` and `uRipple`, the fragment shader on `uHue`, and a scene without material bindings takes none of them. A scene with deformation costs one normalisation and one sine per vertex.
- **Measured here.** 24 spheres at 256 x 256 on Mesa llvmpipe, 40 frames, three runs, average milliseconds per frame: 6.0 to 6.3 without bindings, 5.2 to 6.2 with the bindings and the switch off, 5.6 to 7.9 with them on. The difference is inside the noise of this machine.
- **The switch.** Settings, Performance, Music moves 3D materials (on at the start). Off leaves the six material targets out; Size, Glow, Twist, Lift, Light and Zoom are not affected.
- **Not measured.** A graphics card, Windows, a deformed mesh with many vertices, and a long show (`M-MBD-1`).

## What is new in 0.69.0: the virtual camera

[ADR 0063](adr/0063-virtual-camera-glide-roll-offsets-and-gltf-cameras-for-3d-scenes.md). A scene camera got a roll, a look-at offset, shot lengths, a glide between cameras, seven camera targets for the bindings, three layer controls and cameras imported from a model. The camera is one view matrix per draw, as before.

- **Processor.** Working out a pose and a view for a scene with 8 cameras, a glide and 3 bindings took 0.148 to 0.160 microseconds (best of 5 rounds of 20,000 evaluations, three runs, llvmpipe machine). It is done once per draw of a scene, not per object.
- **Graphics card.** No texture, buffer, thread or readback is added, so the graphics memory does not change (`estimatedGpuBytes` 58,290,528 in both builds in the benchmark). The view matrix gets a roll and a look-at offset, and the far plane is moved out by the length of the offset so a moved camera does not clip the scene.
- **Measured here.** 256 x 256, 8 cameras, average milliseconds per frame on Mesa llvmpipe, three runs: 0.80, 1.10 and 0.84 with hard cuts, 0.79, 1.00 and 0.88 with the switch off and 0.74, 0.82 and 0.86 with a glide and bindings; the modes are inside each other's noise. `--bench-scene` on the same machine, 0.68.0 against this version (average ms per frame): Torus Knot Mesh 154.9 and 154.5, Chrome Orbs Mesh 250.8 and 253.2. A scene that does not use the new features draws byte for byte the same picture as in 0.68.0.
- **The switch.** Settings, Performance, Camera moves in 3D scenes (on at the start). Off gives the old camera.
- **Not measured.** A graphics card, Windows, a long show with a gliding camera and live audio, and the cost next to VRChat (`M-VCM-1`).

## What is new in 0.70.0: the shared 3D scene

[ADR 0064](adr/0064-shared-3d-scene-hierarchy-model-reuse-and-shared-worlds-across-layers.md). A scene document got a parent for its objects, a model that is used twice is built once, layers can be drawn into shared worlds with one depth buffer each, and instances outside the view are not drawn.

- **Processor.** The frustum test is six plane tests per instance and runs only for instances that are not skinned and have no Inflate, Ripple or morph target; it was not timed on its own. In a wide test scene 26 of 40 instances were skipped (14 drawn). The hierarchy is linked once when a scene is built, not per frame; the evaluation of a scene adds the parent's matrix as it did for a node with a parent in a model.
- **Graphics card.** Each world in use has a depth renderbuffer of the size of its layers, 4 bytes per pixel: two worlds of 256 x 256 held 524,288 bytes in the test, and at 1920 x 1080 it is about 8 MiB per world (the 8.0 MiB of the depth buffer in [SCENE3D.md](SCENE3D.md)), at most four worlds. The sum is part of the 3D depth total in the memory report, and a world that no layer used for 180 frames is freed (0 bytes in the test). A model used twice has half the vertices and half the graphics memory (24 against 48 vertices, 2,448 against 4,896 bytes). A member layer needs no extra picture: it is drawn into its own layer texture as before.
- **Measured here.** Four layers of the same scene at 256 x 256 on Mesa llvmpipe, average milliseconds per frame, one run: 63.42 with every layer on its own and 41.11 in one shared world. That is one run on a software rasteriser, so it says that sharing was not slower here and no more; no speedup is claimed. A scene that does not use a world or a parent draws byte for byte the same picture as in 0.69.0 (the built-in scenes at three times in both paths and the twelve music moments of 0.68.0).
- **The switch.** Settings, Performance, Shared 3D worlds (on at the start). Off draws every layer on its own scene as before 0.70.0.
- **Not measured.** A graphics card, Windows, four worlds with four layers each at 1920 x 1080, a long show, and the cost next to VRChat (`M-WLD-1`).

## What is new in 0.71.0: geometry graphs

[ADR 0065](adr/0065-procedural-geometry-graph-for-3d-scenes.md). A scene can have geometry graphs: a node graph that builds a mesh once on the processor, with instances that share it. Nothing is added to a show that does not use one.

- **Processor.** A graph is worked out in the loader thread of the scene and never per frame. The default rock (a sphere subdivided twice, with noise; 24,897 vertices) takes 10 to 16 ms to evaluate in the benchmark and 0.016 ms when it comes from the cache; the largest benchmark graph (98,945 vertices) takes 50 to 80 ms, and the vertex limit refuses the next level after 10 to 16 ms. Loading the rock scene took 12.8 to 24.9 ms in four selftest runs, a scene with 1, 10 or 1,000 instances of a cached sphere 0.2 to 0.7 ms. The key of the cache (a hash of the graph) takes 0.015 ms. The cache keeps 8 graphs and at most 600,000 vertices.
- **Graphics card.** The mesh of a graph is uploaded once, on the render thread, at the first draw: 0.05 to 0.24 ms for the instance scenes and 0.61 to 0.95 ms for the rock. Graphics memory is that of the mesh and nothing more: 114,480 bytes for a sphere graph with 1, 10 or 1,000 instances and 1,784,880 bytes (1.7 MiB) for the rock. Every instance is a draw call, so the load of the card grows with the instances times the triangles; one graph may draw at most 4,000,000 triangles per frame.
- **Measured here.** 256 x 256 on Mesa llvmpipe, a software rasteriser, average milliseconds per frame, best of three rounds of 60 frames, four runs, which spread widely on this shared machine: 1 instance 1.71 to 1.79, 10 instances 2.37 to 2.91, 1,000 instances 201 to 333 (0.2 to 0.3 ms per instance, which is the rasterising of 3,072 triangles on the processor); the rock 5.3 to 9.0 against 1.7 to 2.3 for a sphere; 64 instances 14.5 to 20.1 for a graph and 14.3 to 21.2 for the built-in repeat with 64 copies, so a graph costs what the repeat cost. With music rows the figures stay inside the same ranges for 10 and 1,000 instances. For one instance, 1.7 ms without music rows and 0.4 ms with them came out in every run; it is the picture that gets smaller on the screen and not the rows, which was not looked into further. The numbers say nothing about a real graphics card. A scene that does not use a graph draws byte for byte the same picture as in 0.70.0 (the 7 built-in scenes, the 7 camera cases and the music-material preview).
- **The switch.** Settings, Performance, Geometry graphs (on at the start). Off leaves graph objects out of scenes that load from then on.
- **Not measured.** A graphics card, Windows, 1,000 instances at 1920 x 1080, a long show with graph clips, and the cost next to VRChat (`M-GEO-1`).

## What is new in 0.81.0: Mixxx

Optional and off by default ([ADR 0075](adr/0075-mixxx-bridge-over-a-midi-port-as-a-beat-source.md), [MIXXX.md](MIXXX.md)). With Follow Mixxx off the sync system skips the whole block and no port is opened.

- **Where the cost goes.** Once per frame, on the main thread: the MIDI input of the port is drained (the messages since the last frame, about 8 per 33 ms with a deck playing and 2 decks), each message is decoded in a few instructions, the tracker updates its state and builds at most one observation for the beat clock. There is no thread of NyrexVJ for it besides the MIDI input thread that the other MIDI inputs use as well. The script inside Mixxx costs Mixxx a timer every 33 ms and a few control reads per tick (not measured in a real Mixxx).
- **Measured here** (a simulation of the script interface of Mixxx and a fake port, two processor cores, three runs). The tracker needs 0.08 to 0.09 microseconds for a round of 8 messages with the update and the observation. One step of the whole sync system needs 0.06 microseconds with Mixxx off and 0.08 to 0.09 microseconds with Mixxx on, the port open and a deck followed (`nvj_mixxx_tests`).
- **Follow times** (the same simulation): after a deck starts the clock source is Mixxx after 0.03 s and locked after 0.13 s, a tempo change from 128 to 130 BPM is followed within 0.05 BPM after 0.09 s, the worst phase error was 0.012 beats, a stopped script is reported lost after 3.01 s.
- **Not measured.** A real Mixxx, the delay of a real loopback port, the frame time of a show that follows a Mixxx deck, Windows, and the load of the script on Mixxx.

## What is new in 0.80.0: Ableton Link

Optional, off by default and only in a build that contains the Link SDK ([ADR 0074](adr/0074-optional-ableton-link-beat-source.md), [SYNC.md](SYNC.md)). A build without the SDK has no Link code and the sync system skips the whole block when the setting is off.

- **Where the cost goes.** Once per frame, on the main thread: one `captureAppSessionState()` of the SDK and four reads (tempo, phase, playing, peer count), then the tracker builds one observation for the beat clock. There is no thread of NyrexVJ; the discovery of peers and the measurement of the network clock run on the threads of the SDK. Nothing blocks the frame: the SDK's calls for the app thread are made for being called from a user interface.
- **Measured here.** `LinkSession::sample()` of the real SDK (5.0 beta 3) 0.15 to 0.18 microseconds per call (20,000 calls with a peer connected, three runs). One step of the whole sync system with a simulated session (`nvj_link_tests`, 200,000 steps, three runs, an optimised build): 0.08 to 0.10 microseconds with Link off, the same with Link on and no peer, 0.14 to 0.23 microseconds with a peer connected. The frame is about 16,000 microseconds at 60 per second, so this is not measurable in the frame time.
- **Peers.** In the test with two instances in one process the peers found each other after 0.05 s (and once after 0.55 s), a tempo change and a start reached the other instance after 0.05 s, which is the update interval of the SDK.
- **Not measured.** Link next to a running VRChat, with several peers and over a real network, on Windows, and the frame time of a show that follows a tempo ramp of a real DJ.

## What is new in 0.78.0: live collaboration

[ADR 0072](adr/0072-optional-live-collaboration-on-a-project-document.md), [COLLAB.md](COLLAB.md). An optional mode that shares a project between people. It is off at the start. All numbers come from a shared machine with two processor cores and a software OpenGL renderer over the loopback address (`--collab-selftest`, three runs), so they say nothing about a real show computer or a real network.

- **Off.** With the feature off the program spends 0.03 to 0.04 microseconds per frame on it (one test of a flag and a return) and opens nothing on the network. 500 frames in the self test change nothing. It was not timed against 0.77.0 as a whole program, only as the cost of the new call.
- **Joining.** A 16 deck show with every effect slot filled is a project of 90 KB. Connect, sign in and load took 0.05 seconds.
- **Round trip.** One change from a guest to the host took 30 to 37 ms on average, and from the host to a guest 31 to 38 ms (worst case 59 ms), including the check interval of the program (0.25 seconds on the host and 0.05 seconds on the guest in the test; a real session checks at the program's own rate).
- **A bulk change.** 60 values in 15 decks arrived complete in 0.05 seconds. The host's frame took 2.2 to 4.0 ms on average and 13 to 17 ms at the worst while the changes were applied.
- **A guest that does nothing.** The comparison of the whole 16 deck project runs at most every 0.25 seconds and only when something changed; it costs 0.3 to 0.4 ms of a frame on average.
- **Taking remote changes.** Applying a change from someone else rebuilds the whole composition of the show, which took 12 to 26 ms in the worst case in the test (one frame at 60 frames per second is 16.7 ms). Only a change to a deck that is not live or a change that you take on purpose does this, and a program that does not play can switch Keep the live deck as it is off. Applying only the deck that changed is open question 2 of the ADR.
- **The first version.** The first comparison turned the show into a text and back, which took up to 41 ms. It now builds the data directly and keeps the data of a deck that did not change.
- **Network.** 200 KB were sent and 9 KB received by the host during the self test session (110 changes applied). A frame is at most 2 MiB, the project at most 1 MiB, the changes at most 400 per second per person (burst 800), and the host holds at most 8 MiB of unsent data per link before it drops the link.
- **Memory.** The change log keeps 2,048 entries and the event list of the window 200; the document of a 16 deck show is about 90 KB and exists once on the host and once on each guest, plus one copy of the data of every deck for the comparison. The resident memory was not measured separately.
- **Not measured.** A real network (Wi-Fi, a switch, a VPN, delay and loss), a real show computer with a graphics card, a long session, more than three people, a show that plays while a collaborator edits a live deck and Windows at run time (`M-COL-1`).

## What is new in 0.77.0: offline render and render queue

[ADR 0071](adr/0071-offline-render-and-render-queue-on-the-existing-recorder.md), [OFFLINE.md](OFFLINE.md). An optional render that takes over the picture while a job runs. It is off at the start, and while it is off no job can run. All numbers come from a shared machine with two processor cores and a software OpenGL renderer (`llvmpipe`), so they say nothing about a real show computer, a real graphics card or a hardware encoder.

- **Off.** The live frame has a few extra tests of a flag (`offline_`, the transparency flag, the exact modes of video and text). They were not timed against the previous version, so the cost of a live frame with the feature off was not measured; it is not expected to be visible. The final pass has one more uniform, `uKeepAlpha`, which is 0 outside a transparent job. The window and the system do no work while the feature is off.
- **Speed of a job.** `--offline-selftest` renders a test show (shaders, feedback, particles and a 3D scene) into FFV1: 1920 x 1080 for 6 frames at 9.3 frames per second with a peak of 453 MB resident, and 3840 x 2160 for 3 frames at 2.1 frames per second with a peak of 790 MB (an earlier run: 9.0 and 2.2 frames per second, 443 and 828 MB). A software renderer does the drawing here, so a real graphics card should be far faster; the rate is dominated by the renderer and the lossless encoder.
- **Memory over several jobs.** Four more jobs in a row, after one warm-up job, grew the resident memory by 7.8 MB in the last run and by 0.0 MB in an earlier one. The size change of the first large jobs grew it by 55 MB at 1080p and by 338 MB at 4K, which stayed allocated.
- **Waiting.** A frame waits for the pictures it needs (up to 20 seconds per clip, 8 seconds per video frame). The test show needed no wait and no timeout (`waits 0`, `timeouts 0`); a show with big videos or 3D scenes will wait, and the report counts it.
- **A slow encoder and a pause.** With an encoder that needed 25 ms per frame the same 24 frames took 0.79 seconds instead of 0.34 and no frame changed. A job that was paused after 8 frames for 40 interface frames and then continued took 0.32 seconds in total and no frame changed.
- **Work per tick.** At most 24 ms of rendering per tick (4 to 200), so the window stays responsive while a job runs.
- **Video memory.** The offline render makes no object of its own; it uses the engine and the recording targets (see [RECORDING.md](RECORDING.md)). A transparent job switches the graph optimizer off for its run.
- **Not measured.** The cost of a live frame with the feature off against the previous version, a real graphics card, a hardware encoder, a job of an hour or more, 4K with a long show on real hardware, and a run next to VRChat (`M-OFF-1`).

## What is new in 0.76.0: DJ show automation

[ADR 0070](adr/0070-dj-show-automation-on-existing-clock-cues-and-events.md). An optional automation that plays cue sets on the beat clock and writes through the existing control layer. It is off at the start, and while it is off the program does what it did before. All numbers come from a shared machine with two processor cores, a software OpenGL renderer (`llvmpipe`) and a simulated MIDI clock, so they say nothing about a real show computer, a real DJ set or VRChat.

- **Off.** No queue, no write, no file: one mode compare per frame. The runner took 0.003 microseconds per frame in `nvj_djshow_tests`; through the real application (`updateDjShow`, building the frame record and the tap) a frame took 0.016 to 0.021 microseconds in the self test.
- **Playing.** A frame with a playing song took 0.038 microseconds in `nvj_djshow_tests` with 64 songs and 256 cues in a cue set (a fake host), and 0.075 to 0.11 microseconds in the self test with the real engine and control system. A cue is one write through the control layer, and at most 16 cues fire in one frame.
- **Launch on the beat.** With the launch quantize on Bar and the exact launch on, a clip launched by the first cue of a song started 0.034 beats after its beat, which is one frame at 120 BPM (0.033 beats); with the exact launch off it started 4.00 beats later, on the next bar.
- **Window.** Drawing the Sets tab with a set of six songs and 24 cues took 88 microseconds in the interface test (the Dear ImGui work on the processor only). The window draws nothing while it is closed.
- **Saving.** `djshow.json` is written half a second after the last change and when the program closes, never per frame.
- **Video memory.** None. The show makes no GL object.
- **The switch.** The mode Off in the window, which is the default. The mode is saved as `djShowMode` only when it is not off.
- **Not measured.** The cost next to a running VRChat (CPU, GPU, video memory, frame time of both programs), a real Pro DJ Link player, a mixer, a real controller or pedal, Windows, and a long session with a real DJ (`M-DJS-1`).

## What is new in 0.75.0: VRChat stage toolkit

[ADR 0069](adr/0069-vrchat-stage-toolkit-on-existing-dmx-and-osc.md). A diagnostic window on top of the existing Art-Net, strip and VRChat output. It is closed at the start, and while it is closed the program does what it did before. All numbers come from a shared machine with two processor cores, a software OpenGL renderer (`llvmpipe`) and the loopback of that machine, so they say nothing about a real network, a real graphics card or VRChat.

- **Window closed.** No socket, no report, no file work: the cost per frame is one boolean check, and nothing is read from `stageprofiles.json` until the window is first opened (the interface test checks that no socket is open and the state is empty).
- **Processor.** The channel report, the checks and the parameter preview for 128 rows and 32 parameters took 21.7 to 34.7 microseconds per round in `nvj_stagetool_tests` and 27.8 microseconds in the self test; the window works them out four times a second. A probe that is not running costs 0.003 microseconds per frame. Saving the profile file took 134 to 229 microseconds and loading it 95 to 107 microseconds. Drawing the Overview tab took 61 microseconds, the Strip tab 150 and the Test patterns tab 36 in the interface test (the Dear ImGui work on the processor only).
- **Network on the loopback.** Compose, send and receive of one Art-Net round (three universes) took a median of 7.2 microseconds with a worst case of 54.7, and one VRChat OSC round 5.0 to 5.5 microseconds; a simulated node's reply was read 8 to 11 microseconds after it was sent. This is the cost of the program's own path through the operating system and not a network latency.
- **Rates.** The toolkit adds no packets of its own except what you ask for: at most one ArtPoll every two seconds, one OSC test value every half second, and a listener that reads at most 256 datagrams per frame and keeps at most 256 addresses.
- **Video memory.** None. The toolkit makes no GL object.
- **The switch.** The window itself (Output, VRChat stage toolkit...). There is no setting and nothing is written to `settings.json`.
- **Not measured.** The cost next to a running VRChat (CPU, GPU, video memory, frame time of both programs and the delay to the avatar), a real network, a real Art-Net node, Windows, and a long session with the window open (`M-VST-1`).

## What is new in 0.74.0: stage simulator

[ADR 0068](adr/0068-stage-simulator-on-existing-output-and-mapping-data.md). A 3D room window that draws the real output and mapping data. It is closed at the start, and while it is closed the program does what it did before. All numbers come from a shared machine with two processor cores and a software OpenGL renderer (`llvmpipe`), so they say nothing about a real graphics card.

- **Window closed.** No graphics object, no scene work, no file: the cost per frame is one boolean check, and the video memory of the view is 0 bytes (the interface test checks it).
- **Processor.** Building the scene took 31 to 56 microseconds for 2 projectors and one LED wall of 4,096 pixels and 147 to 155 microseconds for 4 projectors with 16 divisions, 6 platforms and 2 walls with 8,192 pixels in all (three runs each). The coverage check took 57 to 84 microseconds (144 samples, 98 ray casts) and 1.88 to 1.92 milliseconds for the larger scene, and is limited to 40,000 ray casts. The scenes take 51,920 and 169,120 bytes.
- **Drawing.** One base pass and one additive pass per projector, with the LED walls as points. The larger scene (8,192 points, 2,048 triangles) took 3.2 to 3.9 ms per picture at 640 x 360, 5.0 to 5.8 ms at 960 x 540 and 7.3 to 7.5 ms at 1280 x 720 on the software renderer, and the submit time on the processor was 1.5 to 3.4 ms. The GPU timer queries are read one frame late and never wait, but the values of a software renderer (0.004 to 0.01 ms) are not GPU times.
- **Video memory.** The framebuffer takes 8 bytes per pixel (7,372,800 bytes at 1280 x 720). With the larger scene the view took 2,653,784 bytes at 640 x 360, 4,957,784 at 960 x 540 and 8,183,384 at 1280 x 720. It is created when the window opens and released when it closes.
- **The preview rate.** 15 pictures per second at 960 x 540 at the start, 2 to 30 in the window. Nothing is drawn while the window is collapsed or hidden behind another tab.
- **The switch.** The window itself (Output, Stage simulator...). There is no setting and nothing is written to `settings.json`.
- **Not measured.** The GPU time of the passes on a real graphics card, the cost next to a real show with several outputs, Windows, and a long session (`M-SIM-1`).

## What is new in 0.109.0: depth order of the 3D preview

[ADR 0124](adr/0124-3d-mapping-depth-cpu-reference-and-fitted-planes.md). The Stage simulator has a setting Depth order: Depth buffer (the drawing of 0.108.0, the default), Depth buffer with fitted planes and Sorted drawing without a depth buffer. The window is still closed at the start and creates nothing while it is closed. All numbers come from a shared machine with two processor cores that was busy with other builds (load average 2.6 to 6.6) and a software OpenGL renderer (`llvmpipe`), so they say nothing about a real graphics card. The scene is the larger one of 0.74.0 (4 projectors with 16 divisions, 6 platforms, 2 LED walls with 8,192 points, 2,048 triangles).

- **Time per picture (four runs, 150 pictures per order in each, the four orders drawn in turn in blocks of 10 pictures, from `--stagesim-selftest --bench-out`).** At 640 x 360 the median (p50) was 7.5 to 12.0 ms with the depth buffer, 9.3 to 12.3 ms with fitted planes, 8.0 to 10.8 ms sorted and 6.5 to 9.8 ms sorted without a depth attachment; p95 was 14.8 to 20.3 ms and p99 16.3 to 26.8 ms across the four. At 960 x 540 the median was 11.0 to 22.8 ms (depth buffer), 11.3 to 23.5 (fitted planes), 9.8 to 19.8 (sorted) and 8.8 to 17.3 (sorted, no attachment); p95 24.0 to 37.8 and p99 25.5 to 48.0. In every run the median had the same order: no attachment fastest, then sorted, then the depth buffer and the fitted planes about equal. On this renderer a depth test costs about 1 to 3 ms of 8 to 12 ms at 640 x 360. The percentiles come from the 0.25 ms buckets of the existing frame statistics (`gpudiag::WindowStats`). A quiet-machine value (3.2 to 3.9 ms at 640 x 360, 0.74.0) was not reached because of the load.
- **Processor.** The time spent submitting the draw calls was 0.9 to 1.8 ms at 640 x 360 and 1.1 to 3.0 ms at 960 x 540 in all four orders and runs; the order with fitted planes, which also fits the planes and sorts the platform faces every picture, took 1.0 to 2.6 ms against 0.9 to 1.8 ms with the plain depth buffer, a difference that the spread between runs does not let me call a cost.
- **Video memory.** The same as before with a depth attachment (2,653,784 bytes at 640 x 360, 4,957,784 at 960 x 540). Sorted drawing creates no depth attachment: 1,732,184 and 2,884,184 bytes, which is 4 bytes per pixel less.
- **The default.** Nothing changes for a project that never touches the setting: the four test pictures have the same checksums as 0.108.0 on the renderer they were recorded on.
- **Depth precision.** At 280 m with the default planes (0.05 to 600 m) one step of the 24 bit buffer is 93.5 mm; with fitted planes (239 to 293 m) it is 0.0035 mm. From about 250 m the 32 bit float of the vertex transform (one step 0.015 mm at 250 m) is the first limit, so planes cannot make the step finer than that.
- **Not measured.** A real graphics card, Windows, the cost next to a real show, and the interface test with the new controls (`M-SIM-2`).

## What is new in 0.73.0: LED pixel mapping

[ADR 0067](adr/0067-fixture-and-led-pixel-mapper-on-top-of-art-net.md). A mapper that reads the output picture at the points of LED fixtures and sends the colours as Art-Net. It is off at the start, and while it is off the program does what it did before. All numbers come from a shared machine with two processor cores and a software OpenGL renderer (`llvmpipe`), so they say nothing about a real graphics card.

- **Mode Off.** 0.7 ns per update (2,000,000 calls of `nvj_pixelmap_tests --bench`). No socket, no capture, no picture memory.
- **Processor, 8,192 pixels in 52 universes (four 64 x 32 panels).** Compile of the layout 1.06 to 1.97 ms (only when the layout changes). Compose per frame 0.36 to 0.53 ms in the unit test and 0.31 to 0.41 ms on average (0.37 to 0.63 ms worst) in the real program (three runs of each). At the 28 frames per second that the packet budget allows for 52 universes this is about 1 % of one core.
- **Graphics card.** The output picture is halved to a plane of 256 x 144 (the width is 64 to 512) and read back through two pixel buffers, one frame late. A 1080p capture took 2.99 to 3.45 ms on average and 4.4 to 21.6 ms at the worst in three runs on the software renderer (the worst value is one outlier of the shared machine). The textures and buffers of the sampler take 672,768 bytes for the default plane. Nothing is captured for the wire test patterns.
- **Network.** One ArtDmx packet of 530 bytes per changed universe, and every universe once a second. The rate is lowered so that packets per second stay at 1,500 or below: 52 universes run at 28 frames per second, and a layout of 50 universes (two strips of 4,096 pixels) sent 283 packets per second in the script test with the default scene, because only universes that changed are sent.
- **Delay.** About one frame from the picture to the packet, plus the wait for the next send slot. The window shows the age of the picture at the moment of sending.
- **The switch.** Mode Off, Offline test or Live in Output, Pixel mapping... (`pixelMapMode` in `settings.json`, written only when it is not off).
- **Not measured.** A real LED controller or Art-Net node at the highest rate, the delay from picture to light on a real panel, a real graphics card, Windows, and a long run with a real panel (`M-PIX-1`).

## What is new in 0.72.0: event automation

[ADR 0066](adr/0066-event-graph-visual-scripting-on-control-targets.md). A graph of rules that reacts to events and writes controls. It is off at the start, and while it is off the program does what it did before.

- **Processor.** The graph runs on the main thread once per frame, in the place where the timeline is updated, and has no thread of its own. A graph of 64 nodes (twelve chains of Compare, Delay, Gate and Counter into an Action, a Toggle and a Condition, with two controls written on every frame) takes 0.8 to 1.7 microseconds per frame on average in Live, p99 1.5 to 2.5 microseconds, and 40 to 53 nanoseconds in Off (three runs of `nvj_event_tests --bench`, 20,000 frames; the worst frame was 74 to 134 microseconds, an outlier of the shared machine). A burst of 1,024 writes to one control on every frame costs 1.2 to 2.1 microseconds per frame, because the writes are merged to the newest value.
- **The write path.** Every write to a control now tells a listener where it came from. Per call, over 2,000,000 writes: 7.8 to 15.8 ns without the system, 9.3 to 16.4 ns with the system and the mode Off (0.6 to 1.5 ns more), 10.8 to 21.8 ns in Live for a control that no rule watches (3 to 6 ns more) and 9.7 to 19.8 ns for a watched control. The three runs differ by a factor of two on this machine.
- **Graphics card and memory.** Nothing: the graph touches no texture and no shader. The rules, the queue and the log are a few kilobytes.
- **Limits.** 64 nodes, depth 16, 256 delayed events, 512 pulses, 16 effective writes and 128 action requests per frame, 1,024 noted writes per frame, 400 events per second with a burst of 64, and a stop after two seconds of sustained overload. The limit of noted writes counts per frame, so a slow frame rate lowers it per second.
- **In the real program.** 336,000 OSC messages in six seconds (56,000 per second) to a watched control on a software renderer left the web interface answering in 0.01 s and the rules running with the newest value (`scripts/test_event_automation.py`).
- **The canvas.** With 64 nodes and 126 wires the canvas is built in 0.12 ms of the main thread per frame (median of 200 frames, `nvj_canvas_tests` on a loaded computer) and has about 9,000 vertices. In a run with software OpenGL the open window made a frame of 146 ms 3 ms longer.
- **The switch.** Mode Off, Dry run or Live in Timeline, Event automation... (`eventMode` in `settings.json`, written only when it is not off).
- **Not measured.** MIDI or OSC from real hardware at the highest rate, a full show with many rules next to VRChat, Windows, and the window used by hand for a longer time (`M-EVT-1`).

## What is new in 0.95.0: 4K, schedule drift, feedback at other frame rates and draw calls

[ADR 0089](adr/0089-live-stability-matrix-4k-composition-and-schedule-drift.md). All numbers in this section come from the shared Linux container with two processor cores and Mesa llvmpipe; they say nothing about a graphics card.

- **3840 x 2160** is the last entry of the Resolution list. The render targets at idle are 40,500 KiB at 1920 x 1080 and 162,000 KiB at 3840 x 2160 (`--bench-memory`, exactly four times). A 45 second soak at 60 frames per second took about 160 ms per frame in the calm windows at 1920 x 1080 and about 650 to 780 ms at 3840 x 2160 (about 4.3 times), with no OpenGL error.
- **A soak keeps the size it was started with.** Before 0.95.0 `--soak` with `--resolution` went back to 1920 x 1080 at the first look change. Runs of 960 x 540, 1920 x 1080 and 3840 x 2160 then gave the same frame time and the same graphics memory estimate (45.5 MiB), and the report still named the chosen size. Reports written by older programs with another `--resolution` than the default are therefore not runs at that size.
- **Schedule drift.** The soak report has `scheduleDriftSeconds` (the wall time minus the frames times the frame period, positive when the run ended behind its schedule), `scheduleDriftSecondsPerHour` and `driftSeconds` in every sample. On the software renderer a run is always far behind (43.1 s after 45 s at 1920 x 1080 and 46.8 s at 3840 x 2160, because it renders 3.3 and 0.78 frames a second instead of 60); what the value is on a graphics card that holds its rate was not measured (`M-SOAK-2` to `M-SOAK-5`).
- **Feedback at 30, 60 and 144 frames per second.** After one second of black from a grey of 204, Time Echo shows 105, 103 and 104 and Accumulate 103, 100 and 101 (about 102 expected, so they do not depend on the rate). Trails shows 131, 85 and 33 and Hue Feedback 149, 85 and 27: they fade by a number per frame, so the trail is about four times shorter at 144 than at 60 (33 is the 8 bit residue of the fade). `--shader-selftest` records this and the two effects are not changed until the maintainer decides ([KNOWN_ISSUES.md](KNOWN_ISSUES.md), KI-33).
- **Draw calls of geometry graph instances.** One cube instance takes 0.49 ms and 1,000 cube instances 6.62 ms, so one more draw call costs 6.1 microseconds on the software renderer; 1,000 sphere instances take 172 ms, which is the raster time of the triangles, not the draw calls. No instancing code was written: the number says nothing about a driver, and `M-GEO-2` asks for it on a real graphics card.

## What is new in 0.109.0: frame rate independence and the performance matrix

[ADR 0128](adr/0128-frame-rate-independence-proof-performance-matrix-program-and-open-decisions.md). Nothing in the renderer changed: no shader, no default, no setting. What is new is how the claims are shown and how a frame time is measured.

- **The fade by time of Trails and Hue Feedback** (Settings, Performance, Feedback, **Trails and Hue Feedback fade by time**). `NyrexVJ --perf-selftest` renders both effects at ten frame rates and pacings (30, 60, 120 and 144 frames per second even; jitter at 60 and 144; a burst at 120; dropped frames at 144; a stutter at 60 and 144; hitches of 90 ms) and compares them with the clock and with a model of the rounding (`src/core/feedback_fade.*`). One second after the cut from a grey of 204 Trails shows 81.0 to 85.2 where the clock gives 82.4 (largest distance 2.85 levels of 255); Hue Feedback shows 85.0 to 86.8 where the clock gives 85.7. With the switch off the same cut gives 131, 85, 33 and 33 at 30, 60, 120 and 144 frames per second, and the model gives the same numbers.
- **Where it still depends on the rate.** The tail: three seconds after the cut Trails shows 16.0 at 30, 33.0 at 60 and 13.5 at 144 frames per second (the clock gives 13.4), because the 8 bit buffer rounds to the nearest value up to 60 frames per second. A frame longer than 0.1 seconds counts as 0.1 seconds, as for every effect that reads the frame time; the exact fade below removes both for Trails and Hue Feedback. Both are in KI-66.
- **Exact fade by time (0.112.0).** Settings, Performance, Feedback, **Exact fade by time** (off by default, only with the fade by time on) hands Trails and Hue Feedback the real frame time up to 0.5 seconds instead of 0.1 and rounds with noise at every rate; the zoom, the rotation and the add term keep the clamp. At 960 x 540 on llvmpipe, one second after the cut, with one frame of 0.5 seconds inside it, at 30, 60 and 144 frames per second: Trails 118, 119 and 119 with the fade by time and 82, 82 and 82 with the exact fade (the clock gives 82), Hue Feedback 133, 134 and 133 and 86, 86 and 86 (the clock gives 86); three seconds after the cut Trails shows 16, 33 and 13 with the fade by time and 13, 13 and 14 with the exact fade (the clock gives 13.4), Hue Feedback 14, 27 and 10 and 10, 10 and 10 (the clock gives 9.7). Time Echo, Motion Smear, Feedback Transform and Accumulate show 134 to 135 after the same frame where the clock gives 102; they have no exact variant. The table of all feedback effects against the frame rate is in [EFFECT_CATALOG.md](EFFECT_CATALOG.md). Nothing of this ran on a graphics card.
- **Slit Scan at the full size (0.112.0).** At the start budget of 256 MB the feedback picture of Slit Scan is 8,294,400 bytes at 1920 x 1080 and 33,177,600 bytes at 3840 x 2160 (width times height times four), with no buffer reduced or refused and no half tone in the streaks. On llvmpipe, with other work on the machine, a frame took 45 to 143 ms at 1080p and 260 to 566 ms at 4K, and the whole program held 714 to 868 MB and 806 to 931 MB (including the memory of the software renderer). These numbers show that the effect works at those sizes; they say nothing about a graphics card.
- **The original fade is unchanged.** With the switch off the picture of Plasma with Trails has the same hash in this version and in an older program (0.97.0-dev, the only one that was at hand), and `python3 scripts/measure_perf_matrix.py compare --old OLD --new NEW` found four scenes (Plasma with Trails, Plasma with Hue Feedback, Bars with Trails, Tunnel with Hue Feedback) identical, pixel by pixel. With the switch on at 60 frames per second the picture is the one of the original.
- **Layer transitions, effect blend, Smooth Transform.** A layer transition of 1 second shows the curve of the transition to 0.49 levels at eight rates and pacings and ends on time after a frame of 250 ms; the picture of an effect blend does not change with the frame rate (0 of 2,073,600 values); Smooth Transform follows the same path at 24 rates and pacings (1e-6).
- **`--soak SECONDS[,FPS[,SCENARIO[,SIZE]]]`.** The scenarios are `baseline` (four layers, no effect), `layer-transition` (all four layers change clip every 2 seconds with a fade of 1 second), `effects`, `effect-blend`, `feedback` and `feedback-time`; the size is `540`, `720`, `1080` (the default of a scenario), `1440`, `2160` or `4k`, or a width and height. The first 60 frames are not counted. The report (`--bench-out`) is of the kind `perf-cell` and holds the work time of a frame and, where the driver answers `GL_TIME_ELAPSED`, the GPU time, each as P50, P95, P99 and the longest, also for the frames inside and outside a transition, the number of transitions, the memory of the transition pictures, and the graphics card, vendor, driver and class from the run conditions.
- **The picture watch in `--soak`.** Every soak run watches the output picture with a probe of 32 x 18 brightness values ten times a second and adds a `picture` block and `pictureOk` to its report (black without a reason, a picture that stands still, gaps between frames, recovery times and the cost of the watch, which was 0.15 to 0.26 ms on average per call on software OpenGL). The work time of the run includes that cost; `--soak-watch off` removes it. The options, the fields and the measured numbers are in [LIVE_RELIABILITY.md](LIVE_RELIABILITY.md) ([ADR 0130](adr/0130-live-failure-detection-picture-watch-stall-watchdog-memory-watch-and-display-claims.md)).
- **`scripts/measure_perf_matrix.py`.** `run` starts the cells (default 60, 120 and 144 frames per second, 1080p and 2160p, all six scenarios, 30 seconds each, one program run per cell), `summarize` writes a Markdown table and a JSON file and says "Software renderer, not a GPU" when the renderer is one, and `compare` renders one scene with two programs and compares every pixel. Example: `python3 scripts/measure_perf_matrix.py run --binary build/NyrexVJ --out perf` and then `python3 scripts/measure_perf_matrix.py summarize --in perf --out perf.md`.
- **Numbers on software OpenGL (not a graphics card).** Mesa llvmpipe, 2 cores, a shared machine. 960 x 540 at a target of 60 frames per second, work time P50 / P95 / P99: baseline 31.99 / 43.99 / 62.93 ms, layer-transition 45.32 / 66.81 / 81.52, feedback 53.67 / 67.47 / 90.94, feedback-time 55.85 / 65.49 / 71.62. 1920 x 1080: layer-transition 331.55 / 513.68 / 534.54 ms (3.0 frames per second reached), feedback 211.88 / 245.99 / 258.54. 3840 x 2160: layer-transition 713.35 / 1375.66 / 1534.78 ms (1.2 frames per second), 265,420,800 bytes for the transition pictures of four layers, 667 MiB resident, no growth over 240 seconds. The GPU timer follows the work time within 3 percent because the rasteriser runs on the processor.
- **Not measured.** A graphics card, 4K on a card, a screen at 144 Hz, Windows. `M-PERF-1` to `M-PERF-3` in [TESTING.md](TESTING.md) are the protocol; no frame time limit is set for any cell.

## What is new in 0.137.0: nothing waits on the render thread

Interface, engine and output windows are drawn by one thread, so everything it waits for stops the picture everywhere. What waited there was moved away or cut into portions. What runs where, and what happens when it is slow, is the table [What must never wait](LIVE_RELIABILITY.md#what-must-never-wait); the reasons are in [ADR 0171](adr/0171-nothing-waits-on-the-render-thread-bounded-loading-background-saving-and-a-safety-net.md).

- **Reading back.** One ring of three buffers with fences for NDI, OMT, SDI, the webcam, depth effects, scopes, snapshots and the monitor pictures of the control API. A buffer the card has not finished is asked again in the next frame. NDI and OMT convert and send on a thread of their own.
- **Loading.** Two threads and a short line for pictures and scenes, six for videos, four for closing. At most 8 MiB per frame go to the graphics card for pictures and models together. A picture is shown with at most 4096 pixels on its longer side. Of the pictures in a deck only as many stay loaded as fit into an eighth of the graphics memory (256 MiB to 1 GiB, 512 MiB when the driver does not say how much there is), the playing and the next column first. A picture beyond that is loaded once for its thumbnail, one after the other, and again when it is started. A load nobody waits for any more, for example after a deck change, is given up after three seconds.
- **Effects are built ahead.** Every eighth frame the engine looks for an effect of the loaded show that has no program yet and hands it to the driver. With `ARB_parallel_shader_compile` or `KHR_parallel_shader_compile` the driver compiles on one to four threads (a quarter of the processor's threads) and the engine takes the program when it is ready. Without it, compiling and linking are two frames. NyrexVJ keeps no compiled programs on the disk itself: the drivers do that, and a stored program that does not fit the driver could end the program inside the driver.
- **Memory.** 16 bit pictures count with 8 bytes per pixel in the estimate, and the helper pictures of effect groups, clip lists, layers with a size of their own and Mask only the layer below are freed after 300 frames without use. Settings, Performance, Graphics memory and traffic has **Keep free for other programs**: when the driver reports less free graphics memory than that, clips that do not play are released as if the budget were exceeded.
- **Undo history.** The show is compared with the last state 20 times a second and at the end of every mouse or key action instead of every frame (0.34 ms per comparison for a show with 8 decks, 8 layers and 16 columns).
- **Autosave.** The show was turned into text twice on the render thread every 30 seconds when it had changed. For the same show (231 KB of JSON) that took 13 to 23 ms each time; the copy that stays on the render thread takes 0.6 to 4.4 ms.
- **Frame pacing.** Unchanged and checked again: output windows swap without waiting for their screen, only the main window follows its own screen (VSync) or the frame limit. Waiting for every output would add the waits up. While the main window is minimised the limiter keeps the rate of the screen.

**Measured**, both programs on the same machine one after the other: Linux, 2 processor cores shared with other builds, Mesa llvmpipe, 960 x 540, no graphics card, two runs each. "Before" is the build of 0.136.0 (ff016e1d). The numbers belong to this machine; on a graphics card the picture itself costs a fraction of this and the waits weigh more.

| Run | Before | After |
| --- | --- | --- |
| `--ndi Test --clip Plasma --frame-report 20` with a stand-in NDI library whose send call takes 40 ms (load 6.6 to 7.0), median time between frames | 164 and 168 ms | 104 and 97 ms |
| the same, slowest 5 percent | 239 and 249 ms | 180 and 165 ms |
| `--soak 40,60 --soak-media` with three photos of 8000 x 6000, three of 5000 x 3500 and two videos (load 9.0 to 10.3), frames drawn | 136 and 123 | 179 and 196 |
| the same, work time P50 | 229 and 264 ms | 114 and 141 ms |
| the same, work time P95 | 699 and 765 ms | 646 and 567 ms |
| the same, longest frame | 1,384 and 1,381 ms | 1,672 and 1,306 ms |
| the same, largest estimate of graphics memory | 1,046 and 1,044 MiB | 343 and 418 MiB |
| the same, largest memory of the process | 1,627 and 1,625 MiB | 1,307 and 1,352 MiB |

`--soak 70,60` (factory looks at 1920 x 1080, another look every 20 seconds) shows no difference larger than the spread of the runs: 55 and 54 frames before, 57 and 75 after, longest frame 3.1 and 3.0 seconds before, 2.9 and 2.7 after. The software renderer needs about a second for a frame of that size, and the time for building shaders disappears in it.

The longest frame of the media run did not get shorter: a software renderer makes the smaller copies of a 4096 x 3072 picture and draws four large layers on the same two cores that decode the photos. During a run of `--stress 60` the render thread was stopped 43 times to see where it is. It waited for the software renderer 40 times (drawing, an upload, the swap of an output window), asked the window system for the window size once, and twice the list of calls could not be read. It was never seen in a file, a network call or a wait for another thread of NyrexVJ. That is a sample, not a proof.

**Not measured:** a graphics card, real NDI and OMT receivers, an encoder of a graphics card (its start is what the background start is for), a drive that hangs (only tested with an interrupted open), Windows, macOS, and the program next to VRChat.

## What is new in 0.135.0: glass and material shaders

A 3D layer whose scene has Glass refraction or a custom material with `background: yes` adds one copy of the opaque part of its own scene per frame (a colour blit of the scene surface into an RGBA8 texture, 8.3 MB at 1920 x 1080, created with the surface and freed with it) and up to six texture reads per pixel of glass for the three colours of dispersion, five times that with Frost. The picture of the layers below is not copied: the layer reads the texture the composition already holds. A scene without such a material takes no copy (`materials: a shader without background takes no snapshot` in the scene self test). More than 16 material programs are kept only while they are in use, and a shader that failed is not compiled again until its text changes. No frame time was measured, on software OpenGL or on a graphics card (`M-GLASS-1` in `tests/hardware/matrix.json`).

**The analysis of the sound** works in steps of 5.3 ms since 0.137.0 instead of once per frame, so a frame has about three times as many spectra. It still needs less than half of the processor time of 0.136.0, see Cost in [AUDIO.md](AUDIO.md).

## What is new in 0.137.0: the look of 3D scenes

[ADR 0172](adr/0172-scene-light-smooth-edges-glow-fog-spotlights-shadows-beams-pictures-and-3d-text.md), [SCENE3D.md](SCENE3D.md). A scene that uses nothing of it draws with the old shaders into the layer picture and costs what it did.

- **Graphics memory at 1920 x 1080**, worked out from the formats: smooth edges alone 32 MiB (2x), 63 MiB (4x) and 127 MiB (8x) with their depth. Glow or light beams need 16 bit float targets: 26 MiB without smooth edges, 103 MiB at 4x and 206 MiB at 8x, plus 5 MiB for the halved pictures of the glow and 16 MiB for beams. A shadow map takes 4 MiB at 1024, 16 MiB at 2048 and 64 MiB at 4096, up to three per scene; soft shadows need fewer texels, so Softness 0.5 draws with 1024 and Softness 1 with 512 also when a higher resolution is chosen. A picture on an object takes 11 MiB, at most twelve. One stage is held under 320 MiB, so at 3840 x 2160 a scene with glow gets 2x and a scene without it 4x. Scenes that are drawn one after the other share a stage of the same size, and everything is freed after 180 frames without use. All of it is in the estimate of the graphics memory.
- **Graphics time.** Not measured on a graphics card. The scene self test draws a small stage at 640 x 360 with Mesa llvmpipe, a software renderer on two busy processor cores; best of three pictures, including the read back: without any of it 9 ms, fog 12 ms, smooth edges 4x 18 ms, glow 27 ms, a shadow 49 ms, two spotlights with shadows and beams 80 ms (`lookMs` in the file of `--bench-out`). Only the order is a hint. `A-LOOK-1` to `M-LOOK-2` in [TESTING.md](TESTING.md) are the tests for a real card.
- **Processor.** A shadow map draws the geometry a second time from the light, so a scene with three of them submits up to four times the draw calls; objects outside the light are skipped and 4,000,000 triangles are the most for all maps of a frame. Pictures on objects are drawn once per frame for all scenes that use them.
- **When it gets too slow.** 3D effects on Automatic goes down five steps before the layer resolution is touched, see [SCENE3D.md](SCENE3D.md). Off draws the scenes without smooth edges, shadows, beams and glow.
- **3D text with live values** is built on a worker thread when the shown text changes, at most about 30 times a second. The render thread only uploads the finished mesh.

## Measured

Test machine: Linux, no graphics card, Mesa llvmpipe (OpenGL 4.5 core, a software rasteriser on the processor). 960 x 540 unless stated. Medians of three runs of 30 to 40 frames each, run to run spread about 5 percent. "Before" is the build of 0.18.0 (main at 6f19641), "after" is this version with the same preset file. The numbers are frame times of the whole frame (`--bench-comp`).

| Scenario | Before | After | Change |
| --- | --- | --- | --- |
| Four Visible: four layers, each with Glow and Blur, all opaque | 132.4 ms | 130.9 ms | none (within spread) |
| Three Hidden: the same, three layers at opacity 0 | 146.2 ms | 46.8 ms | **-68 %** |
| Fade Mix: the same with opacities 1, 0.5, 0.25 and 0 | 133.5 ms | 95.6 ms | **-28 %** |
| Hidden Feedback: three hidden layers with a Trails feedback effect | 98.1 ms | 100.4 ms | none, as intended (not skipped) |
| Heavy Chain: Star Burst, Light Rays, Glow, Anamorphic Streak, master Radial Blur | 138.5 ms | 142.8 ms | none at Full quality |

| Render quality (after) | Four Visible | Heavy Chain | Render targets (540p) |
| --- | --- | --- | --- |
| Full quality | 129.8 ms | 140.6 ms | 15.5 MiB |
| Balanced (75 %) | 80.0 ms (-38 %) | 84.2 ms (-40 %) | 13.8 MiB |
| Performance (50 %) | 44.7 ms (-66 %) | 46.8 ms (-67 %) | 12.5 MiB |

Render target memory at 1080p, from `--bench-memory` on the look Bench Four Visible:

| Moment | Before | After |
| --- | --- | --- |
| Idle | 39.6 MiB | 39.6 MiB |
| During a deck transition | 63.3 MiB | 55.4 MiB |
| 5 seconds after the transition | 63.3 MiB | 39.6 MiB |
| Quality Balanced / Performance | not available | 32.6 / 27.7 MiB |

The "before" values of the transition rows are computed from the code of 0.18.0 (the unused picture, which was always allocated together with the two transition pictures and never freed), not measured with that build.

Image checks, all with the output pictures of the old and the new build compared pixel by pixel: all 26 factory looks (20 frames each), the five scenario presets and three deck transitions (Fade, Dissolve, Zoom) at three moments each are identical at Full quality. The picture of a hidden layer does not change anything, as it does not before.

All 26 factory looks together, 1080p (every look sets its own resolution), `--bench-comp 40 --bench-all`, 0.18.0 run twice and the new build once, one after the other: 7686 ms and 7388 ms for the old build (the two runs of the same build differ by 3.9 %, which is the drift of the test machine), 7339 ms for the new one. Against the second old run that is -0.7 %, and per look the ratio lies between 0.88 and 1.08 (median 1.00), the old build against itself between 0.82 and 1.05. Factory looks have all layers visible and use Full quality, so no change is the expected and the wanted result: nothing got slower.

### Where the time goes (ranking from `--bench-shaders 8`, 960 x 540, llvmpipe)

Most expensive clips (one layer alone): Mandelbox Fly 158 ms, Tesseract 79 ms, Cube Field 3D 72 ms, Crystal Lines 59 ms, Sphere Grid 3D 59 ms, Laser Web 50 ms, Terrain 3D 50 ms, Cube Tunnel 3D 49 ms. 23 of the 43 clips cost under 6 ms.
Most expensive effects (one effect alone): Image Terrain 72 ms, Star Burst 70 ms, Pixel Smear 32 ms, Shatter 31 ms, Hyperspace 24 ms, Anamorphic Streak 19 ms, Light Rays 18 ms, Glow 14 ms. 48 of the 76 effects cost between 2 and 5 ms and 13 cost more than 10 ms.

These are times of a processor rasteriser. The order is a useful hint (the raymarched 3D clips and the effects with many texture reads at the top are the expensive kind on every graphics card), the ratios on a real graphics card will differ. Run `--bench-shaders 30 --bench-out shaders.json` on the target computer for the real ranking.

## Evaluated and not changed

- **Constant tables in the multi-tap effects.** Glow, Blur, Anamorphic Streak and Star Burst compute cosines, sines, roots and exponentials from the loop index in every pixel. Replacing them by constant arrays changed the time by -5 to +4 percent (three runs each, spread about 4 percent): the shader compiler already folds them. Reverted, the shaders are as in 0.18.0.
- **The big costs are the number of texture reads.** Star Burst reads the picture up to 113 times per pixel, Light Rays 29 times, Glow 25 times. Fewer reads change the picture, so the only lever that keeps the effect itself unchanged is fewer pixels (render quality).
- **Reducing single effects only.** Drawing one effect at lower resolution needs an extra reduce and an extra enlarge pass around it, which costs memory traffic and one more picture. The layer-wide setting avoids that.
- **Skipping the final stage, ping-pong feedback pictures, uniform caches.** Skipping the final stage when it changes nothing is done since 0.67.0 (see above). The final stage is where colour, level and blackout happen and every output reads its result, so it still runs whenever one of them does something, and behind a master effect. A ping-pong feedback target needs a second full-size picture per feedback effect, which is more memory than the copy it saves. Every pass already sets only its program, one or two textures and a few uniforms. None of the three was measured as a problem and each adds risk, so they stay as they are.
- **Allocating the second layer and composition pictures on demand.** Every factory look uses effects, so the saving only exists in compositions without any effect (8.3 MiB per picture at 1080p).
- **Fusing effects, removing the copy of a feedback effect and not drawing covered layers.** Looked at for 0.67.0 and not built: a merged shader changes the rounding between effects, the copy of a feedback effect is the one thing the 8 bit tests of 0.66.0 cannot see go wrong, and a covered layer cannot be told apart from a see-through one on the processor. See [ADR 0061](adr/0061-gpu-effect-graph-optimizer-skip-passes-that-only-copy.md).
- **Blackout skipping.** Skipping all drawing while blackout is on would freeze feedback trails and previews for a state that normally lasts seconds.

## Limits of these numbers

- No real graphics card, no VR, no VRChat: everything above was measured on a software rasteriser. The saving of skipped work (hidden layers, fewer pixels, freed pictures) carries over, the milliseconds do not.
- On llvmpipe the time of small passes (blend, final stage, thumbnails) is not attributed reliably to the pass, because the rasteriser works asynchronously; only the sum is. The per-pass numbers of effects and clips are reliable.
- The Windows build was not run, only compiled and tested by the build service. The reduced resolution, the timers and the freeing of pictures use plain OpenGL 3.3 calls.
- Automatic was tried through the log of a run (100, 88, 75, 63 and 50 percent in sequence under constant overload); how it behaves on a real show with changing load is open.
- Please run `NyrexVJ --bench-shaders 30 --bench-out shaders.json` and `NyrexVJ --preset "Bench Heavy Chain" --bench-comp 300 --profile --bench-out heavy.json` (after `scripts/make_bench_presets.py`) on a real graphics card, with VRChat running, and share the files.
