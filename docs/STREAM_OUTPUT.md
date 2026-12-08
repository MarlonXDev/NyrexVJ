# Network output: SRT and RTSP, and the separate status of NDI and SDI

Version 0.93.0. [ADR 0087](adr/0087-network-output-srt-and-rtsp-publisher-with-the-recording-encoder.md) has the reasons and the open questions, [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-31), [TESTING.md](TESTING.md) the tests, [STREAMS.md](STREAMS.md) the stream inputs and the NDI runtime, [MEDIA.md](MEDIA.md) the recording that shares the encoder.

## What this version gives you

Nothing changes until you start it. The output is off by default, it never starts from a saved address and it never starts by itself. While it is off, no encoder, no thread, no connection and no port exist. The page is Settings, Output, **Network output (SRT, RTSP)**; the Output menu has **Start network output**, **Stop network output** and **Network output settings...**.

| Address | Role | What NyrexVJ does |
| --- | --- | --- |
| `srt://host:9000` | SRT caller | Connects to a receiver that already waits and sends MPEG-TS over SRT. |
| `srt://:9000?mode=listener` | SRT listener | Opens the port and waits until a receiver connects. This opens a port on this computer. Since 0.108.0 ([ADR 0116](adr/0116-settings-version-stamp-stream-secrets-file-and-listener-scope.md)) the output page marks a listener that is not on `127.0.0.1` in orange with the port and a text that says who can connect; the behaviour is unchanged, an address without a host still listens on every network card and the output is **not** refused as the input is (KI-21). |
| `rtsp://server:8554/live` | RTSP publisher | Connects to an RTSP server that is already running (for example MediaMTX) and publishes to the path, over TCP. The address needs a path and takes no options. A login goes in the address (`rtsp://user:pass@server:8554/live`); it was tested against a small test server that answers `401` with Basic and Digest, see "Peer scenarios" below. |

Everything else is refused with a message before anything starts: `udp://`, `http://`, `file://`, `rtmp://`, an SRT address without a port, an RTSP address without a path or with options, and any option that the SRT input does not allow either. The address is checked with the same rules as a stream input (`src/core/stream_url.cpp`, `makeOpenPlan`), and a password in it is hidden in the window and in the log. Since 0.108.0 the password and the SRT `passphrase` and `streamid` are saved in `stream_secrets.json` and not in `settings.json`, and FFmpeg gets the SRT ones as options and not in the address ([STREAMS.md](STREAMS.md), [ADR 0116](adr/0116-settings-version-stamp-stream-secrets-file-and-listener-scope.md), KI-20).

The picture is the main picture (`engine_.outputTexture()`, the same picture as the recording takes), scaled to the size you choose, without transparency. There is **no sound**. The encoder and the converter are the ones of the recording ([MEDIA.md](MEDIA.md)): H.264 on the processor (`libopenh264`, the only software H.264 encoder that the recorder uses), and H.264 and HEVC on the graphics card (NVENC, Quick Sync, AMF) where the computer and the FFmpeg that was found have them. A codec that does not work on this computer is not offered.

| Profile | SRT latency | Key frame every | Queue | A receiver may stop taking data for | Pool of pictures |
| --- | --- | --- | --- | --- | --- |
| Low latency | 120 ms | 0.5 s | 3 pictures | 1.5 s | 6 |
| Balanced (default) | 250 ms | 1 s | 6 pictures | 3 s | 9 |
| Smooth | 800 ms | 2 s | 10 pictures | 6 s | 10 |

(`kProfiles` in `src/core/stream_output.cpp`. The pool is the queue plus 3, between 4 and the pool size of the recording, and it is memory on the processor side: width times height times 4 bytes per picture, for example 7.9 MiB at 640x360 and 71.2 MiB at 1920x1080 with the Balanced profile.)

**RTSP: which role.** NyrexVJ is only a publisher (the RTSP `ANNOUNCE` and `RECORD` side of a client). It runs **no RTSP server**, so a viewer cannot open `rtsp://` on the NyrexVJ computer. To give viewers an RTSP address, publish to a server and let them open the server. A server inside NyrexVJ would open a port, need authentication, sessions and a second set of limits, and would be code that nobody has run against a real client; it was not built (ADR 0087, open question 1).

