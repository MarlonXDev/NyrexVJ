# Mixxx

NyrexVJ can follow the tempo and the beat of a Mixxx deck, its play state and the crossfader. The decision and the alternatives are in [ADR 0075](adr/0075-mixxx-bridge-over-a-midi-port-as-a-beat-source.md). The beat clock and the other sources are in [SYNC.md](SYNC.md).

Mixxx does not send any of this to the outside by itself. The checked facts (the Mixxx manual and its controller scripting documentation, state of 2026-11-29):

- Mixxx has no MIDI clock output. The blueprint for it is not started, so NyrexVJ does not assume it.
- The stable Mixxx has no Ableton Link ([SYNC.md](SYNC.md), the request is open and unassigned).
- Mixxx can run a controller script that reads controls (`engine.getValue`, `engine.makeConnection`) and sends MIDI (`midi.sendShortMsg`). This is the official way to get deck data out, and it is what the bridge uses.
- A track id, a title or an artist cannot be read by a controller script in a release (the upstream request is open and the patch is not merged), so NyrexVJ gets none.
- The library database of Mixxx is not read. It is not a live interface and nothing here opens it.

## What is followed

Settings, Sync, Mixxx. Optional and off by default. Nothing is opened until Follow Mixxx is on and a MIDI port is chosen.

| Signal | Direction | Provided by | Used for |
| --- | --- | --- | --- |
| Tempo of the deck (`bpm`) | Mixxx to NyrexVJ | script, 0.001 BPM steps | beat clock tempo |
| Position inside the beat (`beat_distance`) | Mixxx to NyrexVJ | script, about every 33 ms while the deck plays | beat clock phase |
| Play (`play`) | Mixxx to NyrexVJ | script, on change | deck choice, modulation source Mixxx playing |
| Track loaded (`track_loaded`) | Mixxx to NyrexVJ | script, on change | deck choice |
| Sync leader (`sync_leader`) | Mixxx to NyrexVJ | script, on change | small preference in the deck choice, shown on the page |
| Cue indicator (`cue_indicator`) | Mixxx to NyrexVJ | script, on change | modulation source Mixxx cue |
| Channel volume (`volume`) and crossfader side (`orientation`) | Mixxx to NyrexVJ | script, on change | deck choice |
| Crossfader (`[Master],crossfader`) | Mixxx to NyrexVJ | script, on change, 14 bit | modulation source Mixxx crossfader, deck choice |
| Anything from NyrexVJ | NyrexVJ to Mixxx | **none** | NyrexVJ sends nothing to Mixxx |

**Not available, and said so on the page:** the position inside the bar (Mixxx has no bar information, so the clock follows the beat and not the bar start), the track id, title and artist, MIDI clock, Ableton Link, the key, the loop state, the waveform and the position in the track.

The three modulation sources Mixxx crossfader (0 to 1), Mixxx playing and Mixxx cue (0 or 1) appear in the list of sources only while Follow Mixxx is on and are 0 while Mixxx is not connected. They follow the deck that NyrexVJ follows.

## Set it up

You need Mixxx 2.4 or newer (the controls `sync_leader` and `[App],num_decks` are new in 2.4.0), a MIDI port that only the two programs use, and the two files in the folder `integrations/mixxx` (in the source and in the download packages, folder Mixxx).

1. Copy `NyrexVJ-Bridge.midi.xml` and `NyrexVJ-Bridge-scripts.js` to the controllers folder of the Mixxx settings directory: Windows `%LOCALAPPDATA%\Mixxx\controllers`, Linux `~/.mixxx/controllers`, macOS `~/Library/Application Support/Mixxx/controllers`.
2. Make a virtual MIDI port. On Windows use a loopback port such as the free loopMIDI and name it `NyrexVJ Bridge`. On Linux the port `Midi Through` exists on most systems, or load `snd-virmidi` for four virtual ports. Do not use the port of your DJ controller: the bridge must not mix with its messages.
3. In Mixxx open Preferences, Controllers, choose the virtual port, pick the mapping NyrexVJ Bridge, tick Enabled and Apply.
4. In NyrexVJ open Settings, Sync, tick Follow Mixxx, choose the same port in MIDI port (Refresh devices if it is not in the list) and choose the deck. The status goes from Waiting for Mixxx to Connected, no deck playing, and to Following when a deck plays.

Mixxx opens the port for input and output and hears its own messages too. The mapping maps no input, so they do nothing.

## The deck

