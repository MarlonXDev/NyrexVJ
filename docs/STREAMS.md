# Network streams: RTSP, SRT and UDP input, and the NDI runtime

Version 0.55.0. [ADR 0048](adr/0048-network-stream-inputs.md) has the reasons, [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-19 to KI-22, KI-53), [TESTING.md](TESTING.md) the tests, [LIVE.md](LIVE.md) the other live inputs.

## What this version gives you

Nothing changes until you switch it on. With **Allow network stream inputs** off (the default) no stream thread, socket, decoder or port exists, and the four clips **Stream Input 1** to **Stream Input 4** stay empty. The switch is in the details of a Stream Input clip under **Network stream input**. The inputs also need the FFmpeg libraries that video clips and cameras already use ([DEPENDENCIES.md](DEPENDENCIES.md)); without them the page says so and nothing is opened.

| Scheme | Example | What it does |
| --- | --- | --- |
| `rtsp://` | `rtsp://192.168.1.20:8554/live` | Connects to a camera or server and reads the video over TCP (interleaved). User name and password go in the address (`rtsp://user:pass@host/path`). |
| `srt://` | `srt://host:9000` or `srt://192.168.1.5:9000?mode=listener` | Connects to a sender (caller), or opens a port and waits for a sender (listener). Options: `latency`, `rcvlatency`, `peerlatency`, `connect_timeout`, `timeout`, `pkt_size`, `passphrase`, `streamid`, `mode`. |
| `udp://` | `udp://@192.168.1.5:5000` | Opens a port and receives MPEG-TS packets. Options: `fifo_size`, `buffer_size`, `overrun_nonfatal`, `reuse`, `pkt_size`, `timeout`, `localaddr`. |

**Which address a listener uses.** A `udp://` address and an `srt://` address with `mode=listener` open a port. Since 0.108.0 ([ADR 0116](adr/0116-settings-version-stamp-stream-secrets-file-and-listener-scope.md)) an input accepts such an address only when it names the address of one network card or `127.0.0.1` (for example `udp://@192.168.1.5:5000`, `srt://127.0.0.1:9000?mode=listener`). An address without a host (`udp://@:5000`, `udp://0.0.0.0:5000`, `srt://:9000?mode=listener`, `[::]`) would listen on every network card, so it is refused with a message and a button, **Only this computer**, that changes it to `127.0.0.1`, unless the check box **Listen on all network addresses** next to the address is ticked. The check box is off for a new installation; a settings file that already has such an address keeps it working. The page shows a listener on one card in orange (anyone on that network can send to the port) and a listener on `127.0.0.1` as local. The listener of the network output keeps its behaviour and is only marked in orange ([STREAM_OUTPUT.md](STREAM_OUTPUT.md), KI-21).

Three profiles trade delay against smoothness (Settings of the clip, **Profile**):

| Profile | Allowed lag before a jump | SRT latency | Probe size | Analysis time | Maximum delay | FIFO | No buffering flag |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Low latency | 0.4 s | 120 ms | 1,000,000 bytes | 0.7 s | 0 | 7168 | yes |
| Balanced (default) | 1.0 s | 250 ms | 2,000,000 bytes | 1.5 s | 0.2 s | 14336 | yes |
| Smooth | 2.0 s | 800 ms | 5,000,000 bytes | 3.0 s | 0.5 s | 28672 | no |

(`kProfiles` in `src/core/stream_url.cpp:12`.)

What is **not** here: audio from streams, a UDP **output** (SRT and RTSP output came with 0.93.0, see [STREAM_OUTPUT.md](STREAM_OUTPUT.md)), RTSP over UDP or multicast, any SDK for an SDI card, HDR or 10 bit paths, any claim that a stream is encrypted or authenticated beyond what the sender and FFmpeg do. See "Not built" below.

## NDI: which version is it?

The prompt asked for NDI 6 and for proof. What the code does and does not prove (code of 0.54.0 at commit `5cb5f7a`, and this version):

