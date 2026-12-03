# ADR 0102: Every copy of a video picture is counted, the upload median joins the percentiles, the video memory change is read around opening a clip, and the zero copy route stays unbuilt

- **Status:** Accepted for the copy bookkeeping (`copyRoute`, copies per picture, the copies into the upload buffer, the uploads and the conversion passes), the upload median (`p50`), the video memory change while a video opens, their place in the video monitor and in the `--bench-video` file, and the manual tests `M-FF-8` and `M-FF-9`. **Not built:** any route that hands a decoded surface to OpenGL (Direct3D 11 with `WGL_NV_DX_interop2`, CUDA, VA-API with EGL). **Not claimed:** that any of the new numbers was seen on a graphics card, a hardware decoder or a driver that reports video memory.
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [MEDIA.md](../MEDIA.md) (Zero copy: status), [PERFORMANCE.md](../PERFORMANCE.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-39, KI-43), [ADR 0010](0010-video-decode-pipeline.md), [ADR 0024](0024-video-pipeline-audit-and-measurement.md), [ADR 0076](0076-gpu-zero-copy-audit-and-transfer-counters.md) (the first audit and the download counters), [ADR 0096](0096-decoder-graphics-card-choice-and-failure-reasons.md)
- **Issue:** none opened; the work was done on `main` at the maintainer's request. The earlier audit issue is [#184](https://github.com/MarlonXDev/NyrexVJ/issues/184) (closed).

## Context
State at main `2e4e876` (0.103.0). The audit of the request "hardware decoding without needless processor downloads and OpenGL uploads" was read again against the source; each line below was checked in the code at that commit.

| Area | Status | Evidence |
| --- | --- | --- |
| Choice of the hardware decoder | VORHANDEN | order Direct3D 11, DXVA2, CUDA, QSV on Windows and CUDA, VA-API, QSV, VDPAU on Linux in `hardwareBackendOrder` (`src/media/video_hardware.cpp`); a plan per graphics card; the loop of attempts in `VideoDecoder::open` |
| Probe of the real file and the fix of KI-39 | VORHANDEN, not confirmed on a card | the expected picture format is an argument of the check (`video_hardware.cpp`, `test_media.cpp` `testHardwareProbeUsesTheGivenFormat`); KI-39 stays open until `M-FF-7` ran |
| Fallback when opening or uploading | VORHANDEN | reason and detail per interface in `VideoDecoder::open`; `MediaPlayer::effectiveOptions` and `safeUpload_` |
| Fallback in the middle of playing | VORHANDEN, no test | `kMaxHardwareFailures` (24) then `fail()`; `MediaPlayer::update` sets `hardwareRetired_` and reopens in software; nothing under `tests/` names it |
| Copy counters | TEILWEISE before this ADR | `hardwareDownloads`, `downloadMs`, `downloadBytes`, `cpuConversions` counted only `av_hwframe_transfer_data` and the processor conversion; the copy into the upload buffer, the upload and the conversion pass were not counted |
| Percentiles | TEILWEISE before this ADR | upload p95, p99 and the worst of 120 existed; the median did not; decode and download time are smoothed means |
| Video memory | TEILWEISE before this ADR | an estimate from the texture sizes (`VideoMemory`), the driver value in `Engine::sampleDriverMemory` once a second for the memory warning; no difference around the opening of a clip |
| Texture path today | VORHANDEN | `produce` copies a hardware picture with `av_hwframe_transfer_data`; `VideoUploader::presentYuv` copies the planes into a mapped pixel buffer (`copyTight`), uploads them with `glTexSubImage2D` and converts with one shader pass (`convert`). Three copies and one pass |
| Direct3D 11 into OpenGL | FEHLEND | no `WGL_NV_DX_interop` anywhere in `src`; no `hw_frames_ctx`, `extra_hw_frames` or `av_hwframe_map`; `ffmpeg_api.hpp` includes only `hwcontext.h` and `av_hwframe_transfer_data` is the one hardware frame function |
| CUDA into OpenGL | FEHLEND | same; the CUDA header needs `cuda.h`; the licence question is ADR 0076 question 2 |
| VA-API into OpenGL | FEHLEND | the main context comes from GLFW (GLX or WGL) with no creation API hint (`src/main.cpp`); an EGL context would change every Linux user |
| Synchronisation objects | TEILWEISE | `glFenceSync` only in the recorder (`src/render/recorder.cpp`); the video upload has no fence and no synchronisation with a decoder |
| Surface lifetime | FEHLEND | a `VideoFrame` holds the downloaded `AVFrame`; the queue holds 5 pictures, `peekAhead(2)`, reverse up to 16; no plan for a hardware pool |
| Seek, loop, clip change | VORHANDEN for the processor route | `flush` on seek, loop keeps the queue, `MediaPlayer::release`; run by `nvj_media_tests` on the software decoder |
| Alpha | processor yes, hardware no | an alpha plane exists only for planar software formats; `NV12` and `P010` have none |
| Several streams | TEILWEISE | each `open` creates its own `av_hwdevice_ctx_create`; no shared device, no session limit |
| Device loss | FEHLEND | no `DEVICE_REMOVED` or `glGetGraphicsResetStatus` anywhere in `src` and `tests` (KI-3) |
| Decoder and renderer on the same card | FEHLEND | `GpuAdapter` has no LUID or PCI id; the drawing card cannot be chosen (ADR 0096, question 3) |
| Tests and matrix | 0 hardware | `A-FF-1` to `A-FF-6` and `M-FF-1` to `M-FF-7`; no `hardware` result for the area |

