# ADR 0154: Hardware pictures stay on the graphics card on Windows (interop copy, opt-in)

- **Status:** Accepted (0.121.0). Built for Windows with Direct3D 11 and FFmpeg; the Windows sources were compiled with MinGW for syntax only. Not run on Windows, not run on any graphics card, not seen on a screen.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0076](0076-gpu-zero-copy-audit-and-transfer-counters.md), [ADR 0102](0102-copy-bookkeeping-upload-percentiles-and-video-memory-delta.md), [ADR 0132](0132-video-path-diagnosis-adapter-match-lifetime-counters-and-a-measurement-protocol.md), [KI-43](../KNOWN_ISSUES.md), [MEDIA.md](../MEDIA.md)

## Context

A picture from a hardware decoder took three copies: from the graphics card to memory, into the upload buffer and back to the graphics card. ADR 0076 and MEDIA.md (Zero copy: status) list what a first route needs: Windows, the Direct3D 11 decoder, NVIDIA, a conversion of `NV12` to RGBA on the card with `ID3D11VideoProcessor`, a registration with `WGL_NV_DX_interop2`, lock and unlock around every use, and a fallback for every failure. That route keeps one copy inside the card and must never be called zero copy.

## Decision

1. **Opt-in.** Settings, Performance, Video playback has the option "Keep hardware pictures on the graphics card (experimental)" (`videoZeroCopy`, off by default). It is greyed out outside Windows. Changing it reopens the playing videos.
2. **Where it applies.** The planner (`chooseVideoPath`) allows `gpu-frame` only when the option is on, the build has the route (`kGpuFrameBuilt`, true on Windows), the converter can run (`D3D11FrameConverter::built()`), the interface is Direct3D 11, the decoding card is NVIDIA and is the card that draws, and the picture is 8 bit `NV12`. `P010` stays on the copy route (code `gpu-frame-format`), because a 10 bit conversion on the card was not written. Clips with an alpha plane never reach a hardware decoder (`alpha-plane`), and a clip with optical flow keeps its pictures in memory (`setGpuFramesAllowed`, switched while it plays).
3. **Decoder side** (`src/media/d3d11_frames.*`). A decoded `AV_PIX_FMT_D3D11` picture is converted by `ID3D11VideoProcessor` into one of 8 BGRA textures (`D3D11_USAGE_DEFAULT`, render target and shader resource) on the device of FFmpeg, under the lock of the FFmpeg device context, with the colour space (BT.601 or BT.709, limited or full range) taken from the frame, then flushed. The texture travels in the `VideoFrame` as a `GpuSurface` and is given back to the pool when the frame is released. When all 8 are still in use the picture takes the copy route for that frame only.
4. **OpenGL side** (`src/render/gl_dx_interop.*`). `VideoUploader::presentSurface` opens the Direct3D device with `wglDXOpenDeviceNV`, registers each texture once with `wglDXRegisterObjectNV` (read only), locks it, copies it with `glBlitFramebuffer` into the output texture of the uploader in the same row order as an upload from memory, and unlocks it. A registration is dropped after 240 copies without use and when the device changes. The shader conversion of the copy route is not used.
5. **Fallback.** Any failure other than a full pool (no video processor, no interop functions, a failed open, registration, lock or blit, a lost device) stops the route for that decoder for good: the next pictures take the copy route and the reason is shown under "Why the copy through memory is used again" in the tooltip of the video. The picture whose hand-over failed is dropped, the one after it is copied as before.
6. **Honest numbers.** The copy route is `gpu-interop`, the path `gpu-frame`. A new counter `cardCopies` counts the copy inside the card and goes into the copies per picture, so the route reports 1.0 copies per picture, not 0. The report line reads "Hand-over to OpenGL on the graphics card built (one copy inside the card, not zero copy)", and the zero copy line of a `gpu-frame` clip says "no, one copy inside the graphics card remains".

## Alternatives considered

- **Register the `NV12` texture array of the decoder directly.** Rejected: the interop specification does not name `NV12`, and a texture array of the decoder pool cannot be locked per picture while the decoder writes the next one.
- **CUDA for NVIDIA, VA-API with EGL on Linux.** Not built. On Linux the program uses a GLX context, and an EGL image from a dmabuf needs an EGL context; CUDA interop would be a second route for one vendor.
- **On by default.** Rejected while nobody has run it on a card.

## Consequences

- With the option on and on a matching card, a hardware decoded `NV12` picture should take one conversion and one copy inside the card instead of three copies through memory. This is arithmetic from the route, not a measurement.
- Without the option, on Linux, on AMD or Intel, with `P010`, with optical flow or with alpha nothing changes.
- The pool of 8 textures at 4K is about 265 MB of video memory per playing video (8 x 3840 x 2160 x 4 bytes, arithmetic).

## Not checked

The whole route never ran: no Windows run, no NVIDIA card, no picture compared with the copy route, no colour check of the video processor against the shader conversion, no check of the time per picture, no run next to VRChat. The planner, the counters and the option are covered by `nvj_media_path_tests` and `nvj_zero_copy_tests` on Linux. The test to run is `M-FF-12` in [TEST_MATRIX.md](../TEST_MATRIX.md).