| Question | Answer | Evidence |
| --- | --- | --- |
| How is the NDI runtime found? | Loaded at run time, never linked: `Processing.NDI.Lib.x64.dll` on Windows, `libndi.so.6`, `libndi.so.5`, `libndi.so` on Linux, `libndi.dylib` on macOS | `src/core/ndi_runtime.cpp:71`, `:83`, `:89`-`:96` (before) |
| Which functions are used? | `NDIlib_initialize`, `NDIlib_send_create`, `NDIlib_send_send_video_v2`, `NDIlib_find_create_v2`, `NDIlib_recv_create_v3`, `NDIlib_recv_capture_v2` | `src/core/ndi_runtime.cpp:120`-`:132` (before) |
| Does the repository prove that a user has NDI 6? | No. It looks for `libndi.so.6` first and `libndi.so.5` second, and takes whichever it finds. Nothing in the repository was built against a vendor header of a given version. **NDI 6: NOT VERIFIED** | read from the code |
| What is new in this version? | The program asks the loaded runtime for `NDIlib_version`, cleans the text (printable ASCII only, at most 160 bytes) and shows it in the NDI output settings ("NDI runtime: ...", or "version not reported") and in the log. If the runtime has no `NDIlib_recv_capture_v2` but has `NDIlib_recv_capture_v3`, the receiver uses `v3` | `src/core/ndi_runtime.cpp:122`, `:139`, `:154`, `:159`, `:170` |
| What was tested? | A stand-in library (`tests/fake_ndi.cpp`) that answers like the runtime: with a version text, without one, and with only `v3` (`tests/fake_ndi.cpp` built a second time as `fake_ndi_v3`). Passes in `nvj_ndi_receive_tests` and `nvj_ndi_v3_tests` | `ctest`, 57 of 57 |
| Is the layout of the structures handed to the runtime checked? | Only against the numbers of this repository: `static_assert`s in `src/core/ndi_runtime.hpp` fix the offsets and widths of the five structures on 64 bit, the value of the colour format `UYVY_RGBA` (3), the highest bandwidth (100), the progressive frame format, the three frame types the receiver reads and the character codes of UYVY, UYVA, RGBX, RGBA, BGRX and BGRA. The numbers were written from the header as the repository mirrors it and from the NDI documentation, **not** from the official `Processing.NDI.Lib.h`, so they catch an accidental edit and not a wrong copy. A compile error is the test; `nvj_ndi_tests` builds it | `src/core/ndi_runtime.hpp`; `tests/fake_ndi.cpp` checks its own copies the same way |
| What was not tested? | The real NDI runtime, any real NDI source or receiver, any NDI 6 feature, the official header | KI-22 |

NDI audio and NDI metadata are not read: the receiver captures video only (`recvCapture(recv, &video, nullptr, nullptr, 100)`, `src/core/ndi_receiver.cpp:294`, before and after).

Two findings from reading the sender and the receiver for the real-world check, neither changed ([ADR 0115](adr/0115-ndi-srt-rtsp-peer-scenarios-and-what-the-stand-in-library-cannot-show.md), KI-22):

- **Sender rate.** `NdiSender` creates the sender with `clockVideo = false` and writes the rate 60/1 into every frame (`src/core/ndi_sender.cpp:63`, `:112`); `NdiOutput::send` is called once per rendered picture without a pacing of its own. A show that renders at 30 pictures per second therefore announces 60 and delivers 30. Whether a receiver copes with that, or shows a wrong rate, was not run. The stand-in library records what it is given but cannot show how a real receiver reacts, so no change was made without evidence.
- **Alpha.** The receiver asks the runtime for `UYVY_RGBA` (value 3). That setting is meant to give UYVY for pictures without alpha and RGBA for pictures with alpha, so alpha is expected to arrive as RGBA, which the program keeps (`video.hasAlpha = true`, `src/render/live_input.cpp:180`). The UYVA branch of the receiver drops the alpha; it would only matter if a runtime sent UYVA for this request, which the NDI documentation says it does not. No real source with alpha was ever run.

## Before and after: what really keeps what

"Before" cites the code of 0.54.0 (commit `5cb5f7a`), "after" the code of this version. "Measured" means a command in "Tests and measurements" below.

