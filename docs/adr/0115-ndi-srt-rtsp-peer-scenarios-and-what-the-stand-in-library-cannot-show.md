# ADR 0115: Peer scenarios for SRT passphrase and RTSP login, compile-time checks for the NDI structures, and what a stand-in library cannot show

- **Status:** Accepted for the test scenarios, the compile-time checks and the documentation corrections. **Not built, not approved and not claimed:** any change of the NDI sender (rate, pacing, alpha, groups), any change to how a secret in an address is passed to FFmpeg or printed, an SDI output, a statement about the licence of the Blackmagic SDK, and every result with a real NDI runtime, a second computer, OBS, vMix, MediaMTX, Windows, a graphics card encoder or a DeckLink card
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [STREAMS.md](../STREAMS.md), [STREAM_OUTPUT.md](../STREAM_OUTPUT.md), [LIVE.md](../LIVE.md), [DEPENDENCIES.md](../DEPENDENCIES.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-19, KI-20, KI-21, KI-22, KI-31, KI-53), [ADR 0048](0048-network-stream-inputs.md), [ADR 0087](0087-network-output-srt-and-rtsp-publisher-with-the-recording-encoder.md)
- **Issue:** none opened (completion prompt 15; the work goes directly into main)

## Context
State at main with the working tree of 0.106.0-dev, read in `scripts/test_stream_input.py`, `scripts/test_stream_output.py`, `src/media/stream_capture.cpp`, `src/media/video_recorder.cpp`, `src/core/stream_url.cpp`, `src/core/stream_output.cpp`, `src/core/ndi_runtime.hpp`, `src/core/ndi_sender.cpp`, `src/core/ndi_receiver.cpp`, `src/render/ndi_output.cpp`, `src/render/live_input.cpp`, `tests/fake_ndi.cpp` and `docs/`:

- **VORHANDEN:** scenario scripts for the stream input (nine default scenarios) and the network output (twelve, fifteen results) with `ffmpeg` as the other side and a small RTSP server and record server written for the tests; address checks and masking of passwords and passphrases in the window and the log (`maskUrl`); a reconnect policy; an NDI sender and receiver tested against the stand-in library `tests/fake_ndi.cpp`.
- **TEILWEISE:** SRT `passphrase` was accepted and range checked but no encrypted stream was run; an RTSP address may carry a login (input and output) but no server ever asked for one; the structures handed to the NDI runtime had their sizes checked in a few places only.
- **FEHLEND:** a refused or missing login, a wrong passphrase, a missing server and the console output of a failing address as scenarios; checks of the offsets and enum values of the NDI structures; a statement of what the stand-in library cannot show.
- **NICHT VERIFIZIERT:** the real NDI runtime (any version), any real NDI source or receiver, the official `Processing.NDI.Lib.h`, a real camera or streaming server with a login, OBS, vMix, MediaMTX, another SRT implementation than `ffmpeg`, a second computer, Windows, a graphics card, DeckLink and SDI.

