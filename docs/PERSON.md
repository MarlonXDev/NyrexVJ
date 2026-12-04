# Person detection: background removal and 2D tracking of people in a camera picture

Version 0.92.0. [ADR 0049](adr/0049-person-segmentation.md) and [ADR 0086](adr/0086-optional-local-ai-model-for-person-segmentation.md) have the reasons, [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-24 to KI-27), [TESTING.md](TESTING.md) the tests, [MODULATION.md](MODULATION.md) the sources. Changed at 0.109.0 ([ADR 0127](adr/0127-fades-quality-measure-and-ghost-removal.md)): an optional ghost removal for Background difference, the effect **Person Cutout** with real transparency, and a tool that measures video files.

## What this version gives you

Nothing changes until you switch it on. With **Person detection** on **Off** (the default) no session, no thread, no texture and no uniform binding exists, the clip and effect paths are those of 0.55.0, and a live show is drawn the same way. The setting is under Settings, Performance, Person detection and is marked experimental.

**There are two methods, and no model is part of the program.** **Background difference** (the default once detection is on) learns a picture of the empty scene (the first 12 analysed pictures), compares every later picture with it, and calls everything that differs a person. It does not know what a person is. A box that is carried in, a door that opens and a shadow count as well. **AI model** (since 0.92.0, optional) uses a small segmentation network that you download once after you agreed; it needs no empty scene and works with a moving background, but it finds the most prominent objects, not only people (see "The AI model"). Without the file, or when it fails, the program uses Background difference and says so on the page.

| Part | What it does |
| --- | --- |
| Mask | A soft picture (white is a person, black is the background) from the picture of the chosen camera, NDI or stream input. It is the same in size as the analysis picture (96, 160 or 256 pixels wide) and is stretched over the picture when it is drawn. |
| Effect **Person Key** | An ordinary effect for a layer or the master. Its **Mode** slider has four steps: the picture only where the person is, the picture only where the person is not, the person as a flat colour, and the outline of the person on the picture. **Backdrop** chooses black or a dark version of the colour for the area outside. |
| Six modulation sources | **Person present**, **Person X**, **Person Y**, **Person size**, **Person motion**, **Person count**, usable everywhere a source can be chosen (layer, master, effect reaction). They are appended to the list; old presets keep their meaning. |
| Tracking | Up to 8 people get a number. A person who is partly covered keeps the number, one who is fully covered is held for a moment and searched at the predicted place, and two people who cross keep their numbers (tested). The sources follow the biggest tracked person. |

What is **not** here: a model inside the program or an automatic download (the AI model is fetched only after you tick the box and press the button), transparency through **Person Key** (since 0.109.0 the effect **Person Cutout** has it, see below), an input from Spout, recognition of faces or poses, or any promise that it works well with a real camera. See "Not built and not claimed".

## How it works

1. **Reduction** (`src/core/person_mask.cpp`, `reduce`, line 392). The live picture (UYVY or RGBA) is reduced to an RGB picture of 96, 160 or 256 pixels width (Fast, Balanced, Fine; the height follows the aspect, at most 65,536 pixels in all). UYVY is read with the Rec. 709 matrix from 720 lines up and Rec. 601 below. It takes about 0.2 ms for a 1280 x 720 picture and 0.4 to 0.6 ms for 1920 x 1080.
2. **Backend** (`Backend`, `src/core/person_mask.hpp`; `DifferenceBackend`, `person_mask.cpp:61`). Background difference: a per pixel average and spread of the empty scene, a gain estimate that follows a change of the whole light, a threshold from the spread and the **Sensitivity** setting, and a slow adaptation (the background follows changes with a time constant of 20 seconds, a pixel that is held as person with 300 seconds). A scene that changes completely (85 percent of the pixels for three pictures) starts learning again.
3. **Stabiliser** (`Stabiliser::process`, line 820). Blends the new score with the last mask (**Stability**) and softens the edge (**Softness**, 0 to 16 pixels in the analysis picture).
4. **Blobs and tracks** (`findBlobs`, line 488; `Tracker::update`, line 621). Connected areas become blobs, small ones are dropped, blobs are matched to the tracks from the last pictures (position and size, predicted from the speed). A track needs 3 hits before it counts as a person and coasts for 1.5 seconds after the last hit (4 seconds when it was merged into another blob, for example when two people overlap); after that it is dropped and a person who appears again gets a new number.
5. **Signals** (`SignalFilter::update`, line 760). Smoothed values of the biggest tracked person; when nobody is visible **Person present** falls to 0 and x, y and size keep their last value (use **Person present** to gate them).
6. **Worker thread** (`src/media/person_worker.cpp`). Runs at background priority, keeps only the newest picture (an older waiting picture is replaced, never queued), measures its own time and has a **governor** (`Governor::record`, `person_mask.cpp:1074`) that lowers the quality tier, then the rate, when the average of the last 6 analyses is over 25 percent of one analysis interval, raises them again after 60 calm analyses (below 35 percent of the budget) and switches the module off when even the lowest setting does not fit.
7. **Session** (`src/render/person_session.cpp`). Takes the pictures from the live input (`LiveFrameObserver::offer`, called by `LiveInput::update` right after a frame is taken, `src/render/live_input.cpp:131`), cuts the rate (**Analysis rate**), uploads the newest mask to one `R8` texture and gives the signals to the engine. The live picture itself is not changed.
8. **Engine and effect** (`Engine::setPersonSettings`, `servicePerson`, `sourceValue`; effect `Person Key` in `src/render/effects_extra.cpp:1161`). The mask is bound to texture unit 3 for every effect pass and `personMask(uv)` in `src/render/effect_library.cpp` reads it with the aspect fit of the camera picture on the output. Without a ready mask `uPersonOn` is 0 and the effect returns the picture unchanged.

