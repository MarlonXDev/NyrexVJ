# Optical flow: motion estimation, frame interpolation and motion blur

Version 0.54.0. [ADR 0047](adr/0047-optical-flow.md) has the reasons, [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-17, KI-18), [TESTING.md](TESTING.md) the tests. Changed at 0.109.0 ([ADR 0127](adr/0127-fades-quality-measure-and-ghost-removal.md)): an optional second look for fades and changes of exposure, a measure for how good a pair is, and a tool that measures video files.

## What this version gives you

Nothing changes until you switch it on. With **Optical flow mode** on **Off** (the default) no flow object, no thread, no texture and no shader exists, and every video is drawn by the same path as in 0.53.0. The setting is under Settings, Performance, Optical flow and is marked experimental.

| Mode | What it does |
| --- | --- |
| Interpolate frames | Creates the pictures between two real video frames. A 30 frames per second video on a 60 Hz output gets a new picture for every output frame, and slow motion (speed below 1) no longer shows each frame for several output frames. |
| Motion blur | Smears the picture along the measured motion. **Shutter (%)** says how long the virtual shutter is open. |
| Show motion vectors | Draws the measured motion as colour (red and green for the direction, blue for how sure the estimate is). It is meant for checking what the analysis sees. |

Three quality tiers (**Fast**, **Balanced**, **Fine**) and a graphics memory limit (**32 to 2048 MB**, 256 by default) belong to it. The video list on the same page shows for every playing video its state, its tier, the analysis time, how many pictures were made or held and its memory.

What is **not** here: a second source of motion (no AI model, no driver feature such as NVIDIA Optical Flow or AMD Fluid Motion), analysis on the graphics card, interpolation of backwards playback, a flow of HAP or other compressed sources, or a promise that real footage looks as good as the synthetic test clips. See "Not built and not claimed".

## How it works

Three parts that do not know each other's insides:

1. **Motion vectors** (`src/core/optical_flow.cpp`, no OpenGL). A video frame is reduced to a small brightness picture (160, 240 or 360 pixels wide for Fast, Balanced and Fine), weighted by alpha. A pyramid of smaller copies is searched block by block (8 x 8 blocks) from coarse to fine, refined to a fraction of a pixel, smoothed, and every block gets a **confidence** from how well the match fits. The Fine tier also checks the match backwards. A **scene cut** is declared when most textured blocks have no good match at all.
2. **Frame synthesis** (`src/render/flow_interp.cpp`, shaders; `src/core/flow_synth.cpp`, the same formulas on the processor for the tests). For a time `t` between frame A and frame B the picture is read from A at `uv - t * flow` and from B at `uv + (1 - t) * flow`, mixed in premultiplied colour, and the mix is weighed by the confidence and by how well the two readings agree. Where the vectors are not trustworthy the result falls back to the nearer real picture. A time that sits exactly on a real frame returns that frame unchanged (bit for bit, tested).
3. **Interface and control** (`src/app/ui_flow.cpp`, `src/render/flow_session.cpp`, `src/media/flow_worker.cpp`). The session sits between the decoder and the texture of a video: it asks the decoder for the next frame (`VideoDecoder::peekAhead`), gives a pair to a **worker thread** that runs at background priority, uses the result when it is ready and otherwise shows the current picture and counts it. The worker measures its own time; a **governor** lowers the tier when the analysis does not fit into 0.75 of a frame period (4 of 6 recent pairs too slow) and switches the feature off for that video at the lowest tier. It raises the tier again after 90 calm pairs.

Each source frame is converted once for the analysis and uploaded once for the picture. The decoder, the upload and the pacing of the output are not changed.

## Before and after: what really keeps what

"Before" cites the code of 0.53.0 (commit `6c8909e`), "after" the code of this version. "Measured" means `NyrexVJ --flow-selftest` or `nvj_flow_tests` on Linux with Mesa llvmpipe; nothing was measured on a graphics card.