| Path | Before (0.54.0) | After (0.55.0) | Evidence |
| --- | --- | --- | --- |
| NDI receive | `NdiReceiver` captures UYVY, UYVA and RGBA video (`src/core/ndi_receiver.cpp:211`, `:217`, `:294`) | the same; `v3` fallback when the runtime lacks `v2`; the version is read | `nvj_ndi_receive_tests`, `nvj_ndi_v3_tests` |
| NDI send | `NdiSender` creates a sender with `clockVideo = false` and sends with `send_send_video_v2` (`src/core/ndi_sender.cpp:63`, `:66`, `:122`) | untouched | `--output-selftest` with the stand-in library |
| Spout (Windows) | `SpoutInput::ReceiveTexture` (`src/render/spout_input_win.cpp:156`); Windows only | untouched | not run here (no Windows) |
| Camera and capture card | DirectShow on Windows (`src/media/camera_capture.cpp:48`, `:59`), `swscale` to UYVY in the file itself (`:358`) | the conversion moved to `convertToUyvy` (`src/media/live_convert.cpp:15`) and the camera calls it (`src/media/camera_capture.cpp:315`); same result | `nvj_camera_tests` (121 checks) pass |
| Live state, lost signal, reconnect | `LiveStateMachine` and `ReconnectPolicy` (`src/core/live_source.hpp:14`, `:25`; lost after 1.5 s `src/core/live_source.cpp:116`, reconnect after 3 s `:121`, attempt timeout 6 s `:126`) | reused for streams; `LiveStatus` gained `jitterMs`, `resyncs`, `detail` (`src/core/live_source.hpp:101`-`:103`) | scenarios: loss seen after 1.4 to 1.5 s, recovered |
| Kinds of live input | NDI, camera, plugin (`LiveInput::sameConfig` `src/render/live_input.cpp:19`, creation `:81`, `:89`, `:104`) | adds `LiveKind::Stream` (`src/render/live_input.cpp:30`, `:107`) | scenarios; `--live-selftest` unchanged |
| Settings | no stream key | `streamInputEnabled` (default false), `streamInputs` (4 addresses), `streamProfile` (0 to 2, default 1) (`src/core/settings.cpp:286`-`:302`) | `nvj_stream_tests` (default left out of the file, round trip, a wrong profile or wrong types read as the default, an address over 1024 bytes dropped) |
| Recording | `VideoRecorder` writes files: H.264, HEVC, ProRes (`src/media/video_recorder.cpp:59`-`:67`, `:825`) | untouched; no network output | read from the code |
| Output of the picture to other programs | NDI and Spout only | the same | read from the code |
| Show without the feature | no stream code runs | no stream code runs: four empty clips and one line of NDI version text | `--live-selftest`, `--output-selftest`, smoke start unchanged |

## Matrix: protocol, platform, hardware

"Tested" means: run in this project's tests on the stated machine. Everything on a real network, a real camera, Windows or a real card is **not tested**.

