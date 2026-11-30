# Clip sound

NyrexVJ can play the sound of video clips and of audio files, mix it on its own and send it to a sound output. It is off by default. The picture, the Audio window and the analysis of the music are not touched by it. The decision, the alternatives and the numbers are in [ADR 0081](adr/0081-clip-audio-playback-and-mixing.md).

Nothing changes for a composition that does not use it. With Play sound from clips off, no sound device is opened, no file is read for sound and no thread runs.

## What there is

| Part | Where | What it does |
| --- | --- | --- |
| Clip sound window | Timeline, Clip sound... | switch, sound output, delay to make up, the mixer and the details |
| Audio clip | Library, Media, `Audio: name` | an audio file as a clip: it has a sound and no picture |
| Video with sound | any video clip | its sound plays when clip sound is on |
| Mixer | Clip sound window | four layers, two groups and a master, each with level, mute, solo, three EQ bands and a filter |
| Limiter | Clip sound window, Master | keeps the sum under a ceiling, on by default |
| Controls | `sound/...` | level, mute and solo of every strip for MIDI, OSC, the timeline and the Dashboard |

## How the sound follows the picture

The sound is not a separate player with its own time. Every frame, NyrexVJ reads the play head of the clip on each layer (position, speed, In and Out point, loop mode, pause, the end of a clip that plays once) and tells the sound where to be.

- **Start and jumps.** When a clip starts, when you scrub, when a loop wraps, when the In or Out point moves, or when the layer jumps to another place, the sound is started again at the right place. A jump is also made when the sound is more than 0.12 seconds off for two frames in a row.
- **Small differences.** A difference below 12 milliseconds is left alone. Above that, the sound plays up to 2 percent faster or slower until it has caught up, which cannot be heard. This is how the sound keeps up with a picture whose clock is a little different from the clock of the sound card.
- **Speed.** The sound follows the clip speed and the layer speed. Faster or slower sound is higher or lower in pitch (like a record), there is no pitch correction.
- **Reverse, pause and the end.** A clip that plays backwards, is paused, stopped or has reached its end is silent. Backwards sound is not built.
- **Hidden layers.** A layer that is bypassed or not drawn is silent. The sound of a layer that is not shown is not played, so use an audio clip when only the sound is wanted.
- **The delay of the output.** NyrexVJ asks the output how long the sound needs to reach the speakers and sends the sound that much earlier. Output delay to make up adds to this, from -500 to 500 milliseconds, for a delay that the program cannot measure, for example Bluetooth speakers or an amplifier with its own delay. Raise it if the sound comes too late and lower it if it comes too early.
- **Loops.** A loop plays without a gap at the seam. A loop shorter than a piece of the sound buffer is handled inside the piece.
- **Preparing.** The file of the clip that is active on a layer is opened in the background as soon as the clip starts, also while the layer is hidden, so showing the layer does not wait for the file.

Everything about the files runs on a worker thread, and the sound card is fed by its own thread. The render thread only reads the play heads and writes a few numbers. It never reads a file and never waits for the sound card. The sound thread takes no lock at all. The few locks between the render thread and the file thread guard small numbers and are never held while a file is opened, read or decoded.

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

## Sound output

| System | How the sound is played |
| --- | --- |
| Linux | PulseAudio or PipeWire through `libpulse-simple`, loaded when it is needed. The list shows the sinks of the system. |
| Windows | WASAPI in shared mode, with the device chosen in the window or the default device. |

Sound output lists the devices. Default output follows the choice of the system. Refresh reads the list again. A device that disappears does not stop the program: the window shows that the output stopped and NyrexVJ tries again every five seconds. The entry Simulated output (no sound device) plays into nothing and runs on the clock of the program, which is how the sound can be checked on a computer without a sound card.

## Sound and the analysis of the music

The sound of the clips and the analysis of the music are two separate paths. The sound of clips is not given to the analysis. If the visuals should react to it, choose an input that listens to the sound output of the computer (System audio) in the Audio window, as described in [More inputs and a mix](manual/manual.en.md#multi-input).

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

## Saving

The mixer is saved in the composition under `audio`, only when something differs from the defaults, so older files load unchanged and older programs ignore the key. The switch, the output and the delay are saved in the settings and not in the project, because they belong to the computer.

## What it does not do

- No backwards sound, no pitch correction and no sound for a layer that is not drawn.
- The sound is not part of recordings or offline renders. A recording of the screen has the sound that the recorder takes from the audio input, as before.
- The mixer is not in the undo history and not shared in a collaboration session.
- The program does not measure the real delay of a device, only what the system reports. A hardware measurement with a microphone or a second channel is part of the manual test M-CA-1 in [TESTING.md](TESTING.md).
