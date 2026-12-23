# Offline render and the render queue

NyrexVJ can render the show into a video file at its own pace: frame by frame, with a clock that the render owns, so that the same show gives the same pictures twice. It reuses the recorder and the encoder of the live recording ([RECORDING.md](RECORDING.md)); there is no second codec path. This page says what is rendered, how to use it, what is reproducible and what is not, how the queue and its limits work, what was measured and what was not tested.

Offline rendering is **off by default**. While it is off no job can be added or started, nothing in the live show changes and the window does no work.

## When to use it

- You want a file of the show in a size or quality that the computer cannot show live (4K, a heavy look at a low speed).
- You want the same file twice, for example after a small change somewhere else in the show.
- You want a clip with transparency for another program.
- You want to leave a queue of renders running and come back.

Do not use it during a performance: while a job runs the render takes over the picture.

## Start

1. Open **Output, Offline render...** and tick **Allow offline rendering**.
2. On the **New job** tab choose a name, the format, the size, the frame rate, the quality, the start and the length in seconds, the sound and the options.
3. **Add to the queue** stores the job together with a copy of the show as it is now. Editing or closing the show later does not change a queued job.
4. **Run the queue one job after the other** starts the first job. A job can also be started on its own from the queue.

While a job runs, a small window shows the progress, the frames per second, the time left, the memory and the counters, with Pause, Continue and Cancel the render. The output windows show the render. The window shows Saving the file... while the encoder finishes.

## The options of a job

| Option | What it does |
| --- | --- |
| Format, size, frame rate, quality | The same choices as the live recording. Only formats that work on this computer are listed. At most 3840 x 2160 pixels, at least 16. The picture size of the show is in the list too, and it is the first choice when the show is not 16:9. |
| Start in seconds, Length in seconds | The job renders the show from the start time for the length. 0.05 seconds to 6 hours, a start up to 24 hours. At most 1,500,000 frames. |
| Audio source | What drives the audio reactive parts. **Demo signal**: the engine's own virtual signal, which moves with the beat. **Silence**: they see nothing. **Audio file**: a WAV file, which also becomes the sound of the video. **Sound of the clips**: the sound of the clips of the show, as in the live program with this choice. The live audio input is never used. |
| Clip sound | Writes the sound of the clips into the video, with the faders, groups, sound effects, master and limiter of the show. With an audio file both are mixed. It starts with the setting of Clip sound in Settings, Audio. |
| VRSL strip | Draws the light channels into the picture as in the live output, at the place chosen in Settings, Stage, so that a video that plays in a VRChat world with VRSL carries its light. Off by default. It grows and shrinks with the picture, which has to be in 16:9, and is not transparent. |
| Play the timeline | Plays the blocks, cues, lanes and effects of the timeline. A copy of the timeline is stored in the job. On by default. |
| Give shaders a timecode | Runs the job time as a timecode for the modulation sources TC second and TC minute. The timeline does not need it, it always follows the job time. |
| Warm-up frames | Frames that run before the start (0 to 600) so that feedback effects and particles are filled. They are not saved. The warm-up cannot start before time zero. |
| Transparent background | Keeps the transparency of layers in the normal blend mode. It needs a format with transparency: ProRes 4444, HAP Alpha, FFV1 or VP9. |
| Render even when files are missing | Missing images, videos and models then render as nothing. Without this the job does not start. |
| Folder | Leave it empty to use `offline` inside the NyrexVJ data folder. A file is named after the job and its number, and an existing file is never overwritten. |

The window shows the estimated file size and warns when the folder may not have enough free space (the estimate plus 512 MiB).

## What is reproducible

A job is built so that the same show, the same options and the same computer, graphics card and driver give the same pictures.