| Protocol or path | Direction | Linux, FFmpeg 8.1 LGPL, software OpenGL (this container) | Windows | Real hardware or network |
| --- | --- | --- | --- | --- |
| RTSP over TCP | input | tested on loopback with a small RTSP server written for the test (MJPEG over RTP/JPEG, `scripts/test_stream_input.py`); H.264 and H.265 over RTSP were **not** run | built and the unit tests run in the continuous build; the receiver was not run | no real camera, no real network |
| RTSP over UDP or multicast | input | not used (refused: only TCP is set) | - | - |
| SRT caller | input | tested on loopback with `ffmpeg` as sender: MPEG-2 (Low latency, Balanced, Smooth) and H.264 (libopenh264, Balanced) | as above | no network loss, no real encoder |
| SRT listener | input | tested on loopback with `ffmpeg` as caller (MPEG-2, Balanced) | as above | opens a port, see KI-21 |
| RTSP with a login (`rtsp://user:pass@host/path`) | input | tested on loopback against a small RTSP server written for the test that answers `401` with Basic, Digest and Digest with `qop`: the right login gives a picture; a wrong or missing login gives no picture and the message "Server returned 401 Unauthorized (authorization failed)". This tests the FFmpeg client and the way the program passes the address on, **not** a real camera or server | as above | no real camera or server; other realms, a challenge on `OPTIONS` and other digest algorithms were not run (KI-19) |
| SRT with `passphrase` | input | encrypted SRT between `ffmpeg` (libsrt) and the program on loopback, both roles: the right passphrase gives a picture, a wrong one gives none; as caller the program shows the message "Input/output error" (the real cause, "Incorrect passphrase", appears only in the output of the SRT library of the other side), as listener it shows no message at all and keeps waiting while the sender tries again; the option is also range checked (`nvj_stream_tests`) | - | no other SRT implementation (OBS, vMix, a hardware encoder); see KI-53 |
| Nothing listening, RTSP | input | the program tries again with the gaps 0.5, 1.0, 2.0, 4.0, 8.0 and then 10 s, shows the state "searching" and the message "Connection refused", and shows no picture | - | - |
| UDP MPEG-TS, unicast | input | tested on loopback with `ffmpeg` (MPEG-2, Balanced); multicast was **not** tested | as above | no real network |
| HEVC, AV1, VP8, VP9 | input | allowed by the codec list; the decoders exist in the test SDK; none of them was run through a stream | - | - |
| Audio of a stream | input | discarded (`AVDISCARD_ALL`, `src/media/stream_capture.cpp:166`) | - | - |
| RTSP, SRT, UDP | output | **not built** | - | - |
| NDI input and output | both | tested only against the stand-in library; the layout of the structures is checked at compile time against this repository's own numbers, not against the official header | not run | real runtime never loaded (KI-22) |
| Spout | both | - | not run here | - |
| SDI | input | no SDK, no claim | - | only through a card that shows up as a camera (DirectShow or Video4Linux2); no card was ever used |

SDI: the program has no SDI code. A capture card with SDI inputs that offers itself as a camera works through **Camera or capture card** like any other camera, if its driver and the FFmpeg device library support it. Whether a given card does is hardware dependent and **not tested**.

## Licence and build check

- FFmpeg is used as before: loaded at run time from an LGPL shared build; NyrexVJ itself links nothing new ([DEPENDENCIES.md](DEPENDENCIES.md)).
- The test SDK (`ffmpeg-n8.1-latest-linux64-lgpl-shared-8.1`) reports `--enable-version3` without `--enable-gpl` and lists the protocols `srt`, `rist`, `udp`, `tcp` and `rtp`. The protocols and decoders therefore come from the FFmpeg build, not from NyrexVJ. A build without them answers with an FFmpeg error text, which is shown in the details of the clip.
- The Windows SDK of the continuous build is named `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1`; whether it contains `srt` was **not checked**.
- The system `ffmpeg` of the container (6.1.1, GPL, with `libx264`) was not used for any test of NyrexVJ's own receiving.

## Security

A stream is untrusted data, and so is the address that someone types or pastes. What the program does (`src/core/stream_url.cpp`, `src/media/stream_capture.cpp`):