| Path | Before (0.53.0) | After (0.54.0) | Evidence |
| --- | --- | --- | --- |
| Playback clock and speed | `Playhead::advance` (`src/core/playhead.cpp:170`) moves the position by clock delta times speed; `PlaybackDriver::drive` (`src/media/playback_driver.cpp:38`) turns it into a time in the file; `periodOf` (`:5`) is the frame period | the same, untouched | not changed |
| Choosing the frame | `VideoDecoder::frameAt` (`src/media/video_decoder.cpp:1236`) returns the newest decoded frame not later than the time (`pickForward`, `:892`); at 30 frames per second on a 60 Hz output every frame is shown twice | the same call; the flow session receives that frame as picture A and looks at the frames behind it | measured: with the feature off no picture goes through the flow path, 0 pairs, 0 bytes |
| Backwards playback | its own buffer (`pickReverse`, `:932`; `reversing()`, `:1313`) | the same; the session switches itself off for the video and shows the normal picture | measured: state "plain playback", reason "reverse playback is not analysed" |
| Decoder queue | `kQueueLimit = 5` (`:86`), pool `kQueueLimit + 4` | the same; `peekAhead` only reads the front of the queue and never takes a frame out | measured and read from the code |
| Upload | `MediaPlayer::present` (`src/render/media_player.cpp:218`) gives the frame to the single texture of `VideoUploader::present` (`src/render/video_gpu.cpp:433`) | with the feature on, `present` hands the frame to `presentFlow`, which uploads A and B into the same uploader once each and draws into its own target; `texture()` returns that target while the flow is engaged | measured: exact frames equal normal playback 20 of 20 |
| Fallback of the player | a failed GPU upload switches the clip to the safe CPU path | the same; with the safe path the flow is not used | read from the code |
| Output frame rate limit and pacing | `FramePacer` (`src/core/frame_pacer.cpp:31`, `:45`) and the VSync setting | the same, untouched | measured: 16.7 against 15.2 ms per step with the feature on and off |
| Frame skipping (the output is slow) | the clock jumps, the next frame is chosen by time | the same; a gap between two frames of more than 2.5 periods is not interpolated | measured: with three steps at once every fifth step the clip keeps playing, 0 upload failures, 58 pictures made and 7 held |
| Scene cuts | none | detected from the match, the current picture is held across the cut (equal to normal playback) | measured: 4 cuts found in the cut clip, the picture at the cut equals normal playback |
| Variable frame rate | the time of every frame is its own | the pair uses the real times of A and B; a gap above 2.5 periods falls back | measured: the clip with a 0.2 s gap interpolates around the gap and holds in it |
| Loop boundary | the position wraps, the decoder seeks | the frame after the wrap is earlier than A, so the pair is refused and the picture is held; the frame ids restart with a new decoder, so the session forgets all frames when the decoder is replaced (`forgetFrames`, `:18`) | unit tests of the loop case; the GL path was not run across a loop |
| Alpha | RGBA and planar frames with an alpha plane are drawn with their alpha | the analysis weighs by alpha, the synthesis mixes premultiplied colour and alpha alike | measured: a ProRes 4444 clip runs through the flow and its exact frames equal normal playback |
| Graphics memory | the player counts its textures (`MediaPlayer::gpuBytes`) | adds the flow targets; reserved against the limit before anything is created | measured: reported memory, reservation and refusal |
| Settings | no key | `flowMode`, `flowQuality`, `flowBudgetMb`, `flowShutterPercent`, written only when they differ from the default | `nvj_flow_tests` (default left out of the file, values round trip, wrong values and wrong types read as the default or brought into range) |

## Quality tiers, time and memory

| Tier | Analysis width | Pyramid | Search | Check backwards | Measured analysis time of one pair on a 320 x 176 picture (one core, two runs) |
| --- | --- | --- | --- | --- | --- |
| Fast | 160 | 3 levels | 4 | no | 0.7 ms |
| Balanced | 240 | 3 levels | 5 | no | 0.75 ms |
| Fine | 360 | 4 levels | 5 | yes | 1.3 to 1.8 ms |

- **Latency.** The shown picture is never delayed: the picture for a time between A and B is made from A and the already decoded B, and exact frames are the unchanged frames. If the analysis of the pair is not ready, the current picture is shown and the counter "pending" goes up. The budget for one analysis is 0.75 of the frame period of the video.
- **Graphics memory (the reservation, per video).** `estimateBytes` in `src/core/optical_flow.cpp` counts the picture of the video three times for Interpolate (two stored frames and the result) and twice for Motion blur and Vectors, plus the largest flow texture (131 072 bytes). It is a ceiling; the real use is a little lower (the 320 x 180 test clip: 822 272 bytes reserved, 695 280 bytes used).

| Picture | Interpolate | Motion blur or vectors |
| --- | --- | --- |
| 1280 x 720 | 10.7 MB | 7.2 MB |
| 1920 x 1080 | 23.9 MB | 15.9 MB |
| 3840 x 2160 | 95.0 MB | 63.4 MB |

  With the default limit of 256 MB that is about ten 1080p videos or two 4K videos at once in Interpolate mode. A video that does not fit is shown without the flow and says so (**the video memory budget is too small**, and how much it would need).