- **Automatic** follows the playing deck that is the most audible. A deck is more audible with a higher channel volume and when the crossfader does not mute its side (decks on the left side are cut when the crossfader goes right, and the other way round; a deck with the orientation center is never cut). A deck that is the sync leader gets a small bonus (0.02), and the deck that is followed stays unless another deck is more than a third louder, so two equal decks do not flicker.
- **Deck 1 to 4** follows that deck whether or not it is audible, and whether or not it plays. The tempo and the beat come only while it plays.
- Decks 1 to 4 are the Mixxx decks `[Channel1]` to `[Channel4]`. Samplers and preview decks are not read.

## Status, loss and return

The page shows Waiting for Mixxx, Connected no deck playing, Following, Lost trying again and Wrong script version, and below it the followed deck, tempo, beat position, transport, track loaded, sync leader, cue, crossfader and counters (messages, ignored, deck changes, reconnects, phase jumps).

- The script sends a heartbeat every second. NyrexVJ accepts nothing from a port before it has seen the heartbeat, so a port that carries other MIDI (a controller, a keyboard) is ignored and counted under Ignored.
- A heartbeat with another version number shows Wrong script version and nothing is accepted. A new bridge version has to be installed on both sides.
- Without a heartbeat for 3 seconds the page shows Lost, trying again, the source is not present, Automatic falls back to the next source and the modulation sources go to 0. NyrexVJ closes and opens the port again every 5 seconds while it is lost (when opening the port fails, the attempts are 1, 2, 4 and up to 15 seconds apart). When the heartbeat is back the next report moves the clock at once.
- The script sends the whole state again every 2 seconds, so a NyrexVJ that starts later or comes back needs no action in Mixxx.
- A deck change, a start of a deck and a jump of more than a quarter of a beat (a loop, a hot cue, a seek) move the clock at once instead of sliding.

## Diagnostics and the setup hint

Under the status line the page shows one line of advice when the counters say what is missing. A pure function (`mixxxSetupHint`) picks it from counters that NyrexVJ keeps anyway. It asks nothing from Mixxx and sends nothing to it.

| What the counters show | Advice |
| --- | --- |
| Could not open the MIDI device, another program may be using it | The port may be gone or open exclusively elsewhere; choose another one |
| The port is open since 3 seconds and nothing arrived | Check in Mixxx that the mapping is enabled on this port and that the script loaded without an error |
| MIDI arrives, but no heartbeat | Another device probably uses the port; choose the port that the mapping sends to |
| A heartbeat with another version number | Install the two files of this NyrexVJ again and reload the controller |
| Lost | The script stopped (Mixxx closed, controller switched off or reloaded, port lost); NyrexVJ keeps trying |
| A fixed deck is chosen, connected for 2.5 seconds, nothing reported for it | The script reads `[App],num_decks` only when it starts; reload the controller after changing the number of decks |
| Connected, no deck loaded, no deck playing, or a deck plays without a tempo | Load a track, start one, or analyze the track (a track without a beat grid reports 0 BPM) |

Settings, Sync, Mixxx also has a block Mixxx diagnostics (closed by default): the messages on the port, the messages that are not control changes, the time since the last message, mean, 95th percentile and maximum of the heartbeat interval and of the phase interval (the last 128 intervals of each, measured when the messages reach NyrexVJ), the decks reported (loaded and playing) and the last 16 status changes with their age.

The button Copy diagnostics puts the same facts on the clipboard as text for a bug report, with the NyrexVJ version, the platform and the result of the hint. The text holds the name of the MIDI port and the text of the last open error, and nothing else about the computer. Nothing is sent anywhere.

## Latency

- The phase message is sent about every 33 ms, so a report can be that old when it is sent; a MIDI loopback port adds well under a millisecond on Linux and a few milliseconds at most on Windows (not measured).
- `beat_distance` is the position of the audio engine of Mixxx. The sound leaves the sound card a little later (the Mixxx audio buffer, as set in its preferences). Use Settings, Sync, Latency to move the picture onto the sound. The right value was not measured with a real Mixxx.
- In the tests with a simulation of the Mixxx script interface the clock followed a new deck after 0.03 s, was locked after 0.13 s and followed a tempo change of 2 BPM within 0.05 BPM after 0.09 s ([PERFORMANCE.md](PERFORMANCE.md)).
- With a real Mixxx 2.4.0 and no sound device the phase moved in steps of about 21.3 ms (above). The delay between the sound card and the picture is still not measured.
- Emulated, not measured with Mixxx: against the truth of the emulator the beat clock was 0.0105 beats off at the median and 0.0110 at the 95th and 99th percentile in the four deck scenario (about 5 ms at 128 BPM). With timer jitter and a jittery transport (`jitter`) it was 0.0099, 0.0145 and 0.0157 beats; with 5 percent of the messages lost and a 4 second blackout (`message_loss`) 0.0083, 0.0198 and 0.0198. These numbers describe NyrexVJ and the emulator together. They say nothing about the delay of a real Mixxx, a real port or the sound card, and no limit was derived from them.