- **Schemes.** Only `rtsp://`, `srt://` and `udp://`. `file:`, `http:`, `concat:`, `pipe:`, device names and everything else are refused before FFmpeg sees them. FFmpeg also gets a `protocol_whitelist` of exactly the protocols of that scheme (`src/core/stream_url.cpp:495`).
- **Address.** At most 1024 bytes (`:260`), only characters from a fixed list (everything else must be written as `%XX`), no `..` in the path, a valid host and a port from 1 to 65535. An SRT or UDP address has no path.
- **Options.** Only the keys in the table above, each with a range (for example `latency` 0 to 10,000,000 microseconds, `pkt_size` 188 to 1456 for SRT); an unknown key, a duplicate or a value out of range is refused with a message.
- **What a stream may be.** Video only; at most 8 streams in the container (`src/media/stream_capture.cpp:141`); every stream except the chosen video stream is discarded (`:166`); codecs H.264, HEVC, AV1, MJPEG, MPEG-2, VP8 and VP9 only (`src/core/stream_url.cpp:512`); a picture of 16 to 8192 pixels per side and at most 8192 x 4608 pixels (`:521`), checked before a frame buffer exists.
- **Time.** Every blocking call runs under a deadline and an interrupt callback (`src/media/stream_capture.cpp:122`, `:235`, `:265`), so a sender that never answers cannot hold the program.
- **Secrets.** `maskUrl` hides the password of an RTSP address and the values of options with names like `passphrase`, `streamid`, `pass`, `key`, `token` in the interface and the log; the input field shows dots when the address has a secret. Since 0.108.0 ([ADR 0116](adr/0116-settings-version-stamp-stream-secrets-file-and-listener-scope.md)) the same list (`isSecretKey` in `src/core/stream_url.cpp`) decides what is kept out of `settings.json`: the password, the `passphrase`, the `streamid` and the values of such option names are saved in `stream_secrets.json` (`src/core/stream_secrets.cpp`, mode 0600 on Linux, a temporary file and a rename) and the address in `settings.json` keeps the place empty. An address with a clear text secret from an earlier release loads as it is and is moved at the next save. A missing or damaged secrets file gives the address without the secret and a log line; a file that cannot be written gives a message and no clear text in `settings.json`.
- **Ports.** A UDP address and an SRT `mode=listener` open a port. An address without a host is refused unless **Listen on all network addresses** is ticked (see above); the page shows the port and the reach in orange (KI-21).
- **SRT options.** The `passphrase` and the `streamid` of an SRT address are given to FFmpeg as options (`makeOpenPlan` puts them in `secretOptions`, decoded the way FFmpeg decodes them from an address), not in the address, so the line `[srt @ ...] Connection to srt://... failed` of FFmpeg no longer holds them. Measured with the scenario `leak-srt-input`: 2 failed attempts, 2 FFmpeg lines, 0 with the passphrase or the `streamid`. Before this change the same scenario found the passphrase and the `streamid` in both lines (KI-20, [ADR 0115](adr/0115-ndi-srt-rtsp-peer-scenarios-and-what-the-stand-in-library-cannot-show.md)).
- **Not protected:** `stream_secrets.json` is plain text for any program of the same user and for a copy of the data folder; on Windows it has the permissions of the folder (no ACL, no DPAPI, not run there). An RTSP password has no FFmpeg option, so it stays in the address that is given to FFmpeg and in memory; it was not found on the error output in the six login scenarios (KI-20).

Tested: `nvj_stream_tests` (541 checks at 0.108.0) and the scenarios `reject-codec`, `reject-size`, `garbage` and `corruption`. The last two send random bytes and a damaged MPEG-TS over UDP to the receiver; the program is not ended by a signal, writes no crash text, shows no picture and exits with code 1 (the self test got no usable picture); on the development computer this held in every run, but in two continuous builds in a row the `corruption` scenario ended with damaged memory (`malloc(): corrupted top size`); the cause was a picture conversion that wrote up to 28 bytes past its buffer for widths that are no multiple of 16, found with `valgrind` and fixed (KI-23). This is not a fuzz test and does not prove the absence of faults in FFmpeg's demuxers and decoders.

## Latency, jitter, drift, colour, alpha, audio, reconnect

