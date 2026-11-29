# ADR 0073: Multiple audio inputs with a rate matching mixer, per input sources and automatic reconnecting

- **Status:** Accepted for four audio inputs, the mix, the routes Drives the show and Recorder source, the sources Audio 1 Bass to Audio 4 Kick, the automatic reconnecting of a lost or missing device and the settings `audioMain`, `audioRecorder`, `audioInput1Mix`, `audioReconnect` and `audioInputs`, requested by MarlonXDev (2026-11-29, prompt 31, Multi Input Audio): several audio inputs at the same time with their own analysis, a mix, a choice of what drives the show and what is recorded, sources per input, devices with different sample rates and clocks, and a device that is lost or missing. Everything else in this record is proposed until a maintainer accepts it.
- **Date:** 2026-11-29
- **Owners:** Maintainers (pending assignment)
- **Related:** [MODULATION.md](../MODULATION.md), [RECORDING.md](../RECORDING.md), [TESTING.md](../TESTING.md), [COMPATIBILITY.md](../COMPATIBILITY.md), [ADR 0028](0028-live-recording.md) (the recorder and `AudioSink`), [ADR 0058](0058-audio-analysis-beat-tracker-latency-bands-and-channels.md) (the analysis that every input reuses), [ADR 0071](0071-offline-render-and-render-queue-on-the-existing-recorder.md) (the offline render does not listen to a device)
- **Issue:** [#178](https://github.com/MarlonXDev/NyrexVJ/issues/178)

## Context
- State at main `c89d3b7` (0.78.1), as an inventory:
  - **VORHANDEN:** one `AudioInput` per platform (system audio and input devices), `AudioAnalyzer` with the bands, the kick, the beat tracker, the latency and the band split of ADR 0058, `AudioSink` that hands the samples of the running device to the recorder, `AudioSystem::lost()` and `noSignal()`, the setting `audioDevice` and the five audio sources by name in presets, and `virtualAudio` (the BPM clock) that the engine uses when the analysis is not active.
  - **TEILWEISE:** a device that was lost was shown as lost in the status bar and came back only after the user chose it again; a device that was missing at start was forgotten because a failed `select()` cleared the choice.
  - **NICHT GEFUNDEN:** a second input, a mix, a conversion between sample rates, a choice of what drives the show and what is recorded, a source that belongs to one input, a reconnect that does not stop the picture.
  - **NICHT VERIFIZIERT:** several real devices at once, a real device that is unplugged and plugged in again, Windows at run time.
- Not part of this change: the beat tracker, the band split and the latency (ADR 0058), LTC (it has its own input in `SyncSystem`), the recorder itself, and the offline render.

### Function matrix (before and after)

| Function | Before (0.78.1) | After (0.79.0) | Code |
| --- | --- | --- | --- |
| Inputs | one | up to four; input 1 is the old one and keeps its settings | `src/audio/audio_hub.*` |
| Analysis | one analyzer | one analyzer per input and one for the mix | `AudioSystem`, `AudioMixer::analyzer` |
| Sample rates | the rate of the one device | every input is converted to 48 kHz for the mix with a buffer that follows the clock of the device | `src/audio/rate_matcher.*` |
| Mix | none | the inputs marked In mix, with a gain each, summed and clamped | `src/audio/audio_mixer.*` |
| What drives the show | the one input | Input 1 to 4 or the mix (`audioMain`) | `AudioHub::mainFeatures` |
| What is recorded | the one input | Input 1 to 4 or the mix (`audioRecorder`), locked while recording | `AudioHub::setRecorderRoute`, `lockRecorderRoute` |
| Modulation sources | Bass, Mid, High, Level, Kick | and 20 more, Audio 1 Bass to Audio 4 Kick, that always follow their own input | `AudioInputBands`, `modulationSource` |
| A device that is lost | shown, then waits for the user | looked for in the background with a delay of 1 to 15 seconds and connected again; the show follows the BPM clock meanwhile | `AudioSystem::handleLost`, `startAttempt`, `finishAttempt` |
| A device that is missing at start | forgotten | kept and connected when it appears | `AudioSystem::select` |
| Offline render | does not use a device | the same: it never uses an input or the mix | `engine_offline.cpp`, `offline_system.cpp` |
| Settings | `audioDevice`, `audioGain` and others | and `audioMain`, `audioRecorder`, `audioInput1Mix`, `audioReconnect`, `audioInputs` | `src/core/settings.*` |

## Decision
1. **Four inputs, and input 1 is the old one.** `AudioHub` owns four `AudioSystem` objects. `App::audio_` is a reference to the first, so every place that used it before still works and means the same. The settings of input 1 keep their keys. The number four is a constant (`kAudioInputMax`) and not a promise; question 1.
2. **One analysis per input.** Each `AudioSystem` has its own analyzer, so the bands, the kick and the beat of an input never depend on another input. Inputs 2 to 4 are only updated while they are on, so a show that uses one input pays for one.
3. **The show gets small data from the other inputs.** The engine gets `AudioInputBands` (five numbers and a flag per input), not four copies of the whole feature set with the spectrum. The 20 sources are appended after Person count (numbers 36 to 55) and are stored by name in presets (`Audio 2 Bass`), like every source. An older program reads such a name as Off.
4. **Two routes.** `audioMain` says which input, or the mix, the old sources Bass, Mid, High, Level and Kick and the tempo and the beat follow. `audioRecorder` says what the recorder receives. The recorder route is read-only while a recording runs, because the recorder takes its sample rate at its start.
5. **The mix is made for the analysis.** Every input has a `RateMatcher` that takes the samples of the device and gives samples at 48 kHz. It fills a buffer and steers the ratio so that the buffer keeps a fill of 60 ms: the error of the fill is turned into a correction of the ratio by a proportional step (a gain of 0.02 per unit of error, limited to 2 percent, smoothed by 0.1 per call). A device clock that is a few hundred parts per million off is followed, and a device that is much faster or slower than its name is clamped at 2 percent and then runs over or dry. The conversion is linear interpolation. That is good for the bands and the beat, and it is not studio quality: a high frequency loses some level and aliasing is not removed. A buffer that grows past 500 ms drops its oldest samples (counted), and a buffer that runs dry gives silence and waits until it is filled to 60 ms again (counted).
6. **The recorder is not fed from the mix unless asked.** A single input is written with the sample rate of the device and without any conversion. The mix is written at 48 kHz after clamping to plus and minus one. A recording of the mix has the delay of the buffers, 60 ms and a little more; the recorder's own audio sync is not changed.
7. **An input that stops feeding leaves the mix.** A slot that has not received samples for one second is reset, so a device that was pulled does not keep a held buffer.
8. **Reconnecting runs on a thread, never on the render thread.** Opening a device can take hundreds of milliseconds. When a device that was chosen is lost or missing, `AudioSystem` starts one attempt at a time on a thread: it creates a new `AudioInput`, lists the devices, starts the wanted one and hands the finished input over; the render thread swaps it in on its next update. The delay between attempts is 1 second and doubles up to 15. `select()` cancels the attempt and the destructor cancels it and waits for the thread. An attempt looks for the device id that was chosen.
9. **The picture does not wait and does not go quiet.** Half a second after an input is lost its analysis is set inactive. For the input that drives the show the engine already uses the virtual audio of the BPM clock when the analysis is inactive, so the show keeps moving. The sources Audio 1 to 4 of a lost input are 0.
10. **A stream that comes back by itself is used again.** If an input reports that it runs again without a new attempt, the analysis is switched on again. Without this a device that came back on its own stayed silent for the analysis (found by a test).
11. **A missing device is kept.** With Connect lost devices again on, a failed `select()` keeps the chosen device in the settings and in the program (not running, shown as lost) and the reconnect looks for it. With it off, a failed `select()` clears the choice as before.
12. **Settings and old files.** The new keys have defaults that give the old behaviour (`audioMain` and `audioRecorder` are `1`, `audioInput1Mix` and `audioReconnect` are true, the extra inputs are empty with a gain of 1 and In mix on). A file of an older release loads with them (tested against the frozen files of 0.50.0 and 0.64.0), and the writer is checked against the new frozen file `settings_v0.79.0.json`. A newer file with an unknown route name loads as input 1.
13. **The offline render never listens.** The engine's input bands are cleared for an offline render and in every offline frame, as the live audio is.
14. **The window.** Audio window and Settings, Audio, get a section **More inputs and mix** with a row per extra input (device, Gain, In mix, a meter, a note when the device is lost or silent), the two routes, an explanation of the mix and the switch for reconnecting. Every text is translated in all seven tables.

## Alternatives considered
- **Sample accurate resampling with a polyphase or sinc filter.** Not built: a dependency or an own filter bank for a result that the analysis does not need. The matcher has a clear seam (`RateMatcher`), so a better method could replace the interpolation. Question 2.
- **One shared clock and dropping or repeating single samples instead of changing the ratio.** Rejected: a click every few seconds in a recording of the mix, and no gain over a slow ratio change for the analysis.
- **Mixing in the device callback.** Rejected: the platform inputs deliver to a queue that the render thread drains; a mix in the callbacks would need locks between two device threads for no gain in the analysis.
- **Reconnecting on the render thread with a short timeout.** Rejected: a device that needs 400 ms to open would drop 24 frames at 60 Hz; the test shows the update takes 0.16 ms in that case.
- **Re-creating the whole `AudioSystem` on a reconnect.** Rejected: it would reset the analyzer, the settings and the sink; swapping only the device keeps them.
- **Giving every input its own band split, latency and beat settings.** Not built: the settings stay global and apply to all inputs and the mix. Question 3.
- **More than four inputs.** Not built, see decision 1.

## Measured
All values come from a shared machine with two processor cores and a software OpenGL renderer, so they say nothing about a real show computer.
- **Unit tests:** `nvj_audio_hub_tests` has 272 checks: the rate matcher (the frequency of a 1 kHz tone from 44.1, 48 and 96 kHz, a clock that is 100 ppm fast, 300 ppm slow and 2,000 ppm fast, a source that delivers in bursts, a dry buffer and its recovery, an overfull buffer, a changed rate), the system with a simulated device (select, a missing device that appears, a device that is pulled and comes back, a stream that comes back on its own, reconnecting switched off, cancelling, destroying the system while an attempt runs, a device that needs 400 ms to open), the hub (two inputs with different tones and rates stay independent, the routes and their limits, the bands, an input that is switched off, In mix), the mixer (gain, In mix off, clamping, an input that stops feeding, a mixer with nothing), the recorder routing (the rate, the route that cannot change while locked, no samples when no input is chosen), the route names, the sources and their names, and the edges of `AudioInputBands`.
- **The rate matcher:** over 25 seconds of simulated time the fill, measured right after each pull of 16.7 ms from a buffer that is steered to 60 ms, stayed between 43.6 and 49.6 ms with a clock that is 100 ppm fast, between 42.4 and 49.5 ms with 300 ppm slow and between 49.3 and 50.3 ms with 2,000 ppm fast. A 1 kHz tone stayed within 3 Hz of 1,000 Hz after the conversion from 44.1 and 96 kHz.
- **Reconnecting does not block the picture:** with a simulated device that needs 400 ms to open, the slowest update of the system was 0.16 ms in 88 updates.
- **Cost:** one demo input about 170 microseconds per frame, four demo inputs about 570 microseconds, with every input off about 41 microseconds (the analysis of the first input still advances while it is off, as before).
- **Compatibility test:** `nvj_compat_tests` has 166 checks: the new frozen settings file, the load of the files of 0.50.0 and 0.64.0 with the defaults of the new keys, and the writer compared with the new file.
- **Interface test:** the Audio window shows the rows of the extra inputs and the routes when the section is open, two inputs with the demo signal fill their bands in the engine, the mix runs, the show follows the mix when it is chosen, and switching the inputs off leaves one input and a quiet mix.
- **A fault the tests found while they were written:** a device that came back by itself after the analysis was switched off stayed silent (decision 10).

## Not tested
Several real devices at once on Windows and Linux, a real USB interface that is unplugged and plugged in again (the platform inputs were not changed, so their behaviour on a lost device is as it was), two inputs on the same device, a long session with devices on different clocks (the matcher was tested with simulated clocks for 25 seconds), the sound of a recording of the mix, and the delay between a recording of the mix and the picture. The manual test is `M-AIN-1` in [tests/hardware/matrix.json](../../tests/hardware/matrix.json).

## Consequences
- A show with one input is the same show as before: input 1 keeps its keys, `audioMain` and `audioRecorder` default to it, the extra inputs are off and cost a check each frame.
- A recording of the mix has the sound of a simple conversion and a short delay, and says so in the window and the manual. For the best sound a recording takes one input.
- A device that is not plugged in at start no longer disappears from the settings. It stays chosen and shows as lost until it is found or the user chooses another.
- The settings and presets get new names that an older program ignores or reads as Off.

## Open questions
1. Is four inputs enough, or should the number be a setting?
2. Should the mix use a better resampler, for a recording of the mix that is meant to be used and not only for the analysis?
3. Should each input get its own band split, latency and channel, and its own beat tracker settings?
4. Should the buffer target (60 ms) and the clamp (2 percent) be settings?
5. Should two inputs on the same device be refused?
6. Should a recording of several inputs write one file with several tracks instead of the mix?
7. Which numbers does the maintainer want as thresholds for `M-AIN-1` (the drift of the buffer over an hour, the delay of the mix, the time to reconnect after a device is plugged in)?