- **The render owns the clock.** Frame `n` is the time `start + n / fps`, worked out from the number and never added up, so a long job does not drift. The engine moves one step of `1 / fps` per frame. Only the Clock and Date nodes, texts with the time of day and the date in shaders read the real time, see below.
- **Every frame waits for its pictures.** Text, images, 3D scenes, generators and video frames must be ready before a frame is taken. The wait is limited (20 seconds per clip, 8 seconds per video frame). A wait and a timeout are counted and shown in the report.
- **The beat clock is the job's.** It is set to manual at the tempo of the show and moved to the start time. It does not follow MIDI clock, Pro DJ Link or the audio during the job.
- **Feedback, shaders, nodes with a memory and particles start cold.** Feedback is emptied, shaders restart, Smooth, Counter, Sample and Hold and the like begin again, particle state is released, and the warm-up frames fill them in a defined way. This also holds for a job that starts in the middle of the show: a Counter counts from the first warm-up frame.
- **Audio has a defined source.** A WAV file (PCM or float, 1 to 16 channels, 8 to 384 kHz) is mixed to mono, cut into the exact samples of each frame (rounded, so the sum over the job is exact) and analysed with the same analyser as the live input. A file that is shorter than the job ends in silence.
- **The timeline plays as in the live show.** The job uses the same runner, the same block player and the same router of the controls as the live program (`TimelineBlocks`, `ControlRouter`), with its own copies, so nothing of the open show is touched. Clip blocks with their clip start and fades, sound blocks, effect blocks, column blocks, cues, lanes, looks, dashboard knobs and the animations of the Animations window are in the file. Between two frames of the video no position is skipped, and a block or cue that begins between two frames starts its clip with the exact time that has passed since then.
- **A start in the middle.** When cues or column blocks lie before the start of the job, the job first plays the show from zero without drawing it, so that their clips run where they would run live. The window counts these frames as Frames before the start.
- **The sound of the clips** goes through the mixer of the live program and is computed in step with the frames, without a sound device. It waits for the sound files; a gap is counted as Sound gaps in the report.
- **The show is locked.** MIDI, OSC and the web interface wait until the job is done; network sync, the DJ show and event rules that listen to live inputs do not run. Nobody can change the picture during a render.
- **The encoder never drops.** The live recorder drops a frame when the encoder is slow. In an offline job the render waits for a free slot, so a slow disk changes the speed and not the pictures.

### What is not reproducible

The audit before a job (and the report after it) names these:

| Source | What happens |
| --- | --- |
| Clips and nodes with a picture from NDI, camera, stream or Spout | Skipped: they render as nothing and are counted |
| Clock and Date nodes, texts with `{time}`, `{seconds}`, `{date}` or `{countdown ...}`, `iDate`, `uDate` and `uWallClock` in shaders | They show the time at which the job starts plus the time of the frame. The audit names nodes and shaders, not text clips |
| MIDI and OSC nodes | They keep the values they have when the job starts |
| Plug-in sources and plug-in modulation | Not driven by the offline clock; not part of the promise |
| Person tracking | Switched off for the job |
| Optical flow interpolation | Switched off for the job (it runs on a worker thread) |
| GPU particles | Same computer, graphics card and driver only |
| Video with a variable frame rate or a damaged index | A frame can land on a neighbour; counted as Video frames not exact |
| Hardware encoders (NVENC, Quick Sync, AMF) | The pictures before the encoder stay the same; the bytes of the file may differ |
| Another graphics card or driver | Colours can round differently |
| Timecode input | The job uses its own start time. Clips with Follow timecode play from their beginning |
| Cues that only work live (recording, streaming, outputs, venue setups, lights, transport and pages) | Left out and named |
| Blocks with clips or effects that do not exist, columns without clips, clip blocks on locked layers, lanes of controls that do not exist | Left out and named |
| The loop of the timeline | Not repeated in the file |
| Animations and LFOs that run freely, and the beat | They start at zero with the show time. Live they have run since the program started, so their phase can differ from what you see live |
| Sound plug-ins | Not used |
| Animations that follow the mouse | The mouse stands in the middle |

The promise is the pictures on the same computer, not the same bytes from every encoder and not the same bytes on every machine.

## Transparency

With **Transparent background** the accumulation buffer is cleared with alpha 0 and the last pass writes straight colour and alpha instead of alpha 1. Layers in the normal blend mode keep their alpha and their opacity: a layer at half opacity gives alpha 128 with the same colour as the full one (measured in the self test). The following still write opaque pixels, and the report says so:

- the blend modes from Subtract on,
- deck transitions,
- the master colour grade,
- master effects, which pass alpha only as far as each effect does, and layer effects, which are not alpha aware.

The graph optimizer is switched off for such a job. Live Spout, NDI and the output windows are not changed: outside a job the new uniform is 0.

## The queue

- At most 64 jobs. One job runs at a time.
- States: Queued, Running, Paused, Done, Failed, Cancelled, Interrupted.
- **Pause** holds the render and keeps the encoder open, **Continue** goes on, **Cancel the render** stops it and deletes the file. A job can be moved up and down, removed (not while it runs), tried again after Failed, Cancelled, Interrupted or Done, and finished jobs can be cleared.
- The queue is saved as `offline_queue.json` (`nyrexvj-render-queue`, version 1, a strict reader, at most 64 MiB) in the data folder after every change and every five seconds while a job runs. A file that cannot be read is kept as `offline_queue.json.damaged`.
- After a crash or a power loss a job that was running or paused comes back as **Interrupted**, and the queue is on hold. **Try again** starts it from the first frame: a partly written video cannot be continued from the middle (see [ADR 0071](adr/0071-offline-render-and-render-queue-on-the-existing-recorder.md), question 2).
- Every job has a report: the state, the size, the frames, the render time, the file, the bytes, the counters (waits, timeouts, live clips skipped, video frames not exact), the findings of the audit and the error text. The queue shows it under the job.

### Limits

