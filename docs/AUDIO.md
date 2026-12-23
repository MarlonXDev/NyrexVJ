# Audio input and analysis

How sound gets into NyrexVJ, what the analysis finds in it and who else receives it. For the sound that clips play see [CLIP_AUDIO.md](CLIP_AUDIO.md), for the beat clock [SYNC.md](SYNC.md), for files [RECORDING.md](RECORDING.md).

## The way of the sound

```
AudioInput (capture thread, stereo)
  -> AudioSystem::update (render thread): fill gaps, delay, then
       -> AudioAnalyzer (mono: both sides, left or right)
       -> feeds of the hub: recording, network stream (stereo)
       -> AudioMixer (stereo, 48 kHz) -> its own AudioAnalyzer, feeds
clip sound -> AudioHub::pushClipSound -> feeds, or the analysis when it drives the show
```

- Every input delivers interleaved stereo floats. A mono device is put on both sides. System sound with more than two channels is folded down with fixed weights. A capture device with more than two channels is folded in pairs, odd channels left, even channels right.
- Left, Right or Mix is only a choice for the analysis. A recording always gets both sides.
- `AudioHub` has eight inputs, the mix and the sound of the clips as routes. A feed (`SoundFeed::Recorder`, `SoundFeed::Stream`) takes one route. While a feed is locked it keeps its route and its sample rate, and sound that comes back with another rate is converted.
- The mix is put together and analysed only while somebody uses it: it drives the show, a feed takes it, or the section More inputs and mix was open in the last 30 seconds (so that a switch to the mix finds a running analysis). Otherwise the hub only counts which inputs would be in it. The tests keep it on all the time.
- `RateMatcher` (mix, tap) follows the drift between two clocks by a small change of the ratio and converts with a windowed sinc of 24 taps. `StereoTap` is a tap for another thread: any sample rate, silence when nothing is there, never more than 0.5 s.

## Inputs

| Id | Kind | System |
| --- | --- | --- |
| `in:...`, a source name, `default` | input: microphone, line-in, interface | all |
| `out:...`, `....monitor` | system sound | Windows, Linux |
| `app:<program>` | the sound of one program | Windows, Linux |
| `except:<program>` | everything except one program | Windows, Linux |
| `live:1` to `live:4` | the sound of the network stream in Stream Input 1 to 4 | all, with FFmpeg |
| `live:dj` | the sound of the stream that is the live source of the current DJ | all, with FFmpeg |

The id of a program is the name of its file (`app:chrome.exe`, `app:firefox`), so the choice is still right after the program or the PC was restarted. A program that is not running is waited for and connects by itself. It is looked for again when it closes.

**Windows** (`program_capture_win.cpp`): process loopback through `ActivateAudioInterfaceAsync`, loaded at run time from `mmdevapi.dll`. Microsoft documents it from build 20348, other programs use it from build 19041 (Windows 10 version 2004), so NyrexVJ offers it from 19041 and shows an error if Windows refuses. The list comes from the audio sessions of all active outputs, one entry per program. A browser plays from a child process, so the entry stands for the topmost process with the same file name and the capture takes the whole process tree. The format is asked for as 48 kHz stereo float, with 16 bit as a fallback. If two copies of a program run, the one that plays is taken. When the program of Everything except is not running, the sound of NyrexVJ itself is left out instead, because Windows needs a process to leave out.

**Linux** (`program_capture_linux.cpp`): one record stream on the monitor of each playback stream of the program (`pa_stream_set_monitor_stream`), added together in `StreamBlend`. It works with PulseAudio and with the PulseAudio server of PipeWire. The library is opened at run time. If the server restarts the capture connects again.

**macOS**: not available. A program can be sent to a virtual device such as BlackHole, which then appears as an input.

A browser is always captured as a whole, never a single tab.

**Network streams** (`src/audio/live_sound.cpp`): `StreamCapture` decodes the sound in the same thread that reads the picture and hands it to the `LiveSoundFeed` of its address. The decoder runs only while an audio input listens, and the picture never waits for it. `LiveSoundBoard` knows the addresses of the four inputs and the slot of the current DJ, and `Engine::serviceLive` keeps a stream open while somebody listens, even without a layer. Every listener has a `SoundCushion`: it starts with 0.22 s, keeps a reserve of 0.12 s at the lowest point of the last two seconds, changes the speed by at most 1 percent to stay there, jumps when more than 0.5 s is left over, and takes 0.1 s more reserve after every gap (at most 1 s). An RTSP stream is asked for its sound only when it is wanted, so choosing the sound later opens the stream once more. For `live:dj` the streams of all DJs of the line-up are opened with sound, and at the change the old sound goes on until the new one is ready (at most 1.5 s). `AudioSystem` never reconnects such an input by itself, because the capture does that. AAC, MP3, MP2, Opus, Vorbis, AC-3, FLAC, G.711, G.722 and PCM are accepted.

Nothing here runs on the render thread. Devices are listed on a thread of their own (`BackgroundScan`). `AudioSystem::choose` opens and closes sources on a worker, one after the other. A driver that does not return within 1.5 s is set aside with its thread (at most four), so that another source can be chosen meanwhile; its thread ends when the driver lets go. A source that is lost or refuses is tried again after 1, 2, 4, 8 and then every 15 seconds, also after a program capture gave up on its own five tries. `AudioSystem::select` opens on the calling thread and is only meant for tests.

## Analysis

