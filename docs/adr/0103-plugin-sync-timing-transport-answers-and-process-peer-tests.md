# ADR 0103: Plugin sync timing, transport answers and tests against a process peer

- **Status:** Accepted for the changes and their tests. **Not claimed:** any real Ableton Link, Mixxx, DAW or hardware peer through a sync plugin, a second computer, a network with real delay and loss, a sync plugin used by hand on Windows, and the peer tests on Windows (they are not built there). `KI-41` and the manual test `M-PLG-1` stay open.
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0097](0097-plugin-api-1-2-sync-providers-and-typed-parameters.md), [ADR 0085](0085-optional-plugin-worker-process.md), [PLUGINS.md](../PLUGINS.md), [SYNC.md](../SYNC.md), [TESTING.md](../TESTING.md)

## Context
State at main `2e4e876` (0.103.0). The API 1.2 sync provider (ADR 0097) was not redeveloped here. The task was to run it against a peer with a clock of its own, to test tempo, phase and transport in both directions, a peer that leaves and returns, drift, the process boundary and old plugins, and to fix what that shows.

ADR 0097 marks *Time stamps and latency* as *Done*, and its *Measured* section reports a best phase error of 0.004 beats. Reading the code showed that both statements were weaker than they sounded. The plugin tests fed the clock with a peer that advanced by the frame time of the host, answered at once and reported a receive time of zero, and the process tests took the smallest of 60 errors against a reference that used the receive time while the program did not. So every number came from a case where the age and the receive time were zero.

## Findings
Each point was first reproduced with a failing test (V1 to V5 and V9 in `nvj_plugin_sync_tests` with a simulated clock, V6 with a plugin process that aborts inside the call), and only then changed.

| | Suspicion | Result before the change | Decision |
| --- | --- | --- | --- |
| V1 | `age` does not move the phase | **Confirmed.** Age 0.1 s at 124 BPM: phase error p95 0.2155 beats. Age 0.5 s: 1.0422 beats. | Fixed |
| V2 | the receive time is read and dropped | **Confirmed.** Updates every 40 ms: p95 0.0497 beats. A peer that runs 0.1 % fast or slow: p95 0.0089 beats. | Fixed |
| V3 | frozen data is reported as fresh | **Confirmed.** 0.9 s without new data: the clock fell behind by up to 0.4689 beats (it ran at about three quarters of the tempo). | Fixed |
| V4 | the fallback takes longer than 2 s | **Confirmed for data that stops changing: 2.500 s.** An offline status and a plugin without any answer already took 1.500 s. | Fixed, 1.5 s for all three |
| V5 | a pause and a play before the answer end in the wrong state | **Confirmed.** The second command was not sent and the late answer to the first one paused the clock: the host stayed paused after a play and the peer stayed paused. | Fixed |
| V6 | a request is lost with a failed call | **Confirmed with a process peer.** A tempo request that was inside a call that crashed the plugin process never reached the peer. The tempo of the clock came back after the outage through the reset of the tracker, the play state did not. | Fixed |
| V7 | a counter that moves with frozen data passes as alive | **Real, kept.** A test shows the source still present after 10 s of the same beat. | Documented limit |
| V8 | the play state follows the plugin while another source leads the clock | **By design, as with Ableton Link, and only with Share play and pause on.** A test pins it. | Documented |
| V9 | `HAS_TRANSPORT` missing for a moment stops the show | **Confirmed.** 80 ms without the flag paused the host. | Fixed |
| V10 | *alone* is documented as driving the clock | **A wrong sentence, not wrong code.** *Alone* never takes the clock over (as Link without a peer), and `testAloneNeverTakesOver` already pins that. | Docs corrected |