## SDI and NDI: separate status

The block **Video connections** on the same page shows three lines on purpose, because they have three different states of evidence:

| Connection | State in this version | Evidence |
| --- | --- | --- |
| Network (SRT, RTSP) | Built and run against FFmpeg and a test server on loopback | `nvj_stream_output_tests`, `scripts/test_stream_output.py` |
| NDI | Output and input exist since earlier versions ([CHANGELOG.md](../CHANGELOG.md), [STREAMS.md](STREAMS.md)). The runtime and the version it reports are shown. Checked **only against a stand-in library** and, for the layout of the structures handed to the runtime, by compile-time checks against this repository's own numbers (not against the official header), never against the real NDI runtime, never with a second NDI computer, so **NDI 6 stays not verified** (KI-22). The sender declares 60/1 frames per second whatever the show renders and sends one picture per rendered picture without a pacing of its own ([STREAMS.md](STREAMS.md)); how a real receiver reacts was not run. The NDI SDK licence was not evaluated here: NyrexVJ does not ship, link or include the SDK, it loads the runtime that the person installed | `nvj_ndi_tests`, `nvj_ndi_v3_tests`, `--output-selftest` with `tests/fake_ndi.cpp` |
| SDI (Blackmagic DeckLink) | **Output through FFmpeg's DeckLink device, since 0.121.0, only with an FFmpeg that has it** ([ADR 0159](adr/0159-sdi-output-through-the-decklink-device-of-a-user-supplied-ffmpeg.md)). It needs an FFmpeg that was built with DeckLink support (FFmpeg's `configure` allows it only together with `--enable-nonfree`, and such a build cannot be redistributed, so the FFmpeg that NyrexVJ downloads or ships cannot have it) and a DeckLink card. NyrexVJ contains no part of the Blackmagic SDK. `src/media/sdi_output.*` lists the devices with `avdevice_list_output_sinks`, opens the `decklink` muxer with a fixed mode (1080p 23.98 to 60, 1080i 50 and 59.94, 720p 50 and 59.94, 2160p 25 and 50), sends 8 bit UYVY (Rec. 709, limited range, converted by `src/core/sdi_format.*`) through the `wrapped_avframe` encoder on a thread of its own, repeats the last picture when none is new, scales a picture of another size, and on an error reports it and opens again every two seconds. No sound. The page shows the device, the mode, the state and the counters. | `nvj_stream_output_tests`: the mode table, the colour conversion with fixed values, and the whole sender against FFmpeg's `null` muxer (pictures paced at the mode rate, repeated, scaled, a muxer that is missing reported as lost); no DeckLink FFmpeg and no card were available |

An SDI **input** card that the system shows as a camera works as a camera input as before ([LIVE.md](LIVE.md)); that is not an SDI output and no claim is made for any card.

## What happens when the connection is bad

- **No receiver yet, or the receiver is gone.** NyrexVJ keeps going. It tries again after 0.5 s, 1 s, 2 s, 4 s, 8 s and then every 10 s (`ReconnectPolicy` of the live inputs). Every attempt that fails is counted (`connectAttempts`). A connect attempt gets the write deadline of the profile plus 5 s. An SRT listener waits without a deadline until a receiver comes, a stop is pressed, or the output is finished.
- **No pictures are taken while there is no connection.** The render thread asks the recorder whether it is suspended and returns at once when it is, so nothing piles up and no encoder runs for nothing. Pictures that were read back at the moment of the loss are counted as `framesAway`.
- **A receiver that is connected but does not take data.** Every write has a deadline (1.5, 3 or 6 s by profile, `AVIOInterruptCB`). A write that takes longer than that counts as lost even when it returns without an error (`sendTimeouts`), the connection is closed and the retry starts. Until then the queue is bounded (3, 6 or 10 pictures): when it is full the **oldest** picture is dropped (`framesStale`) and the render thread is never blocked.
- **After every (re)connect** the muxer is opened new, the next picture is forced to be a key frame, the times of the pictures start again from zero and pictures with a negative time are dropped, so a receiver can show a picture at once and the stream has no jump back. With RTSP every session started with an IDR picture in the measurement below.
- **A receiver that vanishes without closing the connection (SRT).** The SRT library notices that only after its own idle time of about 5 seconds. FFmpeg has no option to shorten it (the `timeout` option of the URL does not change it), so the page shows "Sending" for about 5 s after a pulled cable or a killed receiver. RTSP over TCP notices a closed connection at once.
- **Stopping.** Stop flushes the encoder, writes the end of the stream and closes the connection (0.0 to 0.23 s in the measurements). A stop while a connect attempt or a retry is under way cancels it (0.0 s in the run without a receiver). A stop while an SRT listener waits is meant to interrupt the wait, but that case was not run on its own. If the program is closed while the output runs, it is stopped in the shutdown.