What can and cannot be tried in the environment where this was written (a Linux container, two cores, software OpenGL, no render node, no Windows, no NVIDIA, AMD or Intel card):

- Can be tried: pure decisions and bookkeeping, the software decoder with seek, loop and clip change, settings and project files, the uploader on software OpenGL through `--video-selftest`.
- Cannot be tried: any interop call, the behaviour of a driver (the reports of Intel showing black and of AMD needing a flush are forum and source reports quoted in ADR 0076), synchronisation correctness (flicker, tearing), a real p95 or p99, the video memory a real driver reports, device loss, Windows at run time (KI-4).
- The specification of `WGL_NV_DX_interop2` does not name `NV12` or `P010`, so whether a hardware decoder picture can be registered as it is is not specified. The Direct3D resource must have default usage, the device must be multithreaded, lock and unlock are the points of synchronisation and neither API may touch the resource while the other does.

So "demonstrably compatible" is out of reach here. A route written here would be a claim in a document, not a feature.

## Decision
1. **The zero copy route is not built** in this step. It stays as described in ADR 0076 with the prerequisites in [MEDIA.md](../MEDIA.md) (Zero copy: status). Nothing in the interface, the tooltip, the benchmark file or the documents calls any route zero copy; the route names are `cpu-download` and `cpu-decode`, and a test checks that they contain neither "zero" nor "interop".
2. **Count every copy of a picture** (`src/media/copy_ledger.*`, no OpenGL and no FFmpeg, so it can be tested). `VideoUploader` counts what it does: one copy into the upload buffer per picture (`stagingCopies`, with the processor time in `stagingMs`), one upload to the graphics card (`textureUploads`) and one conversion pass per `convert` call (`conversionPasses`). `UploadLedger` holds the sums, the smoothed times and the percentiles; `applyUploadStats` joins them with the decoder's own counters in `VideoStatus` (`MediaPlayer::status`).
3. **`copyRoute`** is `cpu-download` when a hardware decoder works and `cpu-decode` for the processor, HAP and the fallbacks. `copiesPerPicture` is the upload side copies per presented picture plus the downloads per decoded picture. It is 0 while no picture was presented, and that means "not measured yet", never "no copy": a test checks that every non-empty state gives at least 2.0. Pictures that are decoded and downloaded but never shown (dropped, seek, reverse buffer) raise it above the fixed 3.0 on purpose, they cost bandwidth.
4. **Not counted, and said so:** the time of the upload on the graphics card (asynchronous) and the time of the conversion pass (it would need a timer query per picture). `stagingMs` is the processor time of one memory copy only.
5. **The median.** `UploadStats::p50Ms` joins `p95Ms`, `p99Ms` and `maxMs` (the same 120 samples), written as `uploadP50Ms` and shown in the tooltip of the upload time.
6. **Counters start with the decoder.** `MediaPlayer::installDecoder` resets the upload ledger whenever a new decoder is installed (a clip opened, the fallback to the processor, a converted HAP copy that takes over, a video released and loaded again). Before, the upload percentiles of the old decoder carried over into the new one, which mixed two routes in one number. A seek or a loop does not reset anything.
7. **The video memory change while a clip opens.** `MediaPlayer` reads the driver memory through a function that `Engine::makeMedia` gives it (`Engine::measureDriverMemory`, which calls `sampleDriverMemory`) when the opening starts and when the first picture is shown. `openMemoryDelta` takes the difference of the free memory and only when both readings come from the same source (`GL_NVX_gpu_memory_info` on NVIDIA, `GL_ATI_meminfo` on AMD). Where the driver gives nothing the status says not measured, the tooltip says "not measured" and the benchmark file has `null` and `vramNote`. The value is an indication: other allocations in that window (other clips, render targets, memory the driver commits late) are in it. The benchmark also reads the memory once before the clips are triggered and once after 60 frames (`videoMemoryDelta`), which is cleaner when only one clip is in the run.
8. **Shown honestly.** The tooltip of a video lists the route, the copies per picture, the copies into the upload buffer with their time, the uploads, the conversion passes, the video memory change and a line that says there is no zero copy path. The benchmark file gets `copyRoute`, `copiesCounted`, `copiesPerPicture`, `presented`, `stagingCopies`, `stagingMs`, `textureUploads`, `conversionPasses`, `uploadBytes`, `uploadP50Ms`, `vramOpenDeltaBytes` and `vramSource` or `vramNote`, all additive.
9. **Tests without hardware.** `nvj_zero_copy_tests` (new): percentile values of known series and the window of 120, reset, route names and mapping, the copy numbers of each route from made-up statuses (hardware 3.0, wasted downloads 3.2, processor 2.0, HAP 2.0, nothing presented 0), the video memory difference from made-up NVIDIA and AMD readings (positive, negative, zero, unmeasured, mixed sources), and the real software decoder with the counters mirrored by a stand-in for the uploader over forward play, seeks, a loop of one and a half passes, a clip change and a reopened decoder. `--video-selftest` now also compares the counters of the real uploader with the number of pictures on each clip. The existing compatibility fixtures are untouched, because no setting, preset or file format changed.
10. **Manual tests.** `M-FF-8` (an RTX card on Windows: copies, upload percentiles and video memory before and after) and `M-FF-9` (AMD and Intel cards: the route and the video memory value or "not measured", and, once a route exists, the fallback). Both open, no result recorded. `M-FF-2` and `M-FF-7` of the earlier ADRs stay the first runs to make.
11. **KI-43** records that zero copy is not built and that the counters never ran on a card. KI-39 is not changed.