## Decision
1. **The age reaches the clock.** `LinkSample` gets `age` (default 0). `LinkTracker::takeObservation` hands it to `BeatClock::report`, which already knew how to project with it. Ableton Link never sets it, so that path is bit for bit as before. `PluginSyncSession::sample` reports the age of the plugin (limited to 1 s) plus the time since NyrexVJ received the update. The receive time is used only when it lies between 0 and 2 s before now, otherwise the moment the session first saw the update counts, so a provider that cannot give it (or a clock that does not match) costs nothing.
2. **Frozen data is extrapolated, then dropped.** The same age that fixes V1 also covers V3: data that stops changing keeps a growing age, so the clock keeps running at its tempo, and after 1 s the session reports nothing (unchanged). The presence timer of the clock counts from the time the data was true, which gives the 1.5 s fallback of V4 without a new constant.
3. **The transport answer.** `LinkTracker::setAcknowledgedTransport` (only the plugin tracker turns it on) remembers the command that NyrexVJ sent. While it waits, a change reported by the plugin that does not match the command is ignored, a new local action is sent even if it equals the last reported state, and after 2 s the wait is dropped. `LinkSample::transportUnknown` (default false, set by the plugin session when `HAS_TRANSPORT` is not set) keeps the last play state instead of reading a missing flag as a stop.
4. **Requests survive a process crash.** When a call through a worker process fails, `SyncChannel::restoreRequest` puts the tempo and the play state of that call back, unless a newer one is waiting, and takes them out of the *sent* counters. In the program itself a failed call fails the plugin for the session, so nothing changes there.
5. **A plugin of an older API as a sync source** is refused with the kind of its source in the text (`the source pulse is a modulation source, but a sync source is needed here`) and with the source name when it does not exist. Older plugins run next to an active sync plugin as before; a test checks that, in the program and in a process of its own.
6. **Tests.**
   - `nvj_plugin_sync_tests`: a simulated peer with its own clock and a seeded generator (data age, receive time, 100 Hz with jitter against 60 frames a second, frozen data, fallback time for three causes, return after silence, a peer 0.1 % fast and slow, tempo steps, a pause and a play before the answer, a flag that drops for a moment) and checks on the session, the tracker and the request channel. They take milliseconds and are deterministic.
   - `nvj_plugin_peer_tests` (Linux only, `RUN_SERIAL`, 120 s limit, exit code 77 is *skipped*): `peer_sim` is a program with its own steady clock that sends versioned UDP datagrams over `127.0.0.1` to `net_sync_plugin`, a plugin that never blocks. The peer can lose, delay and double datagrams with a seed (a different delay for each datagram means they can arrive out of order), can be told to run a little fast or slow, and answers a request late. The tests do not use the rate option yet; a peer that runs fast or slow is covered by the simulated clock only. The test stops it (`SIGSTOP`, `SIGCONT`), kills it and starts another, kills the plugin process, and compares the clock with the peer's own timeline. Every case runs in the program and in a process of its own. Before the cases a probe of the scheduler decides: when the lateness of a 5 ms sleep is too high the run is *skipped* and not red. Phase accuracy is the 95th percentile and not the minimum.
   - `nvj_plugin_tests`: the end to end check now uses the 95th percentile of 120 frames with a limit of 0.02 beats (it used the minimum of 60 with a limit of 0.25), and an older plugin (1.0 and 1.1) is run in the program and in a process of its own, next to an active sync plugin and as a refused sync source.
   - CI also runs `--plugin-selftest` on `nyrexvj-compat11` plain and isolated.

## Alternatives considered
- **Lower the presence timeout of the plugin source to reach the fallback faster.** Rejected: 1.5 s already meets the two seconds of `M-PLG-1`, and the constant belongs to the clock that every plugin shares.
- **Let the session send a phase only for a new update.** Rejected: with the age in place, repeating the same data with a growing age is the same as extrapolating it, and a display that runs faster than the plugin (144 Hz against 100 Hz) would otherwise see gaps.
- **Turn the transport answer on for Ableton Link as well.** Rejected: the SDK answers inside the same call, nothing waits there, and that path stays unchanged.
- **Watch whether the beat moves to find frozen data (V7).** Not done: a paused or stopped peer may keep its beat still, so a rule would stop sources that are fine. The limit is documented and the open question 5 of ADR 0097 stays.
- **Make a failed call in the program restart the plugin.** Not decided here; the rule that such a plugin stays off until the next start is unchanged.

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Age and receive time move the phase | Done | `plugin_sync_session.cpp`, `link_tracker.cpp` | `testAgeShiftsThePhase`, `testReceiveTimeIsCompensated`, `testSessionAgeAndReceiveTime`, `testTrackerCarriesTheAge`, peer tests P1, P6 |
| Frozen data does not slow the clock | Done | same | `testFrozenDataKeepsTheClockRunning` |
| Fallback within 2 s | Done, 1.5 s | `beat_clock.cpp` (unchanged), session | `testFallbackTime`, peer tests P4, P5 |
| Jitter, loss, duplicates | Done | | `testJitterAgainstFrames`, peer test P6 |
| A peer that runs a little fast or slow | Done on the simulated clock only | | `testPeerRateDrift` |
| Tempo from the peer and to the peer | Done | | `testTempoFollowTime`, peer tests P2, P3 |
| Transport in both directions with a late answer | Done | `link_tracker.cpp` | `testFastPauseAndPlay`, `testAcknowledgedTransportInTheTracker`, peer test P3 |
| A missing transport flag is no stop | Done | `plugin_sync_session.cpp`, `link_tracker.cpp` | `testTransportFlagBlink` |
| Peer stops, returns, is killed and replaced | Done | | `testReturnAfterSilence`, peer tests P4, P5 |
| Plugin process killed, requests survive | Done | `plugin_table.cpp`, `plugin_host.cpp` | `testTransportRequestsAreRestored`, peer test P7 |
| Old plugins next to a sync plugin, as a refused sync source, isolated | Done | `plugin_host.cpp` | `testOldPluginsInBothModes`, CI self test of `nyrexvj-compat11` |
| Frozen data with a moving counter | **Not detected** | | `testStaleDetectionCountsUpdatesOnly` pins it |
| A real peer on a real network | **Not tested** | | `M-PLG-1` |