## Tests and measurements

Environment of all numbers: Linux x86-64 cloud container, 2 cores, 8 GB, Xvfb, Mesa llvmpipe (software OpenGL 4.5), **no graphics card**, loopback network (127.0.0.1), FFmpeg 8.1 LGPL shared SDK (`srt`, `mpegts`, `rtsp` muxers, `libopenh264`) for the program and the receivers, release build of the branch `feature/stream-output`, the composition `Neon Club` at 960x540. One run per row (**not a statistic**); the processor of the container is shared and the program and the encoder compete for the same two cores.

Commands:

```
ctest --test-dir build
LD_LIBRARY_PATH=$FFMPEG_SDK/lib python3 scripts/test_stream_output.py --binary build/NyrexVJ --ffmpeg $FFMPEG_SDK/bin/ffmpeg --out stream-out.json
build/NyrexVJ --fresh --no-update-check --no-welcome --stream-out-selftest "balanced@srt://127.0.0.1:9000|seconds=6" --bench-out one.json
python3 scripts/test_stream_output.py ... --scenario srt_pass_caller --scenario srt_pass_caller_wrong --scenario srt_pass_listener --scenario srt_pass_listener_wrong --scenario rtsp_basic --scenario rtsp_digest --scenario rtsp_digest_qop --scenario rtsp_basic_wrong --scenario rtsp_digest_wrong --scenario rtsp_no_credentials --scenario leak_srt_output   (the eleven peer scenarios; all are in the default list)
```

The driver starts its own virtual display and its own receivers (`ffmpeg` for SRT and RTSP, a small RTSP record server written for the test that parses the RTP packets and checks the NAL types and the sequence numbers), starts the program with `--stream-out-selftest`, and checks the picture at the receiver: the output shows a colour that changes on a fixed beat, the receiver cuts the pictures to 64x36 pixels and the driver reads the colour and the time. All 15 results passed in one run (0.93.0); with the eleven peer scenarios the default list has 26 results (see "Peer scenarios" below the table).