## The AI model (optional, since 0.92.0)

**What it is.** A second method next to Background difference. You choose it under Settings, Performance, Person detection, **AI model (needs a one time download)**. It uses the segmentation network U²-Net-P: it looks at one picture at a time and marks the most prominent objects. There is no learning phase and no empty scene is needed. The result goes through the same stabiliser, blobs, tracker, sources and effect as the other method.

**What it is not.** It is a salient object model, not a person model. It was not trained only on people: a large prop, a chair or a plant in front of the camera can be found as well, and a person who is small, far away or at the edge of a busy picture can be missed. Hair, hands and fine edges are rough at an analysis width of 160 pixels. It was tried with computer-made pictures only (see "What was measured for the model").

| Part | Value |
| --- | --- |
| Model | U²-Net-P (`u2netp.onnx`), 4,574,861 bytes, SHA-256 `309c8469258dda742793dce0ebea8e6dd393174f89934733ecc8b14c76f4ddd8` |
| Project and licence | [github.com/xuebinqin/U-2-Net](https://github.com/xuebinqin/U-2-Net), Apache-2.0 (the LICENSE file of the project). The weights file has no licence text of its own that was found; this is an open question in [ADR 0086](adr/0086-optional-local-ai-model-for-person-segmentation.md) |
| Where the file comes from | `https://github.com/danielgatis/rembg/releases/download/v0.0.0/u2netp.onnx`, a release file of the rembg project, which publishes the same weights in the ONNX format. The program has no copy of it |
| Where it is stored | `<user data folder>/models/person/u2netp.onnx` |

**Download, only with your consent.** Nothing is downloaded when you pick the method. The page shows the model, its licence, size and source, a check box (*I agree that NyrexVJ connects to github.com once to download this file*) and the button **Download the model**, which stays disabled until the box is ticked. The file is written to `u2netp.onnx.part`, limited to the expected size plus 1 MiB, checked for the exact size and the SHA-256, and only then renamed; a file that does not match is deleted. **Cancel** stops it and removes the part file. Nothing from this computer is sent (a plain HTTPS request for one file). You can also put the file there yourself (**Show the model folder**); it is checked the same way before every use.

**Runtime.** NyrexVJ has its own small ONNX reader and executor (`src/core/onnx_lite.cpp`, `onnx_lite_kernels.cpp`). It reads the protobuf file itself, understands exactly the 12 operator types this network needs (Shape, Gather, Unsqueeze, Slice, Cast, Concat, Conv, Relu, Sigmoid, Add, MaxPool, Resize, plus constants) and refuses everything else with a message; it is not a general ONNX runtime. Limits: file 64 MiB, 8,192 nodes, 32 Mi values per tensor, 96 MiB working memory for the model. It runs on the processor only. The convolutions use a matrix multiplication with AVX2 and FMA when the processor has them (checked at run time) and plain C++ code otherwise. No new third-party library was added, nothing has to be installed.

**How it runs.**

- On the person worker thread at background priority, one picture at a time, only the newest. The render thread never waits for it.
- The analysis width is at least 160 pixels (the Fast step works like Balanced) because the network found nothing in a test picture of 96 pixels width. The rate is at most 5 per second.
- The budget of the governor is 60 percent of one analysis interval (120 ms at 5 per second, 300 ms at 2 per second) instead of 25 percent, because one analysis of this network is far longer than one of Background difference. When the average of 6 analyses is over it, the governor lowers the rate (to 2 per second); when even that does not fit, the program switches to Background difference by itself ("the model is too slow for this computer, using the background difference") instead of switching detection off.
- The mask is not moved between two analyses. At 5 per second a mask is 200 ms old plus the time of the analysis (about 150 to 160 ms on the test machine at 160 pixels, more on a slower computer); a fast moving person has a trailing edge.
- While the method is not selected, nothing of this exists: no file is opened or checked, no model is loaded, no memory is held (counted in `nvj_person_model_tests`).

## What was measured for the model

Machine: 2 processor cores, AVX2 and FMA, Linux, no graphics card. The numbers say nothing about other computers.

| What | Result |
| --- | --- |
| Own executor against ONNX Runtime 1.32 (CPU, one thread) | the largest difference of the output over the test pictures (up to 256 x 144) was 3.6e-5 (values between 0 and 1); at the 12 test points of the test scene 1.4e-5, the mean of the output and the number of pixels above 0.5 are identical (0.13580, 2,219) |
| Mask quality, computer-made scene (head and torso, noisy background, 160 x 90) | overlap with the true silhouette 0.94, false foreground 0.12 percent of the picture; the empty scene gives 0 of 14,400 pixels. ONNX Runtime gives the same numbers on this scene |
| Mask quality, other computer-made figures (measured with ONNX Runtime, the executor gives the same output) | overlap about 0.87 (160 x 90 and 256 x 144); at 96 x 54 the network found nothing (overlap 0), which is why the width is at least 160 |
| Time of one analysis, 160 x 90, AVX2 (median, p95) | 146 to 186 ms, 168 to 228 ms over several runs; the container is shared and the values moved by about 20 percent between runs (163 ms and 193 ms with a compile running next to it) |
| Time of one analysis, 160 x 90, plain code (processor without AVX2 and FMA) | 370 to 550 ms; only this machine's AVX2 path was run as the normal path, the plain path was timed here by forcing it |
| 256 x 144 | AVX2 about 410 to 430 ms, plain 1.0 to 1.3 s |
| Working memory | 15.2 MB at 160 x 90, 39 MB at 256 x 144; with the 4.4 MB of weights the model holds 19.5 MB at 160 x 90; the limit is 96 MiB |
| Whole path through the worker with the real file | 8 to 12 pictures handed in one after the other: a result 148 to 220 ms after the picture (median over three runs), the person found in the middle of the picture, method "model"; the governor lowered the rate to 2 per second on this machine because the analysis is over the 120 ms of 5 per second |
| Failures | missing, damaged or unreadable file, a file that is not a model, a model that fails three times in a row, a network that answers with the wrong size, a model that is too slow: in every case Background difference takes over and the page says why (`nvj_person_model_tests`) |
| Damaged files | every shorter prefix of a model file (832 of them) and 2,496 changed bytes were loaded and run: no crash, no hang, every refusal has a message |

## What was not measured for the model

Windows (the program was not run there; the Windows build with the processor check is compiled by the CI), a real graphics card, a real camera or capture card, stage light, a person who is really in the picture (only computer-made pictures were used), VRChat running next to NyrexVJ on the same computer, a processor without AVX2 (the plain code was timed by forcing it on a machine that has AVX2), and the real download on Windows and on a normal internet connection (the download function is tested with a replacement for the network; the real request is made by `platform::httpDownload`, which the update download and the FFmpeg setup use too; on Linux the check box and the download button in the program window fetched the real file from github.com once, 4,574,861 bytes with the expected SHA-256, and the page then said that the file is there and has the expected checksum, behind the proxy of a cloud container; the progress bar, the cancel button and an interrupted connection were not tried in the window, and on Windows nothing was run). `M-PERSON-5` to `M-PERSON-7` in [TESTING.md](TESTING.md) describe how to try these.

## Before and after: what really keeps what

"Before" cites the code of 0.55.0 (commit `ee1881b`), "after" the code of this version. "Measured" means `NyrexVJ --person-selftest` or `nvj_person_tests` on Linux with Mesa llvmpipe; nothing was measured on a graphics card, with a real camera, on Windows or next to VRChat.

| Path | Before (0.55.0) | After (0.56.0) | Evidence |
| --- | --- | --- | --- |
| Live pictures (camera, NDI, stream) | `LiveInput::update` (`src/render/live_input.cpp:75`) takes a frame with `source_->take` (`:128`) and uploads it with `present` (`:144`) | the same; one more call, `observer_->offer(scratch_)` (`:131`), only when an observer is set (person detection on and the input chosen) | measured: with detection off no observer is set and no session exists; the mask path does not change the picture of the clip |
| Existing masks | `MaskBitmap` (`src/core/output_map.hpp:63`) and `MaskImages` (`src/core/mask_images.cpp:84`) are used for output masks only | the person mask is a `MaskBitmap` as well, built by the same type and used by the same blob code; it is a new texture and does not touch the output masks | `nvj_person_tests` (mask type, edges), the output mask tests were not changed |
| Effects | `kEffectHeader` / `kEffectFooter` (`src/render/effect_library.cpp:47`, `:114`) have no mask input; the footer keeps the alpha of the picture (an opaque picture stays opaque) | the header adds `uPerson`, `uPersonOn`, `uPersonFit` and `personMask`; the footer is not changed; the effect library has one more effect (`Person Key`) | measured: with detection off `Person Key` equals the plain picture (largest channel difference 0 of 255); `--check-shaders` compiles all effects |
| Mask orientation and fit | not applicable | the mask has the row order of the camera picture (row 0 at the top); `personMask` flips it once; a 4:3 camera on a 16:9 output gets the pillar boxes, as the clip does | measured: person at the top left of the camera picture is at the top left of the output; a vertical or horizontal flip fails four checks (a deliberate flip of the shader was tried and caught) |
| Modulation sources | `Engine::sourceValue` (`src/render/engine.cpp:2106`) and `modulationSource` (`src/core/modulation.cpp:86`) know audio, LFOs, macros, beat, bar and the plugin sources `BandPlugin1` to `BandPlugin8` (`src/core/composition.hpp:57`, `:64`) | six sources appended after the plugin sources (`BandPersonPresent` to `BandPersonCount`); the numbers of the old sources do not change and presets store the name | `nvj_person_tests`, the existing modulation tests and the preset tests passed unchanged (59 of 59 tests) |
| Interface for sources | the combo lists all sources | the six person sources are shown only while person detection is on or when a slot already uses one (`pluginBandVisible` in `src/app/ui_panels.cpp`) | read from the code; a preset with a person source and detection off keeps its source and reads 0 |
| Graphics memory report | `Engine::gpuMemory` (`src/render/engine.cpp:1564`) adds live inputs (`:1587`) | adds the size of the mask texture (`PersonSession::gpuBytes`) to the live inputs | measured: 14,400 bytes while on, 0 after switching off |
| Camera, NDI and stream capture | `CameraCapture`, the NDI receiver and `StreamCapture` own their threads and reconnect rules | unchanged; the session only reads the frames that `LiveInput` hands on and reports "no picture from the source" when none arrives for 1 second | measured: the signals fall to zero 3.4 s after the last picture, the state says "source lost", and everything comes back when pictures arrive again |
| Frame pacing and output frame rate | `FramePacer` and the VSync setting | unchanged | the person path runs on its own thread; the render thread only takes the newest result |
| Settings | no key | `personMode`, `personInput`, `personQuality`, `personRate`, `personSensitivity`, `personSoftness`, `personStability`, each written only when it differs from the default | `nvj_person_tests` (default left out of the file, values round trip, wrong values and wrong types read as defaults or brought into range) |

## Ghosts, a person who stands still, light and shadows (since 0.109.0)

**Remove ghosts and keep a person who stands still** (Settings, Performance, Person detection, under Background difference; key `personRobustBackground`, written only when on) is **off by default**, so the method and the old projects behave as before. It changes two things in `DifferenceBackend`:

1. **A person is no longer faded into the background.** Without the switch a pixel that is held as foreground follows the picture with a time constant of 300 seconds, so a person who stands completely still disappears after some minutes. With the switch on, the pixels of a shape with a clear edge are not adapted at all.
2. **A ghost is healed.** A shape of the mask (a connected area of at least 1/400 of the picture) is checked at its border: the mean strength of the edge in the current picture is compared with the edge of the same pixels in the learned background. If the shape has an edge that the learned picture does not have (at least 5 levels more), it is a real object and is held. If the learned picture has the edge and the current one does not (at least 5 levels less), the learned picture shows a person who is no longer there: after 1.5 seconds the learned picture is replaced by the current one at those pixels.

Measured (`nvj_person_tests`, computer-made pictures, 160 x 90, 15 pictures per second):

| What | Default | Ghost removal on |
| --- | --- | --- |
| Share of the place where a person stood while the background was learned, marked as person after 1, 3 and 6 s | 0.807, 0.807, 0.809 | 0.807, 0.000, 0.000 |
| A person who stands completely still: IoU after one and after ten minutes, persons found after ten | 0.978, 0.000, 0 | 0.975, 0.977, 1 |
| A shadow (30 percent of the light over a quarter of the picture), worst share of the shadow marked, persons, IoU | 0.0000, 1, 0.967 | 0.0000, 1, 0.967 |
| Two people moving for ten seconds, lowest IoU, pictures without a person | 0.768, 0 | 0.768, 0 |

Light and shadows were not changed. The method already estimates one gain for the whole picture (a change of the whole light is followed) and treats a darker place with the same colour as a shadow (the colour difference stays below 0.08 and the brightness ratio between 0.45 and 0.95, so the score is cut to a quarter). The tests above, the light changes, the drift and the strobe in "Quality that was measured" show what that gives for computer-made pictures. A camera with auto exposure, compression noise and flicker was not tried.

**What can go wrong with the switch on:** a person whose edge is as weak as the wall behind them (clothes of the colour of the wall) can look like a ghost and be taken into the background after 1.5 seconds; an object that was moved stays foreground until you press **Learn background now**, as before. Whether the switch should be on by default is an open decision in ADR 0127.

## Real transparency: Person Cutout (since 0.109.0)

**Person Key** puts the person on a backdrop; the area outside is not transparent. **Person Cutout** (the last effect in the library, appended after Smooth Transform, so old presets keep their numbers) writes the mask into the **alpha** of the layer: the layer is visible only where the person is, and the layers below show through everywhere else. **Softness** widens the edge, **Invert** shows the layer everywhere except where the person is. The composite of the program honours the alpha of a layer for effects that declare that they write it (see [EFFECT_CATALOG.md](EFFECT_CATALOG.md)); the output is premultiplied.

Checked with `--person-selftest` on software OpenGL (5 checks): the two test layers differ by 110 levels on average; inside the person the cutout equals the layer alone (difference 0.00), outside it equals the layer below (0.00 flipped, mirrored and elsewhere), the inverted variant shows the layer below inside the person (0.00) and the layer elsewhere (0.00), and **Person Key** still gives a black backdrop (0.00) and no transparency. A real graphics card was not tried. The mask still follows the camera picture and not a scaled, moved or rotated layer (KI-26).

## Quality, rate and cost

| Tier | Analysis width | Measured analysis time (median, p95, one core, one picture, 16:9) | Share of one core at 15 analyses per second |
| --- | --- | --- | --- |
| Fast | 96 pixels | 0.16 ms, 0.20 ms | 0.25 percent |
| Balanced | 160 pixels | 0.55 ms, 0.60 ms | 0.83 percent |
| Fine | 256 pixels | 1.96 ms, 2.65 ms | 2.9 percent |

- **Budget.** One analysis may take at most 25 percent of the interval between two analyses (8.3 ms at 30 per second, 16.7 ms at 15). When the average of the last 6 analyses is over it, the governor lowers the tier, then the rate (halved, at least 2 per second), and switches the module off at the lowest setting ("the analysis is too slow for this computer and was switched off"). It raises rate and tier again after 60 analyses below 35 percent of the budget.
- **Rate.** 2 to 30 analyses per second, 15 by default. Between two analyses the last mask and the last values stay.
- **Reduction on the render thread.** The live picture is reduced where the frame arrives, 0.2 ms (measured at 1280 x 720) to 0.6 ms (1920 x 1080). Only the analysis happens on the worker.
- **Graphics memory.** One `R8` texture of the analysis size: 5,184 bytes (Fast, 96 x 54), 14,400 (Balanced, 160 x 90) or 36,864 bytes (Fine, 256 x 144) for a 16:9 camera, and nothing else. Counted in the memory report.
- **Whole step in the real engine** (960 x 540 output, 1280 x 720 camera, software OpenGL, 40 steps): 14.2 ms per step with detection off, 22.7 ms with detection on and a picture handed in every step; analysis 0.92 ms on average and 3.7 ms at the 95th percentile, budget 8.3 ms. On a graphics card these numbers mean little; they show that the person path stays far under its own budget on this machine.

## Quality that was measured (synthetic pictures only)

All of these are from `nvj_person_tests` with computer-made pictures (a moving person-shaped area on a textured background with noise). They compare against the true mask. Real cameras have noise, automatic exposure, compression and clothes that look like the wall; none of this was tried.

| What | Result |
| --- | --- |
| Overlap with the true mask (IoU) at 96, 160 and 256 pixels | 0.93, 0.97, 0.99; false positives 0.36, 0.15 and 0.03 percent of the picture |
| A person whose colour is close to the background | IoU 0.71 at sensitivity 0 and 0.96 at 100 |
| Edge softness 0, 50, 100 | a transition of 0, 8 and 16 pixels on each side of the edge (in the analysis picture), IoU 0.97 to 0.99 |
| Flicker (mean change per pixel and frame) at stability 0, 50, 100 | 0.00027, 0.00008, 0.00004 |
| Two persons crossing | numbers kept, 2 tracks, left and right assigned correctly after the crossing |
| Light changes (brighter, darker, warmer, cooler) | false positives 0.2 percent after four pictures, IoU 0.96 to 0.99 |
| Slow drift of the light by 60 percent | worst false positives 0.21 percent, lowest IoU 0.97 |
| Strobe (light doubled every second picture) | worst false positives 2.2 percent; the person was found in 30 of 30 pictures |
| Camera lost | the mask is empty after 3 pictures, the signals are quiet after 40 pictures, no track is left |
| A person partly or fully covered by an object | partly covered: same number, smaller area; fully covered for 10 pictures: held as coasting and found again with the same number; covered for 75 pictures (5 seconds at 15 per second): the number is dropped and the person comes back with a new one |
| The scene changes completely | learning starts again; a person who is in the picture at that moment becomes part of the new background (see KI-24) |
| Worker | 200 pictures submitted, 200 analysed, none replaced while busy at 30 per second; destroyed with 50 pictures waiting in about 100 ms |
| Pictures of the wrong size, too short buffers, random pictures, pictures only 1 to 64 pixels wide, extreme settings | the analysis refuses what it cannot read and reports "failed"; no crash (part of the 3,341 checks) |

## Fallbacks

| Situation | What happens |
| --- | --- |
| The module is off | nothing is created; `Person Key` returns the picture unchanged |
| No source is set for the chosen input | the module waits; the page says "no source is set for this input"; the mask stays empty |
| The camera or stream stops delivering | after 1 second the state is "source lost"; the mask and the signals fall to zero (about 3 seconds in the test); everything comes back by itself |
| The picture size changes | the background is learned again |
| The whole picture changes (a cut, a big light change over many pixels) | the background is learned again, shown as "the picture changed completely, learning the background again" |
| The analysis is too slow | quality tier down, then rate down, then switched off with a reason on the page. With the AI model: rate down, then Background difference takes over (the page says "the model is too slow for this computer, using the background difference") |
| The AI model is chosen but the file is missing | Background difference is used, the page says "the model file is missing, using the background difference" and offers the download; nothing is downloaded by itself |
| The model file is damaged, not the expected file, unreadable or cannot be started | Background difference is used; the page says which of the four it is; the file is not deleted |
| The model fails 3 pictures in a row | Background difference takes over for the rest of the session ("the model failed several times in a row, using the background difference"); selecting the method again tries the model again |
| The download fails, is cancelled or the file does not match | the part file is removed, the page says what happened; the program keeps working with Background difference |
| An analysis fails or the backend reports a problem | the state is "failed", the mask is not used and the effect shows the plain picture; the reason is on the page |
| Settings with unknown or damaged values | read as the defaults (`off`, `camera1`, `balanced`, 15, 50, 50, 50) |
| The mask texture cannot be made | the effect shows the plain picture |

## How the model plugs in

`person::Backend` (`src/core/person_mask.hpp`) is the only place that decides what counts as a person: it gets a small RGB picture and returns a score per pixel, plus `Provenance` (id, title, licence, origin, whether it needs a model, whether it uses the network, whether it is deterministic), `method()` and a `notice()`. The model is another class behind `makeBackend` (`ModelBackend` in `src/core/person_model.cpp`) that wraps a Background difference backend as its fallback. It loads the file lazily when the first picture arrives, not when the method is chosen. Everything after it (stabiliser, blobs, tracker, signals, worker, texture, effect, sources, settings page, governor) is the same for both methods. The download is a separate class (`PersonModelSetup`, `src/media/person_model_setup.cpp`) that the person starts by hand; the analysis path has no network code.

Privacy: the module reads pictures of people. The pictures stay in memory (a copy of 96 to 256 pixels width for a moment), nothing is written to disk, nothing is sent anywhere. The only network access is the one download of the model file, started by a button after a check box was ticked. The page says so; the code can be read at the files named above.

## Reproduce

```
cd build
ctest -R "nvj_person_tests|nvj_person_model_tests"
xvfb-run -a -s "-screen 0 1280x720x24" env LIBGL_ALWAYS_SOFTWARE=1 \
  ./NyrexVJ --fresh --no-update-check --no-welcome --person-selftest --bench-out person.json
```

The tests with the real model run only when `NYREXVJ_TEST_PERSON_MODEL` points to the downloaded `u2netp.onnx` (`NYREXVJ_TEST_PERSON_MODEL=/path/u2netp.onnx ./nvj_person_model_tests`); without it they are skipped and say so. The Linux job of the CI downloads the file, checks its size and SHA-256 and runs them; when the download itself fails, the step prints a warning and skips them, and a wrong file or a failing test fails the job.

Measuring a video file with the mask: `python3 scripts/measure_video_quality.py --mode person clip.mp4` (needs FFmpeg and the target `nvj_video_measure`). It runs the Background difference twice, with and without the ghost removal, and prints the share of the picture marked as person (mean and in the last quarter), the flicker of the mask, the pictures with a person and the analysis time. It has no true mask to compare with, so it shows differences and not errors. **Real videos were not measured**; `--selftest` uses the synthetic clips of `tests/data`, in which nobody is visible.

`--person-selftest` needs no camera and no files. It feeds computer-made pictures into the session of the real engine (a feed switch, `Engine::setPersonFeedExternal`, replaces the live input) and reads the output of the real effect. It changes no files and restores the composition at the end.

## Not built and not claimed

- **A person model.** The optional AI model finds the most prominent objects, it was not trained only on people, and it is rough on hair, hands and small or distant people. Background difference does not know what a person is at all. There is no pose or face model. A moving camera is not handled by either method.
- **The model inside the program.** The file is not part of the program or its release files and is not downloaded without the check box and the button.
- **Real cameras.** All tests use computer-made pictures. How it behaves with a real webcam, a capture card, auto exposure, compression artefacts, flicker of stage lights and projections on the wall behind the person was not tried. A camera that sees the projected show is expected to produce false foreground; that was not tested (KI-25).
- **Transparency in Person Key.** **Person Key** draws the person's picture over a backdrop colour; it does not make the area outside transparent. Since 0.109.0 **Person Cutout** does, and it was checked on software OpenGL only. A cutout of a layer that is scaled, moved or rotated is not aligned (see the next point).
- **Graphics card, Windows, VRChat.** Not measured. The analysis runs on the processor only; the numbers above are for one 2 core machine with software OpenGL.
- **Spout input.** Not supported; Spout pictures never reach `LiveInput::update`.
- **Layer scale and position.** The mask is aligned to the camera picture when the clip is shown unscaled and unmoved; if a layer scales or moves the camera clip, the mask does not follow; this was read from the code and not tried (KI-26).
- **Audio, telemetry and a network.** None. No covert telemetry exists in this module.
- **The manual tests** `M-PERSON-1` to `M-PERSON-4` in [TESTING.md](TESTING.md) describe how to try it with real cameras and a real graphics card.