## Decision
1. **Twelve new scenarios in `scripts/test_stream_input.py` and eleven in `scripts/test_stream_output.py`, all in the default lists.** RTSP with a login (Basic, Digest, Digest with `qop`) with the right, a wrong and a missing password; encrypted SRT with the right and a wrong passphrase in both roles; for the input, nothing listening on the RTSP port (status, number of attempts, gaps); for both, a dead SRT address with a passphrase whose console output is searched for the secret.
2. **The RTSP servers are Python classes in the scripts, and the scenarios say what they test.** They answer `401`, check Basic and Digest (RFC 2617, with and without `qop`) and are checked against the RFC example first. The scenarios therefore test the FFmpeg RTSP client and muxer and the way NyrexVJ hands the address over. They do not test a real camera or server. A scenario does not depend on the exact text of a refusal when that text turned out to vary (output, KI-31): it asserts what the server saw and what the client sent, and records the text.
3. **A secret that leaks is a finding, not a failure.** The measurement found the passphrase and the stream id of an unreachable SRT address on the console of the program, written by FFmpeg's own `srt` protocol (the `ffmpeg` command line does the same); the program's log, its log file and its data folder did not contain them. It is recorded in KI-20 and in both scenario results and **not fixed here**: a fix means taking the secret out of the address that is handed to FFmpeg (an option dictionary instead of the URL) or capturing FFmpeg's log, and it belongs with the change of how secrets are stored (KI-20, KI-21).
4. **Encrypted SRT scenarios report "not run" when the `ffmpeg` in use has no libsrt with a passphrase,** and the scripts count that separately from "passed". CI runs both scripts with the FFmpeg 8.1 SDK `ffmpeg` on both sides. With the system `ffmpeg` 6.1.1 of the development container as the receiver, an encrypted output in the listener role failed with BADSECRET while the same pair of builds without NyrexVJ fails the same way (KI-53); the scenario prints a diagnostic for it.
5. **The NDI structures get compile-time checks.** `static_assert`s in `src/core/ndi_runtime.hpp` fix standard layout, field widths, the offsets of all five structures on 64 bit, the colour format `UYVY_RGBA` (3), the highest bandwidth (100), the frame format and frame types the code uses and the six character codes; `tests/fake_ndi.cpp` checks its own copies. They guard against an accidental edit. The numbers come from this repository's mirror of the header and the NDI documentation, so a wrong copy would not be caught; the official header is not in the repository.
6. **Nothing about the NDI sender is changed.** The sender declares 60/1 frames per second, has `clockVideo` off and sends one picture per rendered picture without pacing; alpha is not sent (RGBX); no group or extra address can be named. A test against `fake_ndi` can show what is handed over (it already checks 60/1) but not what a real receiver does with it, so a change would rest on a guess. They are findings in KI-22 and [STREAMS.md](../STREAMS.md).
7. **The alpha statement in `docs/LIVE.md` is corrected.** The receiver asks for UYVY, or RGBA when the source has alpha, and keeps the alpha of an RGBA picture; the UYVA branch drops the alpha and would only matter if a runtime sent UYVA for this request, which the NDI documentation says it does not. Never run with a real source with alpha.
8. **SDI: nothing is built.** `docs/DEPENDENCIES.md` and KI-31 no longer state whether the licence of the Blackmagic SDK allows shipping it; they say it is an open question and that the agreement was not read.
9. **No new text in the window, no setting, no change of the behaviour of the program.** The documentation of the output page was wrong where it said the page warns when an SRT listener opens a port; it does not (the input page does); `docs/STREAM_OUTPUT.md` now says so.

## Alternatives considered
- **Fix the leak now (option dictionary or log capture).** Rejected here: it touches how an address is built for FFmpeg and how settings keep the secret, which is the work of KI-20 and KI-21 and needs the maintainer's decision first.
- **Use a real RTSP server such as MediaMTX in the tests.** Not done: it is not in the container, would be downloaded in CI, and the question this prompt asked (what does the FFmpeg client do on `401`) is answered by a small server that is honest about being one.
- **Change the NDI sender to declare the render rate or to clock the video.** Rejected without a receiver to measure against (see decision 6).
- **Mark a leaking scenario as failed.** Rejected: the scenario would fail forever until KI-20 is fixed and hide the other results of the same script. The finding is a named field in the result and a documented issue.
- **Hide the text of a refused login in the assertions or make the scenario retry until the text matches.** Rejected: the text varies for a reason that was not found, and a retry loop would hide that.

## Measured
Linux x86-64 cloud container, 2 cores, Xvfb, Mesa llvmpipe, loopback only, FFmpeg 8.1 LGPL SDK for the program and for the other side, one run each, not a statistic; other jobs ran in the same container.
- `scripts/test_stream_input.py` default list: 21 of 21 scenarios passed in 286 s. `scripts/test_stream_output.py` default list: 26 of 26 passed in 472 s (load average 1.5 to 3.6). A first full output run on a busier machine (load 3 to 4) failed `reconnect_srt_caller`, `reconnect_rtsp` and `srt_pass_listener`; `reconnect_rtsp` passed in 3 of 3 single runs at a load of about 1.1 to 1.5 and failed in 2 of 3 at a load of 3 to 4, so the first receiver's 8 pictures before the kill are a load limit of the older scenarios (the code of the output was not changed).
- Refused RTSP login: input text "Server returned 401 Unauthorized (authorization failed)" in 12 of 12 runs; output the same text in 8 and "Invalid data found when processing input" in 4 of 12 runs, whatever the scheme.
- Wrong SRT passphrase: as caller "Input/output error" (input 3 attempts, output 5); as listener no message, the other side kept trying. Nothing listening on the RTSP port: 9 attempts in the window, gaps 0.52, 1.02, 2.02, 4.01, 8.03 and then 10 s, "Connection refused".
- Leak: 2 console lines with the passphrase and 2 with the stream id per dead address and run, both scripts.
- `ctest`: `nvj_ndi_tests` 41 checks, `nvj_ndi_receive_tests` 181, `nvj_ndi_v3_tests` 11, `nvj_stream_tests` 261, `nvj_stream_output_tests` 118, 0 failed (stack limit 1 MB). Four deliberate edits of the layout numbers in a copy of the header each stopped the compile.