| Scenario | What it shows | Result |
| --- | --- | --- |
| refused addresses | 6 addresses (`udp`, `file`, `http`, `srt` without a port, `rtsp` without a path, `rtsp` with options) | all refused with a message, nothing started |
| no receiver | SRT caller to a port where nobody listens, 5 s | 3 connect attempts, no crash, 0 pictures encoded, stop in 0.0 s, worst capture 0.01 ms |
| SRT caller | receiver `ffmpeg -listen`, Balanced, 640x360 | connected 0.07 s after start, H.264 640x360 at the receiver, the changing colour read correctly, stop in 0.21 s |
| SRT listener | receiver `ffmpeg` as caller | connected 0.08 s after start, the same checks passed |
| RTSP publisher | own RTSP record server | connected 0.10 s after start, the same checks passed, stop in 0.01 s |
| reconnect, SRT caller | the receiver is killed and started again | loss seen 5.32 s after the kill (SRT idle time), picture again 0.26 s after the new receiver, 1 reconnect, 2 connect attempts |
| reconnect, SRT listener | the same | loss seen after 5.12 s, picture again 0.06 s after the new receiver |
| reconnect, RTSP | the server is stopped and started again | loss seen 0.05 s after the stop, picture again 2.05 s after the new server (4 connect attempts, 0.5 s, 1 s and 2 s apart) |
| stall, SRT | the receiver is frozen (SIGSTOP), then ended, and a new receiver is started | loss seen after 5.2 s, the output connected to the new receiver afterwards; queue maximum 1 (the SRT library takes the data, so this case tests the loss detection and not the queue); render thread: worst capture 34.8 ms against a frame time p99 of 110 ms (59 ms without the output) |
| stall, RTSP | a TCP reader that stops reading, 1920x1080, Balanced | write deadline 3.0 s hit once (`sendTimeouts` 1), the queue reached its bound of 6, 65 pictures were dropped as stale, the pool stayed at 9 pictures (71.2 MiB), the worst capture was 48.3 ms, a second session started with an IDR picture first (both sessions) |
| delay per profile | the change of the colour in the output against the change at the receiver, SRT caller, 10 s | see the table below |
| NyrexVJ to NyrexVJ | one program sends to a second program that has an SRT listener stream input | the receiver was live, 640x360 H.264, the middle pixel red (254, 0, 0), 34 pictures received, 73 sent |

**Peer scenarios** (build 0.106.0-dev, the same container, `ffmpeg` 8.1 SDK for the program and the receivers; the default list has 26 results now and all 26 passed in one run of 472 s, on a machine whose load average was between 1.5 and 3.6 on two cores because other jobs ran in the same container; one run each, **not a statistic**). Eleven are new:

| Scenario | What the peer does | What the program did |
| --- | --- | --- |
| `srt_pass_caller` | `ffmpeg` listens with a passphrase, the program calls with the same | connected 0.05 s after start, H.264 at the receiver, 119 pictures received of 150 encoded |
| `srt_pass_caller_wrong` | the same with a wrong passphrase | 5 connect attempts, nothing encoded, no picture at the receiver; the status said "Input/output error" at 0.107.0 and says "Input/output error. The SRT connection was refused at once. The passphrase is probably not the same on both sides, or the sender does not use encryption." since ADR 0139 (rerun: the same 5 attempts, the same text); the receiver's own output says "rsp(REJECT): 1010 - Incorrect passphrase" (KI-53); the passphrase was on the console of the program 5 times at 0.107.0 (one line per attempt, KI-20) and 0 times since ADR 0116 |
| `srt_pass_listener` | the program listens with a passphrase, `ffmpeg` calls with the same | connected 0.08 s after start, H.264 at the receiver, 105 pictures received of 136 encoded |
| `srt_pass_listener_wrong` | the same with a wrong passphrase | no picture; the program stays in one connect attempt and shows no message, while the caller was started 81 times and got no picture (KI-53) |
| `rtsp_basic`, `rtsp_digest`, `rtsp_digest_qop` | own RTSP record server answers `401` with Basic, Digest, Digest with `qop=auth` | connected 0.12 to 0.13 s after start; the server accepted ANNOUNCE, SETUP and RECORD after one challenge each and received 368, 427 and 440 RTP packets; the password was not in the program's log, its log file or its console output |
| `rtsp_basic_wrong`, `rtsp_digest_wrong` | the server refuses the password | 5 connect attempts, nothing encoded, 10 challenges, the client answered 5 times with the wrong password, nothing accepted; the status says "Server returned 401 Unauthorized (authorization failed)" in this run |
| `rtsp_no_credentials` | the server asks for a login, the address has none | the same, and the client sent no credentials |
| `leak_srt_output` | a dead SRT address with passphrase and `streamid` | 2 connect attempts; 2 lines of FFmpeg's own output on the console, none with the passphrase or the `streamid` (the program gives both to FFmpeg as options, [ADR 0116](adr/0116-settings-version-stamp-stream-secrets-file-and-listener-scope.md)); the program's log, log file and data folder did not hold them either. The scenario fails when one does (it measured the leak at 0.107.0: 2 lines with each value, KI-20) |

