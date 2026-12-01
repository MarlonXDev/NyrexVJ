# ADR 0091: An optional WebSocket stream on the existing web interface with subscriptions, state and delta messages, a read-only default, limits and backpressure, and no TLS yet

- **Status:** Accepted for an optional WebSocket stream (`GET /api/v1/ws`, subprotocol `nyrexvj.v1`, schema version 1) on the server of the web interface, off by default and read-only by default, with the token of the REST API, the control ids of the control registry, per connection limits and backpressure that closes a client that does not read; TLS, a read-only token, a replacement of the polling page and events beyond state are open questions below. Not accepted: any change to the render thread, a new dependency or a second control path.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [API.md](../API.md), [INTERFACES.md](../INTERFACES.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), [ADR 0008](0008-osc-output-protocol.md), [ADR 0029](0029-rest-api.md), [ADR 0072](0072-optional-live-collaboration-on-a-project-document.md), [ADR 0090](0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md)
- **Issue:** [#215](https://github.com/MarlonXDev/NyrexVJ/issues/215)

## Context
- State at main `5f3107a` (0.95.0) with the branch of ADR 0090 (0.96.0) below it, as an inventory. The prompt names 0.78.0 as its base; the code was read again.
  - **VORHANDEN:** the web interface and REST API of ADR 0029 (`src/control/api_server.*`, `api_router.*`, `api_hub.*`, `api_security.*`, `src/app/api_system.*`): one extra thread at background priority with a poll based state machine, an immutable `Snapshot` that the main thread publishes every 0.25 seconds and after each command, a queue of at most 64 commands that the main thread drains at most 16 a frame, a token compared in constant time, Host, Origin and Sec-Fetch-Site checks, a rate limiter per address with a lockout after five wrong tokens, and limits on header, body and connections. The control registry (`controlTargets()`, `controlTargetIndex()`) is shared with OSC, MIDI and DMX, and `Snapshot::controlValues` holds the value of every control by index. `--api-selftest`, `--bench-api` and `nvj_api_tests` exist.
  - **TEILWEISE:** live values reach a client only by polling. The page polls about twice a second and every request asks for everything; the snapshot is built four times a second. [ADR 0029](0029-rest-api.md) listed WebSocket and server sent events as left open, and [API.md](../API.md) listed events as not in version 1. Nothing tells a client what changed.
  - **FEHLEND (confirmed with a search of the repository for `websocket` outside this change):** no handshake, no frame codec, no per connection state, no subscriptions, no difference between two states, no backpressure for a client that reads slowly, no split of the right to read and the right to change, and no limit on messages per connection. The page forbids `WebSocket` in its own script (a test checks that), so the change does not touch it.
  - **NICHT VERIFIZIERT:** the stream against the WebSocket client of a browser and against libraries of other languages (only the own client of this change and a test client were run), Windows at run time, TLS (none exists), and a client on a second computer.

### Function matrix (before and after)

| Function | Before | After |
| --- | --- | --- |
| Follow the state live | poll, 2 a second, everything each time | one connection, whole content once, then only changes, 1 to 30 a second |
| Change a control | one REST request each | a message on the open connection, answered by a result with the new value |
| Choose what to follow | no | status, layers, decks, outputs, all controls or the controls with a prefix |
| Rights | one token, read and write together | the stream reads until changes are allowed in the settings |
| Slow client | not an issue (one answer per connection) | fewer and larger updates, a pause above 256 KiB, a close with 1013 after 10 seconds or above 1 MiB |
| Wrong token | counted, lockout after five in a minute | the same counter and the same lockout |
| Load on the main thread | one snapshot every 0.25 seconds | the same, and every 0.05 seconds while a stream is open |
| Encryption | none | none (reverse proxy for `wss://`, see below) |

## Decision
1. **Where it lives.** The stream is an upgrade of the existing server: `GET /api/v1/ws` goes through the same Host, Origin, Sec-Fetch-Site and rate checks as every request, then `Router::upgrade` answers 101 and the connection changes to a WebSocket phase in the same poll loop. There is no second server, no second port and no thread per client. The session (`src/control/api_ws.*`) is a plain object that is fed bytes and a clock and produces bytes; the server only moves bytes. That is what makes it testable without a socket.
2. **Off by default, read-only by default, loopback by default.** Two settings, `apiWebSocket` and `apiWebSocketWrite`, both false. With the stream off the address answers 404. The stream listens where the web interface listens: `127.0.0.1` unless other devices are allowed.
3. **Authentication.** The token of the REST API, in the handshake as `Authorization: Bearer`, or if the client cannot set a header (a browser), in the first message within 5 seconds. A token in the address is never read. A wrong token counts in the rate limiter that the REST API uses, so the lockout is one counter for both. A handshake counts as a request.
4. **The codec is written here.** `src/core/ws_codec.*` has SHA-1, Base64, the accept key, a strict UTF-8 check and a frame parser with bounds (masked frames only, no extensions, no reserved bits, control frames of at most 125 bytes and not fragmented, minimal length encoding, a message of at most 8192 bytes, close codes checked). It has no dependency and no allocation beyond the message limit.
5. **State, not events.** For every followed topic the session remembers what the client was last sent and, at most `rate` times a second, sends the difference to the newest snapshot. There is no queue of old changes, so a slow client skips intermediate values and never receives an old one, and memory per client does not grow with the speed of the show. A large change of the controls is sent as a whole `state`. `seq` counts messages per topic, `revision` is the revision of the snapshot, and `resync` sends everything again.
6. **Topics.** `status`, `layers`, `decks`, `outputs`, `controls` and `controls:<prefix>`, built from the same snapshot and the same JSON helpers as REST (`src/control/api_json.*`, moved out of the router without a change of its answers). A topic is a view, not a promise of events: nothing is sent that the snapshot does not show, so a trigger that is over before the next snapshot is not seen. Events beyond state are an open question.
7. **Commands.** `control` messages use `controlTargetIndex()` and `Hub::submit`, the queue and the main thread path of REST, so there is one control logic. Values are checked as in REST (0 to 1 or a boolean). A connection may have 16 commands waiting; one that is not run within a second is cancelled and never run later.
8. **Limits and backpressure.** 8192 bytes a message, 50 messages a second with a burst of 100, 16 topics, ten invalid messages in a row, 16 sockets for the program and 8 per address, updates paused above 256 KiB of unsent output, a close with 1013 after 10 seconds there or at once above 1 MiB, a ping after 20 seconds of silence and a close after 10 more, 5 seconds to sign in and 2 seconds for the closing handshake. The sockets are non-blocking and a write that cannot finish stays in the buffer of the session.
9. **The main thread.** It builds the snapshot every 0.05 seconds while a stream is open (every 0.25 seconds otherwise). It never touches a socket. The server thread keeps its background priority and polls every 10 ms while a stream is open (2 ms and 5 ms in the tests).
10. **TLS is not built.** TLS needs a library or the platform API and a place for a certificate and a key. That is a dependency and a decision about user data, so it is left to the maintainers. The documented way is a reverse proxy that forwards to `127.0.0.1` and sets the `Host` header to the local address. A browser page served by the proxy is refused by the Origin check.
11. **Versioning.** The schema version is in `hello` (`version`) and in the subprotocol name. New fields and new topics are compatible inside version 1; a client ignores what it does not know. A change of a meaning or the removal of a field needs `nyrexvj.v2`.
12. **Tests.** `nvj_ws_tests`, the WebSocket cases of `--api-selftest` and four phases of `--bench-api`, see below.

## Alternatives considered
- **A library for WebSocket (for example a small header only server).** Rejected: a new dependency and licence for about 500 lines, and the library would own threads or sockets that must not touch the render thread.
- **Server sent events.** Rejected: one direction only, so changes would still need REST and a second connection, and a browser limits the number of connections per host.
- **An event queue per client.** Rejected: memory grows with the speed of the show and a slow client receives old values late. State with differences is bounded by construction.
- **A thread per client.** Rejected: the same reasons as in ADR 0029.
- **Sending a full snapshot every time.** Rejected: about 8 KB for all controls at every update for every client; a difference is a few bytes while nothing moves.
- **Compression (permessage-deflate).** Rejected: a larger attack surface (decompression bombs) for messages that are small.
- **A token in the address.** Rejected: it ends in logs and browser history. The first message exists for clients that cannot set a header.
- **Allowing every origin with the first message as the only protection.** Rejected for now: the checks of the REST API are the same for every route, and a page of another site cannot read a token it does not have. Whether to allow listed origins is an open question.

## Measured
One run of `NyrexVJ --bench-api 240` on the build server (Linux, 2 cores, Mesa llvmpipe, 960 x 540, 240 frames a phase paced at 60 a second). The frame time is render plus `glFinish` on a software renderer, so only the differences between phases count.

| Phase | Frame p50 | p95 | p99 | API update per frame (average / longest) |
| --- | --- | --- | --- | --- |
| Off (first) | 40.9 ms | 52.1 | 57.9 | 1.9 µs / 0.042 ms |
| Off (last) | 37.2 ms | 44.2 | 46.6 | 1.4 µs / 0.018 ms |
| Interface on, 3 REST clients | 37.5 ms | 45.3 | 48.4 | 33.9 µs / 0.102 ms |
| Stream on, no client | 36.6 ms | 45.0 | 48.4 | 7.7 µs / 0.093 ms |
| Stream on, 8 clients (4 write) | 39.1 ms | 46.5 | 50.8 | 71.1 µs / 0.291 ms |
| Stream on, 8 clients and 3 REST clients | 38.2 ms | 45.6 | 55.9 | 68.5 µs / 0.273 ms |
| Stream on, 8 clients, writers without a pause | 38.3 ms | 45.8 | 52.3 | 74.7 µs / 0.699 ms |

Every phase with the stream lies inside the spread of the two baseline phases (p95 44.2 to 52.1 ms). The update of the interface on the main thread costs about 70 µs per frame with eight clients, and 0.7 ms at most in one frame. The control round trip of the stream was 13.7 ms at p50 and 26.8 ms at p99 when the writers paused, and about one frame (38.3 ms at p50, 52.0 ms at p99) when they did not, because commands run once per frame on the main thread. Nobody was rate limited or closed as too slow in the benchmark. In the phase with REST clients two of the eight stream connections failed to connect; the likely reason is the limit of 8 connections per address, which the benchmark does not record. The CPU of the process is the same in every phase (193 to 195 % of one core) because the software renderer uses both cores, so the CPU cost of the server is not measured. Memory and video memory were not measured.

Tests: `nvj_ws_tests` 9,091 checks, `nvj_api_tests` 21,347 checks, the whole `ctest` 100 of 100, `--api-selftest` 86 of 86, `scripts/check_i18n.py`, `scripts/check_release.py`. `nvj_ws_tests` and `nvj_api_tests` also ran once under AddressSanitizer and UndefinedBehaviorSanitizer with leak detection, without a finding.

## Not tested
- The stream against the WebSocket client of a browser, against a library of another language and against a client on a second computer. Only the client of this change, which is written against the standard, was used. Its handshake and frames were checked against the examples of the standard (the accept key) and against known SHA-1 and Base64 values.
- Windows at run time. The unit tests and the real server tests run on Windows in the CI; the self test, the settings page, and the Winsock path of the new phase were not run there.
- A graphics card, a show computer and VRChat next to the stream. The frame times above come from a software renderer on two cores that the load generator shares.
- ThreadSanitizer. The session runs on the server thread only and touches the hub through its mutex, as the REST code does; a run under ThreadSanitizer was not done for this change.
- Hours of running with a client connected, a lossy or slow network, a proxy with TLS and the timeouts of a real proxy, and a phone.

## Consequences
- Positive: an app sees a change within one update (50 to 100 ms) instead of up to half a second, sends controls without a request for each, receives only differences, and a client cannot hold up the picture or grow the memory of the program.
- Negative: the program gains a protocol parser that is exposed to the network when remote access is on, a third path that reads the snapshot (it is built four times as often while a stream is open), and no encryption.
- Neutral: the page keeps polling, the REST API does not change, no dependency was added, the settings of older versions load as before, and the control ids and the network sync do not change.

## Open questions
1. **TLS.** Should the program ship TLS (a library such as the platform one or a small one, and a place for a certificate), or stay with a proxy? Which licence and size are acceptable?
2. **A read-only token.** Should there be a second token that can only read, instead of one switch for the whole stream?
3. **The page.** Should the page of the web interface use the stream instead of polling, with polling as a fallback?
4. **Events.** Should the stream carry events that a snapshot cannot show (a trigger, a beat, a deck change with its cause, an error), and with which guarantees about order and loss?
5. **Foreign origins.** Should a list of allowed origins let a web app on another address use the stream with the token in the first message?
6. **Rates and limits.** Are 1 to 30 updates a second, 50 messages a second, 16 topics, 16 sockets and the limits for a slow client the right numbers for a show with several apps?
7. **Snapshot rate.** Is 20 snapshots a second while a stream is open right, or should the main thread publish only when something changed?
8. **More topics.** Which topics should follow: the clip library, the audio levels, the beat, the timeline or the sync state?
