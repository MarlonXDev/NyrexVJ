# Clip sound

NyrexVJ can play the sound of video clips and of audio files, mix it on its own and send it to a sound output. It is off by default. The picture, the Audio window and the analysis of the music are not touched by it. The decision, the alternatives and the numbers are in [ADR 0081](adr/0081-clip-audio-playback-and-mixing.md).

Nothing changes for a composition that does not use it. With Play sound from clips off, no sound device is opened, no file is read for sound and no thread runs.

## What there is

| Part | Where | What it does |
| --- | --- | --- |
| Clip sound window | Window, Clip sound | switch, sound output, delay to make up, the mixer and the details |
| Audio clip | Library, Media, `Audio: name` | an audio file as a clip: it has a sound and no picture |
| Video with sound | any video clip | its sound plays when clip sound is on |
| Mixer | Clip sound window | four layers, two groups and a master, each with level, mute, solo, three EQ bands and a filter |
| Limiter | Clip sound window, Master | keeps the sum under a ceiling, on by default |
| Effects | Clip sound window, Effects of Group 1, Group 2 and Master | compressor, delay and reverb with Dry/Wet per effect and one Bypass for the chain, off by default |
| Controls | `sound/...` | level, mute and solo of every strip for MIDI, OSC, the timeline and the Dashboard |

## How the sound follows the picture

The sound is not a separate player with its own time. Every frame, NyrexVJ reads the play head of the clip on each layer (position, speed, In and Out point, loop mode, pause, the end of a clip that plays once) and tells the sound where to be.

- **Start and jumps.** When a clip starts, when you scrub, when a loop wraps, when the In or Out point moves, or when the layer jumps to another place, the sound is started again at the right place. A jump is also made when the sound is more than 0.12 seconds off for two frames in a row.
- **Small differences.** A difference below 12 milliseconds is left alone. Above that, the sound plays up to 2 percent faster or slower until it has caught up, which cannot be heard. This is how the sound keeps up with a picture whose clock is a little different from the clock of the sound card.
- **Speed.** The sound follows the clip speed and the layer speed. Faster or slower sound is higher or lower in pitch (like a record), there is no pitch correction.
- **Reverse, pause and the end.** A clip that plays backwards, is paused, stopped or has reached its end is silent. Backwards sound is not built.
- **Hidden layers.** A layer that is bypassed or not drawn is silent. The sound of a layer that is not shown is not played, so use an audio clip when only the sound is wanted.
- **The delay of the output.** NyrexVJ asks the output how long the sound needs to reach the speakers and sends the sound that much earlier. Output delay to make up adds to this, from -500 to 500 milliseconds, for a delay that the program cannot measure, for example Bluetooth speakers or an amplifier with its own delay. Raise it if the sound comes too late and lower it if it comes too early.
- **The delay of the limiter.** The limiter looks 96 samples ahead (2 milliseconds at 48 kHz), so everything the mixer plays leaves it that much later. Before the effects were built, the follower did not count this and the sound was heard 2 milliseconds late; the delay of the mixer is now added to the delay of the output while the limiter is on. The effects add no delay (their chain reports 0 samples). Through the real driver, the sound of a ramp that starts at a known picture position was heard -0.0002 ms away from that position with the limiter on, and -1.9999 ms away when the mixer delay was left out.
- **Loops.** A loop plays without a gap at the seam. A loop shorter than a piece of the sound buffer is handled inside the piece.
- **Preparing.** The file of the clip that is active on a layer is opened in the background as soon as the clip starts, also while the layer is hidden, so showing the layer does not wait for the file.

Everything about the files runs on worker threads, one for each layer that has sound (`ClipAudioFeeder`), and the sound card is fed by its own thread. A file that opens, reads or jumps slowly, for example on a network drive, holds up only its own layer. When the sound output changes or the program closes, a file that does not answer is left behind after 0.1 s. The render thread only reads the play heads and writes a few numbers. It never reads a file and never waits for the sound card. The sound thread takes no lock at all. The few locks between the render thread and the file thread guard small numbers and are never held while a file is opened, read or decoded.

## The mixer