For a refused RTSP login the status text is not stable: across 12 runs of the three refused-login scenarios it was "Server returned 401 Unauthorized (authorization failed)" 8 times and "Invalid data found when processing input" 4 times, with the same FFmpeg line ("401 (Unauthorized)") in the log; the test server keeps the connection open after its `401`, and the cause was not tracked down (KI-31). The scenarios therefore check that nothing was accepted, the number of challenges and the client's answers, and only record the text. The server is a small Python class of the script that checks Basic and Digest (RFC 2617, with and without `qop`; its digest calculation is checked against the RFC example first), so the scenarios test the **FFmpeg RTSP muxer and the way NyrexVJ hands the address to it**, not a real server such as MediaMTX.

The encrypted SRT scenarios need an `ffmpeg` with libsrt; without one they are reported as "not run". **Use the same SDK `ffmpeg` as the continuous build for the receivers.** With the system `ffmpeg` 6.1.1 of this container as the receiver, `srt_pass_listener` failed: the receiver, a caller with the right passphrase, was rejected by the sending listener with BADSECRET, while the program showed itself connected and encoded pictures. The same pair of builds without NyrexVJ (an 8.1 listener as sender and a 6.1.1 caller) fails the same way and the other combinations work, so this is an interaction of two SRT library builds and not of NyrexVJ's code, but it was not traced into the library (KI-53). The scenario prints a diagnostic line for this case.

The two scenarios `reconnect_srt_caller` and `reconnect_rtsp` need the first receiver to get 8 pictures before it is killed 2.5 s after the connection. On a busy machine (load average 3 to 4 on two cores, other jobs compiling and running programs in the same container) they failed in a first full run (0 and 2 pictures), and `reconnect_rtsp` failed in two of three single runs at that load (5 and 7 pictures, a third run gave 9 and passed) while it passed in three single runs at a load of about 1.1 to 1.5 (24, 24 and 29 pictures). In the same first full run `srt_pass_listener` failed once because the receiving `ffmpeg` printed "Application provided invalid, non monotonically increasing dts to muxer"; it passed in every later run (a single run, the final full run). On this evidence it is a limit of the test on a loaded two core machine (the code of the output was not changed by this work), and it is the reason the numbers above say how loaded the machine was. The cause of the repeated time stamp at the receiver was not examined.

**Delay from a picture in NyrexVJ to the same picture at the receiver** (the time of the colour change in the output, taken from the program's own log, against the time that the receiver's pictures show it; the same computer, so the same clock):

| Profile | SRT latency | Median | p95 | Smallest | Changes timed |
| --- | --- | --- | --- | --- | --- |
| Low latency | 120 ms | 309 ms | 332 ms | 299 ms | 10 |
| Balanced | 250 ms | 450 ms | 499 ms | 419 ms | 9 |
| Smooth | 800 ms | 991 ms | 1029 ms | 976 ms | 7 |

In all three profiles the median is the SRT latency plus about 190 to 200 ms. That rest contains the readback of the pictures (three slots, and the show here runs at 40 to 45 ms per picture), the encoder, the receiver's decoder and the pipe to the driver; it was **not** split further. A real graphics card renders and reads back faster, so lower numbers are expected there, but that was not measured. These numbers are not glass to glass: no screen, no camera and no network are in them.

**Cost for the show** (the frame time of the whole program with the output connected against the same run without it, the time the render thread spent in the capture, and the memory of the pool):

| Output size, profile | Frame time p50 / p95 / p99 without the output | with the output | Capture on the render thread p50 / p95 / max | Pool |
| --- | --- | --- | --- | --- |
| 640x360, Balanced, SRT caller | 40.0 / 53.4 / 66.5 ms | 47.8 / 62.0 / 71.8 ms | 6.9 / 10.3 / 22.6 ms | 7.9 MiB |
| 640x360, Low latency | 43.7 / 57.4 / 68.8 ms | 46.3 / 53.4 / 60.8 ms | 5.5 / 7.8 / 22.1 ms | 5.3 MiB |
| 640x360, Smooth | 44.0 / 50.3 / 61.8 ms | 44.2 / 57.9 / 67.5 ms | 5.3 / 7.3 / 23.1 ms | 8.8 MiB |
| 1280x720, Balanced (the connected part of the SRT stall run) | 45.0 / 53.9 / 59.1 ms | 61.5 / 84.2 / 110.0 ms | 13.1 / 18.1 / 34.8 ms | 31.6 MiB |
| 1920x1080, Balanced (the connected part of the RTSP stall run) | 40.0 / 51.6 / 59.6 ms | 65.1 / 96.7 / 109.4 ms | 18.2 / 28.2 / 48.3 ms | 71.2 MiB |