## Fallback

When Mixxx is not connected the clock behaves as before: in Automatic the next source that is present is used (Timecode, Ableton Link, MIDI clock, audio) and finally Manual. A fixed choice of Mixxx shows Searching or Lost and keeps the last tempo. Tap tempo and the BPM field work all the time.

## The protocol (version 1)

All messages are MIDI control changes, only from Mixxx to NyrexVJ.

| Channel | CC | Value |
| --- | ---: | --- |
| 16 | 3 | heartbeat, 64 plus the protocol version (65) |
| 16 | 1, 33 | crossfader, high 7 bits then low 7 bits, 0 left to 16383 right |
| 1 to 4 | 20, 21, 22 | tempo in thousandths of a BPM, 21 bit, the value is taken when CC 22 arrives |
| 1 to 4 | 23, 24 | position inside the beat, 14 bit over 0 to 1, the position is taken when CC 24 arrives |
| 1 to 4 | 25 | flags: 1 playing, 2 loaded, 4 sync leader, 8 cue |
| 1 to 4 | 26 | channel volume, 0 to 127 |
| 1 to 4 | 27 | crossfader side: 0 left, 64 center, 127 right |

A change of the layout means a new version number. NyrexVJ and the script check each other through the heartbeat.

## The emulator and the scenarios

`tests/mixxx/mixxx_sim.js` is an emulator of the script interface of Mixxx (`engine.getValue`, `engine.setValue`, `engine.makeConnection`, `engine.beginTimer`, `engine.stopTimer`, `midi.sendShortMsg`), written from the documentation. It is not Mixxx. Everything it prints or records is labeled emulated.

- **Allow-list.** The script may read `[ChannelN]` with `bpm`, `beat_distance`, `play`, `track_loaded`, `sync_leader`, `cue_indicator`, `volume` and `orientation` (N up to the number of decks of the scenario), `[Master],crossfader` and `[App],num_decks`. A read, a connection or a write of anything else, a deck that does not exist, a function the emulator does not offer (system exclusive messages, for example) or a MIDI message that is not a valid short message ends the run with exit code 3 and the reason, also when the script catches the error itself. The emulator never answers an unknown control with 0, because a script that reads a control that does not exist would then look fine.
- **Scenarios.** `--scenario file.json` runs the real script against a scenario: the number of decks, the start values, a list of events (start, stop, set a value, a beat, a ramp), a seed, a jitter of the timers and a transport model for the MIDI port (delay, jitter, random loss, blackouts). Timers under 20 ms are raised to 20 ms and counted. The same seed gives the same messages.
- **Files.** `tests/mixxx/scenarios/` has eight scenarios: `four_decks`, `pitch_ramp`, `empty_track`, `cue_preview`, `controller_reload`, `steady`, `jitter` and `message_loss`. `tests/data/mixxx/session_<name>.json` is the recording of each. `tests/mixxx/probes/` holds ten small scripts for the emulator itself: eight must be refused, one uses a timer under 20 ms and one is allowed.

## Tests