- **Processor.** One analysis thread per video at background priority (`setCurrentThreadBackground`: below normal on Windows, nice 5 on Linux). It leaves the cores to the program and to other programs; a late analysis lowers the tier by itself. How the load of another program such as VRChat changes this was only simulated (see "What was measured").

## Fades, flashes and changes of exposure (since 0.109.0)

Until 0.108.0 a pair of pictures whose brightness changes fast was taken for a scene cut: the block match looks for the same brightness, finds nothing, and the picture is held (KI-18). The switch **Do not take a fast fade or a change of exposure for a scene cut** (Settings, Performance, Optical flow; key `flowBrightnessSafeCuts` in the settings file, written only when it is on) adds a second look. It is **off by default**, so old projects and settings behave as before.

The second look runs only for a pair that the normal check calls a cut (and for a pair with one black picture, see 2):

1. The mean brightness of both pictures and a straight line from the first to the second (gain and offset) are measured.
2. When exactly one picture is black (mean up to 6) and the other has a mean up to 96, the pair is the edge of a fade. The motion is set to zero and the two pictures are cross-dissolved.
3. When the two pictures correlate (at least 0.85) and the gain lies between 0.12 and 8, the first picture is brightened with the line and the motion is searched again. If that finds a match, the pair is no cut; the synthesis then compares the pictures at the matched brightness, and the worker and the shader (`uBright`) apply the same gain and offset.
4. In every other case the pair stays a cut and the picture is held.

What was measured (`nvj_flow_quality_tests`, synthetic pictures of 320 x 176; the numbers are pairs found as cuts, normal check then with the switch on):

| Pairs | Normal check | With the switch |
| --- | --- | --- |
| Hard cut, hard cut to a dark or a brighter other shot, two pictures of noise | 1 of 1 | 1 of 1 (stays a cut at all three tiers) |
| Fade out over 4 frames, also with moving objects | 4 of 4 | 0 |
| Fade out over 2 frames | 2 of 2 | 0 |
| Fade in over 4 frames | 2, 0 and 1 of 4 (Fast, Balanced, Fine) | 0 |
| Flash with double gain, flash with 70 levels added | 2 of 2 | 0 |
| Exposure ramp of 20 percent per frame | 1, 0 and 0 of 2 | 0 |
| Fade over 15 frames, exposure step of 10 percent, noise of 4 or 12 levels, dissolve between two shots | 0 | 0 |
| Picture in the middle of a fade of a still test picture, against the real middle picture | held picture 23.6 to 25.9 dB | 54.1 to 54.7 dB |

Limits that are known:

- **A real cut stays a cut**, also to a dark or a brighter shot. A cut to or from black out of a **dim** picture (mean up to 96) is read as the edge of a fade with the switch on, and the pictures between the two frames are a cross-dissolve. That is a design choice, not a bug; see ADR 0127.
- **Strong noise.** Noise up to 12 levels (sigma) gave no cut; a run with 20 and 30 levels (one try with the measuring tool, not a kept test) gave a cut in all 9 pairs, with and without the switch.
- **Fast motion together with a fade.** The correlation is measured on the two pictures without motion compensation. A fade over fast motion in a very detailed picture can fall below 0.85 and then stays a cut. In a one-off calculation a fine pattern moving 1.5 pixels per frame reached 0.84, a coarser one 0.96.
- **A white flash that clips** (gain 2, most of the picture at 255) correlates just barely (0.87 in the test) and sits near the limit.
- Real footage was not tried. Whether the switch should be on by default is an open decision in ADR 0127.

## Is the interpolation good here? (since 0.109.0)

`measureQuality` (`src/core/optical_flow.cpp`) rates a pair without a picture to compare. It estimates the motion forward and backward and checks, for every textured block, whether the backward vector at the place where the block lands points back (within 1 pixel). The score is the consistent share times the share of blocks with a confident match. The verdict is **good** from a score of 0.85, **poor** below 0.5, when a scene cut was found, or when more than a quarter of the textured blocks sit at the end of the search range (20, 26 and 48 pixels for Fast, Balanced and Fine); everything between is **degraded**.

Measured on a picture shifted as a whole (`nvj_flow_quality_tests`, 320 x 176, Balanced; held picture and plain blend against the real middle picture):

