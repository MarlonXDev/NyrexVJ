# ADR 0120: A small effect chain in the clip sound, sample-time changes without a producer, and the open decisions on plug-in hosting

- **Status:** Accepted for stage 1: an internal chain of three effects (compressor, delay, reverb) on group 1, group 2 and the master of the clip sound, with Dry/Wet per effect and one Bypass per chain, off by default, saved under `audio.fx` with a version of its own; a queue for changes at a frame of the audio clock; and the delay of the limiter counted by the follower. **Not built, and proposed only:** stage 2 (the clip sound and its effects in the offline render and a stereo recorder), a host for VST3 or CLAP plug-ins, a worker process for audio plug-ins, FFGL, and any change of the reserved category `effect.audio`. **Not claimed:** that the effects sound good (nobody listened), that anything ran on a real sound device or on Windows, that the licenses below were read by a lawyer.
- **Date:** 2026-12-04
- **Owners:** Maintainers (pending assignment)
- **Related:** [CLIP_AUDIO.md](../CLIP_AUDIO.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-58), [ADR 0081](0081-clip-audio-playback-and-mixing.md) (the mixer, with an addendum for this change), [ADR 0085](0085-optional-plugin-worker-process.md) (worker process for plugins), [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md) (open question 3, audio effects), [ADR 0105](0105-plugin-api-1-3-video-effects.md) (`effect.video`, the audio categories stay reserved), [PLUGINS.md](../PLUGINS.md), [THIRD_PARTY_LICENSES.md](../../THIRD_PARTY_LICENSES.md), [ADR 0044](0044-interface-workspaces-shortcuts-accessibility.md) (a settings key is written only when it differs from the default)
- **Issue:** none opened (completion prompt 18, "Audio FX und FFGL VST"; the work goes directly into main)

## Context
State at main with the working tree of 0.107.0, read in `src/audio/clip_audio_*.{hpp,cpp}`, `src/app/clip_audio_system.cpp`, `src/app/ui_clip_audio.cpp`, `src/core/preset.cpp`, `src/control/control_targets.cpp`, `docs/CLIP_AUDIO.md`, `docs/PLUGINS.md` and the ADRs above:

- **VORHANDEN:** the clip sound mixer ([ADR 0081](0081-clip-audio-playback-and-mixing.md)): four layer strips, two group strips, a master strip with level, mute, solo, a three band EQ and a filter, then a limiter that looks 96 samples ahead; a follower that keeps the sound on the picture and adds the delay of the output to its target; a fixed mixer rate of 48 kHz; the controls `sound/layer/N/...`, `sound/group/N/...` and `sound/master/...`; `audio` in the composition, written only when it differs from the default; the plugin API 1.3 with the category `effect.video` that runs and the categories `effect.audio`, `source.audio`, `control.output` and `service.background` that are reserved and refused ([ADR 0105](0105-plugin-api-1-3-video-effects.md)); a worker process for plugins whose protocol carries pictures and no sound ([ADR 0085](0085-optional-plugin-worker-process.md)).
- **TEILWEISE:** the delay of the limiter. The mixer reported its 96 samples (2 ms) nowhere, so the follower sent the sound 2 ms too late; the effect of this was never measured before.
- **NICHT GEFUNDEN:** any effect on the sound of a clip (the question was open since [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md), open question 3: "Audio effects. Resolume has audio effects with a dry and wet amount. NyrexVJ has a mixer with gain, mute and solo and no effect chain for audio. Is an audio chain in scope for a visual program?"), a queue for a change that must happen at a given sample, a host for audio plug-ins of any format, FFGL anywhere in the code (the word appears only in the ResoPort import, which reads names from Resolume files).
- **NICHT VERIFIZIERT:** a real sound device, Windows, the sound of any of this, the legal situation of the plug-in SDKs.
- **A wrong reference in the prompt.** The prompt of this work names KI-36 as the open issue for audio effects. KI-36 is "The blend of an effect was only checked with a software renderer, the opacity of a transform effect does nothing, and two comp...", which is [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md); it has nothing to do with sound. The question about an audio chain is open question 3 of that ADR and had no entry in the list of known issues. This work adds KI-58 for what stays open and links it from here; KI-36 is not touched.
- Where the audit needed a decision of the maintainers, this ADR took the most cautious variant (small, internal, off by default, nothing new on disk for people who do not use it) and listed it under "Open decisions".