## Measuring plan
The numbers a person with a real card sends decide whether a route is worth its cost.

1. Run `M-FF-7` and `M-FF-2` first: does a real clip decode on the card, and what do `downloadMs` and `uploadP99Ms` look like.
2. `M-FF-8`: `NyrexVJ --bench-video 20:CLIP --video-mode hardware --bench-out hw-CLIP.json` and the same with `--video-mode software`, one clip per run for `h264_1080`, `h264_4k`, `hevc_1080`, `hevc_4k`; per video `copyRoute`, `copiesPerPicture`, `downloadMs`, `downloadBytes`, `stagingMs`, `uploadP50Ms`, `uploadP95Ms`, `uploadP99Ms`, `dropped`, `underruns`, `vramOpenDeltaBytes`, `videoMemoryDelta`, next to `nvidia-smi --query-gpu=memory.used --format=csv -l 1`.
3. A first route is worth building only if, at 4K, the copy and the upload together leave too little of the frame time next to VRChat, and only for the vendor where it can be tried before a show.

Prerequisites of the first route, in order: Windows, Direct3D 11 decoder, NVIDIA only; adapter matching by LUID (the adapter list has none); a hardware frame pool made by NyrexVJ with the bind flags and `extra_hw_frames` above the queue, the reverse window and the pictures held for the next frame; conversion from `NV12` or `P010` to RGBA with `ID3D11VideoProcessor`, then the registration of the RGBA texture and one copy into the OpenGL texture (route name **interop-copy**, never zero copy); lock and unlock around every use; a fallback to `cpu-download` on any failure and a session long block after repeated failures; alpha and optical flow clips stay on the processor routes.