The sound goes through four layer strips, then two group strips (the groups of the layers, see [MIXER.md](MIXER.md)) and the master strip. A layer that is in no group goes straight to the master.

| Setting | Range | What it does |
| --- | --- | --- |
| Level | -60 to +12 dB | -60 dB is silent, 0 dB leaves the sound as it is |
| Mute | on or off | silences the strip |
| Solo | on or off (layers and groups) | only soloed layers play, or only layers of soloed groups |
| Low, Mid, High | -12 to +12 dB | a shelf at 120 Hz, a bell at 1 kHz and a shelf at 8 kHz |
| Filter | Off, Low-pass, High-pass | with a cutoff from 20 Hz to 20 kHz |

Changes are made smoothly over one block of sound, so moving a level does not click. The master has no Solo.

**Limiter.** On by default, with a ceiling of -1 dB (from -24 to 0 dB). It looks 2 milliseconds ahead and lets go over 80 milliseconds, so a loud mix is turned down before it clips and not after. The window shows how much it turns down. With the limiter off the sound is cut at full scale, and the number of cut samples is counted and shown.

**Effects.** Each of the four layers, Group 1, Group 2 and the master has an Effects section with the same chain of three effects. They run in the order chosen under Order, compressor, delay, reverb at first (since 0.121.0 any of the six orders can be chosen per chain; a change fades the effects out over 15 ms, swaps them and fades them in again, and it is saved as `order` in the chain only when it is not the first one). On a group the chain sits behind the strip of the group (level, EQ and filter). On the master it sits behind the strip and in front of the limiter. On a layer (since 0.123.0) it sits behind the strip of the layer, and it keeps running for the tail of a delay or reverb after the clip stops. A file saved with layer effects loses them in a program before 0.123.0. Every effect is off by default, and a chain with every effect off costs nothing.

| Effect | Settings | Range | Notes |
| --- | --- | --- | --- |
| Compressor | Threshold, Ratio, Attack time, Release time, Knee, Makeup, Dry/Wet | -60 to 0 dB, 1:1 to 20:1, 0.1 to 200 ms, 5 to 2000 ms, 0 to 24 dB, 0 to 24 dB, 0 to 1 | one detector for both sides (the louder side decides), so the picture of the stereo field is kept; the window shows the reduction |
| Delay | Time, Feedback, Tone, Ping-pong, Dry/Wet | 1 to 2000 ms, 0 to 0.95, 500 Hz to 20 kHz, on or off, 0 to 1 | Tone darkens every repeat; Ping-pong sends the repeats from side to side |
| Reverb | Size, Damping, Pre-delay, Dry/Wet | 0 to 1 (0.2 to 6 s of decay), 0 to 1, 0 to 100 ms, 0 to 1 | a reverb of eight comb filters and four all-pass filters per side, written for this program |

- **Dry/Wet.** 0 plays the sound as it is, and the output is then bit for bit the input (the effect is still switched on, but nothing of it is heard). 1 plays only the effect. The delay and the reverb mix with equal power, the compressor mixes linearly, so a half-wet compressor is a parallel compression.
- **Bypass.** One switch per chain. It crossfades from the effects to the unchanged sound over 15 milliseconds, so it does not click. The effects keep running underneath, which means that the delay line and the reverb tail are still there when Bypass is switched off again.
- **Switching one effect off.** The effect fades out over 15 milliseconds and its memory is cleared afterwards, so it does not play a tail and starts clean when it is switched on again. When it is switched on, the sound it takes in is faded in over 15 milliseconds, so the first repeat of a delay does not begin with a jump.
- **Changing a value.** Every number is smoothed for each sample (about 10 milliseconds, the delay time 60 milliseconds so a change of the time glides, and the reverb size 100 milliseconds), so moving a slider does not click.
- **Safety.** Settings are limited to the ranges above wherever they come from (window, file, event). Damaged samples (NaN or infinity) are set to silence before the effects and, if an effect still produces them, the chain is cleared, the block is silenced and the counter Effect resets after damaged samples in the details goes up. Very small numbers are flushed to zero, so a long tail does not slow the processor down.
- **Memory and cost.** The three chains hold about 2.75 MB at 48 kHz, all of it allocated when the sound starts and never in the sound thread. Five seconds of stereo noise through one chain with all three effects took 51.6 ms on the development machine (best of 5, a shared machine), and three such chains at 48 kHz took 2.89 percent of real time (5.11 percent at 96 kHz).
- **The same sound every time.** The effects work sample by sample, so the result does not depend on how the sound is cut into blocks. The same program on the same machine gives the same bits (a test compares a hash for seven block sizes). Another compiler, another platform or another math library is not promised to give the same bits.