## Decision
1. **Stage 1 is built, stage 2 is not.** A chain of compressor, delay and reverb in own code (`src/audio/clip_audio_fx.{hpp,cpp}`), in that order, with no dependency and no vendored source. The structure of the reverb (eight parallel feedback comb filters with damping and four all-pass filters per side) is the published Schroeder and Moorer structure; no code was copied.
2. **Three buses, hooked after the strip.** The chain exists for group 1, group 2 and the master only. A group chain runs behind the strip of the group, the master chain behind the master strip and in front of the limiter. A group whose chain still rings counts as in use, so its tail is mixed after its layers stop. The layers have no effects.
3. **Settings are plain data with one table.** `AudioFxSettings` (two groups and a master) is part of `ClipAudioMix` and is limited by one table of parameters (`audioFxParamInfo`: key, range, fallback, toggle) wherever a value comes from: the window, a file or an event. A `NaN` or an out of range value becomes the fallback or the nearest allowed value.
4. **Dry/Wet per effect.** 0 plays the sound as it is and the output is bit for bit the input; 1 plays only the effect. Delay and reverb mix with equal power (cosine and sine), the compressor mixes linearly (parallel compression). Defaults: compressor -18 dB, 4:1, 10 ms, 120 ms, 6 dB knee, mix 1; delay 375 ms, 0.35 feedback, 8 kHz tone, mix 0.3; reverb size 0.5 (a decay of 1.1 s), damping 0.5, mix 0.25. These are proposals, not tuned by ear.
5. **Bypass is one switch for the chain and crossfades.** Over 15 ms the output moves from the effects to the unchanged input with an equal-power crossfade at the end of the chain. The effects keep running while bypassed, so the delay line and the reverb tail are still there when the switch goes back, and the result after the fade is bit for bit what a chain that was never bypassed gives (tested). Switching **one effect** off fades it out over 15 ms and clears its memory afterwards; when it is switched on, the sound it takes in is faded in over 15 ms so that the first repeat of a delay does not start with a jump.
6. **Nothing allocates or waits in the sound thread.** All memory (two seconds of delay line, the reverb lines and a scratch block) is allocated when the mixer is prepared for a rate, in total 2,752,632 bytes for the three chains at 48 kHz. There is no lock and no allocation in `render`. Values change smoothly for every sample (10 ms; the delay time 60 ms; the reverb size 100 ms). Very small values are flushed to zero. A chain that produces `NaN` or infinity is cleared and the block is silenced; the counter `fxNonFiniteBlocks` goes up.
7. **The chain has no latency.** `kAudioFxLatencyFrames` is 0. The mixer reports its latency (`latencyFramesFor(mix)`: 96 samples with the limiter on, plus the chain latency) and the driver adds it to the delay that the follower already compensates. This also fixes the 2 ms that were uncompensated before (a Fix in the changelog).
8. **Changes at a sample, with an honest word.** A ring of 1024 events (`frame`, `bus`, `param`, `value`) goes from any thread (one writer at a time) to the mixer. The mixer sorts up to 256 pending events, splits the block at the frame of each one and applies it there; the 10 ms smoothing starts at that sample. The frame is a frame of the audio clock (`audioClockFrames`, the frames the mixer has rendered). An event whose frame has passed is applied at the start of the block and counted as late; an invalid event is refused and counted as dropped. **Exact relative to the audio clock.** What decides at which frame a change should happen is not exact: the render thread that would write it has jitter. **No part of the program writes into the queue yet** (see KI-58), and no control id (MIDI, OSC, Dashboard, timeline) moves an effect; the names for such ids are an open decision.
9. **Saved under `audio.fx` with a version of its own.** `{"version": 1, "master": {...}, "groups": [{...}, {...}]}`, only values that differ from the defaults, and the key is missing when everything is default, so a file of a program that does not use effects is unchanged byte for byte. A higher version, no version, a version that is not a whole number or an entry that is not an object loads with the effects off, the rest of the mixer kept and a message in the warnings; single damaged values become the defaults with one message. An older program ignores the key and drops it when it saves.
10. **Same sound for the same input, with a limit on the promise.** The effects work sample by sample, so the result does not depend on how the sound is cut into blocks (tested with the blocks 1, 7, 64, 480, 2048, 5000 and 96000, with parameter changes and a Bypass in the middle, and through the mixer with a call of 9000 frames and blocks of 480 and 777). The same binary on the same machine gives the same bits. A promise across compilers, platforms, math libraries or processors with other fused multiply-add behavior is not made.
11. **Not built:** the offline render and the recorder with the clip sound and its effects (stage 2), a host for VST3 or CLAP, a worker process for audio plug-ins, FFGL, controls for the effects, a change of `effect.audio` (it stays reserved and refused, no facade, no manifest field).