`AudioAnalyzer::push` takes samples, `advance` works through them in steps of 256 samples at 48 kHz (187.5 per second). Everything is measured in the time of the samples, so the values are the same at 24 and at 1000 frames per second and do not depend on how the device delivers its packets. When no sound arrives for a while (WASAPI sends nothing while nothing plays), `GapFiller` adds silence. It waits at least 0.12 s and longer when the device delivers in long packets, so that no silence gets between two packets.

**Automatic gain** measures the loudness (fast up, 30 s down) and brings it to -14 dB before everything else, with a factor from 0.1 to 31.6. Quieter parts of a track stay quieter. Settings files from before 0.137.0 load with it switched off.

**Tempo.** Improved finds 80 to 200 BPM, or 60 to 120 or 102 to 204 when a range is chosen. Between 80 and 100 BPM and twice that both readings can be right. The slower one is taken unless the hits between its beats are about as strong as the beats. Half time and Double time change the result afterwards.

**Trust.** `beatTrust` says how much the beat clock may follow a beat: the beat confidence of the grid, or for Classic whether the last four intervals fit the tempo. It is 0 as soon as the bass is missing. The clock then runs on with its own tempo and phase. `audio_clock.cpp` turns one trusted beat into one observation with a phase, a tempo, an age and the trust.

**Drums.** `BandPowerMeter` measures the power below 130 Hz, from 900 to 5000 Hz and above 7500 Hz per step. `DrumDetector` looks for jumps of the middle and high power and tells a snare from a hi-hat by the relation of the two and from the click of a kick by the relation to the bass.

**Sections.** `SectionDetector` keeps a reference of the bass level of the track (rises in about a second, falls in a minute).

| Event | Rule at sensitivity 0.5 |
| --- | --- |
| Breakdown | at least 4 s of music with bass, then the bass is 13 dB below the reference for 1.9 s while other sound goes on |
| Build-up, 0 to 1 | grows in a breakdown with brighter sound, more hits per second and more level than at its quietest point, at most from 0 to 1 in 4 s |
| Drop | the bass comes back after a breakdown of at least 3 s. With a build-up at the first hit, without one at the second hit, so that a single boom does not count |

These are estimates. Music without a clear bass, a build-up over a running kick, long mixes of two tracks and live bands will give wrong or no events. A track that starts after silence is not a drop.

**Cost.** The loops over samples and bins work on four values at a time (`lanes.hpp`: SSE2 on 64 bit PCs, NEON on ARM, plain C++ elsewhere). `PowerSpectrum` computes the 2048 point spectrum as a complex transform of half the length, with tables that all inputs share, and only up to the highest bin that is shown. Factors that depend only on the step length are computed once. The pitch is only looked for on the route that drives the show. Processor instructions per frame at 60 frames per second (callgrind, GCC 13, `-O3`, music from memory, Improved, without the capture itself):

| | 0.136.0 | before these changes | now | now, mix not used |
| --- | --- | --- | --- | --- |
| 1 input | 1.69 million | 2.96 million | 0.96 million | 0.60 million |
| 4 inputs | 4.30 million | 7.02 million | 2.06 million | 1.32 million |

In processor time 4 inputs with the mix took 0.54 ms (0.136.0), 0.72 ms (before) and 0.24 ms (now) per frame on a busy virtual machine with two cores, medians of three runs. The results are the same: 41,920 frames with eight combinations of sample rate, frame rate, scale and gain give the same beats, drums and sections in the same frames, and all other values differ by at most 0.0000003 (the tempo by 0.00002 BPM).

## Delay

`audioDelaySeconds` (0 to 30) holds the sound of the inputs back before the analysis, the mix and the feeds. The buffer has a fixed size (11.5 MB per input at 30 s and 48 kHz) and is only there while the delay is on. With `audioDelayMusicData` the same delay goes to the beat of Pro DJ Link, Mixxx and sync plugins (`SyncSystem::reportMusic`, at most 8192 entries) and to track titles from OSC and the title file (at most 64). MIDI clock, timecode, Ableton Link and the network sync are not delayed. Audio latency (-250 to 250 ms) is a different setting: it only moves the beat grid.

## Tests

- `nvj_audio_events_tests`: a synthetic club track with a breakdown, a build-up and a drop, cases without an event, the same values at 24 to 1000 frames per second, packets of 480 to 4096 samples, automatic gain, breakbeat at 174, hardcore up to 200 BPM, the beat clock through a breakdown with off-beat notes, quantised starts.
- `nvj_audio_stereo_tests`: sides kept through hub, mix, feed and tap, the rate matcher at 12 kHz, delay, gaps, blending of several streams, opening devices without waiting.
- `nvj_audio_hub_tests`, `nvj_audio_tracker_tests`, `nvj_audio_tests`: routes, mixing, reconnecting, the tracker.
- `nvj_live_sound_tests`: the cushion with steady, lumpy, late and stalled deliveries and with clocks that differ by 0.3 percent, the change of the DJ, two captures of one address, and a real MPEG-TS stream from FFmpeg over UDP with picture and sound, without sound and with sound only. `nvj_live_sound_tests --listen <address> <seconds>` listens to any stream and prints what arrives.
- `nvj_linux_audio_tests`: PulseAudio with a stand-in library, with programs that start, stop and play twice, and a server that goes away.

Checked by hand against a real PulseAudio 16 and a real PipeWire 1.0.5 (with its PulseAudio server) without sound hardware, with three players and three different tones: one program alone contains no trace of the others, everything except one program follows players that come and go, a player that ends is waited for and found again on another output, and a restarted server is found again. Stopping took under 5 ms.

Not tested: Windows at run time (the code was only checked by a compiler), macOS, real music, real browsers, VRChat next to it.