## Not verified
- Everything listed under NICHT VERIFIZIERT above.
- Whether a real RTSP server answers `401` as the test server does (realm, a challenge on `OPTIONS`, other digest algorithms).
- The cause of the two texts for a refused output login and of the repeated time stamp that the receiving `ffmpeg` printed once under load.
- Why an `ffmpeg` 8.1 listener as sender is rejected by an `ffmpeg` 6.1.1 caller with BADSECRET (the pair fails without NyrexVJ too).

## Open decisions
1. **SDI and DeckLink.** Build an SDI output at all? It needs the Blackmagic SDK (the licence agreement must be read first, and whether it may be shipped or only used by the person who installs it is open), an FFmpeg with DeckLink support (which FFmpeg's own configure ties to a non-redistributable build) and a card for testing. Until decided, the page keeps saying that there is no SDI output.
2. **NDI sender rate.** Declare the real render rate, clock the video (`clockVideo`), or declare a rate that a receiver treats as variable? Each needs a test with a real NDI receiver (NDI Tools) first, and the choice changes what the sender does at 30, 60 and 144 pictures per second.
3. **NDI alpha send, groups and extra addresses.** Send alpha (RGBA, a new option), and offer an NDI group and extra IP addresses for the sender and the receiver (new settings, new texts in seven languages)? The receiver side of alpha needs one real source with alpha to be confirmed.
4. **An ABI test against the official header.** Allow a test that builds against a header the person provides (not stored in the repository, not downloaded by CI), so that the numbers of decision 5 can be compared with the vendor's? The licence of the header and the SDK has to be read first.
5. **The secret in the address.** Keep passing the whole address to FFmpeg (and accept the console line), pass the secret through an option dictionary, or capture FFmpeg's log through its callback before it reaches the console? Part of KI-20 and KI-21; the scenarios `leak-srt-input` and `leak_srt_output` are ready to turn into a pass or fail check once decided.
6. **Messages for a wrong SRT passphrase.** Is the text "Input/output error" enough, or should the program say that a passphrase may be wrong when an SRT address with a passphrase fails? FFmpeg does not report the reason, so this would be a guess in a text (seven languages). The listener role shows nothing at all.
7. **A warning for an SRT listener on the output page.** The input page warns in orange and names the port; the output page does not. Add the same warning (a text in seven languages)?
8. **The older reconnect scenarios on a loaded machine.** Lower the number of pictures that the first receiver must get before it is killed (8), lengthen the time before the kill (2.5 s), or leave them as they are and run the script on a quiet machine?
9. **Which `ffmpeg` runs the scripts.** Keep "the same SDK `ffmpeg` as the continuous build" as the rule for the encrypted SRT scenarios (documented), or make the scripts refuse a receiver that is not the SDK build?

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| RTSP input with a login: Basic, Digest, Digest with `qop`, wrong, missing | Done against an own test server, not a real one | `scripts/test_stream_input.py` | `A-STREAM-5` |
| Encrypted SRT input, both roles, right and wrong passphrase | Done with `ffmpeg` as the other side | `scripts/test_stream_input.py` | `A-STREAM-5` |
| Input without a server: status, attempts, gaps | Done for RTSP | `scripts/test_stream_input.py` | `A-STREAM-5` |
| Passphrase leak measurement | Done, finding documented, not fixed | both scripts, KI-20 | `A-STREAM-5`, `A-STREAMOUT-4` |
| RTSP output with a login and encrypted SRT output | Done against an own test server and `ffmpeg` | `scripts/test_stream_output.py` | `A-STREAMOUT-4` |
| NDI layout and enum checks | Done at compile time against the repository's own numbers | `src/core/ndi_runtime.hpp`, `tests/fake_ndi.cpp` | `A-STREAM-6` (the build) |
| A test with the real NDI runtime or the official header | Not done | - | `M-STREAM-4`, `M-STREAM-5` (manual) |
| NDI sender rate, alpha, groups | Not changed, documented | KI-22 | - |
| SDI output | Not built | - | - |
| Real camera, server, OBS, vMix, MediaMTX, another SRT implementation | Not run | - | `M-STREAM-6`, `M-STREAMOUT-5` (manual) |