## Alternatives considered
- **A VST3 host in the process.** The widest choice of effects, but it needs module loading on two systems, the interface of the format, scanning, state saving, a window for each plug-in and a plan for a plug-in that crashes in the sound thread. Not built; see the options below and the open decisions.
- **A CLAP host in the process.** Simpler (C headers, extensions as C interfaces) and MIT, but few plug-ins in use today. Not built.
- **An audio plug-in in the worker process ([ADR 0085](0085-optional-plugin-worker-process.md)).** It would contain a crash but needs a shared sound buffer between two processes with a clock of its own and a fixed extra block of delay; the current protocol carries pictures. Not designed.
- **FFGL.** A standard for video effects and sources on the graphics card, not for sound. If it is wanted at all, it belongs to `effect.video` and not to this ADR's chain.
- **VST 2.** Not considered. Its SDK is not offered under an open license (not re-read for this ADR).
- **A third-party DSP library for the effects.** Rejected: a dependency and a license entry for three small effects that are cheap to write and to test.
- **Effects on every layer.** Rejected for stage 1: four more chains at 2.75 MB each and a UI four times as long, for a use that a group already covers.
- **Bypass per effect with a reset.** Rejected for the chain switch: it clicks less when the state is kept and it gives a result that can be tested bit for bit. Per effect, the reset is kept (decision 5), which is why that switch frees the memory and the processor.
- **Parameter changes once per block.** Rejected for the queue: a block of 2048 at 48 kHz is 42 ms, which is no timing for a change that is meant for a sample.
- **A compressor with look-ahead.** Rejected for stage 1: it adds latency that the follower would have to count. The hook is there (`kAudioFxLatencyFrames`, `latencyFramesFor`).
- **Control ids for the effects now.** Not done: the ids `sound/...` are also touched by other work in the same period, and the naming is a decision of its own.

## Options for plug-in hosting and FFGL, and the license situation
This part is a record of what was read on 2026-12-04, **not legal advice**. The pages were read through a summarizing tool, not word by word, and no license file was read in full. A maintainer or a lawyer has to read the licenses before anything is vendored, linked or shipped.

| Option | What it is | License as read | What it would take |
| --- | --- | --- | --- |
| VST3 host | The format of most commercial plug-ins | The page of the VST 3 developer portal says "Since version 3.8, VST 3 is licensed under MIT license" and that licensing under GPLv3 and the Steinberg proprietary license "is no longer available". So the SDK is MIT **since 3.8.0**; versions before 3.8 are not covered by that sentence. The trademark and logo rules for the name "VST" were not read. | A vendored SDK (or a fetch at build), an entry in [THIRD_PARTY_LICENSES.md](../../THIRD_PARTY_LICENSES.md), module loading on Linux and Windows, scanning, state, plug-in windows, and a plan for crashes (worker process or not). |
| CLAP host | An open format with a C interface | The repository `free-audio/clap` states the MIT license and describes CLAP as C interfaces and a stable ABI. | The same list, with a smaller interface and fewer plug-ins in use. |
| Worker process for audio | The existing isolation of [ADR 0085](0085-optional-plugin-worker-process.md) | No new license | A shared sound buffer and clock between the processes, a block of added delay, and a new protocol version. Not designed. |
| FFGL | FreeFrame GL, a format for video effects and sources that run on the graphics card | The repository `resolume/ffgl` states BSD-3-Clause; the license text read in a copy of its SDK is a BSD 3-clause text with the copyright of FreeFrame (2002 to 2008). Whether every file of the SDK has the same terms was not checked. | A host for OpenGL plug-ins with its own context rules. It would be a video effect (`effect.video`) and never an audio effect. Not built. |
| VST 2 | The older format | Not considered | Not offered under an open license (not re-read). |

No SDK was added to the repository, nothing was downloaded by CMake, and [THIRD_PARTY_LICENSES.md](../../THIRD_PARTY_LICENSES.md) is unchanged.

## Measured
Linux x86-64 cloud container, 2 cores, Xvfb, Mesa llvmpipe, no audio device (simulated output), release build, working tree of 0.107.0. All numbers are from a test or a program run listed in the function matrix; none is from a sound device.

