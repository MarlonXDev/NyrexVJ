# Network output: RTMP, SRT and RTSP, and the separate status of NDI and SDI

Version 0.137.0. [ADR 0087](adr/0087-network-output-srt-and-rtsp-publisher-with-the-recording-encoder.md) has the reasons for the first version (SRT and RTSP, one target, no sound), [KNOWN_ISSUES.md](KNOWN_ISSUES.md) the open problems (KI-31), [TESTING.md](TESTING.md) the tests, [STREAMS.md](STREAMS.md) the stream inputs and the NDI runtime, [MEDIA.md](MEDIA.md) the recording that shares the encoder.

## What it does

The output is off by default and never starts by itself, not from a saved address and not from a show. While it is off, no encoder, no thread, no connection and no port exist. The page is Settings, Stream, **Network output (RTMP, SRT, RTSP)**; the Output menu has **Start network output**, **Stop network output** and **Network output settings...**.

One encoder makes the video once. Up to four targets send it at the same time, each on a thread of its own with a bounded queue, a status, a real bit rate, dropped frames and reconnects.

| Address | Role | What NyrexVJ does |
| --- | --- | --- |
| `rtmp://server/live` and a stream key | RTMP publisher | Connects to a streaming service or server and publishes with the key (FLV, H.264 and AAC). The part after the host is the application of the server (`live`, `app`, `live2?backup=1`). |
| `rtmps://server/app` and a stream key | RTMP over TLS | The same, encrypted. The certificate of the server is checked (`tls_verify`), a server without a trusted certificate gets neither the key nor the picture. |
| `srt://host:9000` | SRT caller | Connects to a receiver that already waits and sends MPEG-TS over SRT. |
| `srt://:9000?mode=listener` | SRT listener | Opens the port and waits until a receiver connects. The page marks a listener that is not on `127.0.0.1` in orange with the port and says who can connect (KI-21). |
| `rtsp://server:8554/live`, `rtspt://...` | RTSP publisher | Connects to an RTSP server that is already running (for example MediaMTX) and publishes to the path, always over TCP. The address needs a path and takes no options. A login goes in the address (`rtsp://user:pass@server:8554/live`). |

Everything else is refused with a message before anything starts: `udp://`, `http://`, `file://`, an RTMP address without an application or without a key, a login in an RTMP or SRT address, HEVC together with an RTMP target, an SRT address without a port, an RTSP address without a path or with options, and any option that the SRT input does not allow either (`streamout::checkTarget` on top of `stream::parseOutputUrl`).

**Stream key.** The key has a field of its own. When a whole address with the key at its end is pasted (`rtmp://server/live/KEY`), the last part moves into the key field. The key is handed to FFmpeg as the option `rtmp_playpath` and never as part of the address. It is saved only in `stream_secrets.json`, together with the address it belongs to: when the address in `settings.json` was changed by hand, the key is not used for the other server. The passwords, SRT passphrases and stream ids of all addresses are kept there too. Entries that older versions know stay in `entries`, the new ones are in `output`, so an older program still reads its own.

**Messages of FFmpeg.** FFmpeg writes its errors to the console of the program, and some servers repeat the wrong key in their answer. One filter (`src/media/ffmpeg_log.*`) handles these lines for every use of FFmpeg in the program: it hides the key, the passphrase and the password of the connection that writes the line, hides every registered secret, cuts each address to its host and drops control characters. The log file of the program never holds lines of FFmpeg.

## Settings

| Setting | What it does |
| --- | --- |
| Preset | Sets size, 30 pictures per second, constant bit rate, key frame interval and sound for a service and can be changed afterwards. See the table below. |
| Picture from | Composition, crossfader bus A or B, or output 1 to 4 with mapping. An output is taken as its window shows it, with slices, warp, masks and color correction. A virtual screen opens by itself. While a window output is closed the composition is sent and the page says so. It can be changed while the output runs. |
| Size, Frame rate | The picture is scaled to the size. A picture with another aspect ratio gets black bars. |
| Codec | H.264 on the processor (`libopenh264`), H.264 or HEVC on the graphics card (NVENC, Quick Sync, AMF), as far as the computer has them. |
| Bit rate | *Constant* with a value in kbit/s, or *By quality* as before (a target that follows size, frame rate and quality, with peaks of one and a half times on a graphics card). |
| Advanced: Profile | Low latency, Balanced or Smooth, see the next table. |
| Advanced: Key frame every | Automatic takes the value of the profile. |
| Advanced: H.264 profile | High or Main. |
| Advanced: Color range | Limited (16 to 235, usual for video) or full (0 to 255). The stream is marked accordingly. |
| Sound | Off or a source. AAC, 48 kHz, stereo, 128 to 320 kbit/s. Missing sound is filled with silence, so receivers that wait for both tracks do not stall. |
| Sound offset | -2000 to 2000 ms, also while the output runs. |

