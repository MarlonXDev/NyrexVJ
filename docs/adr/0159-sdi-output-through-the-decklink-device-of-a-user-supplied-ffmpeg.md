# ADR 0159: SDI output through the DeckLink device of a user supplied FFmpeg

- **Status:** Accepted (0.121.0). Run against FFmpeg's `null` muxer on Linux. Not run with an FFmpeg that has DeckLink support, a DeckLink card, Windows or a monitor.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0139](0139-srt-against-libsrt-directly-through-a-lossy-link-the-passphrase-hint-and-honest-ndi-sdi-and-unreal-status.md), [STREAM_OUTPUT.md](../STREAM_OUTPUT.md), [FFMPEG.md](../FFMPEG.md), [KI-31](../KNOWN_ISSUES.md)

## Context

Until 0.120.0 the program only told whether the FFmpeg it found has the `decklink` muxer and always said that there is no SDI output. The task asks for an optional SDI backend with an explicit SDK and licence boundary, device enumeration, format negotiation, frame pacing, audio when available, disconnect handling and a fallback, without claiming SDI when it is missing.

## Decision

1. **No SDK in NyrexVJ.** The output uses the `decklink` output device of FFmpeg (libavdevice). NyrexVJ includes no header, library or code of the Blackmagic SDK. FFmpeg builds DeckLink support only with `--enable-nonfree`, so such an FFmpeg cannot be redistributed; the user supplies it. The release keeps shipping and downloading the LGPL FFmpeg, which has no DeckLink device, and the page then says "No SDI output with this FFmpeg".
2. **Detection.** The probe loads libavdevice first (it registers the devices; before, the probe could never find `decklink`). `listSdiDevices` asks `avdevice_list_output_sinks` for the devices.
3. **Formats.** A fixed list of 14 modes (`sdi::Mode`, 1080p 23.98 to 60, 1080i 50 and 59.94, 720p 50 and 59.94, 2160p 25 and 50). The size, rate and field order go to FFmpeg, which picks the matching mode of the card or refuses in `avformat_write_header`; a refusal is shown with the mode. The picture is 8 bit UYVY, BT.709 limited range, converted by `sdi::rgbaToUyvy` (tested with fixed values); a picture of another size is scaled with swscale first. An interlaced mode sends each progressive picture as both fields.
4. **Pacing and frames.** The render thread reads the picture back through two pixel buffers (like the main NDI output) and hands the newest one to a mailbox. A thread of its own writes one picture per period of the mode through the `wrapped_avframe` encoder and `av_interleaved_write_frame`; the DeckLink device blocks when its queue is full, so the card sets the pace, and the thread also waits for the wall clock with two frames ahead. When no new picture came, the last one is sent again (counted as repeated); pictures that came in between are counted as skipped. The preroll is 0.1 s.
5. **Disconnect and fallback.** A failed open or write closes the device, sets the state to lost with the reason and tries again every two seconds. Stopping writes the trailer. Without an FFmpeg with DeckLink support nothing of this is offered.
6. **No audio.** Embedding the clip sound would need a tap of the mixer output into the muxer with its own clock; it is not built and the page says "No sound over SDI".

## Alternatives considered

- **Use the Blackmagic SDK directly.** Rejected for this version: its licence was not evaluated, and it would put closed source code into the build.
- **Extend the recorder.** Rejected: its network mode is built around encoders and reconnects of a stream, and a device that sets the pace fits a small thread of its own better.

## Consequences

- With a DeckLink FFmpeg and a card the output can be started from the page; without them nothing changes.
- The colours are BT.709 SDR; 10 bit (v210) and HDR over SDI are not built.

## Checked

`nvj_stream_output_tests`: the mode table, white, black and red through the conversion, the bottom up flip, the sender against the `null` muxer at 720p 50 (33 pictures written, 13 repeated, the scaled path used, state running, then off), a missing muxer reported as lost with its name, and the device list saying why it is empty (here: libavdevice not found).

## Not checked

An FFmpeg with DeckLink, any card, the pacing of a card, a card that is pulled, Windows, the page on a screen.