| What | Result |
| --- | --- |
| Delay, impulse, 44.1, 48 and 96 kHz | the repeat is at exactly rate/10 frames with the value of the input, every other sample is exactly 0; a delay of 100.5 frames gives 0.5 on both neighbors |
| Compressor, static curve against the formula | worst deviation 0.00006 dB |
| Compressor, time constants | attack 9.98 ms (set 10 ms), release 99.96 ms (set 100 ms), reduction 20.98 dB (expected 20.98 dB); a 220 Hz sine at -6 dBFS is turned down by 10.06 dB where the static curve gives 10.48 dB, because the detector follows the peak |
| Reverb, decay | the energy falls 29.8 to 30.1 dB from half to full decay time and from full to one and a half (30 dB expected) for the sizes 0.3, 0.5 and 0.8 with decays of 0.55, 1.10 and 3.04 s; a wet-only reverb of noise has the level of the input within 0.01 dB |
| Reverb, damping | in the tail after the first second the brightness is 1.989 undamped and 0.000 at full damping, with 0.411 of the energy |
| Dry/Wet 0 | bit for bit the input for four combinations of effects and block sizes 1, 64, 480 and 4096 |
| Bypass, largest step of a 1 kHz sine at 0.5 | 0.0637 to 0.0698 through the crossfade, 0.0653 in the steady sound; a hard cut would give 0.28 to 0.81; out of bypass the result is bit for bit the never-bypassed chain |
| One effect off and on again | steps 0.0657 and 0.0652 against 0.0541 in the steady sound |
| Tail | the last non-zero sample of a delay and reverb after an impulse is after 38.3 s and there is no subnormal value in 90 s |
| Cost | five seconds of stereo noise through one chain with all three effects: 51.6 ms (32.6 ms in a decaying tail), best of 5; three such chains: 2.89 percent of real time at 48 kHz and 5.11 percent at 96 kHz (shared machine, best of 3) |
| Memory | 2,752,632 bytes for three chains at 48 kHz |
| Blocks | the same hash `d2416e1c0b3840df` of the chain output for seven block sizes; the mixer renders 9000 frames in one call, in blocks of 480 and of 777 with the same bits |
| A change at sample 1000 | the first changed output sample is 1000 for blocks of 1, 64, 480, 777 and 4000; two events at 1000 and 3000 are both applied; an event whose frame has passed is applied at the next block start and counted late |
| Limiter delay through the real driver, error of the start | -0.0002 ms with the limiter on (the first sound is at frame 96), 0.0001 ms with it off, -0.0002 ms with three idle chains, and **-1.9999 ms** without the compensation (the old behavior) |
| A comb null through the driver | a 440 Hz tone with a delay of half a period at half Dry/Wet has a peak of 0.500 without and 0.000 with the effect |
| Tests | `nvj_clip_audio_fx_tests` 2593 checks, 0 failed (also with a stack of 1 MB); `nvj_clip_audio_tests` 641 checks, 0 failed; `nvj_audio_tests`, `nvj_control_tests`, `nvj_compat_tests` and `nvj_linux_audio_tests` passed |