- `nvj_mixxx_tests`: the tracker (heartbeat gate, version check, the decoding of the 21 and 14 bit values, jumps, stale reports, deck choice with the hysteresis, fixed deck, loss and return), the MIDI input with a simulated port (only control changes, the reconnect times, a lost port), the whole sync system with a recorded session, the priority against the other sources, the cost, and a check that the numbers in the script and in the code are the same.
- `nvj_mixxx_bridge_script` (needs Node.js): runs the script through 18 seconds of a session (two decks, play, cue, a crossfader sweep, a tempo change, the script stopped and started again) and fails when the messages differ from `tests/data/mixxx/bridge_session.json`.
- `nvj_mixxx_scenarios` (needs Node.js): runs the eight scenarios again and fails when a recording differs. `nvj_mixxx_sim_selftest` (needs Node.js, 36 checks): the allow-list refuses the eight forbidden probes with exit code 3 and writes no session, a short timer is raised and counted, the same seed gives the same messages, loss and blackouts do what the scenario says and a broken scenario ends with exit code 2.
- `nvj_mixxx_e2e_tests` (239 checks): plays each recording into the real tracker, input and sync system with a fake port and compares the beat clock with the truth of the emulator: four decks, a tempo ramp, an empty track, a deck in cue preview, a controller reload, a lost middle byte of the tempo, steady and jittery transport, loss. It prints the phase error as p50, p95, p99 and maximum, always as emulated, and sets no limit on it.
- `nvj_mixxx_diag_tests` (177 checks): the hint for every case of the table above, the counters, the intervals with the ring buffer wrapped, the status history, the diagnostics text, and the cost of the counters.
- `nvj_linux_midi_tests` (153 checks): the Mixxx session through the ALSA backend with a fake `libasound` (the 1041 messages decode the same as when fed directly), messages that are not control changes, a port that vanishes and comes back, and the time `poll` spends on reopening a lost port.
- `nvj_compat_tests`: the new settings keys (`settings_v0.81.0.json`) and the files of earlier releases.
- `nvj_mixxx_real_tests` (3,141 checks): the recording of a real Mixxx 2.4.0 (`real_session_mixxx_2_4_0.json`) through the tracker, the input, the sync system and the beat clock with a fake port: the file says what it is, every message is inside the protocol, tempo and transport against the stimuli, the crossfader and volume, the report rates, the staircase of the phase, the phase against a fitted line, loss and return, the diagnostics. It prints the numbers above.
- `nvj_dj_sync_tests` (698 checks): tempo jumps, 40 to 240 BPM, outages with jitter, the whole source ladder, loops with four kinds of peer and StageLinq, in [SYNC.md](SYNC.md). Its Mixxx part is the source ladder.
- `scripts/mixxx_real_session.py`: the run of a real Mixxx above. It is not part of ctest.

## Against a real Mixxx (2.4.0, headless, since 0.111.0)

`scripts/mixxx_real_session.py` runs a real Mixxx with the two files of `integrations/mixxx` and records what it sends, as decided in [ADR 0138](adr/0138-dj-sync-against-real-mixxx-and-link-peers-and-the-sync-cases-that-need-no-third-party-program.md). It needs Linux, a Mixxx 2.4 binary with its libraries (an unpacked package is enough: `--mixxx` or `NVJ_MIXXX_BIN`, and `NVJ_MIXXX_LIBS`, `NVJ_MIXXX_QT_PLUGINS`, `NVJ_MIXXX_RESOURCES` for a private unpack), a C compiler, FFmpeg, `xdotool` and Xvfb. When one of them is missing it prints "not run" with the reason and ends with exit code 77.

```
python3 scripts/mixxx_real_session.py --session-out session.json --report-out report.json
```

What it does: it builds a small library that stands in for PortMidi (the messages of Mixxx go to a text file, and hex lines from another file come in as MIDI input), makes two click tracks of 120 and 128 BPM, starts Xvfb and Mixxx with its own settings folder, the mapping and the script of the bridge enabled for the first port and a test-only mapping (`tests/mixxx/real/NyrexVJ-TestDriver.midi.xml`) on a second port that lets the script press play, move the rate, move the crossfader and the volume, make a deck the sync leader and seek. It plays deck 1 and deck 2, moves the rate to both ends and the middle, jumps the rate, sweeps the crossfader in nine steps, closes Mixxx with a signal, waits, starts it again and plays once more, and checks every step against what arrived. The recording of one run is `tests/data/mixxx/real_session_mixxx_2_4_0.json`; `nvj_mixxx_real_tests` plays it through the tracker, the input, the sync system and the beat clock.

What the run of this change showed (Mixxx 2.4.0 of the Ubuntu package, 24 checks, 0 failed, 3,031 messages, 38.6 s of recording):

- The mapping file and the script load and run in Mixxx 2.4.0 when they are enabled in its settings file for the port. Preferences, Controllers was not looked at.
- Every message is a control change inside the protocol above: 31 different (status, controller) pairs, none outside it, nothing ignored and nothing incompatible in the tracker. Decks 3 and 4 send only the first state (flags 0) and never a phase.
- The heartbeat came every 1000.1 ms at the median (p95 1050.9, maximum 1055.8, 33 intervals). The phase of a playing deck came every 31.9 ms (p95 32.8, maximum 36.8, 843 intervals).
- The tempo of the deck follows the rate: with a rate of -1.0 the 120 BPM track reports 129.6 BPM, with -0.5 it reports 124.8 and with +1.0 it reports 110.4 (a negative value of the rate control makes the deck faster; the run learns that gain at the end of the range before it checks the other steps). A jump from 124.8 to 110.4 BPM was followed by the beat clock within 0.2 BPM after 0.08 s.
- Without a sound device Mixxx reports `beat_distance` in steps of its audio cycle (about 21.3 ms). Two reports in a row therefore differ from the ideal advance at 120 BPM by 0.0216 beats at the median, 0.0228 at the 95th percentile and 0.0247 at most. A straight line through the phase of one deck gave 119.999 BPM against 120.000 reported, and the beat clock stayed within 0.0101 (median), 0.0131 (95th percentile) and 0.0133 (maximum) beats of that line. These numbers describe Mixxx without a sound card and NyrexVJ together; they are not the delay of a sound card.
- After Mixxx was closed the beat clock left Mixxx 0.9 s after the last message and the page showed Lost 2.1 s after it; after the new start the first message came 0.51 s after the process was started, and the clock followed Mixxx again 1.5 s after the deck played.