**Automation with sample accuracy.** The mixer has a queue for effect changes that carry a frame number of the audio clock (`audioClockFrames`, frames the mixer has rendered since it started). A change is applied exactly at that frame, in the middle of a block, and the 10 millisecond smoothing starts there. Exact means exact against the audio clock. When the render thread decides that a change should happen, how long it takes to reach the queue is not exact: the render thread has frame jitter, and a change that arrives after its frame is applied at the start of the next block and counted as late. The controls of the effects (see Controls) do not use this queue. They write the settings that the render thread publishes once per picture frame, and the mixer takes them at the start of the next block. The queue is for a sender that knows the frame number itself; `ClipAudioDriver::scheduleFx` and `scheduleFxAfter` put a change into it, and nothing in the program calls them yet, so today the queue is used by tests only. See [KI-58](KNOWN_ISSUES.md#ki-58-the-audio-effects-were-never-heard-on-a-sound-device-a-change-by-automation-is-heard-about-one-output-delay-after-the-picture-and-an-older-program-drops-them).

## Sound output

| System | How the sound is played |
| --- | --- |
| Linux | PulseAudio or PipeWire through `libpulse-simple`, loaded when it is needed. The list shows the sinks of the system. |
| Windows | WASAPI in shared mode, with the device chosen in the window or the default device. |

Sound output lists the devices. Default output follows the choice of the system. Refresh reads the list again. Outputs are listed, opened and closed on their own threads (`OutputScanner`, `ClipAudioDriver::keepOutput`), never on the render thread. A device that disappears does not stop the program: the window shows that the output stopped, NyrexVJ opens it again at once and after that every five seconds, and the sound joins the picture again where the picture is. The same holds for the extra outputs and the cue output. The entry Simulated output (no sound device) plays into nothing and runs on the clock of the program, which is how the sound can be checked on a computer without a sound card.

## Sound and the analysis of the music

The sound of the clips and the analysis of the music are two separate paths. If the visuals should react to it, choose Sound of the clips under More inputs and mix, Drives the show, or an input that listens to the sound output of the computer (System audio), as described in [More inputs and a mix](manual/manual.en.md#multi-input). With Recorder source on Sound of the clips a recording gets it in stereo with the sample rate of the clip mixer.

That path can feed back: a band that moves a Dashboard knob that moves a sound level makes the sound louder, which makes the band louder. NyrexVJ shows a warning in the Clip sound window when an audio input listens to the output that the clip sound plays on. It does not switch anything off by itself.

## Files

| Kind | Formats |
| --- | --- |
| Audio clips | WAV, MP3, FLAC, OGG, Opus, M4A and AAC |
| Sound of videos | the sound track of any video that FFmpeg can read |

- All sound is converted to 48 kHz stereo with a filter that keeps the sound clean (at least 100 dB under the sound for what lies above the new range). Source rates from 8 kHz to 192 kHz are accepted.
- Mono is played on both sides. Sound with more than two channels is mixed down to two (5.1 and 7.1 with fixed weights, any other layout by its first two channels).
- Without the FFmpeg libraries only WAV works, mixed down to mono, and the whole file is loaded into memory (up to 400 MB). With FFmpeg everything in the table works, and the file is read in small pieces.
- At most 128 audio files appear as clips. Audio clips are part of show packages, the project and the API like other media.

## Controls

| Control | What it moves |
| --- | --- |
| `sound/layer/1/level` to `sound/layer/4/level` | level of a layer, -60 to +12 dB |
| `sound/layer/N/mute`, `sound/layer/N/solo` | mute and solo of a layer |
| `sound/group/1/level`, `sound/group/2/level` | level of a group |
| `sound/group/N/mute`, `sound/group/N/solo` | mute and solo of a group |
| `sound/master/level`, `sound/master/mute` | level and mute of the master |

They work like every other control: MIDI, OSC, the Show timeline, event automation, the web page and the Dashboard can move them.

**Effect controls.** Every setting of the seven effect chains is a control of its own, 20 per chain and 140 in all. The id is `sound/group/1/fx/<name>`, `sound/group/2/fx/<name>`, `sound/master/fx/<name>` or, since 0.123.0, `sound/layer/1/fx/<name>` to `sound/layer/4/fx/<name>`, which come after the earlier ids so none of them moves, and the names are in the table. Like all controls they take 0 to 1; 0 is the low end of the range of the effect and 1 is the high end. A switch is off below 0.5 and on from 0.5. A value that is not a number is read as 0.

| Name | Setting | 0 | 1 | Curve |
| --- | --- | --- | --- | --- |
| `bypass` | Bypass | off | on | switch |
| `compressor/enable`, `delay/enable`, `reverb/enable` | the effect is on | off | on | switch |
| `compressor/threshold` | Threshold | -60 dB | 0 dB | straight |
| `compressor/ratio` | Ratio | 1:1 | 20:1 | logarithmic |
| `compressor/attack` | Attack time | 0.1 ms | 200 ms | logarithmic |
| `compressor/release` | Release time | 5 ms | 2000 ms | logarithmic |
| `compressor/knee`, `compressor/makeup` | Knee, Makeup | 0 dB | 24 dB | straight |
| `compressor/mix`, `delay/mix`, `reverb/mix` | Dry/Wet | dry | wet | straight |
| `delay/time` | Time | 1 ms | 2000 ms | logarithmic |
| `delay/feedback` | Feedback | 0 | 0.95 | straight |
| `delay/tone` | Tone | 500 Hz | 20 kHz | logarithmic |
| `delay/ping-pong` | Ping-pong | off | on | switch |
| `reverb/size`, `reverb/damping` | Size, Damping | 0 | 1 | straight |
| `reverb/pre-delay` | Pre-delay | 0 ms | 100 ms | straight |

- **One path.** MIDI, OSC, the Show timeline, event automation, the web page and the Dashboard write through the same router as the window does, so a value has the same meaning everywhere. The window shows the value after the write and the effect uses it.
- **Undo.** A change made by hand (a slider in the window, a MIDI controller, OSC or the web page) is one step in the undo history. Moving a slider for a while is one step, as for the other settings. A value that the Show timeline, a script or event automation writes is not a step, because it would fill the history while a show runs; undoing something else does not bring such a value back either, and the Undo of a hand change leaves a value alone that a lane has moved since. The strips (level, mute, EQ, filter), the limiter and the ceiling are still outside the history.
- **No stalls in the sound thread.** The sound thread takes no lock and allocates nothing for these changes. The settings reach it through a lock free triple buffer, and the test counts every call of `operator new` inside the render call while another thread keeps sending changes.
- **Changes at a sample.** A change that comes through a control is applied at the start of the next block of the sound thread. Inside the block the smoothing of each value (see Changing a value) removes the step. A change that has a frame number takes effect at that frame (see Automation with sample accuracy).
- **Late against the picture, and the read ahead of the Show timeline.** The sound is rendered ahead by the delay until it is heard (the delay the output reports, plus Output delay to make up, plus the 2 ms of the limiter). Since 0.121.0 a lane of the Show timeline whose target starts with `sound/` is read that much ahead while the timeline plays (at most 1 second; a loop is followed), so a key on such a lane is heard at the time of the key and not one output delay later. While the timeline is paused or stopped the lane is read at the play head. Other lanes are not read ahead.

| Source of a change | When it is applied | When it is heard |
| --- | --- | --- |
| A slider, MIDI, OSC, the web page, the Dashboard, event automation | at the start of the next block of the sound thread | the delay until it is heard later; nothing can know a hand change in advance |
| A lane of the Show timeline on a `sound/...` control | the value of the lane one delay ahead, published once per picture frame and taken at the start of the next block | at the time of the key, within one picture frame and one block |
| `ClipAudioDriver::scheduleFx` with a frame of the audio clock | at that frame inside the block | that frame plus the delay until it is heard |
- **Not in a collaboration session.** The effect controls are left out of the shared show state (like triggers and the tempo), because the state has 280 value slots (258 are used), so 60 more would not fit, and they would change the schema hash that two programs compare. Each program keeps its own effects.
- **What was measured.** On Linux with the simulated output (`nvj_clip_audio_control_tests`): a jump of every one of the 60 controls from 0 to 1 and back, written through the router while a 440 Hz sine plays, gave a largest step between two samples of at most 1.34 times the step of the steady sine (a cut at the peak would give at least 9.6 times). The delay time was jumped by 35 ms (unit 0.45 to 0.55) and compared with a slow ramp over the same span, because its repeat beats against the dry sound; a jump of the delay time from 205 ms to 437 ms gave 2.07 times the largest step of a slow ramp, because the repeats glide in pitch for about 60 ms by design, which is a swoop and not a click. Dry/Wet 0 and Bypass set through the controls gave 48000 of 48000 samples bit for bit the sound without effects. An event for sample N changed the output first at sample N for the frames and block sizes in the test. With another thread sending changes and events without pause, 4000 blocks of 480 frames made no call of `operator new` inside the render call. Nobody has listened to any of it on a sound device.
- **MIDI learn.** A right click on a slider or switch in an Effects section opens a menu with MIDI learn and shows the OSC address of the control. The id is the one from the table.
- **Not in the CI.** The continuous integration runs the tests with the simulated output only. Nothing in it listens to a real output, so the sound of a controlled effect, the click on a real speaker and the delay of a device are part of the manual test M-CA-4 in [TESTING.md](TESTING.md).

## Saving

The mixer is saved in the composition under `audio`, only when something differs from the defaults, so older files load unchanged and older programs ignore the key. The effects are saved inside it under `audio.fx` with a version of their own (`"version": 1`), and only the values that differ from the defaults are written. A file with a higher version, a damaged entry or a missing version loads with the effects switched off and a message in the list of warnings; the rest of the mixer is kept. Opening a preset from the browser shows the message as a notice ("N things in it could not be loaded") and the log names each one, and loading the autosave of the last session writes them to the log. The controls added with the effect controls save nothing new: the file format and its version are unchanged: the same keys are written as in 0.109.0, and a project of 0.109.0 loads as it was. An older program loads such a file without the effects and loses them when it saves. The switch, the output and the delay are saved in the settings and not in the project, because they belong to the computer.

## Cue output and sound buffer (0.129.0)

- **Cue output** (Settings, Clip sound) opens a second sound device that plays only the layers with the Cue button on, at full level, without the faders, groups, master and effects. It reads the sound files a second time and runs on its own clock, so over a long time it can drift a little against the main output. It is off with the simulated output and when it is the same device as the main output.
- **Sound buffer**: Automatic (as before) or 1 to 200 ms. It applies when the output starts again. The sample rate stays 48 kHz. ASIO is not supported.

## What it does not do

- No backwards sound, no pitch correction and no sound for a layer that is not drawn.
- The order of the effects is not a control: it is set in the window and saved, MIDI and OSC cannot change it.
- The effects are in the offline render when its option Clip sound is on ([OFFLINE.md](OFFLINE.md)), the audio plug-ins are not. Neither is in a recording (stage 2 is not built, see [ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md)). Since 0.123.0 each layer, group and the master can run one CLAP audio plug-in after its effects (experimental, off by default, see [EFFECT_PLUGIN_FORMATS.md](EFFECT_PLUGIN_FORMATS.md)); there is no host for VST3, and `effect.audio` of the plug-in API stays reserved and is refused by the program.
- A recording gets the sound when Recorder source is set to Sound of the clips, with the effects and the mix as they are heard. An offline render gets it with its option Clip sound.
- The strips, the limiter and the ceiling of the mixer are not in the undo history. The effect settings are, for changes by hand only (see Controls). None of the mixer is shared in a collaboration session.
- The program does not measure the real delay of a device, only what the system reports. A hardware measurement with a microphone or a second channel is part of the manual test M-CA-1 in [TESTING.md](TESTING.md).