These are the numbers of a machine whose two cores render the show with software OpenGL and encode the stream at the same time (the whole program used 173 to 188 percent of one core, of 200 possible), so they show how much work the output adds in this setup, not what it costs on a graphics card. **Not measured:** the use of a graphics card, graphics memory (there is none), and the frame time of a real show on a real card. The readback and the scaling are the recorder's: they run on the render thread (the capture column) and cost more with a larger size; the encoding and the sending run on their own thread at background priority.

## Not tested (so far)

A real network with loss, reordering or jitter; a real streaming server (MediaMTX, OBS, vMix, a camera server) as the receiver, with its own transport and authentication rules (the login scenarios use a test server written for them); SRT encryption (`passphrase`) with another SRT implementation than `ffmpeg` as the receiver (the second implementation of ADR 0139, `scripts/test_srt_peers.py`, covers the stream **input** only; the output was not run against a receiver that uses libsrt directly); 1080p and 4K over two computers with loss, which has a protocol and a sheet in [STREAMS.md](STREAMS.md) ("Measurement protocol for two computers") and is not run; a firewall; Windows (built and unit tested in the continuous build only); the hardware encoders of a graphics card (NVENC, AMF, Quick Sync) and HEVC, which the container does not have; the output together with a recording at the same time (two encoders); running next to VRChat; the delay with a real graphics card; the real NDI runtime and NDI 6; any SDI card; sound. These are in [TESTING.md](TESTING.md) as manual tests `M-STREAMOUT-1` to `M-STREAMOUT-6`.

## Not built

- An RTSP server (see above), RTSP over UDP and multicast, a UDP output, RTMP output.
- Sound in the stream.
- The Blackmagic SDK itself, sound over SDI, 10 bit over SDI, and a DeckLink FFmpeg in the release.
- A choice of what is sent. Only the main picture is sent; a layer or an output as a source would be a new sender kind in the video routing ([OUTPUTS.md](OUTPUTS.md)).
- A saved list of several outputs. There is one output, one address.
- Keeping `stream_secrets.json` in the credential store of the operating system; the secrets of this address are out of `settings.json` and in a file of mode 0600 on Linux, nothing more (KI-20).

## For developers

- `src/core/stream_output.hpp/.cpp`: the roles, the profile table, the address check (`checkTarget`, on top of `stream::makeOpenPlan`), `normalize`, the codec ids, `toRecordSettings`, the bit rate estimate. No FFmpeg, no OpenGL; `nvj_stream_output_tests` (118 checks).
- `src/media/video_recorder.hpp/.cpp`: the network mode of the recorder. `setNetworkTarget`, `LinkState`, the thread `runNetwork` (connect, send, deadline, reconnect), `writeNetworkPacket`, the counters in `RecordStats`. The file mode is unchanged.
- `src/render/recorder.hpp/.cpp`: `startNetwork`, the suspended state and the status fields.
- `src/media/sdi_probe.hpp/.cpp`: the status of DeckLink support in the FFmpeg that was found.
- `src/media/sdi_output.hpp/.cpp`, `src/core/sdi_format.hpp/.cpp`, `src/render/sdi_readback.hpp/.cpp`: the SDI output.
- `src/app/ui_stream_out.cpp`: the page, the menu actions, the status bar. `src/app/stream_out_selftest.cpp`: `--stream-out-selftest`.
- `scripts/test_stream_output.py`: the scenario driver; no extra Python packages.