- **Latency.** The `latencyMs` of the test is the time from the decoded frame to the upload into the texture (about 17 to 26 ms in the container, [numbers below](#tests-and-measurements)). It is **not** glass to glass: the sender's encoder, the network, the SRT latency (120, 250 or 800 ms by profile) and the output are not in it. Nothing was measured from camera to projector.
- **Jitter.** `JitterMeter` (`src/core/stream_clock.cpp:65`) averages the difference between the arrival step and the stream's own time step over 16 packets and shows it in milliseconds on the page.
- **Clock drift.** `LagTracker` (`src/core/stream_clock.cpp:23`) compares how late the picture is against the lowest lag seen, which rises by 1 ms per second so a sender whose clock runs slow is followed. When the lag stays above the limit of the profile for 0.5 s, the decoder is flushed and the input waits for the next key frame (at most 2 s, `kKeyWaitSeconds`); the page counts these as "catch-ups". `nvj_stream_tests` shows no jump for clock errors of plus and minus 500 ppm and of plus and minus 200 ppm over one hour of simulated time, and a first jump after 4 to 6.5 s when the stream is read at 80 percent speed (wall time 1.25 times stream time). A jump in the stream time of more than 5 s starts the measurement again.
- **Colour.** The picture is converted to 8 bit UYVY with the matrix the stream names (Rec. 709, or Rec. 601 for BT.470BG and SMPTE 170M); a stream that names none is read as Rec. 709 from 720 lines up and Rec. 601 below; full range only when the stream says so (`src/media/live_convert.cpp:43`-`:52`). HDR and 10 bit sources are converted to 8 bit without tone mapping. Whether the colours match another program's was **not checked** against a reference.
- **Alpha.** Streams carry none; the picture is opaque. NDI with alpha is unchanged: the receiver asks for UYVY, or RGBA when the source has alpha, and keeps the alpha of an RGBA picture; the UYVA branch would drop it. This was never run with a real source with alpha (see "NDI: which version is it?" and KI-22).
- **Audio.** Not read, for streams and for NDI.
- **Signal loss and reconnect.** The same state machine as NDI and cameras: after 1.5 s without a picture the state is "signal lost", the last picture or the placeholder stays, after 3 s the input reconnects, the delay between attempts starts at 0.5 s and doubles to at most 10 s, and an attempt is given up after 6 s. RTSP over TCP notices a closed connection at once (`src/media/stream_capture.cpp:272`); SRT and UDP notice it by silence. A listener waits for a sender: an SRT listener stays inside one attempt for up to an hour (`kListenSeconds`), UDP opens at once and the probe waits up to 6 s for packets.

## Tests and measurements

Environment of all numbers: Linux x86-64 cloud container, 2 cores, 8 GB, Xvfb, Mesa llvmpipe (software OpenGL 4.5), no graphics card, loopback network (127.0.0.1), FFmpeg 8.1 LGPL shared SDK for the program and the senders, release build of NyrexVJ 0.55.0 on the branch `feature/network-streams`. One run per row (**not a statistic**); the container's processor is shared.

Commands:

```
ctest --test-dir build
LD_LIBRARY_PATH=$FFMPEG_SDK/lib NYREXVJ_REQUIRE_VIDEO=1 python3 scripts/test_stream_input.py --binary build/NyrexVJ --ffmpeg $FFMPEG_SDK/bin/ffmpeg --out stream.json
python3 scripts/test_stream_input.py ... --scenario srt-h264 --scenario srt-low --scenario srt-smooth   (adds the three that are not in the default list)
python3 scripts/test_stream_input.py ... --scenario rtsp-basic --scenario rtsp-digest --scenario rtsp-digest-qop --scenario rtsp-basic-wrong --scenario rtsp-digest-wrong --scenario rtsp-no-credentials --scenario srt-pass-caller --scenario srt-pass-caller-wrong --scenario srt-pass-listener --scenario srt-pass-listener-wrong --scenario no-server-rtsp --scenario leak-srt-input --scenario listen-refused-udp --scenario listen-refused-srt --scenario listen-any-udp --scenario listen-any-srt   (the sixteen peer and address scenarios; all are in the default list of 25)
build/NyrexVJ --fresh --no-update-check --no-welcome --stream-selftest "balanced@udp://@127.0.0.1:5000" --bench-out stream-self.json
```

The driver starts its own virtual display, starts `ffmpeg` as sender (or a small RTSP server for the RTSP scenario), starts the program with `--stream-selftest`, waits for the phases "live", "lost" and "recovered" and checks the picture (a red picture arrives at the middle pixel). All 12 scenarios passed in one run of the final build (the nine defaults and `srt-h264`, `srt-low`, `srt-smooth`, named with `--scenario`); two earlier runs of the same code gave the same pass result and numbers within the noise of one run each (first picture 1.0 to 2.0 s, jitter 0.8 to 3 ms and 0.8 to 14 ms for RTSP over TCP, decode-to-upload 17 to 26 ms).

| Scenario | Profile | Codec, size | First picture | Picture rate | Jitter | Signal loss seen after | Recovered after |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SRT caller | Balanced | MPEG-2, 640x360 | 1.19 s | 25.0 | 3.03 ms | 1.43 s | 4.61 s |
| SRT listener | Balanced | MPEG-2, 640x360 | 1.26 s | 25.0 | 1.36 ms | 1.47 s | 4.61 s |
| UDP MPEG-TS | Balanced | MPEG-2, 640x360 | 1.97 s | 25.0 | 1.36 ms | 1.50 s | 4.93 s |
| RTSP over TCP (own server) | Balanced | MJPEG, 640x360 | 1.16 s | 25.0 | 0.83 ms | 0.0 s (connection closed) | 1.64 s |
| SRT caller | Balanced | H.264 (libopenh264), 640x360 | 1.13 s | 25.0 | 2.38 ms | 1.36 s | 4.63 s |
| SRT caller | Low latency | MPEG-2, 640x360 | 1.01 s | 25.0 | 1.71 ms | 1.42 s | 4.49 s |
| SRT caller | Smooth | MPEG-2, 640x360 | 1.50 s | 25.0 | 1.43 ms | 1.42 s | 4.95 s |

Profile run (the same stream over SRT, one start per profile): first picture 1.00 s, 1.19 s and 1.46 s; decode-to-upload 26.0, 20.5 and 20.7 ms; jitter 1.51, 2.17 and 1.41 ms for Low latency, Balanced and Smooth. The order of the first-picture times follows the probe sizes; the other differences are within the noise of one run each and show no profile effect.

Peer scenarios (build 0.106.0-dev, same container, FFmpeg 8.1 LGPL SDK for the program and for `ffmpeg` as sender; the default list of the script has 21 scenarios and all 21 passed in one run of 286 s, one run each, **not a statistic**). Twelve are new:

| Scenario | What the peer does | What the program did |
| --- | --- | --- |
| `rtsp-basic` | own RTSP server answers `401` with Basic, then accepts | picture after 1.36 s; the server accepted DESCRIBE, SETUP and PLAY; the password is not in the program's log, its log file or its console output |
| `rtsp-digest` | the same with Digest | picture after 1.13 s; same result |
| `rtsp-digest-qop` | the same with Digest and `qop=auth` | picture after 1.13 s; same result |
| `rtsp-basic-wrong`, `rtsp-digest-wrong` | the server refuses the password | 3 failed attempts in the window, no picture, message "Server returned 401 Unauthorized (authorization failed)"; the server saw the client answer the challenge with the wrong password 3 times and accepted nothing |
| `rtsp-no-credentials` | the server asks for a login, the address has none | 3 failed attempts, no picture, the same message; the client sent no credentials |
| `srt-pass-caller` | `ffmpeg` listens with a passphrase, the program calls with the same | picture after 1.84 s |
| `srt-pass-caller-wrong` | the same with a wrong passphrase | 3 failed attempts, no picture, message "Input/output error"; the sender's own output says "rsp(REJECT): 1010 - Incorrect passphrase" (KI-53) |
| `srt-pass-listener` | the program listens with a passphrase, `ffmpeg` calls with the same | picture after 1.21 s |
| `srt-pass-listener-wrong` | the same with a wrong passphrase | no picture, no failed attempt and no message (the program keeps waiting); the sender's `ffmpeg` failed with "Error opening output files: Input/output error" and was started again 41 times in the window (KI-53) |
| `no-server-rtsp` | nothing listens on the RTSP port | 9 attempts in the window, the gaps between them 0.52, 1.02, 2.02, 4.01, 8.03, 10.02, 10.00 and 10.01 s, state "searching", no picture, message "Connection refused" |
| `leak-srt-input` | a dead SRT address with passphrase and `streamid` | message "Input/output error"; 2 lines of FFmpeg's own output on the console, none with the passphrase or the `streamid`; the program's log, log file and data folder did not hold them either. The scenario fails when one does (it measured the leak at 0.107.0, KI-20) |
| `listen-refused-udp`, `listen-refused-srt` | `udp://@:PORT` and `srt://:PORT?mode=listener` with the check box off (`reject@`), a sender on `127.0.0.1` | the program exits 0, no picture, no connection, message "A listener on all network addresses is switched off. Name the address of one network card, ..." |
| `listen-any-udp`, `listen-any-srt` | the same two addresses with the check box on (`once,any@`) | a picture arrives (UDP after 2.23 s, SRT after 1.96 s) |

The RTSP server is the small Python class of the script (the same one as in the `rtsp-tcp-mjpeg` scenario, extended so that it answers `401` and checks Basic and Digest (RFC 2617, with and without `qop`); its digest calculation is checked against the RFC example first). The scenarios therefore test the **FFmpeg RTSP client and the way NyrexVJ hands the address to it**; they say nothing about how a real camera or server behaves. The two encrypted SRT roles need an `ffmpeg` with libsrt that supports a passphrase; without one the scenarios are reported as "not run" and are not counted as passed.

Other scenarios:

- `reject-codec`: a stream with MPEG-4 part 2 is refused with "The video codec is not allowed for network streams: mpeg4"; no picture is shown.
- `reject-size`: a stream of 8400x64 is refused with "The picture size is not allowed for network streams: 8400x64".
- `garbage`, `corruption`: see Security.
- Release after use: when the clip is removed from its layer the input and its graphics memory are released (`releasedWhenUnused`), and the thread count is not above its value before.
- Stopping: a stream input is asked to stop through the interrupt of every blocking FFmpeg call; if its thread has not ended after 3 seconds it is left behind, a log line names the step it was in (`open`, `probe`, `read`, `decode`, `convert` or `close`), and the next start gets a fresh input. This bound was tested with a stand-in thread that never ends (`nvj_stream_tests`), not with a real hang of FFmpeg, which has not been seen.

The rate is taken from the time stamps of the stream over windows of at least one second; an earlier version computed it from arrival times and showed 34.7 for a burst after the Smooth profile's buffer, which was a measuring fault, not extra pictures.

Everything else: `--live-selftest`, `--flow-selftest tests/data`, `--color-selftest tests/data`, `--output-selftest` (with `NYREXVJ_NDI_LIB=build/fake_ndi.so`), `--shader-selftest`, `--check-shaders` and `--api-selftest` exit with 0 at this version; the graphics here is software, so frame times mean nothing.

## Not tested (so far)

A real RTSP camera or server (the login scenarios use a test server written for them); H.264 or H.265 over RTSP; a real network with loss, reordering or jitter; encrypted SRT with another SRT implementation than `ffmpeg` (OBS, vMix, a hardware encoder); multicast; Windows (built and unit tested in the continuous build only); the real NDI runtime and the official NDI header; the NDI send rate and NDI alpha against a real receiver; any SDI card; HEVC, AV1, VP8 or VP9 streams; running next to VRChat; many streams at once on one machine; the graphics memory and processor use of four 1080p or 4K streams; a hardware decoder. These are in [TESTING.md](TESTING.md) as manual tests `M-STREAM-1` to `M-STREAM-6`.

## Not built

- A UDP **output**. SRT and RTSP output exist since 0.93.0, see [STREAM_OUTPUT.md](STREAM_OUTPUT.md); the RTSP output publishes to a server and NyrexVJ runs no RTSP server.
- RTSP over UDP and multicast.
- Audio from streams and from NDI.
- A promise for SDI. A card only counts as a camera.
- Keeping `stream_secrets.json` in the credential store of the operating system (Windows DPAPI or ACL, macOS Keychain, Linux Secret Service). The secrets are out of `settings.json` and in a file of mode 0600 on Linux, nothing more (KI-20).
- Hiding the four Stream clips while the feature is off. They show in the clip library and stay empty.

## For developers

- `src/core/stream_url.hpp/.cpp`: address parser, `maskUrl`, `makeOpenPlan` (what is handed to FFmpeg), the profile table, the limits. No FFmpeg, no OpenGL; `nvj_stream_tests`.
- `src/core/stream_secrets.hpp/.cpp`: the split of an address into the address with empty places and the secret values, the secrets file, the restore at load and the save at write; `nvj_stream_tests`.
- `src/core/stream_clock.hpp/.cpp`: `LagTracker`, `JitterMeter`; `nvj_stream_tests`.
- `src/media/stream_capture.hpp/.cpp`: the thread that opens, reads, decodes and hands frames to the live path; `StreamSupport` says whether it is compiled in and whether the libraries are found.
- `src/media/live_convert.hpp/.cpp`: the conversion to UYVY that the camera and the stream share.
- `src/app/bench.cpp`: `runStreamSelfTest` and `--bench-live SECONDS:stream:[profile@]ADDRESS`.
- `scripts/test_stream_input.py`: the scenario driver; no extra Python packages.
