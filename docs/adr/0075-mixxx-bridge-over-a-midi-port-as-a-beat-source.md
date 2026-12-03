# ADR 0075: Mixxx as a beat source through a controller script and a MIDI port

- **Status:** Accepted for the source `Mixxx` (Automatic order: Network, Pro DJ Link, **Mixxx**, timecode, Ableton Link, MIDI clock, audio, manual), the bridge files in `integrations/mixxx`, the settings `mixxxEnabled`, `mixxxDevice` and `mixxxDeck`, the three modulation sources and the Mixxx block on the Sync page. Everything is off by default and nothing is sent to Mixxx. **Whether commands to Mixxx, track metadata and a protocol with the position inside the bar are wanted is open (questions 1 to 3).**
- **Date:** 2026-11-29
- **Owners:** Maintainers (pending assignment)
- **Related:** [MIXXX.md](../MIXXX.md), [SYNC.md](../SYNC.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md), [ADR 0016](0016-show-sync.md) (the beat clock), [ADR 0074](0074-optional-ableton-link-beat-source.md) (Ableton Link, which Mixxx does not have), [ADR 0050](0050-stagelinq-analysis-first.md) (the DJ show automation that Mixxx cannot drive with a track id)
- **Issue:** [#182](https://github.com/MarlonXDev/NyrexVJ/issues/182)

## Context
- State at main `01708c8` (0.79.0) with Ableton Link (#181, 0.80.0) underneath, as an inventory:
  - **VORHANDEN:** one `BeatClock` with sources, a fixed order for Automatic, timeouts, gains and a lock state; `SyncObservation` as the one interface for a source; `SyncSystem` that owns the sources; a MIDI input class with a device list and a start/stop/drain interface that the tests replace with a fake (`src/control/midi_input.hpp`); the pattern of a pure tracker with a thin input around it (`LinkTracker`, `MidiClockTracker`); the modulation source list with the audio sources.
  - **TEILWEISE:** nothing of Mixxx. The words "Mixxx has no Link" in ADR 0074 and SYNC.md are the only mention.
  - **NICHT GEFUNDEN:** any Mixxx code, setting, document, mapping file or test; a second MIDI input that is not the control surface; a deck choice, a reconnect and a status per signal for a DJ program.
  - **NICHT VERIFIZIERT:** a real Mixxx on Windows or Linux (none was available, and there is no MIDI sequencer device in the build environment).
- **What Mixxx offers** (the Mixxx manual, its control list and the controller scripting pages, read on 2026-11-29; the latest stable release known here is 2.5.6 of 2026-03-25):
  - Controller scripts (JavaScript) can read every control with `engine.getValue` and `engine.makeConnection`, set timers with `engine.beginTimer` and send MIDI with `midi.sendShortMsg`. This is the official way to get deck data out.
  - The controls used: `[ChannelN],bpm`, `beat_distance` (0 to 1), `play`, `track_loaded` (2.1.0), `sync_leader` (2.4.0), `cue_indicator` (2.0.0), `volume`, `orientation` (0 left, 1 center, 2 right), `[Master],crossfader` (-1 to 1) and `[App],num_decks` (2.4.0, replaces `[Master],num_decks`).
  - **No MIDI clock output.** The blueprint "MIDI beat/tempo clock output" is not started. It must not be assumed.
  - **No Ableton Link** in a stable release (Launchpad bug 1625050, open, wishlist).
  - **No track id, title or artist** for a controller script in a release (upstream issue 6898 is open and the patch is not merged).
  - The library database is a file of Mixxx. The prompt rules out reading it as a live interface, and nothing here opens it.
- Not part of this change: StageLinq (a separate decision, [ADR 0050](0050-stagelinq-analysis-first.md)), a plug-in for Mixxx, anything that sends to Mixxx.

### Function matrix (before and after)

| Function | Before (0.80.0) | After (0.81.0) | Code |
| --- | --- | --- | --- |
| Deck tempo and beat of Mixxx | none (only the audio analysis could guess the tempo of what Mixxx plays) | a source `Mixxx` with the tempo and the position inside the beat of the followed deck | `src/core/mixxx_bridge.*`, `SyncSystem::update` |
| How the data gets out of Mixxx | none | a controller script and a mapping file that send MIDI control changes to a port | `integrations/mixxx/*` |
| A second MIDI port | none | `MixxxInput` with its own port, off until the setting is on and a port is chosen | `src/control/mixxx_input.*` |
| Deck choice | none | Automatic (the most audible playing deck, with a hysteresis) or deck 1 to 4 | `MixxxTracker::chooseDeck` |
| Reconnect | none | heartbeat, loss after 3 seconds, the port is opened again, version check | `MixxxTracker::update`, `MixxxInput::poll` |
| Modulation | no Mixxx sources | Mixxx crossfader, Mixxx playing, Mixxx cue | `src/core/composition.*`, `src/render/engine.*` |
| Priority | Network, Pro DJ Link, timecode, Link, MIDI clock, audio | Network, Pro DJ Link, **Mixxx**, timecode, Link, MIDI clock, audio | `kAutoOrder` in `beat_clock.cpp` |
| Commands to Mixxx | none | none (nothing in the code can send to the port) | `MidiInput` has no send function |
| Track id, title, artist | none | none, and said so on the page | not provided by Mixxx |

## Decision
1. **A controller script and a MIDI port, not a file or a database.** Mixxx runs the script inside itself, so nothing outside of Mixxx has to be installed except the two files. The script only reads controls and only sends control changes. NyrexVJ reads the port with the MIDI input class it already has.
2. **Protocol version 1** is a fixed set of control changes ([MIXXX.md](../MIXXX.md)): channel 16 for the whole of Mixxx (heartbeat CC 3 with the value 64 plus the version, the crossfader in 14 bit on CC 1 and 33), channels 1 to 4 for the decks (tempo in thousandths of a BPM in 21 bit on CC 20 to 22, the position in the beat in 14 bit on CC 23 and 24, flags on CC 25, volume on CC 26, crossfader side on CC 27). A value is taken when its last part arrives, so a half-written number is never used. A change of the layout is a new version number, and a heartbeat with another number shows "Wrong script version" and nothing is accepted.
3. **A heartbeat before anything.** NyrexVJ accepts no message of a port before it has seen the heartbeat, so a port that carries a controller or a keyboard cannot move the clock. Without a heartbeat for 3 seconds the source is lost, the status says so and Automatic falls back. The script repeats the full state every 2 seconds so that a late or returning NyrexVJ needs no action.
4. **One source behind the same clock, appended at the end of the enums.** `SyncSource::Mixxx` is 7 and `SyncMode::Mixxx` follows Link, so the stored names and numbers of the older sources do not change. The name in the settings is `mixxx`; an older program reads it as Automatic. `kSyncSourceCount` is 8. The tuning is `{timeout 1.0 s, phase gain 0.4, tempo gain 0.8}`.
5. **Mixxx sits above timecode in Automatic.** Network and Pro DJ Link stay on top (a master PC of the show and the hardware that makes the music). Mixxx is the program that makes the music, with the tempo of the track that is heard, and it has nothing to do with an absolute time. A show that also has timecode and Mixxx plays the music from Mixxx, so Mixxx is above Timecode; a show that wants timecode first fixes Timecode as the source. This differs from Link, which is below timecode because it has no connection to the music that is played. The order of the other sources is unchanged.
6. **The position inside the beat, not inside the bar.** Mixxx has no bar information, so an observation has modulus 1. NyrexVJ moves the beat into the integer beat that the clock is in already (`beat += round(clock.beat() - beat)`), so the bar start of the clock is not touched and the position inside the beat is followed. A report is a jump at the first report after a start, a deck change, a return from loss, a gap of more than half a second and a step of more than a quarter of a beat.
7. **The deck.** Automatic takes the playing deck with the highest weight, `volume/127 times the crossfader gain` (a deck on a side that is cut by the crossfader has a gain below 1, center is never cut) plus 0.02 for the sync leader. The followed deck stays while its weight is at least 75 percent of the best one. A fixed deck is followed whether or not it plays; the tempo and the beat come only while it plays and has a tempo from 40 to 240 BPM.
8. **The modulation sources** Mixxx crossfader, Mixxx playing and Mixxx cue come after the audio sources in the list (the order of the older ones is unchanged), appear in the list only with Follow Mixxx on, and are 0 when Mixxx is not connected and in the offline render.
9. **Nothing is sent to Mixxx.** `MidiInput` has no function to send, and the new classes have none either. A command to Mixxx would need a second direction and its own opt-in; nothing needs it yet (open question 1).
10. **The port is opened only when it is asked for.** `mixxxEnabled` is false by default, and a port is opened only with a chosen device. Opening fails softly: the page shows the error and the attempts are 1, 2, 4 up to 15 seconds apart. A port that is lost for more than 5 seconds is closed and opened again.
11. **Settings.** `mixxxEnabled` false, `mixxxDevice` empty, `mixxxDeck` 0 (0 to 4, clamped when read). A file of 0.80.0 or older loads with these defaults (the frozen files of 0.50.0, 0.64.0, 0.79.0 and 0.80.0 are loaded by the test), and the writer is compared with the new frozen file `settings_v0.81.0.json`.
12. **The offline render does not use Mixxx.** It sets the clock to Manual as before and the Mixxx signals are 0.
13. **The files.** `integrations/mixxx/NyrexVJ-Bridge.midi.xml`, `NyrexVJ-Bridge-scripts.js` and a short README are in the source and in both download packages (folder Mixxx). The script is plain ES5 so that it runs in the script engine of every Mixxx 2.x.
14. **The page.** A block "Mixxx" on Settings, Sync (checkbox, MIDI port with Refresh devices, deck, status, the followed deck, counters and one line that says what Mixxx does not give). Twenty-three texts are new in all seven languages, and one existing tooltip got the new order of the sources.

## Alternatives considered
- **MIDI clock from Mixxx.** Not possible: Mixxx has no MIDI clock output, and the existing MIDI clock source would give a tempo and no deck, no play state and no crossfader.
- **Ableton Link.** Mixxx has none in a stable release.
- **Read the Mixxx database file.** Not a live interface, and the prompt rules it out.
- **Audio analysis only.** It exists (the Audio source), and works without Mixxx, but it guesses the tempo from the sound, knows nothing about decks and cannot tell a crossfader from a break.
- **OSC or another network message from the script.** Not checked whether a controller script can open a network connection. The documented output of a controller script is MIDI, so that is the route taken.
- **System exclusive messages.** They could carry a track title later. Control changes are enough for the numbers of version 1 and are smaller to decode. A later version can add sysex when Mixxx gives scripts the metadata (open question 3).
- **The control surface MIDI port.** Rejected: the bridge must not mix with the messages of the controller of the person, and a MIDI map would see the bridge as controls.
- **Opening every MIDI port and looking for the heartbeat.** Rejected: it would open ports the person did not choose, and a device that must not be opened twice would break.

## Measured
All values come from a shared machine with two processor cores and a software OpenGL renderer, with a simulation of the Mixxx script interface and a fake MIDI port.
- **Unit tests:** `nvj_mixxx_tests`, 333 checks (names, the numbers of the script against the code, the heartbeat gate, the version check, the decoding, jumps, stale reports, tempo range, the deck choice with the hysteresis, a fixed deck, loss and return, the signals, the port with a fake device and its reconnect times, the whole sync system with the recorded session, the priority, off by default, the timings and the cost).
- **The recorded session:** `tests/data/mixxx/bridge_session.json` holds 1,041 messages that the real script of the bridge produced in the simulation over 18 seconds. `nvj_mixxx_bridge_script` produces them again and compares.
- **Follow:** after a deck starts, the tracker reports after 0.01 s, the clock takes Mixxx as its source after 0.03 s and is locked after 0.13 s; a tempo change from 128 to 130 BPM is followed within 0.05 BPM after 0.09 s; the worst phase error while following was 0.012 beats; the source is reported lost 3.01 s after the last heartbeat, the page is connected again 0.01 s after the script comes back and the clock is locked 0.13 s after the next play.
- **Cost:** the tracker needs 0.08 to 0.09 microseconds for a round of 8 messages, one step of the sync system 0.06 microseconds with Mixxx off and 0.08 to 0.09 with Mixxx on (three runs), see [PERFORMANCE.md](../PERFORMANCE.md).
- **Compatibility test:** `nvj_compat_tests` has 184 checks with the new frozen settings file and the load of the files of 0.50.0, 0.64.0, 0.79.0 and 0.80.0.

## Not tested
A real Mixxx on Windows and on Linux (the script and the mapping file are written from the documentation and run only against a simulation that was written from the same documentation, so a shared misunderstanding would not be found, for example the exact format of the mapping file for a given Mixxx version, how often a connection fires, the name of a control in a given version), the loopback ports (loopMIDI, Midi Through, `snd-virmidi`) with a real Mixxx on the other end, the delay between the sound card and the picture, a long set, a third and fourth deck in a real Mixxx, Mixxx 2.3 and older, Windows at run time of NyrexVJ.

## Consequences
- The official builds are the same as before except for the new block on the Sync page, the new mode in the list of clock sources, the three modulation sources while Follow Mixxx is on and the new folder Mixxx in the download packages.
- Mixxx is above timecode in Automatic, but only while a heartbeat is there and a deck plays. A show that depends on timecode should fix Timecode as its source.
- The person has to install two files in Mixxx and make a virtual MIDI port. That is the price for not needing anything from Mixxx that it does not have.

## Open questions
1. **Commands to Mixxx** (load a track, set the sync leader, start a deck from NyrexVJ): nothing in the code can send to Mixxx today. If wanted, it needs a second direction on the port, its own opt-in and a list of the controls that may be set. Wanted at all?
2. **Bar information.** Mixxx has none for scripts. Should NyrexVJ offer a "this is beat one" button for the Mixxx source (a manual bar start), or is Resync enough?
3. **Track metadata.** When Mixxx gives scripts the track id, title and artist (upstream issue 6898), the bridge can send it with system exclusive messages in protocol version 2 and the DJ show automation could use it. Until then none is available.
4. **Mixxx MIDI clock.** When Mixxx gets a MIDI clock output, the existing MIDI clock source could follow it without a bridge, but it would still have no deck, play state or crossfader. Keep the bridge then?
5. **Samplers and preview decks** are not read. Is that right?
6. **Thresholds for `M-MIX-1`:** which numbers does the maintainer want for the delay between sound and picture with a real Mixxx, for the time until a lost script is noticed and for the time to follow a tempo change?
7. **Mixxx versions.** The script needs 2.4 for `sync_leader` and `[App],num_decks`. Should it also run on 2.3 (a fallback to `[Master],num_decks` exists, `sync_leader` does not)?

## Addendum at 0.103.0
Since 0.103.0 a Mixxx source could also be written as a sync plugin ([ADR 0097](0097-plugin-api-1-2-sync-providers-and-typed-parameters.md)). It would carry only what the MIDI channel of this ADR carries (tempo, position inside the beat, play state) and could set nothing back. No such plugin is built; the bridge of this ADR stays the way Mixxx is read.

## Addendum: checks without a real Mixxx, a setup hint and diagnostics
The decision of this ADR is unchanged. This addendum records what was added after it and what is still not known, because the bridge has still never run with a real Mixxx ([KNOWN_ISSUES.md](../KNOWN_ISSUES.md), KI-46).

- **The emulator has an allow-list.** `tests/mixxx/mixxx_sim.js` used to answer every control with 0. A script that read a control that does not exist would have looked fine. Now the emulator accepts a read, a connection or a write only for the controls the bridge uses (`bpm`, `beat_distance`, `play`, `track_loaded`, `sync_leader`, `cue_indicator`, `volume`, `orientation` of the decks that exist, `[Master],crossfader`, `[App],num_decks`) and ends the run with exit code 3 for anything else, also when the script catches the error. A short timer is raised to 20 ms and counted. Ten probe scripts and a self test keep this honest.
- **Scenarios with fixed seeds.** Eight scenarios (four decks, a tempo ramp, an empty track, a deck in cue preview, a controller reload, steady, jitter and loss) run the real script through a transport model with delay, jitter, random loss and blackouts. Their recordings are test data. They are played into the real tracker, the MIDI input and the sync system, and once through the ALSA backend with a fake library. The phase error is printed as p50, p95 and p99 and always labeled emulated. No limit was derived from it, because it describes the emulator and NyrexVJ together and not Mixxx.
- **The setup hint is a pure function of counters.** `mixxxSetupHint` reads only counters that NyrexVJ keeps (messages on the port, messages that are not control changes, the heartbeat, the status, the decks reported, loaded and playing). It asks nothing from Mixxx, so the bridge stays one way. The Sync page shows one line of advice and a closed block with the counters, the intervals and the last 16 status changes. A button copies them as text for a bug report; the text contains the name of the MIDI port.
- **The hardware test is split.** `M-MIX-1` is now the test for Windows with loopMIDI, `M-MIX-2` the one for Linux with Midi Through or `snd-virmidi`, `M-MIX-3` covers four decks, the cue preview deck, an empty track and a tempo ramp, `M-MIX-4` the delay, the jitter under load and the diagnostics export, and a log sheet ([../templates/mixxx-test-log.md](../templates/mixxx-test-log.md)) lists the steps, including deck 3 and 4, the cue preview deck, a tempo ramp, the diagnostics export under jitter, the delay and the load. Nothing on it is marked as run.
- **Mixxx was not installed.** The system offers only 2.4.0 as a package. There is no sound device and no MIDI port of its own in the build environment, and whether Mixxx can run controller scripts without a sound device was not tried. The package was unpacked for reading only: the control names are in it and its shipped scripts read `[App],num_decks`. That is static evidence for the names and nothing about the behavior.

### What the emulation showed
- A tempo update is three control changes. When only CC 21 is lost the tempo decodes to 123.904 BPM instead of 128.000 until the next complete update or the full state every 2 seconds.
- The deck count is read once, at the start of the script.
- A deck in cue preview takes the clock when it is the only deck that runs.
- With the ALSA backend a vanished port is noticed only through the missing heartbeat, and reopening the port on the frame thread waits for the input thread (p50 9.2 ms, p95 15.1 ms with a fake library).

### Open questions
8. **The cue preview deck.** Should a deck in cue preview (play and cue indicator on) never lead the clock, even when it is the only deck that runs?
9. **Tempo in one message.** Should protocol version 2 carry the tempo so that a lost control change cannot decode to a wrong value?
10. **Closing the port.** `MixxxInput::poll` closes and opens the port on the frame thread. Should the closing move off that thread, or is up to 20 ms once every 5 seconds of loss acceptable?