What it does **not** show: no operating system MIDI port was involved (the stand-in library replaces PortMidi), Mixxx had no sound device, only decks 1 and 2 played, a deck in cue preview, an empty track, a track without a beat grid, a changed number of decks and a lost middle byte of a tempo update were not tried, one Mixxx version was run, and nothing ran on Windows. The test mapping drives Mixxx through its own MIDI input, so a person at the controls was not involved.

## What the emulation showed

All of this is emulated or read from the source. The run against a real Mixxx above did not exercise any of these points ([KNOWN_ISSUES.md](KNOWN_ISSUES.md), KI-46).

- A tempo update is three control changes. When only the middle one (CC 21) is lost, NyrexVJ decodes 123.904 BPM instead of 128.000 until the next complete update or the full state that the script sends every 2 seconds. A lost last one (CC 22) keeps the old tempo.
- The script reads `[App],num_decks` once, when it starts. A change in Mixxx needs a reload of the controller. The setup hint says so.
- A deck in cue preview (play and cue indicator on) is ignored while the crossfader cuts it and while another deck is as loud, but it takes the clock when it is the only deck that runs. Whether it should is a question for the maintainer.
- After the heartbeat came back in `message_loss`, the page was Following again at once and the clock took Mixxx as its source one second later.
- With the ALSA backend the input thread does not notice that a port vanished (`running()` stays true) and does not react to the unsubscribe message. The loss shows only through the missing heartbeat, and the reopen after 5 seconds is what recovers it. `poll` runs on the frame thread and closing the old input waits for the input thread (up to its 20 ms poll time): with a fake `libasound` over 30 cycles that took p50 9.2 ms, p95 15.1 ms and a maximum of 15.1 ms inside one frame, opening 0.04 ms at the median. A real sequencer was not measured.

## What was not tested

- A real Mixxx on Windows, with an operating system MIDI port, with a sound device, in a version other than 2.4.0, and with four decks. A real Mixxx 2.4.0 was run on Linux without a sound device and with a stand-in for the MIDI library (see above). The names `sync_leader`, `beat_distance`, `cue_indicator`, `track_loaded`, `orientation`, `crossfader` and `num_decks` and the behaviour of the controls that the script reads were seen in that run for decks 1 and 2.
- The emulator was written from the same documentation as the script, so a shared misunderstanding would not be found by it. The real run above did not find one for decks 1 and 2 (the mapping loaded, the connections fired, the messages decoded). What stays for a person is that the mapping shows up in Preferences, Controllers and that the page of NyrexVJ goes to Connected through a real port (`M-MIX-1`). The log sheet for it is [templates/mixxx-test-log.md](templates/mixxx-test-log.md); everything that was not run is "nicht ausgeführt" there.
- The loopback ports themselves (loopMIDI on Windows, Midi Through and `snd-virmidi` on Linux) with a real Mixxx on the other end, and the WinMM backend at all ([KNOWN_ISSUES.md](KNOWN_ISSUES.md), KI-4).
- The real delay from the sound card to the picture, a long set, and the load that Mixxx and NyrexVJ put on one computer together.
- Any Mixxx version at all (see above); 2.4 is the oldest the script needs, and a newer version could rename or change a control.
- Four decks, a deck in cue preview, an empty track and a changed number of decks with a real Mixxx; the emulator has them, the real run played decks 1 and 2 only.

## Through the plugin API

Plugin API 1.2 has a sync source that could carry Mixxx too ([PLUGINS.md](PLUGINS.md)). Nothing of that is built: the bridge above is the way Mixxx is read. A Mixxx sync plugin could only report what this channel carries. That is the tempo and the position inside a beat (HAS_TEMPO and, only if it counts beats itself, HAS_BEAT), and the play state (HAS_TRANSPORT) of the followed deck. It has no position inside the bar and no way to set a tempo or to start and stop Mixxx, so it would never set CAN_SET_TEMPO or CAN_SET_TRANSPORT. NyrexVJ sends nothing to Mixxx, with the built-in bridge and with a plugin.