| Shift | Verdict | Score | Flow | Held | Blend |
| --- | --- | --- | --- | --- | --- |
| 2 px | good | 1.00 | 99.0 dB | 26.8 dB | 41.2 dB |
| 12 px | good | 0.96 | 99.0 dB | 12.9 dB | 15.2 dB |
| 18 px | good | 0.94 | 92.3 dB | 11.2 dB | 12.8 dB |
| 32 px | poor | 0.33 | 9.9 dB | 10.4 dB | 11.4 dB |
| 48 px | poor | 0.39 | 10.6 dB | 11.8 dB | 15.3 dB |

Beyond the search range the flow is no better than the held picture (worst 1.2 dB below it at 48 px) and the plain blend is better (0.9 to 3.5 dB above the held picture). Fast sets the verdict to poor already by the saturated blocks (0.31 at 32 px); Balanced and Fine by the score.

Halo at the border of a moving object over another background, measured in the ring around the object (Balanced, the same tests): flow 27.3, 24.3, 20.2 and 15.5 dB for steps of 1.8, 4.5, 9 and 14.4 pixels, the plain blend 27.0, 22.8, 18.6 and 16.1 dB, the held picture 22.7, 19.1, 15.7 and 13.8 dB. So the flow is better than the blend in the ring up to about 9 pixels per frame and about 0.6 dB worse at 14.4 pixels, while the whole picture stays better with the flow (25.0 against 23.6 dB).

The measure is **not connected to the playback**. The session does not change what it draws when a pair is poor. Whether it should fall back to the plain blend, to the nearer picture, or only report the verdict is an open decision in ADR 0127. The tool below reports the verdicts for a video.

## Measuring a video file (since 0.109.0)

```
cmake --build build --target nvj_video_measure
python3 scripts/measure_video_quality.py --mode flow --json result.json clip.mp4
python3 scripts/measure_video_quality.py --selftest
```

`scripts/measure_video_quality.py` decodes with FFmpeg to the analysis size of the chosen tier (the same size the program uses) and gives the pictures to `nvj_video_measure` (`tests/video_measure.cpp`), which prints a JSON report. For the flow it counts the scene cuts with the normal check and with the switch on, the pairs rated good, degraded and poor, the pairs beyond the search range, the score, the unmatched area and the analysis time per pair. `--mode person` and `--mode both` do the same for the person mask (see [PERSON.md](PERSON.md)). `--selftest` runs the tool and measures `test_flow_30.mp4` and `test_flow_cut.mp4` from `tests/data`.

**Real videos were not measured.** The clips in `tests/data` are synthetic and say nothing about real camera video. The tool is for the people who have such videos. On this machine, on the steady clip, the tool found 29 pairs, all good, a score of 0.917 on average, no cut, and 0.62 ms per pair at the median (loaded machine, software only); on the clip with a cut it found the cut at 0.50 s with both checks.

## Fallbacks

| Situation | What happens |
| --- | --- |
| The feature is off | nothing is created, the video is drawn as before |
| Backwards playback | the normal picture, reason shown |
| Compressed frames (for example HAP uploaded directly), an unsupported sample size or layout, no picture data | the normal picture, reason shown |
| Safe CPU upload path (after a failed GPU upload) | the flow is not used |
| The flow shaders cannot be built, or the textures cannot be made | the video is drawn as before and the reason is shown |
| The memory limit is too small | the video is drawn as before, the needed size is shown |
| The analysis is too slow even at Fast | the video is drawn as before for the rest of its run ("switched off, too slow") |
| The analysis of a pair is not ready | the current picture is held, "pending" is counted |
| The frame times are out of order, a gap above 2.5 periods, or no next frame | the current picture is held |
| A scene cut | the current picture is held, so the cut stays a cut |
| A fade, a flash or a step of exposure with the switch on (since 0.109.0) | the pair is interpolated at matched brightness, or cross-dissolved at the edge of a fade to or from black; a real cut is still held |
| The vectors of a block are not trustworthy | that block falls back to the nearer real picture |
| Settings with unknown or damaged values | read as the defaults (`Off`, `balanced`, 256 MB, 50 percent) |

## What was measured

All numbers are from one run on Linux, Mesa llvmpipe (software OpenGL 4.5), a virtual screen, 2 cores and no graphics card. They are an example, not a promise for other machines.

