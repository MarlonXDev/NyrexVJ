# ADR 0158: Clip sound lanes are read ahead by the heard delay, and the order of the effects can be chosen

- **Status:** Accepted (0.121.0). Checked with tests on Linux with the simulated output. Not heard on a sound device.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0081](0081-clip-audio-playback-and-mixing.md), [ADR 0120](0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md), [ADR 0137](0137-effect-settings-of-the-clip-sound-as-controls-undo-for-hand-changes-and-a-message-for-newer-data.md), [CLIP_AUDIO.md](../CLIP_AUDIO.md), [KI-58](../KNOWN_ISSUES.md)

## Context

The code check found the compressor, delay and reverb chains, the 60 controls, the lock free settings path, the sample accurate event queue (`scheduleFx`, used by nothing in the program) and the follower that sends the clip sound early by the output delay. Two gaps were named in KI-58 and CLIP_AUDIO.md: a value that the Show timeline writes is heard one output delay after the picture, because the sound for "now" was rendered a delay ago; and the order of the effects is fixed. The task asks for predictable timing of control changes, documented sync and latency semantics, bypass and effect order, without a second set of effects and without allocation in the sound thread.

## Decision

1. **Read ahead for sound lanes.** `TimelineHost::leadSeconds(target)` (default 0) lets a host ask the runner to evaluate a lane ahead of the play head. `ControlTimelineHost` returns the lead for targets that start with `sound/`, and the app passes `ClipAudioDriver::heardDelaySeconds()` (the delay the output reports or a fixed one, plus Output delay to make up, plus the latency of the mixer) while the clip sound runs. The runner applies the lead only while the timeline advances, limits it to 1 second (`kMaxLaneLead`), follows a loop, and uses the same time for the override check. Picture lanes are unchanged.
2. **Choosable order.** `AudioFxChainSettings::order` (0 to 5, the six orders of compressor, delay and reverb) picks the order in `processBlock`. A change while the sound plays uses the existing bypass crossfade: the chain fades to the dry sound over 15 ms, swaps the order when the dry sound is reached, and fades back. A change with `snap` (loading) takes effect at once. The setting is saved as `order` by name, only when it is not the first order; the version of `audio.fx` stays 1, and an older program ignores the key and uses the first order.
3. **The semantics are written down** in CLIP_AUDIO.md as a table: hand changes at the next block and heard one delay later, timeline lanes on sound controls heard at the key within a picture frame and a block, scheduled events at their frame plus the delay.

## Alternatives considered

- **Schedule timeline keys with sample accuracy through `scheduleFx`.** Not done: it needs the runner to know the audio clock and the keys inside the next frame. The read ahead uses the existing path and the error is bounded by one picture frame and one block.
- **Delay the picture instead of reading the sound ahead.** Rejected: it would add delay to every output.
- **Make the order a control.** Not done: 60 controls are counted in tests and in the collaboration schema, and an order is a setup choice, not something to automate.

## Consequences

- A delay or reverb mix drawn on the Show timeline meets the picture of the same moment, within a frame, on the reported delay of the output. A device that reports a wrong delay moves it by that error; Output delay to make up corrects both the clip sound and the lanes.
- A reverb before a delay, or a compressor after the reverb, is possible without new effects.

## Checked

- `nvj_timeline_tests` (421,165 checks): a sound lane is read 0.25 s ahead and a picture lane is not, a paused timeline reads at the play head, a lead of 5 s is limited to 1 s.
- `nvj_clip_audio_fx_tests` (2,616 checks): every order holds each effect once, an unknown order is reset, the first and the last order give different sound, an order change while a tone plays gave a largest step of 0.0217 against 0.0216 for the dry tone, the order is saved by name only when it is not the first and loads back.

## Not checked

The sound on a real device, a device that reports a wrong delay, the window on a screen.
