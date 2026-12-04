# ADR 0095: StageLinq step A, a passive listener for the discovery announcements

- **Status:** Accepted for step A only: a listener on UDP 51337 that reads the announcements of StageLinq devices and lists them. Off by default, no send call. **Not built, not approved and not claimed: step B (a client that announces itself and opens connections to a device), step C (a beat source), BeatInfo, StateMap, FileTransfer, anything that sends a packet to DJ equipment.** The parser has **never read a real frame**: no Denon device was available.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0050](0050-stagelinq-analysis-first.md), [STAGELINQ.md](../STAGELINQ.md), [SYNC.md](../SYNC.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md)
- **Issue:** [#210](https://github.com/MarlonXDev/NyrexVJ/issues/210) (completion prompts 11, 12 and 13)

## Context
ADR 0050 (0.56.0) analysed StageLinq, built nothing and proposed three steps. It named step A, a passive listener for the discovery frames, as the only step that sends nothing, and said it needs the maintainer's approval, with a Denon device for its first real check. Issue #210 (audit at 0.94.0) recorded that the approval and the hardware were missing and that no code was changed.

State at main `a0f975b` (0.99.0), read in `src/core`, `src/control`, `tests` and `CMakeLists.txt`:

- **VORHANDEN:** the analysis and its sources, a passive Pro DJ Link listener as the pattern (`src/core/djlink.*`, `src/control/djlink_input.*`), `UdpSocket::openShared` and `receiveFrom` (the sender's address), the Sync page, the simulator pattern of `tests/djlink_sim.hpp`.
- **FEHLEND:** a parser for the announcement, a list of devices, a setting, a page section, tests, a place in the test matrix.
- **NICHT VERIFIZIERT:** the layout of a real announcement on any device or firmware, whether a device announces itself without having heard a client (described for one Prime Go only), the addressing (link local or DHCP), and the licence and legal question for a reverse engineered protocol.

## Approval
The maintainer asked in chat to decide everything alone and to finish all prompts, and after the report that only the blocked parts were left, wrote "ja mach doch alles fertig" (2026-12-01). That is taken as the approval for step A, because step A sends nothing and can be switched off and removed without a trace. It is **not** taken as approval for step B, which sends packets to DJ equipment. The maintainer can withdraw the approval in issue #210, and the open questions below are his.

The five questions of the approval gate in STAGELINQ.md, as answered for step A:

| Question | Answer used for step A |
| --- | --- |
| Is StageLinq wanted, is step A enough for now? | Step A only. |
| Licence and legal question for a reverse engineered protocol | NyrexVJ reads what devices broadcast and contains no code of other projects and no captured traffic of other people. The question is **not answered**; it is an open question below. |
| A Denon player and mixer for the manual tests | None available. `M-STAGELINQ-2` stays open. |
| May the program send packets to DJ equipment? | No. There is no send call in the listener, checked by a compile time test. |
| A fixture from a capture of the maintainer's equipment | None. The tests use frames built from the public description. |

## Decision
1. **A parser for the announcement** (`src/core/stagelinq.*`, no I/O). A frame is the four characters `airD`, a 16 byte token, four strings (device name, connection type, software name, software version) and a two byte service port, all read from the public description of a Prime Go (PyStageLinQ). Each string has a four byte big endian length in front and UTF-16 big endian text. A frame is refused as malformed when it is larger than 1,500 bytes, cut short, or has a string that is longer than 256 bytes, has an odd length, runs past the datagram or holds an unpaired surrogate. Control characters become `?`, trailing zero characters are removed, bytes after the port are ignored. The connection types `DISCOVERER_HOWDY_` (ready) and `DISCOVERER_EXIT_` (going offline) are known; any other type is counted as ignored and not listed.
2. **A list of devices** (`StageLinqTracker`): by token, at most 32 (the 33rd is counted as dropped), a device that has not been seen for 10 seconds is removed, an exit announcement removes it at once, at most 200 frames per second are taken (the rest are counted as limited). The sender's address is kept for display only. Nothing is stored on disk and nothing leaves the list.
3. **A listener** (`StageLinqInput`): a UDP socket on port 51337 opened shared, polled on the main thread with at most 256 datagrams per frame, receive only. It reads into a buffer of 65,536 bytes (the largest UDP datagram) that exists only while the listener is on, so a datagram larger than a frame is read whole on every system and refused as malformed; a smaller buffer would be cut on Linux and dropped with an error on Windows, and the CI found exactly that difference. The class has no send function and a test fails to compile if one is added. The port is opened only while the setting is on and closed when it is switched off, and the list is cleared. No thread is started. If the port cannot be opened the page shows the error and nothing else happens.
4. **A setting and a page section.** `stageLinqEnabled`, default off, saved in the settings file; Settings, Sync, StageLinq lists the devices with name, software and version, address, service port and the time since the last frame, and counts frames, ignored, malformed and dropped. It does not feed the beat clock. The Automatic order of the sources is unchanged.
5. **No beats, no connection.** Nothing connects to the service port that a device announces.
6. **The claim stays small.** The manual, the changelog and STAGELINQ.md say that the listener shows which devices announce themselves, that no real device was used, and that beats are not read. The README does not list StageLinq as a supported source.

## Alternatives considered
- **Build nothing, keep the blocker.** Rejected for step A: it sends nothing, it was the step that ADR 0050 itself proposed, and the maintainer asked for everything that can be finished. Its limits are written down, so the blocker is not hidden.
- **Also build step B with a simulated device.** Rejected: a simulated device built from the same reading of the same document only shows that the code matches that reading, and a mistake in step B is seen by the DJ's equipment (ADR 0050).
- **Join the multicast or broadcast group explicitly.** Not needed: the announcements are broadcasts, the socket is bound to any address.
- **Trust the first frame of a token.** Rejected: names and versions come from the network and are bounded, validated as UTF-16 and cleaned of control characters before display.
- **Treat the string length as a count of characters instead of bytes.** Not decided by any source; bytes are used because the description says UTF-16 big endian with a length in front and an odd count of bytes makes the frame malformed. This is one of the things a real frame will confirm or correct.

## Measured
Linux, two cores, software OpenGL, loopback only. `nvj_stagelinq_tests` ran 6,468 checks, 0 failed, also under AddressSanitizer and UndefinedBehaviorSanitizer; `ctest` passed 102 of 102 with a stack of 1 MB; `--interface-uitest` passed 272 checks in 4,092 frames. A new frozen settings file `settings_v0.101.0.json` holds the new key, and the file of 0.87.0 is loaded with the switch off. Nothing is drawn by the listener and no thread exists, so no frame time, GPU or VRAM figure applies; with the setting off nothing is opened or polled. No traffic of a real device was read and no second program held the port.

## Open questions
1. **A real frame.** Does a current Denon device announce itself as described, in which byte order, and with which strings? Needs `M-STAGELINQ-1` (a capture) and `M-STAGELINQ-2`.
2. **Licence and legal question** for a reverse engineered protocol, which this change does not answer.
3. **Step B.** May the program ever announce itself and open a connection to a device, and under which conditions (ADR 0050 lists them)?
4. **Addressing.** A device may use a link local address; NyrexVJ changes no network setting, so a PC on another subnet will see nothing.
5. **Port sharing.** Whether another program (lighting or VJ software) can run next to the listener on port 51337 on Windows and on Linux, with and without `SO_REUSEPORT`, was not tried.

## Addendum (2026-12-03, see [ADR 0112](0112-stagelinq-stage-0-replay-fixtures-characterised-assumptions-and-an-anonymiser.md))
Nothing in the decision above changed: the listener is the one described here, step B and step C are still not built and not approved, and the approval of 2026-12-01 still covers step A only. What was added is around the listener: 22 synthetic replay fixtures and a folder for real captures (empty), a test that prints how many real captures it replayed (`0`), tests that describe what the device list does with the cases that the description leaves open (one token with two kinds of frame, two tokens with one name, traffic of other protocols counted as malformed, forged tokens that fill the 32 places or the 200 frames a second, a known token from another sender), and `scripts/stagelinq_anonymise.py` for a real capture. `nvj_stagelinq_tests` has 7,316 checks (6,468 at the time of this decision). Question 1 above (a real frame) is as open as before, and `M-STAGELINQ-5` is the new matrix entry for the import of a real capture as a fixture. The list is keyed by the token alone (Decision 2 above) and a row takes the text of the last frame; whether that is right for a device that announces two kinds of frame depends on a real frame and is an open decision of ADR 0112, like the other cases above. Also unchanged and listed there as an open decision: a busy port is not tried again (`SyncSystem` ignores the result of `start` and sets the applied flag).