## Alternatives considered
- **Build the Direct3D 11 route now, behind a switch that is off.** Rejected: it cannot be run, the format behaviour of the extension is not specified, and the maintainer's rule is that a feature that cannot be tried is not delivered as a feature.
- **Count from the layout instead of in the uploader.** A table of copies per layout would be simpler, but it would go on saying 2 and 3 after someone adds a path to the uploader. The uploader counts what it does, a stand-in with the same rules is tested without OpenGL, and `--video-selftest` compares the two on a real uploader.
- **A timer query for every conversion pass.** Not done: a query per picture on every video costs the thing being measured, and the performance window already has the GPU time of the whole frame.
- **A percentile for decode and download times.** Not done: the request names the presentation and upload times; the smoothed means stay.
- **Reset the counters on every seek.** Rejected: a seek is not a new decoder, and a reset would hide the pictures that were copied and never shown.

## Measured
Nothing here is a number from a graphics card. All runs were made on a shared Linux container with two processor cores and Mesa llvmpipe (software OpenGL 4.5), no graphics card and no hardware decoder. They check the bookkeeping, not speed.
- `nvj_zero_copy_tests`: 912 checks, 0 failed, six runs in a row on a busy machine, and once built with `-fsanitize=address,undefined` for the test and the new code with no finding (the decoder library was not instrumented). A deliberate fault in each of five places of the new code (downloads left out of `copiesPerPicture`, the percentile window kept on reset, p95 taken from p99, HAP mapped to no route, the sign of the memory difference) was caught by the tests.
- `nvj_media_tests` 1,435 checks and `nvj_compat_tests` 219 checks, 0 failed, unchanged by this change.
- `--video-selftest tests/data` on the 24 test clips: all passed. On every clip the real uploader showed `stagingCopies` = `textureUploads` = `presented`, `copyRoute` `cpu-decode`, 2.0 copies per picture, `conversionPasses` equal to the pictures on the "gpu convert" route and 0 on "cpu rgba" and "compressed direct". The engine is paused there, so each clip presented one picture: this proves the counting rules for every layout, not a long run.
- `--bench-video 4:test_h264,test_hap --video-mode software`: `copyRoute` `cpu-decode`, `hardwareDownloads` 0, `copiesPerPicture` 2.0, `conversionPasses` 86 of 86 pictures for H.264 and 0 of 86 for HAP, `uploadP50Ms` 2.8 and `uploadP99Ms` 9.1 for H.264 on the software renderer, which says nothing about a card.
- The video memory values of this renderer are not usable: Mesa's llvmpipe offers `GL_NVX_gpu_memory_info`, but its readings alternate between "nothing" and values such as 1 TB. One clip showed a change of 32 MiB while the report of the whole run said "not measured". The code treats a reading without values as not measured and only compares readings of the same source, and the documents say that a value is only as good as the driver behind it. No real driver was read.

## Not tested
Windows at run time, any hardware decoder (Direct3D 11, DXVA2, NVDEC, QSV, VA-API), the counting of `hardwareDownloads` with a real hardware picture (counted inside the decoder, no stand-in exists), the video memory values of a real driver, p95 and p99 on a real card, any interop route, 4K at 60 pictures a second, the cost next to VRChat, a run of `--video-selftest` longer than one picture per clip, and the reset in `MediaPlayer::installDecoder` itself (it needs an OpenGL context and a player; the reset of the ledger is tested, the call is read from the source).

## Consequences
- No change of behaviour for any video, setting, preset, show or plugin: same routes, same shaders, same memory, same files. The new fields are additive in the benchmark JSON. The upload counters and percentiles start at zero for a new decoder, which is the one visible change.
- A person with a card can send the files of `M-FF-8` and the decision about a first route gets numbers.
- When a route is added, `copiesPerPicture` and the route names tell the truth about it without a change of the bookkeeping: a route with an interop copy shows a lower count of copies through memory and keeps its own name.

## Open questions
Those of ADR 0076 stay open (which route first and may the Linux main context be created through EGL, the licence of the CUDA declarations, which cards the maintainer can test on, a reuse pool for the downloaded pictures). New:
1. Should a hardware route report the copy inside the graphics card as its own counter, so that `interop-copy` is comparable with `cpu-download`?
2. Is a timer query per conversion pass wanted, switched on only while the video tooltip is open?
