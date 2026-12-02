# ADR 0074: Ableton Link as an optional beat source behind the existing beat clock

- **Status:** Accepted for an optional build switch `NYREXVJ_ABLETON_LINK` (off by default, no SDK in the repository, never part of the official releases), a new clock source `Link` (Automatic order: Network, Pro DJ Link, timecode, **Link**, MIDI clock, audio, manual), the settings `linkEnabled`, `linkQuantum`, `linkSendTempo` and `linkStartStop`, and the Link block on the Sync page. **Whether a build that contains Link may be given to other people is a licence question that the maintainer has to decide (open question 1).**
- **Date:** 2026-11-29
- **Owners:** Maintainers (pending assignment)
- **Related:** [SYNC.md](../SYNC.md), [INTERFACES.md](../INTERFACES.md), [DEPENDENCIES.md](../DEPENDENCIES.md), [TESTING.md](../TESTING.md), [ADR 0016](0016-show-sync.md) (the beat clock, "Link or a plug-in for Ableton Link. Not rejected, but Link needs its own library and a licence check"), [ADR 0041](0041-multi-pc-sync.md) ("Ableton Link ... Not built"), [ADR 0050](0050-stagelinq-analysis-first.md) (the same approach for a protocol that needs a decision first)
- **Issue:** [#180](https://github.com/MarlonXDev/NyrexVJ/issues/180)

## Context
- State at main `c89d3b7` (0.78.1) and 0.79.0, as an inventory:
  - **VORHANDEN:** one `BeatClock` that every part of the program reads, with the sources Audio, MIDI clock, timecode, Pro DJ Link and Network, each with a timeout and gains, a fixed order for Automatic and a lock state (`src/core/beat_clock.*`); `SyncObservation` as the one interface for a source; `SyncSystem` that owns the sources (`src/control/sync_system.*`); the pattern for an optional dependency (`NYREXVJ_MESHOPT`, `NYREXVJ_DRACO`) and for a source that is off by default (`djLinkEnabled`); `Engine::paused` as the one play and pause switch of the user.
  - **TEILWEISE:** the idea of Link in two ADRs (0016, 0041), a sentence in [SCENE3D.md](../SCENE3D.md) that the beat of a scene follows "Link".
  - **NICHT GEFUNDEN:** any Link code, a build switch for it, a setting, a place on the Sync page, a test.
  - **NICHT VERIFIZIERT:** a second Link app other than NyrexVJ itself (no Ableton Live or second computer here; Mixxx has no Link in its stable release 2.5.6 of 2026-03-25, the request is open as Launchpad bug 1625050, confirmed, wishlist, unassigned), Windows at run time.
- **The licence of the SDK** (checked in the SDK folder, `LICENSE.md`, version 5.0 beta 3 at commit `8f92524`): GNU General Public License version 2 or later, "If you would like to incorporate Link into a proprietary software application, please contact link-devs@ableton.com". NyrexVJ is MIT. A program that contains Link is a combined work under the GPL. This is why Link is not added to the repository, not fetched by CMake and not linked into the official releases. [DEPENDENCIES.md](../DEPENDENCIES.md) lists it as an optional dependency with this note. The SDK also comes with "Ableton Link Integration Guidelines" for the name and the badge (the name is written in full, "Ableton Link"; the badge is not edited; all assets come from Ableton).
- Not part of this change: any other transport of tempo (OSC, MIDI) and the Network sync between NyrexVJ PCs. Link does not know a track, a song position or a title, so nothing of the DJ show automation can be driven by it.

### Function matrix (before and after)

| Function | Before (0.79.0) | After (0.80.0) | Code |
| --- | --- | --- | --- |
| Link as a source | none | a source `Link` with tempo and the phase inside the bar (the quantum), reported once per frame while at least one peer is connected | `src/core/link_tracker.*`, `SyncSystem::update` |
| Build | no SDK | optional switch `NYREXVJ_ABLETON_LINK` plus `NYREXVJ_ABLETON_LINK_DIR`; without it every Link call is a small no-op and the page says the build has no Link | `cmake/AbletonLink/CMakeLists.txt`, `src/control/link_session.*` |
| Runtime opt-in | none | `linkEnabled`, off by default; the session object is created only when it is turned on | `SyncSystem::configure` |
| Priority | Network, Pro DJ Link, timecode, MIDI clock, audio | Network, Pro DJ Link, timecode, **Link**, MIDI clock, audio | `kAutoOrder` in `beat_clock.cpp` |
| Quantum | none | `linkQuantum`, 1 to 16, default 4 | `LinkTracker::setQuantum` |
| Sending to peers | none | nothing by default; **Send my tempo to Link** (`linkSendTempo`), tempo only | `LinkTracker::takeTempoToSend` |
| Start and stop | none | **Share play and pause** (`linkStartStop`), maps to the existing pause, both ways | `SyncSystem::syncLinkTransport` |
| Status on the page | none | status, peers, tempo, beat in the bar, transport, peers joined and left, tempo changes, phase jumps | `drawSyncLinkSection` |

## Decision
1. **One more source behind the same clock, appended at the end.** `SyncSource::Link` and `SyncMode::Link` come after Network in the enums, so the stored mode names and the numbers of the older sources do not change. The name in the settings is `link`; an older program reads it as Automatic. `kSyncSourceCount` is 7.
2. **The order of Automatic is Network, Pro DJ Link, timecode, Link, MIDI clock, audio.** Network (a master PC of the same show) and Pro DJ Link (the hardware that makes the music) stay above, timecode stays above because it is the only source with an absolute time. Link is above MIDI clock and audio because it carries tempo and phase of a whole session and has no wrong notes. The relative order of all sources that existed is unchanged. A fixed choice of any source still wins over this order.
3. **Link reports only while a peer is connected.** An enabled Link without peers is a clock that runs at its own start tempo and is no information. Reporting it would let Link take over from MIDI clock or audio in Automatic as soon as the box is ticked. So with no peer the page shows "No peers" and the source is not present.
4. **A pure tracker, a thin session.** `LinkTracker` has no SDK in it. It turns a sample (peers, time, tempo, phase, playing) into an observation, counts joins, leaves, tempo changes and phase jumps and decides what to send. `LinkSession` is the small interface to the SDK (`setEnabled`, `setStartStopSync`, `sample`, `requestTempo`, `requestPlaying`) with one implementation in `link_session.cpp` that is compiled only with the SDK. The tests drive the tracker and the whole `SyncSystem` with a simulated session, and the real SDK is used by the same test file when it is built with it.
5. **The sample is taken on the main thread once per frame** with `captureAppSessionState()` and the SDK's own clock, so the render thread never waits for the network. The SDK's own threads do the discovery and the measurement. The session object is created when Link is first turned on and kept until the program ends, so turning Link off and on does not stop and start a thread.
6. **The phase.** The observation carries the phase inside the quantum (`phaseAtTime`) with the quantum as the length of the bar, so the clock sets the bar start exactly like it does for Pro DJ Link. With Align to the bar start off the length is one beat. The first observation after a join, after a change of the quantum and after a jump of more than a quarter of a beat is marked as a jump, so the clock moves at once and does not slide for seconds.
7. **Nothing is sent by default.** Turning Link on only listens and takes part in the session; the session sees a peer, but no tempo, no beat position and no start or stop comes from NyrexVJ. Two settings send, both off by default, both written next to a tooltip that says so.
8. **Send my tempo** shares the tempo of the beat clock once when it is turned on and again every time the local tempo changes by 0.1 BPM or more, at most twice a second. It never sends while Link is the active source or the chosen mode (so Link cannot be fed its own tempo back), it does not send when the session already has the tempo, and a tempo change that comes from a peer is not answered until the local tempo changes again (two NyrexVJ with this option on cannot fight). The beat position of the peers is never requested. Because Automatic prefers Link as soon as a peer is connected, a PC that is meant to be the tempo master uses a fixed source (Manual, MIDI clock, audio, Pro DJ Link) and this option.
9. **Share play and pause** enables the start and stop synchronisation of the SDK and maps it to `Engine::paused`, the pause of the Play and Pause buttons, in both directions. Only a change counts, never a state: a peer that is already playing when NyrexVJ joins does not change anything, a local pause is sent once, and what came from the session is not sent back. Peers that did not turn on start and stop synchronisation do not take part (that is a rule of Link).
10. **No song position, no track.** Link has no such thing and the DJ show automation gets only what the beat clock already gives it (tempo and beat).
11. **Settings.** `linkEnabled` false, `linkQuantum` 4, `linkSendTempo` false, `linkStartStop` false. They are clamped when read. A file from 0.79.0 or older loads with these defaults (the frozen files of 0.50.0, 0.64.0 and 0.79.0 are loaded by the test), and the writer is compared with the new frozen file `settings_v0.80.0.json`.
12. **The offline render does not use Link.** It sets the clock to Manual as before.
13. **The page.** A block "Ableton Link" on Settings, Sync with the checkbox, the quantum, the two sending options (each with a tooltip), and the status. In a build without the SDK the checkbox is disabled and a line says that the build has none and why. The name is always written in full. Fifteen texts are new in all seven languages, one existing tooltip was extended by the order of the sources.
14. **The build.** `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<folder of the SDK>`. The folder is a clone of `https://github.com/Ableton/link` made with `--recurse-submodules` (the SDK needs the asio submodule). A wrong folder stops CMake with a message that says what is missing and that a binary with Link is GPL. The SDK's own CMake file is included from a small subdirectory so its policy and C++ standard settings do not reach the rest of the project.

## Alternatives considered
- **Vendor the SDK or fetch it by CMake.** Rejected: it would put GPL code into the source tree of an MIT project and into every build.
- **Write our own implementation of the Link protocol.** Rejected: it is a protocol with a measurement service and a session merge that only the SDK is tested against, and it would still be a copy of someone else's design.
- **Link as a plug-in.** A plug-in is a library that the program loads into its own process ([PLUGINS.md](../PLUGINS.md)), and it is made for modulation sources and picture sources, not for a beat source. It would keep the SDK out of the NyrexVJ files, but whether loading a GPL library into the program makes the whole a combined work is the same licence question again, and it would be a larger change for one source.
- **A separate small program that speaks Link and sends MIDI clock.** It keeps the GPL code out of NyrexVJ completely and works today with the existing MIDI clock source, at the price of a second program, a MIDI port between the two and the tempo and the phase of MIDI clock (a phase only after a Start). Not built here; it is the answer if the maintainer wants no GPL in any build (open question 2).
- **Report Link even when no peer is connected.** Rejected (decision 3).
- **Send the tempo always while Link is on.** Rejected: "nothing is sent by default" is a requirement, and the VJ program must not become a tempo master by accident.
- **Force the beat position of the peers.** Rejected: it breaks the music of every other app and has no use for pictures.
- **Put Link above timecode.** Rejected: timecode is an absolute position for cues; a show that has timecode should keep it.

## Measured
All values come from a shared machine with two processor cores and a software OpenGL renderer.
- **Unit tests:** `nvj_link_tests` (names and order of the sources, the tracker with generated timelines, the whole `SyncSystem` with a simulated session, the priority against the other sources, peers that leave and come back, the tempo and the transport sending with the loop checks, the cost).
- **Real SDK, two instances in one process** (SDK 5.0 beta 3, and the small adapter also compiled and run against 4.1.1): the peers found each other after 0.05 s in two runs and 0.55 s in one, a tempo change was seen by the other instance after 0.05 s, a start after 0.05 s, the phase of the two instances differed by 0.00001 beats over 50 samples at 133 BPM, a destroyed peer was gone at the first sample after it was destroyed (the SDK sends a goodbye message when it shuts down). When the sessions of two instances met, the tempo of the second one (100) won over the first (120), so a peer cannot count on keeping its own tempo.
- **Follow:** with a simulated session the clock was locked within 5 seconds of a join and the phase error was below 0.03 beats, it followed a tempo change from 127 to 119.5 BPM, followed a jump of 1.7 beats within half a second, kept 0 requests to the session in the default configuration and in 20 seconds of Automatic with sending on.
- **Cost:** `LinkSession::sample()` of the real SDK 0.15 to 0.18 microseconds per call. One step of the sync system with a simulated session: see [PERFORMANCE.md](../PERFORMANCE.md).
- **Compatibility test:** `nvj_compat_tests` has 175 checks with the new frozen settings file and the load of the files of 0.50.0, 0.64.0 and 0.79.0.
- **A build without the SDK** is the build of the CI and of this repository (`NYREXVJ_ABLETON_LINK` is off); a build with the SDK (4.1.1 and 5.0 beta 3 for the adapter, 5.0 beta 3 for the whole program and its tests) was made on Linux with GCC 13 in a separate folder.

## Not tested
Ableton Live or any other Link app as the second peer (Mixxx cannot be one, it has no Link), two computers on a real network (switch, Wi-Fi, firewall that blocks multicast), a peer that disappears without saying goodbye (the SDK drops it after 5 seconds, the value comes from its source and was not measured), Windows at run time and with MSVC (the SDK is built there by its own CMake file, NyrexVJ with it was not), a long session with a tempo ramp from a real DJ, the quantum of another app that differs from ours, and the Link badge or the wording of the guidelines. The manual test `M-LNK-1` lists what is open.

## Consequences
- The official builds and every build without the switch are the same as before. The only visible change is the new block on the Sync page and the extra mode in the list of clock sources.
- A build with Link is a GPL build. Whoever builds it and passes it on has to follow the GPL (open question 1).
- A show with Link and a DJ who changes the tempo gets that tempo into the clock in about 50 ms, which is the granularity of the SDK.
- The Link session shows this PC to every Link app in the network once Link is on. The tooltip and the line below the block say so.

## Open questions
1. **Licence and approval:** may a build that contains the Link SDK be handed to other people? The code in the repository is MIT and stays so; the build switch is the only thing that links the SDK. Options: keep it as a build-it-yourself feature (what this change does), ask Ableton for a licence, or move Link to a plug-in (question 2). The maintainer decides; until then no release contains Link.
2. Should Link live outside the program, as a plug-in or as a separate small program that sends MIDI clock, so that an official build can offer it without the GPL reaching the program?
3. Should CI build the program with the SDK once (a manual workflow) so that the Link code cannot rot unseen?
4. Should the quantum follow the Beats per bar of the show instead of its own setting?
5. Should a peer that sends tempo also be able to move the beat (a "Re-sync to Link" button that asks the session for a bar start)? It changes the music of the others and is left out.
6. Should the start and stop be offered in one direction only (follow, never send)?
7. Which numbers does the maintainer want as thresholds for `M-LNK-1` (the time to follow a tempo change of a real peer, the phase error against a second computer, the time until a lost network is noticed)?

## Addendum at 0.103.0
Since 0.103.0 the sync plugin API ([ADR 0097](0097-plugin-api-1-2-sync-providers-and-typed-parameters.md)) gives a second way to attach Link in the future: an MIT adapter plugin without Link code that talks over a local connection to a separate GPL bridge program. It is not built. The Link SDK still never enters the repository, the release files or the NyrexVJ process, and no statement about the compatibility of the licences is made. The tracker of this ADR (`link_tracker.*`) is now shared with the plugin source.