| Limit | Value |
| --- | --- |
| Memory | The job stops with an error when the whole program uses more than the limit (default 3,072 MB, 512 to 65,536, checked every 12 frames). Setting `offlineMemoryMb`. |
| Disk | The encoder stops the job when less than 256 MiB are free (the existing recorder check). The window warns earlier. |
| Work per tick | A tick does at most 24 ms of work (4 to 200) before the window gets a turn. Setting `offlineTickMs`. |
| Frames | At most 1,500,000 per job. |
| Time | 0.05 seconds to 6 hours per job. |
| Show in a job | At most 4 MiB. |
| Size | At most 3840 x 2160 pixels, at least 16. |
| Queue | At most 64 jobs. |

Starting a job is refused while a live recording runs. A job that fails (a full disk, a write error, the memory limit, a missing file) is marked Failed with the error text, the partial file is removed, and the next job runs.

## Settings

These are in `settings.json` and are written only when they are not the defaults.

| Key | Default | Meaning |
| --- | --- | --- |
| `offlineEnabled` | `false` | Allows jobs. |
| `offlineTickMs` | 24 | Work per tick in milliseconds (4 to 200). |
| `offlineMemoryMb` | 3072 | Memory limit in megabytes (512 to 65,536). |
| `offlineFolder` | empty | Default folder for the files; empty means `offline` in the data folder. |

## The command line check

`NyrexVJ --offline-selftest` runs the whole thing in the real program with software OpenGL and exits with code 0 or 1. `--bench-out FILE.json` writes the result and the measurements. It keeps its files in a temporary folder and leaves your own queue and settings alone.

Two environment variables help while working on the timeline: `NYREXVJ_OFFLINE_SELFTEST_PART=show` runs only the show with blocks, live against offline, and `NYREXVJ_SHOW_TEST_PICTURES=FOLDER` writes a sheet of the pictures of both as PPM files.

## What was measured and tested

All numbers come from a shared machine with two processor cores and a software OpenGL renderer (`llvmpipe`). They say nothing about a real show computer.

- **`nvj_offline_tests`** (3,690 checks): the frame and sample schedule, the check of a job, the audit, every state change and refusal of the queue, the JSON round trip, a strict reader with a fuzz run, the WAV reader (formats, extensible, odd chunk padding, damaged files), the file size estimate and the report text.
- **Mutation round:** 37 deliberate faults in `offline_render.cpp`, `offline_render_json.cpp` and `offline_audio.cpp`, each built and run alone. 32 were caught at once. Five survived the first round (the rounding of the frame count, removing a paused job, the size limit of the queue file, the job count limit of the queue file, the padding byte of WAV chunks); tests for each were added and each is now caught. The clean code passes after the round.
- **`--offline-selftest`** (see the ADR for the list): the same show twice gives identical frames with shaders, feedback, particles and a 3D scene alone and together; a slow encoder and a pause change no frame; a cancelled job deletes its file; a write error fails the job and the next one runs; the warm-up, the start offset, the timeline and an audio file change the picture as they should; a show with clip, video, sound, effect and column blocks, a cue and lanes gives the same frames twice, shows the right picture of every clip at every time, starts in the middle with the frames of the whole show and has the sound at the right place, and the live program shows the same pictures at the same positions, while it plays, after jumps, after scrubbing and in a loop; a half transparent layer has alpha 128; a missing clip stops a strict job and renders as nothing in an allowed one; live clips are skipped and counted; and a job stops at the memory limit (the test holds extra memory so that the limit really trips, and the same job finishes afterwards).
- **Speed and memory:** 1080p, 6 frames, 9.3 frames per second with a peak of 453 MB; 4K, 3 frames, 2.1 frames per second with a peak of 790 MB. Four more jobs in a row grew the memory by 7.8 MB (0.0 MB in an earlier run).
- **A fault the self test found in the engine:** after a job that changed the output size and put it back, the 3D scene drew into a texture that no longer existed. `SceneRenderer::prepare` now attaches its colour texture every time. The same could happen live after a change of the output resolution.

### Not tested

A real graphics card, a hardware encoder, Windows at run time, 4K on real hardware with a long show, a run next to VRChat, NDI, camera, stream and Spout clips with a real source, plug-in sources, the files in other players and editors, a job of several hours, a full disk during an offline job (the encoder check is the tested live one), a power loss during a job, and a video with the VRSL strip in a VRChat world or after the compression of a video service. The manual tests `M-OFF-1` and `M-OFF-2` are in [TESTING.md](TESTING.md).

## For the maintainer

The open questions are at the end of [ADR 0071](adr/0071-offline-render-and-render-queue-on-the-existing-recorder.md): hiding the window by a setting, resuming a crashed job from the middle, allowing a hand move during a job, transparency through every blend mode, the default limits, recording a live source as a still, a software reference mode, marking hardware encoder files, rendering an output with its mapping, and the thresholds for a run on real hardware.