## Not tested
- Anything on a real sound device, on Windows, with Bluetooth or with a real speaker: the listening test (`M-CA-3`) is open.
- How the effects **sound**. The numbers show the curves, the timing and the absence of jumps, not whether a reverb is pleasant or a compressor pumps; the defaults were not tuned by ear.
- A mouse and touch in the new section of the window. The interface test of the window was not run for this change (it is run by the maintainer's pass).
- Sample rates other than 48 kHz outside unit tests. The product mixer runs at 48 kHz.
- A producer of sample-time changes (there is none), and the cost of a full queue in a long show.
- An older program loading a file with `audio.fx` (only read from the source: it ignores the key).
- Everything about plug-in hosting and FFGL: nothing of it was built or run.

## Consequences
- No change for a program that does not use effects: with every effect off a chain does no work, the key `audio.fx` is not written, and old files load unchanged (a frozen file of version 1 and a file of "version 99" are in `tests/data/compat`).
- The sound is heard 2 ms earlier than before with the limiter on, which is the correct place; a person who had set Output delay to make up by ear may have to lower it by about 2 ms.
- The effects are not in the offline render or in a recording, like the clip sound itself.
- `ClipAudioMix` gets one more field of 240 bytes (three chains of settings, 444 bytes in all), and the mixer has about 2.75 MB more memory in use at 48 kHz after the first prepare, whether or not an effect is on.
- A new KI (KI-58) names what stays open.
- The reserved categories of the plugin API are unchanged.

## Open decisions
1. **Is an audio chain in scope for a visual program?** Chosen here: a small one, internal, three effects, three buses, off by default; it answers question 3 of [ADR 0092](0092-effect-opacity-and-blend-in-the-shader.md) with the least code. Alternatives: remove it again, or grow it (a send per layer, more effects).
2. **Should NyrexVJ host VST3 or CLAP plug-ins at all?** Not built. If yes: which format first (CLAP is simpler and MIT, VST3 reaches more plug-ins and is MIT since 3.8.0), and who reads the license and the trademark rules.
3. **In the process or in the worker process of [ADR 0085](0085-optional-plugin-worker-process.md)?** A plug-in in the process can bring down the sound thread; the worker process needs a shared sound buffer, a clock and a block of added delay. Neither is designed.
4. **FFGL: only as `effect.video`?** Chosen here: it is not an audio format and nothing was built. If wanted, it needs a design for the OpenGL context and a reading of the license by a maintainer.
5. **Stage 2: the clip sound in the offline render and a stereo recorder.** Needs an audio clock for the offline render that matches its frames, and a second source in the recorder ([ADR 0081](0081-clip-audio-playback-and-mixing.md) open question 1). Not built.
6. **The semantics of Bypass.** Chosen here: one chain switch, a crossfade, the effects keep running. Alternatives: a switch per effect, or a true bypass that stops the effects and clears them (less processor, a tail that is lost, a result that can no longer be bit for bit).
7. **A tail when one effect is switched off.** Chosen here: it fades out in 15 ms and its memory is cleared. Alternative: let the delay and the reverb ring out (more natural, needs the memory to stay and a second fade).
8. **Latency of effects.** 0 today. A compressor with look-ahead or a linear-phase filter would add some; the follower already counts the mixer latency, the effect would only have to report it.
9. **Control ids and a producer for sample-time changes.** Which names (for example `sound/group/1/delay/mix`), which tools (the Show timeline, event automation, a plug-in), and what clock the producer would use. The render thread has jitter, so a producer that is not on the audio clock cannot be exact.
10. **The default values** of the effects, the equal-power law for delay and reverb, and the 15 ms of the bypass fade are proposals.
11. **Effects on layers.** Not built. Four more chains and a longer window, or a send to a group.
12. **The text of the limiter tooltip.** It still says "It adds 2 ms of delay"; that is true, and it is now compensated. Change the text, or keep it?

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Compressor, delay, reverb with Dry/Wet per effect, chain Bypass | Done, never heard on a device | `src/audio/clip_audio_fx.*` | `A-CA-6` |
| Hook after the strip of both groups and the master, before the limiter | Done, run through the mixer and the driver with simulated output | `src/audio/clip_audio_mixer.*` | `A-CA-6` |
| Click-free Bypass and effect switch, measured | Done, measured with a sine | `src/audio/clip_audio_fx.cpp` | `A-CA-6` |
| Changes at a frame of the audio clock | Done, no producer in the program | `src/audio/clip_audio_fx.*`, `src/audio/clip_audio_mixer.*` | `A-CA-6` |
| Saving as `audio.fx` with a version, old files, version 99, damaged entries | Done | `src/core/preset.cpp`, `src/audio/clip_audio_types.*` | `A-CA-6`, `A-CA-3` |
| Section Effects in the Clip sound window, seven languages | Done, not clicked through | `src/app/ui_clip_audio.cpp`, `src/core/i18n_*.cpp` | `A-CA-4` |
| Delay of the limiter counted by the follower | Done, measured through the driver | `src/audio/clip_audio_mixer.*`, `src/audio/clip_audio_driver.cpp` | `A-CA-6`, `A-CA-1` |
| Listening and real device test | Not run | - | `M-CA-3` (manual, open) |
| Stage 2: offline render and recorder with the clip sound | Not built | - | - |
| VST3 or CLAP host, worker process for audio, FFGL | Not built | - | - |
| `effect.audio` in the plugin API | Stays reserved and refused | `src/core/plugin_manifest.cpp` | unchanged |
| Controls for the effects (MIDI, OSC, Dashboard) | Not built | - | - |