| What | Result |
| --- | --- |
| `nvj_flow_quality_tests` (since 0.109.0) | 3521 checks, 0 failed, no OpenGL: the cut matrix of the table above at all three tiers, the default and the switch on other pairs (identical results where no cut is found), the black edge, a fade with moving objects, the synthesis across a fade, the settings key, the worker option, large motion with the quality verdicts, and the halo at object borders |
| `nvj_flow_tests` | 2905 checks, 0 failed, no OpenGL: pictures to luma for every frame layout, translations of 3.5 to 20 pixels with errors below 0.3 pixel (mean), static and flat pictures, hard cuts (to black, to a dark copy, between two textured shots) at all tiers and no cut in normal motion, pair planning, governor, budget, sampling, synthesis against a known 60 fps frame, motion blur, vectors, layers moving apart, frame drops, loop boundary, fades and dissolves, determinism, and the settings keys |
| 30 to 60 on a synthetic translation (unit test) | interpolated 48.8 dB, plain blend 23.2 dB, held frame 18.1 dB against the real frame in between |
| Several layers moving differently (unit test) | 28.3 dB, plain blend 26.5 dB, held frame 23.3 dB, with halos at the object borders |
| `--flow-selftest` | 23 checks, all passed (the 23rd, since 0.109.0, plays the cut clip with the switch on and finds the cut and the identical picture at it): library clips, feature off, 30 to 60 against a real 60 fps clip, exact frames, half speed, hard cut, variable frame rate, backwards playback, memory limit, frame skipping, motion blur, vectors, an alpha clip, cost and state of OpenGL |
| 30 to 60 in the real engine (19 frames in between) | interpolated 31.9 dB, held 24.6 dB against the 60 fps clip; exact frames identical 20 of 20 |
| Half speed in the real engine (21 frames) | interpolated 31.9 dB, held 24.5 dB; 86 different pictures against 23 |
| Hard cut | 4 cuts found, the picture at the cut equals normal playback; with the switch on the cut is found as well and the picture is identical (1 of 1) |
| Variable frame rate with a gap of 0.2 s | 72 pictures made, 24 pairs refused at the gap |
| Frame time at 960 x 540, 40 steps without sleep | 15.2 ms per step off, 16.7 ms on; analysis 1.1 ms on average and 2.1 ms at the 95th percentile |
| The same run with two busy processes on the 2 cores (a stand-in for another program, not VRChat) | all checks passed; analysis 3.5 ms on average and 12.9 ms at the 95th percentile, no tier drop |

## Reproduce

```
cd build
ctest -R "nvj_flow_tests|nvj_flow_quality_tests|nvj_video_measure_selftest"
xvfb-run -a -s "-screen 0 1280x720x24" env LIBGL_ALWAYS_SOFTWARE=1 \
  ./NyrexVJ --fresh --no-update-check --no-welcome --flow-selftest ../tests/data --bench-out flow.json
python3 ../scripts/make_flow_test_clips.py ../tests/data
```

`--flow-selftest [FOLDER]` reads `test_flow_30.mp4`, `test_flow_60.mp4`, `test_flow_cut.mp4` and `test_flow_vfr.mp4` from the folder (default `tests/data`) and works in a scratch data folder under the temp folder. It needs FFmpeg; without it the checks are skipped, or fail when `NYREXVJ_REQUIRE_VIDEO` is set. The clips are made by `scripts/make_flow_test_clips.py` from a moving synthetic picture (320 x 180, H.264).

## Not built and not claimed

- **Real footage.** The test clips are synthetic. How the interpolation looks on faces, water, smoke, fine particles, repeating patterns, strobing lights and fast flicker was not judged, and such material can show halos, wobble or smearing. A fast fade to black is read as a scene cut unless the switch for fades is on (measured: a fade over 4 frames in all pairs, not a fade over 15 frames and not a dissolve between two textured shots over 8 frames); the picture is then held, as without the feature. With the switch on the synthetic fades, flashes and steps of exposure keep the interpolation; on real footage that was not tried.
- **Graphics card and Windows.** Speed and behaviour on a real graphics card, with real drivers and on Windows were not measured; the draw time in the report is the processor time to submit the pass, not graphics time. The analysis runs on the processor only. A graphics card path was not built because no measurement showed the processor path to be too slow (about 1 ms per pair on this machine at a small size); the cost at 1080p and 4K on real hardware is not known.
- **VRChat or another program in parallel.** Not run. The analysis thread runs at background priority and adapts by itself, and a run with busy cores passed, but nobody has watched NyrexVJ next to VRChat.
- **Backwards playback, HAP and other compressed sources, 10 bit and higher pictures** are shown without the flow.
- **Hardware motion engines of the graphics card, AI models, new graphics APIs.** None is used.
- **Output at a fixed higher frame rate.** The flow makes pictures for the times at which the program draws; it does not change the frame rate of the output, the pacer or the recorder.
- **The manual tests** `M-FLOW-1` to `M-FLOW-4` in [TESTING.md](TESTING.md) describe how to try it on real hardware.
