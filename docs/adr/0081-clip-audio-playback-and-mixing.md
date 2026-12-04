# ADR 0081: Clip sound with a mixer, a clock that follows the clip and a safe limiter

- **Status:** Accepted for optional sound from video clips and audio files, played through one sound output, mixed per layer, group and master with level, mute, solo, a three band EQ, a low pass or high pass filter and a limiter, and kept on the position of the clip by a follower. Off by default. **Not built:** sound played backwards, sound in an offline render or a recording, undo and collaboration for the mixer, more than four sound layers, a sound output per layer or per group, sound for generated, camera and Spout sources, and a hardware run on Windows or on a real sound device.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [CLIP_AUDIO.md](../CLIP_AUDIO.md), [MEDIA.md](../MEDIA.md), [TESTING.md](../TESTING.md), [ADR 0080](0080-dashboard-knobs-with-curves.md) (state at the start of this work)
- **Issue:** [#194](https://github.com/MarlonXDev/NyrexVJ/issues/194)

## Context
- State at main `adb8a63` (0.86.0), as an inventory:
  - **VORHANDEN:** video clips that decode with FFmpeg and play on the clock of their layer (`src/render/media_player.cpp`, `Engine::mediaPlayer`), a playhead with speed, loop and in/out points, the audio capture and analysis (`src/audio/audio_hub.cpp` and the device files: devices, loopback, the four inputs, the bands, the beat), the recorder (`src/render/recorder.cpp`) with its own audio, FFmpeg loaded at run time through one function table (`src/media/ffmpeg_api.hpp`), the control router with ids and OSC and MIDI, the layer groups of ADR 0078, and the Windows and Linux build with the optional FFmpeg libraries.
  - **TEILWEISE:** the recorder can write sound, but only the mix of the analysis inputs, never the sound of a clip. The layer groups and the master exist for the picture (`Layer::group`, `LayerGroup`, `Master`) and give the sound a place to hang its strips.
  - **NICHT GEFUNDEN:** the decoding of the sound of a video (`src/media/video_decoder.cpp` decodes the picture, and [MEDIA.md](../MEDIA.md) said that sound in videos is ignored), a sound output, an audio clip kind that plays without a picture, a sample based clock for a clip, a resampler, a level and a mute and a solo per layer and group, an EQ, a filter, a limiter, a way to see clipping and drift, and a guard against sound that feeds the analysis input again.
  - **NICHT VERIFIZIERT:** a real sound device on Windows or on Linux, the latency of a real device, Bluetooth, long runs, and the cost next to a real graphics card.
- The prompt asks to keep output and analysis apart, to use the capture of prompt 31 for capturing, to allow no feedback and no blocking call in the audio callback, and to measure drift, seek, loop, reverse limits, dropouts, sample rates, clipping and latency. It asks for no second engine and for everything optional.

### Function matrix (before and after)

| Function | Before (0.86.0) | After (0.87.0) | Code |
| --- | --- | --- | --- |
| Sound of a video clip | none | optional, on the layer that plays it | `ClipAudioSystem`, `AudioFileSource` |
| Audio file as a clip | none | AudioFile kind (WAV, FLAC, MP3, Ogg, Opus, AAC and more through FFmpeg), up to 128 files | `ClipKind::AudioFile`, `audioClipName` |
| Sound output | none | one output at 48 kHz stereo, PulseAudio or PipeWire on Linux, WASAPI shared on Windows, a simulated output for tests | `clip_audio_output*.cpp` |
| Clock | n/a | the playhead of the clip, followed by a rate offset, a jump only beyond a threshold | `AudioFollower` |
| Sample rates | n/a | any rate through a windowed sinc resampler (alias about -100.8 dB at 96 and 192 kHz) | `StreamResampler` |
| Levels | n/a | gain -60 to +12 dB with ramps, mute, solo for layers and groups | `AudioMixer`, `StripState` |
| Routing | n/a | layer, group (two), master | `AudioMixer::mix` |
| EQ and filter | n/a | low shelf 120 Hz, bell 1 kHz, high shelf 8 kHz (±12 dB), low pass or high pass 20 to 20000 Hz | `clip_audio_dsp.cpp` |
| Limiter | n/a | lookahead 96 samples (2 ms), release 80 ms, ceiling -24 to 0 dB, default -1 dB | `Limiter` |
| Controls | n/a | `sound/layer/N/level`, `mute`, `solo`, the same for `sound/group/N` and `sound/master/level`, `mute` | `ControlItem::Sound*` |
| Feedback | n/a | a warning when an input listens to the chosen output (no switch off) | `outputFeedsInput` |
| Statistics | n/a | offset, jumps, gaps, load, limited and clipped samples, cost on the render thread (average, p95, p99, highest) | `ClipAudioCost` |
| Saving | n/a | `audio` in the composition, written only when not default | `compositionToJson` |
| Window | none | Clip sound (Timeline menu) | `App::drawClipAudioWindow` |

## Decision
1. **Output and analysis are separate.** The sound goes to its own output at 48 kHz. The capture and the analysis of prompt 31 stay as they are and are not touched. If an input listens to the output that plays the clip sound (a loopback of the same device), the window shows a warning, because the analysis would then react to the clip. It does not switch anything off, because a user may want exactly that.
2. **No second engine.** Video clips are read with the FFmpeg reader that exists. The audio stream gets a second reader (`FFmpegReader`) for sound, and the player of the picture is not changed. The playhead of the clip is the clock.
3. **Optional and off by default.** Without the switch no thread starts, no device opens and no file opens. Switching it off stops the output, stops the feeder and closes the files.
4. **A feeder thread reads, a lock free mixer plays.** Decoding and resampling happen in one feeder thread that fills a ring of 64 chunks of 1024 frames per layer (about 0.5 MB each, four layers about 2.1 MB). The audio callback only reads those rings and a triple buffer of settings. It takes no lock, opens no file and allocates nothing. Locks in the feeder are short and are never held during file input and output.
5. **The clip clock is followed, not copied.** The target position is the playhead plus the output latency times the speed. A small error is fixed by a rate offset of at most 2 percent, a dead zone of 12 ms keeps it quiet, a hard error beyond 0.12 s (two strikes in a row) or a jump beyond 0.30 s seeks. A start timeout of 1.5 s and a restart cooldown of 0.25 s stop a file that does not open from being retried every frame.
6. **Seek, loop and reverse.** A seek puts the resampler in the state it would have had, so no click appears and the position is exact (error 0.0002 s at every rate in the real files). A loop is a jump back by the follower and is fed without a gap. Sound backwards is not built: a layer that plays backwards is silent, and the window says so.
7. **Strips.** Four layers, two groups, one master. A layer belongs to a group through the two layer groups that the project already has (`Layer::group`). Solo works per level: a soloed layer silences the other layers, and a soloed group silences every layer that is not in it. Every change of gain, mute and solo is a linear ramp across the block in which it happens, so no step appears.
8. **The limiter is the last thing and cannot be left out by mistake.** It is on by default with a ceiling of -1 dB. The output never goes beyond the ceiling, and a sample that would is counted. With the limiter off, clipping is counted and shown, not hidden.
9. **Bounded resources.** At most 128 audio clips, four voices, two groups, rings of fixed size, fixed size cost counters, and a file is kept whole in memory only as a WAV without FFmpeg and only up to 400 MB.
10. **Measured work.** The window shows the cost on the render thread (average, p95, p99, highest), the load of the mixer, gaps, limited and clipped samples and the offset and jumps of each layer. The interface test checks the numbers.
11. **Simulated output.** The device `simulated` renders on a manual clock that runs with the engine time, so the interface test and the unit tests do not depend on a sound card or on how fast the machine is. The cost of the simulated mixing is not counted as render work.
12. **Windows.** The output uses WASAPI in shared mode at 48 kHz stereo with conversion by the system. A thread of its own checks the buffer every 4 ms and fills it from the mixer, so the render thread of the picture is never involved. It is compiled only by the continuous build and has not run on a machine with a sound card.
13. **Files.** `audio` is written in the composition only when something differs from the defaults and everything read is clamped (gain, EQ, filter, ceiling), so a preset without it loads with a default mixer and old programs ignore the key. The settings keep the switch, the device and the delay to make up.
14. **Controls.** Level, mute and solo of the layers and groups and level and mute of the master are control ids, so MIDI, OSC, the timeline and the Dashboard knobs of ADR 0080 can move them. The master has no solo.

## Alternatives considered
- **Play the sound inside the media player.** It would tie the sound to the picture decoder, and a stall of the picture would stall the sound. A feeder with its own rings keeps them apart, and the follower keeps them together.
- **Resample with the output device.** The rates of devices differ and a shared device mixes in its own way. One fixed rate and our own resampler give the same result everywhere.
- **Jump to the clip position every frame.** It would click and would be wrong with every frame time that is not exact. A small rate offset is inaudible for up to 2 percent and is how the clock follows.
- **A limiter that can be switched off without a trace.** A loud mix of four layers reaches far beyond 0 dB. The limiter stays on by default and the number of clipped samples is shown when it is off.
- **Block feedback automatically.** A user may want to analyze the clip sound. A warning with the reason is enough and does not take a choice away.
- **Reverse sound.** It needs a reader that decodes in blocks backwards and a resampler for that. It is left out and said so in the window.
- **Put clip sound in the offline render and the recording.** It would need an audio clock for the render and a mix into the recorder. Both belong to the offline and recorder parts and are listed as open.

## Measured
All values come from a shared machine with two processor cores, software OpenGL (Mesa llvmpipe) and no sound card (simulated device).
- `nvj_clip_audio_tests`: 641 checks, 0 failed. They cover the filters and the EQ against their formulas, gain ramps, the limiter under its ceiling, the resampler, the voice ring with flush and underruns, the mixer with solo, groups and master, 10 real files (WAV, FLAC, MP3, Ogg, Opus and AAC at 8, 22.05, 44.1, 48, 96 and 192 kHz, mono, stereo and 5.1), the feeder with loops and the end of a file, the follower, the check for an output that an input listens to, and the mixer in a preset (round trip, defaults not written, damaged values clamped).
- **Drift against the clip** (simulation of the follower with the clock of the clip against the clock of the output): 0 % skew, highest 16.7 ms (one frame); +0.05 % skew, 28.8 ms with 585 corrections; -0.1 % skew, 13.6 ms; +1 % skew, 32.1 ms; +5 % skew (beyond the range of the correction) 137.5 ms with 16 restarts; frame times uneven between 8 and 40 ms, 39.4 ms; speed 2, 45.5 ms; speed 0.5, 17.3 ms.
- **Seek and loop:** after 30 s of scrubbing 6.7 ms; a loop of 2 s over 60 s (30 wraps) 28.4 ms with 1 restart and 30 loops fed. In the real files the position after a seek is exact to 0.0002 s at all rates from 8 to 192 kHz. A tone of 440 Hz through the feeder measures 440.01 Hz, and the file ends at frame 23999 of 24000.
- **Sample rates:** a tone above the new Nyquist at 96 kHz (30 kHz) and at 192 kHz (40 kHz) falls to -100.8 dB; 20 kHz at 44.1 kHz changes by -0.02 dB.
- **Clipping:** in the interface test four loud layers reach a limited peak of 0.891251 (the ceiling of -1 dB) with 18.98 dB of reduction and 0 clipped samples. With the limiter off the same mix counts 86,556 clipped samples.
- **Latency:** the simulated output reports 40 ms. A real device was not measured.
- **Interface test** (`--interface-uitest`, 217 checks, 0 failed, final build 0.87.0): an audio clip made from a wav file plays through the simulated output with a level of 0.4998, no gaps and an offset of -10.3 ms with 1 restart, the output reports 40 ms and the mixer a load of 1.9 %, the Clip sound window sits inside the main window, the sound controls exist and move the strips (mute gives silence, the level at its minimum is silent), a loud mix is held at 0.891251 (-1 dB) with 18.98 dB of reduction and 0 clipped samples, the same mix without the limiter counts 86,556 clipped samples, double speed follows with an offset of -30.4 ms at a rate of 2.04, a hidden layer is silent and resumes, and four layers play at once (4 of 4 audible).
- **Cost on the render thread** with four layers (80 frames): 8.90 µs on average, p95 11.62 µs, p99 12.51 µs, highest 12.51 µs. The mixer takes 1.43 % of the time of its blocks on average and 3.26 % at most, with 0 gaps. An earlier run of the same test on the previous build gave 8.59 µs on average and 48.62 µs for p99 and the highest, so the tail moves by tens of microseconds on a shared machine and stays far below a millisecond.
- **Frame time with and without four layers of sound** (interface test, software OpenGL, so the frames are slow): with sound p50 169.74 ms, p95 202.03 ms, p99 242.01 ms; without p50 168.08 ms, p95 234.60 ms, p99 237.95 ms. The p50 is 1 percent higher with sound, the p99 2 percent higher, and the p95 is lower, which shows the noise of a shared machine. In the earlier run the p95 and p99 were 5 and 16 percent higher with sound (156.99, 195.95 and 236.39 ms against 153.95, 186.75 and 204.07 ms). The test fails only beyond 1.5 times the value without sound plus a margin, so it catches a large cost and says nothing about a few percent. A run on a real graphics card is open (`M-CA-1`).
- ctest: all 90 tests pass, also with a stack of 1 MB (`ulimit -s 1024`, the Windows default), among them the frozen compatibility files (`nvj_compat_tests`, 194 checks, with a new frozen settings file for 0.87.0 and a load check for the 0.81.0 file) and `nvj_control_tests` (735 checks, with the sound controls).

## Not tested
- A real sound device on Windows (WASAPI) and on Linux (PulseAudio and PipeWire), the latency of a real device, Bluetooth, unplugging a device while it plays, the default device changing, and long runs of an hour or more. The Windows output is compiled only by the continuous build.
- Drift and offset against a real picture (a flash and a click recorded together), and the cost next to a real graphics card with a real decoder.
- A mouse and touch in the new window. The interface test fills the window and checks it, but does not click or drag.
- Sound formats that the FFmpeg libraries of the build did not include, and a video with a damaged audio stream.
- The manual tests `M-CA-1` and `M-CA-2` in [TESTING.md](../TESTING.md) are open.

## Consequences
- No change for existing presets, decks, shows and controllers: with the switch off nothing starts, and a default mixer is not written to a file.
- A hidden or bypassed layer is silent. An audio clip is the way to have sound without a picture.
- The clip sound is not in the offline render and not in a recording. A recording keeps the capture it had.
- The mixer is not in the undo history and not shared in a collaboration session.
- The sound of a layer that plays backwards is silent. A speed change changes the pitch (the sound is resampled, not stretched).
- Surround files are mixed down with fixed weights. They are not routed channel by channel.
- Without the FFmpeg libraries only WAV files play, and only as mono with the whole file in memory up to 400 MB.
- `Composition` carries one mixer (four layers, two groups, master).

## Open questions
1. **Sound in the offline render and the recording.** Should the clip sound be mixed into the file? It needs an audio clock for the offline render that matches the frames, and a second source in the recorder.
2. **Reverse.** Is sound backwards wanted? A reverse mode with a block reader would need its own resampler and has a cost on every loop.
3. **Pitch and speed.** The sound follows the speed as a change of pitch (like a record). Would time stretching with a fixed pitch be better for a VJ, and which setting should be the default?
4. **Hidden layers.** A hidden layer is silent. Should a layer with its picture off keep its sound, so that a video can be heard without being seen?
5. **One output or several.** One output for the whole mixer is built. A show may need a second output for the monitor or one output per group.
6. **Undo and collaboration.** Should the mixer be in the undo history, and shared in a session like the LFOs?
7. **Feedback.** Is a warning enough, or should the analysis input switch itself off when it listens to the output?
8. **Default of the limiter ceiling.** -1 dB is the default. Some outputs need -3 dB or less for converters or for a stream.
9. **Real hardware.** Latency and drift on a real device, Bluetooth, unplugging a device, and the value of Output delay to make up for the usual setups.

## Addendum: effects and the delay of the limiter (working tree of 0.107.0)
Open question 3 of [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md) (audio effects) is answered in a small way by [ADR 0120](0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md): group 1, group 2 and the master have a chain of compressor, delay and reverb behind their strip (the master chain in front of the limiter), off by default, saved as `audio.fx` with a version of its own. The layers have none. Two lines of this ADR change:
- **The limiter's delay is now counted.** The follower of 0.87.0 did not add the 96 samples (2 ms) that the limiter holds the sound back; the sound was heard 2 ms late. The mixer now reports its latency and the driver adds it to the delay that the follower compensates (measured through the real driver: the start is -0.0002 ms from the picture with the limiter on, -1.9999 ms without the compensation).
- **The consequence "The clip sound is not in the offline render and not in a recording" also holds for the effects.** Stage 2 (the clip sound and its effects in the render and a stereo recorder) is not built; a host for VST3 or CLAP plug-ins and FFGL are not built either and are open decisions in ADR 0120. The open question 1 above stays open.
The known issues of this change are in [KI-58](../KNOWN_ISSUES.md#ki-58-the-audio-effects-were-never-heard-on-a-sound-device-a-change-by-automation-is-heard-about-one-output-delay-after-the-picture-and-an-older-program-drops-them).