## Measured
Linux container, two cores, loopback, software OpenGL, no hardware, nothing else running (one run also with four busy loops next to the test). All numbers are from the peer over loopback and the simulated clock, not from a real peer.

- Simulated clock, after the changes (printed by `nvj_plugin_sync_tests`): phase error p95 0.0000 beats for a data age of 0.1 s and 0.5 s and for updates every 40 ms; 0.0062 beats (largest 0.0108) for a plugin at 100 Hz with jitter against 60 frames a second; data frozen for 0.9 s: largest error 0.0000 beats when the receive time is known and 0.0020 beats when it is not; a peer 0.1 % fast or slow: p95 0.0001 beats over 120 s; a tempo step to 90, 120 and 140 BPM followed after 0.017 s each; fallback 1.500 s after an offline status, after frozen data and with no data at all. The numbers before the changes in the table above are from the first runs of the same tests against the code as it was.
- Process peer, three runs: phase error against the peer's own clock p95 0.0001 to 0.0014 beats on an idle machine and up to 0.0037 with the busy loops, 240 frames per window. Time to lock 0.067 to 0.083 s. A tempo change of the peer followed after 0.017 to 0.033 s. Fallback 1.480 to 1.497 s after `SIGSTOP` and after `SIGKILL`. Return within 0.017 s of `SIGCONT`, largest clock step around it 0.0001 to 0.0061 beats. With 20 % loss, up to 20 ms of delay and 20 % duplicates (seed 7) the clock locked after 0.08 s with no dropout and p95 0.0001 to 0.0010 beats. The plugin process, killed with `SIGKILL`, was back after 0.03 to 0.08 s, and a tempo request inside a call that aborted the process arrived after 0.03 to 0.05 s. The whole test takes about 63 s.
- The scheduler probe passed in every run, including the one with four busy loops (lateness p95 0.10 to 0.19 ms), so the *skipped* path was only tried with the switch `NVJ_PEER_TEST_SKIP`.

The numbers are small because the plugin reads the peer's time stamp against the clock of the same computer, so the age is exact. A real network has no such clock; the error there is the error of the clock estimate, which no test here can measure.

**Not measured and not run:** any real peer, a second computer, a network with real delay, loss and reordering, Windows at run time (the peer tests are Linux only; the changed core code is built there in CI), the processor cost of a sync plugin next to a full show, the AddressSanitizer or ThreadSanitizer on the new tests, and a run of hours.

## Open questions
1. **Frozen data with a moving counter** (question 5 of ADR 0097). Is a rule on the beat wanted for peers that never stand still, as an option of the plugin?
2. **A peer on a second computer.** The age then depends on a clock estimate. A shared datagram format for the Link bridge (`peer_sim` and `net_sync_plugin` can serve as a model) should carry the sender's time and a session id, and say how the plugin estimates the offset.
3. **The wait for a transport answer** is 2 s. Is a plugin with a slower answer expected?
4. **Windows.** The peer needs another way to stop and continue a process; until then these tests are Linux only.
