# ADR 0096: A graphics card choice for hardware video decoding, and the reasons a clip fell back to the processor

- **Status:** Accepted for the choice and the diagnostics. **Not decided and not claimed:** the cause of the fallback that was reported (a real H.264 clip decoded by the processor while the test table showed hardware decoding), a decoder change for that clip, a zero copy path, and the card that draws the picture.
- **Date:** 2026-12-02
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0010](0010-video-decode-pipeline.md), [ADR 0024](0024-video-pipeline-audit-and-measurement.md), [ADR 0076](0076-gpu-zero-copy-audit-and-transfer-counters.md), [MEDIA.md](../MEDIA.md), [PERFORMANCE.md](../PERFORMANCE.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-39), [TESTING.md](../TESTING.md)
- **Issue:** [#224](https://github.com/MarlonXDev/NyrexVJ/issues/224)

## Context
A screenshot of build 227 of 0.90.0-dev on Windows shows the table of Test hardware decoding with D3D11VA and DXVA2 working for H.264 and AV1 (HEVC not supported), NVDEC working for all three, Intel QSV not supported, and a real H.264 clip that says "Decoding: software (processor)" with the reason "no hardware decoder worked on this computer" and 13.84 MB of graphics memory.

State at main `1533ea1` (0.101.0), read in `src/media`, `src/app` and `src/core`:

- **VORHANDEN:** the order of interfaces, one hardware attempt per interface with the default device (`av_hwdevice_ctx_create` with no device name), a probe of up to 160 packets of the real file, the fallback to the processor, a table with tiny built-in streams (`kProbeH264`, `kProbeHevc`, `kProbeAv1`), the reason as a tooltip.
- **TEILWEISE:** the reason. Every failed interface adds one entry to a text joined with "; ", and the clip panel shows it only as a tooltip on the line "Why", without the video format. A test that passes says nothing about a real file: the built-in streams are 8 bit 4:2:0 and tiny, and the test does not pass the codec parameters of a real file.
- **FEHLEND:** a choice of the graphics card. On a PC with an integrated and a separate card only the default device of each interface is tried. No setting changes it, and the clip panel does not say which card decodes.
- **NICHT VERIFIZIERT:** why the real clip failed on D3D11VA, DXVA2 and NVDEC although all three passed the table. That all three failed points at the clip (10 bit, 4:2:2 or 4:4:4, a profile, a size over the limit of the decoder) or at a step they share, not at one card. The text of the failures was never read. No graphics card or hardware decoder exists in the environment where this was written, so no hardware path ran.

## Decision
1. **A list of graphics cards** (`src/media/gpu_adapters.*`): on Windows from DXGI (`dxgi.dll` loaded when needed, at most 16 adapters, name, vendor, dedicated memory, index), on Linux from `/sys/class/drm/renderD*` (vendor, memory when the driver reports it, the render node), nowhere else an empty list. The software adapter of Windows (Basic Render, flag or vendor Microsoft) is never offered and never tried. The list is read once and again when the test button is pressed.
2. **A plan of attempts** (`planHardware`, a pure function that takes the list, the choice and the order of interfaces). **Automatic:** Direct3D 11 once per card (by DXGI index) and VA-API once per card (by render node), the card with the most dedicated memory first and the index as tie break; NVIDIA CUDA once, with the first NVIDIA card named; the other interfaces once with their default device. **A chosen card:** only the interfaces that can run on it, which are Direct3D 11 and VA-API on any card, CUDA and VDPAU on an NVIDIA card and QSV on an Intel card, with the device of that card. DXVA2 has no way to name a card here and is skipped for a chosen card. A saved card that is not in the computer gives a note and Automatic.
3. **The card is the name.** The setting `videoGpu` holds the name that the system reports ("auto" by default), not an index, because indices change when a card is added. Two identical cards share a name, and the first one is taken: an open question.
4. **The decoder tries the plan.** For each attempt the device is opened, the codec opened and the real file probed as before; the first attempt that decodes the probe wins. `VideoStatus` names the interface and the card. This is a decoder setting only: the card that draws the picture does not change, and a frame decoded on a card that is not the renderer is copied back to memory as before (ADR 0076).
5. **The reason is readable.** When no attempt worked, the clip panel shows the video format (codec, size, picture format of the stream) and one line per attempt with the card and the failure text, instead of one tooltip. The same lines remain in `fallbackDetail`.
6. **The test table has a row for every interface and card.** The streams are still tiny, so the table says what the card and driver can do for a plain stream and the manual says that a real clip can still fail.
7. **Nothing else about decoding changes.** The order of interfaces, the probe, the "worth it" rule of Automatic, the processor fallback and the restart on a failure in the middle of playback stay as they were.

## Alternatives considered
- **Change the decoder for the reported clip.** Rejected: the cause is not known and cannot be found without the clip, the card or the text of the failures. A guess in a decoder that runs in a live show can break clips that work.
- **Take the index in the setting.** Rejected: indices change when a card is added or a driver is updated.
- **Offer a card for every interface in a list of its own.** Rejected: one card choice is easier to understand, and an interface that cannot run on the card is skipped.
- **Try DXVA2 on a chosen card.** Rejected: it opens a Direct3D 9 device by ordinal, and the ordinal does not match the DXGI order reliably.
- **Pick the renderer card too.** Not decided: that is a different question with another risk (the window, Spout and NDI follow the card that draws).

## Measured
Linux, two cores, software OpenGL, no graphics card, no render node and no hardware decoder. `nvj_media_tests` ran 1,416 checks, 0 failed, also under AddressSanitizer and UndefinedBehaviorSanitizer (with the FFmpeg libraries loaded) with no finding: the plan of attempts is checked as a pure function with made-up cards (two and three cards, an NVIDIA and an Intel card chosen, a card that is not there, the software adapter, no cards, Linux render nodes), and the Linux listing is read from a made-up sysfs folder. `nvj_compat_tests` ran 219 checks, 0 failed, with the new frozen file `settings_v0.102.0.json` and the load of the 0.101.0 and 0.87.0 files with the card on Automatic. `ctest` passed 102 of 102 with a stack of 1 MB. `--interface-uitest` passed 275 checks in 4,106 frames, among them three steps for the Performance page with a saved card that is not in the computer.

The log of the test clip in this container shows the new failure text: the video format first (`Video: h264 128x72 yuv420p`) and one entry per interface with its reason.

**Not measured and not run:** any hardware decoder, the speed of decoding on any card, the processor load with each choice, the DXGI listing at run time (it was written for Windows and is compiled by the Windows CI job only), a laptop with two cards, and the clip of the report. Nothing here shows that the choice fixes that clip.

## Open questions
1. **The cause of the reported fallback.** Needs the lines under "Why" from the clip panel of that clip, its `ffprobe` output and the driver versions (`M-FF-7`).
2. **Two identical cards** share a name; the first is taken. Should the setting also hold the PCI address?
3. **The renderer card.** Should NyrexVJ also let the person choose which card draws, and should decoding then prefer the same card to avoid a copy?
4. **Real cards.** Which interface and card the Automatic order picks first on a laptop with two cards, and whether a decode on the second card costs more than it saves, needs `M-FF-6`.
5. **DXVA2 on a chosen card** could be added if a mapping from the DXGI adapter to the Direct3D 9 ordinal is found.