| Preset | Size | Bit rate | Key frame | Sound | Where the values come from |
| --- | --- | --- | --- | --- | --- |
| VRChat | 1920 x 1080 | 4000 kbit/s | 1 s | 192 kbit/s | A suggestion. The [HNode streaming guide](https://www.mintlify.com/Happyrobot33/HNode/guides/streaming) names 30 pictures per second, constant bit rate, a key frame every second, profile High, high quality tuning and 5000 kbit/s or more for a light grid |
| VRCDN | 1920 x 1080 | 3500 kbit/s | 1 s | 192 kbit/s | A suggestion, no official limit was found. The [VRCDN wiki](https://wiki.vrcdn.live/en/stream/troubleshooting) asks for a key frame interval of 1 |
| TopazChat | 1280 x 720 | 2000 kbit/s | 1 s | 320 kbit/s | Video up to 2 Mbit/s and AAC with 320 kbit/s are named in the [VRChat forum](https://ask.vrchat.com/t/topaz-chat-documentation/45955), the server address and the `rtspt://` link on the [page of the author](https://booth.pm/en/items/1756789) |
| Twitch | 1920 x 1080 | 6000 kbit/s | 2 s | 160 kbit/s | [Restream](https://support.restream.io/en/articles/73108-best-settings-for-streaming-software) names 6000 kbit/s, 2 seconds and 160 kbit/s for the sound |

The page warns when the bit rate is above the limit of the chosen service. No service was used in a test, see "Not tested".

| Profile | SRT latency | Key frame every | Pictures before the encoder | Seconds that a target may lag | A receiver may stop taking data for |
| --- | --- | --- | --- | --- | --- |
| Low latency | 120 ms | 0.5 s | 3 | 0.6 s | 1.5 s |
| Balanced (default) | 250 ms | 1 s | 6 | 1.5 s | 3 s |
| Smooth | 800 ms | 2 s | 10 | 4 s | 6 s |

(`kProfiles` in `src/core/stream_output.cpp`. The pool of pictures is the third column plus 3 and is memory on the processor side: width times height times 4 bytes per picture.)

**Encoder.** No B-frames in any mode. With *Constant* the target, the peak and one second of buffer are the same value. NVENC runs with the preset p5, the tuning `hq`, two passes in quarter resolution, `cbr`, `forced-idr` and no output delay; when a card refuses that, it is opened with p4 and one pass. The profile Low latency keeps the tuning `ll`. AMF and Quick Sync get the matching options. A key frame is forced when the show renders slower than the stream, so the interval holds in time and not only in pictures.

**RTSP: which role.** NyrexVJ is only a publisher. It runs no RTSP server, so a viewer cannot open `rtsp://` on the NyrexVJ computer. Publish to a server and let the viewers open that server.

## Sound

`StereoSource` (`src/media/stream_sound.hpp`) is asked once per picture for exactly the sound that belongs to the time since the last picture, so sound and picture share one clock. Off is the default. The test tone (440 Hz left, 660 Hz right) checks the way to the receiver without any music. A source that holds the whole system sound gets a warning, because with VRChat on the same computer the stream would send its own sound back as an echo.

The encoder thread keeps the sound within 40 ms of the time of the pictures and fills silence when a source gives nothing for more than 250 ms. After a time without any connection sound and picture start together again.

## SDI and NDI: separate status

The block **Video connections** on the same page shows three lines on purpose, because they have three different states of evidence:

| Connection | State in this version | Evidence |
| --- | --- | --- |
| Network (RTMP, SRT, RTSP) | Built and run against FFmpeg and test servers on loopback | `nvj_stream_output_tests`, `scripts/test_stream_output.py` |
| NDI | Output and input exist since earlier versions ([CHANGELOG.md](../CHANGELOG.md), [STREAMS.md](STREAMS.md)). The runtime and the version it reports are shown. Checked **only against a stand-in library** and, for the layout of the structures handed to the runtime, by compile-time checks against this repository's own numbers (not against the official header), never against the real NDI runtime, never with a second NDI computer, so **NDI 6 stays not verified** (KI-22). The sender declares 60/1 frames per second whatever the show renders and sends one picture per rendered picture without a pacing of its own ([STREAMS.md](STREAMS.md)); how a real receiver reacts was not run. The NDI SDK licence was not evaluated here: NyrexVJ does not ship, link or include the SDK, it loads the runtime that the person installed | `nvj_ndi_tests`, `nvj_ndi_v3_tests`, `--output-selftest` with `tests/fake_ndi.cpp` |
| SDI (Blackmagic DeckLink) | **Output through FFmpeg's DeckLink device, since 0.121.0, only with an FFmpeg that has it** ([ADR 0159](adr/0159-sdi-output-through-the-decklink-device-of-a-user-supplied-ffmpeg.md)). It needs an FFmpeg that was built with DeckLink support (FFmpeg's `configure` allows it only together with `--enable-nonfree`, and such a build cannot be redistributed, so the FFmpeg that NyrexVJ downloads or ships cannot have it) and a DeckLink card. NyrexVJ contains no part of the Blackmagic SDK. `src/media/sdi_output.*` lists the devices with `avdevice_list_output_sinks`, opens the `decklink` muxer with a fixed mode (1080p 23.98 to 60, 1080i 50 and 59.94, 720p 50 and 59.94, 2160p 25 and 50), sends 8 bit UYVY (Rec. 709, limited range, converted by `src/core/sdi_format.*`) through the `wrapped_avframe` encoder on a thread of its own, repeats the last picture when none is new, scales a picture of another size, and on an error reports it and opens again every two seconds. No sound. The page shows the device, the mode, the state and the counters. | `nvj_stream_output_tests`: the mode table, the colour conversion with fixed values, and the whole sender against FFmpeg's `null` muxer (pictures paced at the mode rate, repeated, scaled, a muxer that is missing reported as lost); no DeckLink FFmpeg and no card were available |

An SDI **input** card that the system shows as a camera works as a camera input as before ([LIVE.md](LIVE.md)); that is not an SDI output and no claim is made for any card.

## What happens when the connection is bad

- **Every target for itself.** A target that is slow, frozen or gone changes nothing for the others and nothing for the show. The encoder hands each packet to the queues of the connected targets and goes on.
- **No receiver yet, or the receiver is gone.** NyrexVJ tries again after 0.5 s, 1 s, 2 s, 4 s, 8 s and then every 10 s. The pause goes back to 0.5 s only after a connection that held for 20 seconds, so a server that accepts and closes at once is not asked twice a second. A connect attempt gets the write deadline of the profile plus 5 s. An SRT listener waits without a deadline until a receiver comes or a stop is pressed.
- **Refused.** A server that refuses the stream key or the login is asked again for 90 seconds, with the same growing pauses. From the first refusal on the page, the status bar and the menu bar say that the server refuses the stream and what to check. After a power cut or a crash many servers keep the old session for 30 to 60 seconds and refuse the new one, so a program that gives up after a few seconds would leave the stream off. When the server takes the stream, the message goes away. After 90 seconds of refusals the target stops with the same message. When all targets have stopped the output ends.
- **What counts as a refusal.** An answer that says so, a connection that the RTMP server closes before the stream starts, and a server with a key or a login that closes the connection within 6 seconds four times in a row, which is how some services answer a wrong key; for these the 90 seconds start with the first loss. A server that cannot be reached and a receiver that takes nothing (a timeout) are no refusals, they start the 90 seconds anew.
- **A target that was already live.** When a target has sent for 6 seconds since the program was started, refusals never end it, also after the output was stopped and started again: it goes on every 10 seconds. For this the program keeps a hash of the address and the key in memory, not the key itself, so a changed key counts as a new target.
- **Correcting a refused target.** Its address and its key can be changed while the output runs and are used at once. **Try again** asks the server at once and starts the 90 seconds anew.
- **Nobody connected.** No pictures are read back and no encoder runs.
- **A target that is too slow.** Its queue holds at most the seconds of the table above. When it is full, the waiting pictures are dropped and counted, the sound stays, and the target goes on at the next key frame. The stream keeps its time stamps, so the receiver shows the last picture during the gap and stays in sync.
- **A receiver that takes nothing.** A write that takes longer than the deadline closes the connection (`sendTimeouts`) and the retry starts.
- **After every connect** the encoder makes a key frame, and the times of picture and sound start at zero for this target.
- **A receiver that vanishes without closing the connection (SRT).** The SRT library notices that only after its own idle time of about 5 seconds, so the page shows "Sending" that long. RTMP and RTSP over TCP notice a closed connection at once.
- **Stopping.** Stop flushes the encoder, writes the end of the stream to every target and closes the connections, at most the write deadline later. A stop during a connect attempt or a pause ends it at once. If the program is closed while the output runs, it is stopped in the shutdown.

## Tests and measurements

### 0.137.0: RTMP, several targets, sound

Environment: Linux x86-64 cloud container, 2 cores that nine other build and test jobs used at the same time (load average 5 to 8), software OpenGL, so the show ran at only 5 to 8 pictures per second; loopback network; FFmpeg 8.1 LGPL (`libopenh264`, `aac`) for the program and for the receivers; the RTMP server is `scripts/rtmp_test_server.py`. One run per row, **not a statistic**. The numbers say how the logic behaves and nothing about speed.

| Scenario | What it does | Result |
| --- | --- | --- |
| `rtmp` | `ffmpeg -listen 1` records what the preset VRChat sends with the test tone | H.264 High, no B-frames, limited range, first picture a key frame, key frames 1.0 to 1.17 s apart (the pictures were 0.1 to 0.2 s apart), AAC 48 kHz stereo without a gap, sound and picture end within 30 ms of each other, 440 Hz only on the left and 660 Hz only on the right |
| `srt_sound` | the same over SRT with H.264 Main and full range | Main, marked as full range, the same checks of the sound passed |
| `rtsp_sound` | the same over RTSP with the preset VRCDN | passed |
| `rtmp_wrong_key` | the server answers `NetStream.Publish.BadName` and repeats the wrong key in its text | 5 connections in 6.4 s (the test shortens the 90 seconds to 6), the refusal was shown from the first answer on, then the target stops with "The server refuses the stream. Check the stream key and the address"; the key was not in the log, not in a file of the data folder and not on the console |
| `rtmp_wrong_key_closed` | the server accepts and closes at the first picture, as some services do | 4 connections in 7.4 s, the same message from the fourth loss on |
| `rtmp_wrong_app` | the server refuses the application | the same message, run only with the earlier rule of three attempts |
| `rtmp_busy_server` | the server refuses the right key for some time, as after a power cut, takes it later, is stopped and refuses again when it is back | 4 connections while it was busy, then the stream ran; after the restart it came back by itself |
| `rtmps` | a TLS server with a certificate that the program trusts, and one that it does not trust | the stream arrives; without trust no RTMP session starts and the key is not sent |
| `several_targets` | one encoder, four targets: RTMP, RTMP that is killed after 7 s and started again 4 s later, RTSP, and an address without a server | the first and the third got every picture (longest pause 0.22 to 0.27 s, 0 dropped); the killed one came back by itself, started with a key frame and with its time at zero; the last one was tried 6 times and nobody noticed |
| `slow_target` | two RTMP servers, one reads only 60 kB per second | the fast one got every picture; the slow one dropped 77 waiting pictures, its queue never held more than 1.7 s, it went on at a key frame each of the 4 times and was not disconnected |
| `aspect` | a picture of 360x640 in a stream of 640x360 | the picture is 202 pixels wide in the middle with black bars |

The older scenarios ran again with the new code: the refused addresses, no receiver, SRT caller and listener, RTSP, a receiver that is killed and started again in all three roles, a receiver that stands still (SRT and RTSP; the queue of the RTSP target reached 1.6 s and 12 pictures were dropped, the picture came back at a key frame), encrypted SRT in both roles with the right and a wrong passphrase, the RTSP login with Basic and Digest, right, wrong and missing. All passed. Several needed a second run because the machine was busy (a rounding of time stamps in the receiving `ffmpeg`, too few pictures before the receiver was killed, a program that needed more than 45 seconds to start); the script no longer depends on that. The delay was 0.90 s with Low latency, 1.03 s with Balanced and 1.50 s with Smooth at about 5 pictures per second, which says nothing about a real computer; the numbers below were measured at 20 to 25 pictures per second. NyrexVJ to NyrexVJ worked too.

Not run: the scenario `soak` (30 minutes, two targets, one of them restarted every two minutes, with a look at memory and at the offset of sound and picture).

### Measurements of the first version (0.93.0 to 0.107.0)

The numbers below belong to the first version: one target, no sound, bit rate by quality. The wrong login scenarios now go on for 90 seconds, which the test shortens to 6.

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

Any real streaming service (VRCDN, TopazChat, Twitch) and any real server such as MediaMTX, OBS or vMix as the receiver; VRChat as the viewer, and with it the choice between limited and full range and AAC sound over `rtspt://`; the hardware encoders (NVENC, AMF, Quick Sync) with their new options and HEVC, which the container does not have (only that FFmpeg knows the options was checked); Windows at run time; a real network with loss, reordering or jitter; a firewall; SRT encryption with another SRT implementation than `ffmpeg` as the receiver; the output together with a recording at the same time; the delay with a real graphics card; the real NDI runtime and NDI 6; any SDI card. These are in [TESTING.md](TESTING.md) as manual tests `M-STREAMOUT-1` to `M-STREAMOUT-6`.

## Not built

- An RTSP or RTMP server (see above), RTSP over UDP and multicast, a UDP output, SRT over the bonding modes.
- HEVC or AV1 over RTMP.
- Uncompressed sound over RTSP for players that cannot read AAC there.
- The Blackmagic SDK itself, sound over SDI, 10 bit over SDI, and a DeckLink FFmpeg in the release.
- A layer as the picture of the stream. An output with a slice that takes the layer does that.
- Keeping `stream_secrets.json` in the credential store of the operating system; it is a file of mode 0600 on Linux, nothing more (KI-20).

## For developers

- `src/core/stream_output.hpp/.cpp`: the settings, the service presets, the address and key checks (`checkTarget`, `planTargets`, on top of `stream::parseOutputUrl`), `toRecordSettings`. `src/core/stream_output_json.*`: reading and writing the object `streamOut`. `src/core/stream_retry.*`: the retry plan and the bit rate meter. No FFmpeg, no OpenGL; `nvj_stream_output_tests`.
- `src/media/stream_sender.hpp/.cpp`: one target: thread, bounded packet queue, connect, deadline, retry, status.
- `src/media/video_recorder.hpp/.cpp`: the encoder thread of the network mode (`runNetwork`), key frames, sound, `startTarget` and `stopTarget` for a target while the output runs. The file mode uses the same encoder set-up; stereo sound is `RecordSettings::audioChannels`.
- `src/media/stream_sound.hpp/.cpp`: the pull interface for the sound, the test tone. `src/media/ffmpeg_log.hpp/.cpp`: the filter for the messages of FFmpeg.
- `src/render/recorder.hpp/.cpp`: `startNetwork`, the readback with black bars, the status fields.
- `src/app/picture_from.cpp`: the picture sources that the recording, the stream, SDI, the webcam and the monitors share.
- `src/media/sdi_probe.hpp/.cpp`: the status of DeckLink support in the FFmpeg that was found. `src/media/sdi_output.hpp/.cpp`, `src/core/sdi_format.hpp/.cpp`, `src/render/sdi_readback.hpp/.cpp`: the SDI output.
- `src/app/ui_stream_out.cpp`: the page, the menu actions, the status bar. `src/app/stream_out_selftest.cpp`: `--stream-out-selftest`.
- `scripts/test_stream_output.py`: the scenario driver, `scripts/rtmp_test_server.py`: an RTMP server for the tests that checks the key, can be slow and can speak TLS; no extra Python packages.
