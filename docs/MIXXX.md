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

## Latency

- The phase message is sent about every 33 ms, so a report can be that old when it is sent; a MIDI loopback port adds well under a millisecond on Linux and a few milliseconds at most on Windows (not measured).
- `beat_distance` is the position of the audio engine of Mixxx. The sound leaves the sound card a little later (the Mixxx audio buffer, as set in its preferences). Use Settings, Sync, Latency to move the picture onto the sound. The right value was not measured with a real Mixxx.
- In the tests with a simulation of the Mixxx script interface the clock followed a new deck after 0.03 s, was locked after 0.13 s and followed a tempo change of 2 BPM within 0.05 BPM after 0.09 s ([PERFORMANCE.md](PERFORMANCE.md)).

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

## Tests

- `nvj_mixxx_tests`: the tracker (heartbeat gate, version check, the decoding of the 21 and 14 bit values, jumps, stale reports, deck choice with the hysteresis, fixed deck, loss and return), the MIDI input with a simulated port (only control changes, the reconnect times, a lost port), the whole sync system with a recorded session, the priority against the other sources, the cost, and a check that the numbers in the script and in the code are the same.
- `tests/mixxx/mixxx_sim.js` is a small simulation of the script interface of Mixxx (`engine.getValue`, `engine.makeConnection`, `engine.beginTimer`, `engine.stopTimer`, `midi.sendShortMsg`) written from the documentation. It runs the real script of the bridge through 18 seconds of a session (two decks, play, cue, a crossfader sweep, a tempo change, the script stopped and started again) and writes the messages. `tests/data/mixxx/bridge_session.json` is that recording, and the CTest `nvj_mixxx_bridge_script` (needs Node.js) runs the script again and fails when the messages differ. `nvj_mixxx_tests` plays the same recording into the sync system.
- `nvj_compat_tests`: the new settings keys (`settings_v0.81.0.json`) and the files of earlier releases.

## What was not tested

- A real Mixxx, on Windows or on Linux. No Mixxx was available where this was built. The script and the mapping file were written from the documentation of the controls and of the scripting functions and run only against the simulation, so a difference between the simulation and Mixxx (the name of a control in a given version, how often a connection fires, the format of the mapping file for a given Mixxx version) would not be found. The first thing to check with a real Mixxx is that the mapping shows up in Preferences, Controllers and that the page of NyrexVJ goes to Connected (`M-MIX-1`).
- The loopback ports themselves (loopMIDI on Windows, Midi Through and `snd-virmidi` on Linux) with a real Mixxx on the other end.
- The real delay from the sound card to the picture, and a long set with tempo changes, loops and hot cues.
- Any Mixxx version at all (see above); 2.4 is the oldest the script needs, and a newer version could rename or change a control.
- A fourth deck (the simulation has two decks; the code is the same for four).

## Through the plugin API

Plugin API 1.2 has a sync source that could carry Mixxx too ([PLUGINS.md](PLUGINS.md)). Nothing of that is built: the bridge above is the way Mixxx is read. A Mixxx sync plugin could only report what this channel carries. That is the tempo and the position inside a beat (HAS_TEMPO and, only if it counts beats itself, HAS_BEAT), and the play state (HAS_TRANSPORT) of the followed deck. It has no position inside the bar and no way to set a tempo or to start and stop Mixxx, so it would never set CAN_SET_TEMPO or CAN_SET_TRANSPORT. NyrexVJ sends nothing to Mixxx, with the built-in bridge and with a plugin.
