# ADR 0157: Output windows can write a PQ or HLG signal and ask for 10 bits

- **Status:** Accepted (0.121.0). Checked on Linux with Mesa llvmpipe over Xvfb (`nvj_color_tests`, `--output-selftest`, `--color-selftest`). Not tried on a real screen, an LED processor, a capture device, a 10 bit display or Windows.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0046](0046-color-management.md), [ADR 0111](0111-hdr-metadata-from-the-video-file.md), [ADR 0133](0133-colour-reference-source-colour-tags-and-lut-dither-without-an-hdr-output.md), [COLOR.md](../COLOR.md), [KI-15](../KNOWN_ISSUES.md), [HDR_DISPLAY_MEASUREMENT.md](../HDR_DISPLAY_MEASUREMENT.md)

## Context

The program draws an 8 bit SDR picture. Each output window already had a display conversion (gamut Rec. 709, Display P3 or Rec. 2020; curve sRGB or gamma 2.2, 2.4, 2.6). KI-15 named the open decisions: whether an output window may ask for 10 bits, whether the master becomes float, and which way an HDR output should go when GLFW 3.4 has no HDR interface. The task asks for selectable SDR and HDR modes, 10 bit surfaces where supported, PQ and HLG, gamut conversion, metadata where the platform permits, a clear SDR fallback, and separate statements for windows, NDI, Spout and recording.

## Decision

1. **PQ and HLG as output curves.** `isOutputTransfer` allows the four SDR curves and PQ and HLG for the display of an output (`outputTransferAt`, `kOutputTransferCount` 6); `isDisplayTransfer` stays SDR only. The output shader (`cmLinearToDisplay`, modes 4 and 5) and the processor model (`linearToPqSignal`, `linearToHlgSignal`) place SDR white at 203 nits (`kOutputReferenceWhiteNits`, BT.2408). PQ encodes each channel with the BT.2100 curve. HLG uses the inverse BT.2100 OOTF with BT.2020 luma and the system gamma of a 1000 nit screen (`kOutputHlgPeakNits`) and then the HLG OETF; white becomes 0.75. Choosing PQ or HLG in the page also sets the gamut to Rec. 2020; the gamut can still be changed.
2. **10 bits per window, opt-in.** `OutputSpec::tenBit` (saved only when on) makes the window ask GLFW for 10/10/10/2 bits; the hints are reset to 8 bits right after, and when the window cannot be made the program makes an 8 bit one and remembers that the request was refused. Changing the option closes and opens the window again, keeping fullscreen. The format the window got is read as before (`readDisplayPath`).
3. **Every path says what it is.** The page shows for each output window the signal (SDR or the HDR curve), the gamut and the bits the window really has, a warning when 10 bits were asked for and fewer came, when an HDR curve runs in 8 bits, and when the NDI of that output carries an HDR curve as 8 bit SDR video. One line says that Spout, the main NDI output and recordings are 8 bit SDR with sRGB and Rec. 709.
4. **No metadata.** GLFW 3.4 has no way to tell Windows (DXGI colour space, HDR metadata) or a Linux compositor (colour management protocol) that a window is HDR, and an OpenGL window on Windows reaches the HDR path of the system only as a float scRGB swap chain, which GLFW cannot ask for. So nothing is sent, and the page says that the screen or device has to be set to PQ or HLG by hand.
5. **SDR stays the same.** The default (Rec. 709, sRGB, 8 bit) does nothing, as before; old venue files load unchanged; the SDR curves give the same values as before.

## Alternatives considered

- **A float master and a float window.** Not done: GLFW cannot ask for a float frame buffer, and the master as RGBA16F is the larger change ADR 0133 priced.
- **A DXGI swap chain with WGL_NV_DX_interop for HDR on Windows.** Not done here: a second window system for outputs that cannot be run without the hardware. It would be the way to real HDR10 with metadata on Windows.
- **Write PQ into NDI with HDR metadata.** Not done: the NDI sender of the program is 8 bit RGBX and NDI HDR needs a 16 bit format.

## Consequences

- A screen, LED processor or capture device that is set by hand to PQ or HLG gets an HDR signal with SDR white at a defined level.
- On a normal desktop a PQ or HLG window looks pale, which is expected and stated.
- The 10 bit request can only help when the driver honours it; on Xvfb it was ignored and the window got 8/8/8/8.

## Checked

- `nvj_color_tests`: 446,095 checks, 0 failed: PQ white 0.5807, HLG white 0.750, black 0, monotonic greys, a Rec. 709 red spreading into the other channels in Rec. 2020, the JSON round trip of PQ, HLG and `tenBit`, old values (Linear) still reset to sRGB.
- `--output-selftest`: 629 checks, 0 failed; the shader matches the processor model to 0 levels for Rec. 2020 with PQ and with HLG on five colours; a window that asked for 10 bits opened and reported 8/8/8/8.
- `--color-selftest`: passed.

## Not checked

A real HDR or 10 bit screen, a capture device, an LED processor, Windows, a 10 bit window that shares objects with the main window on a real card, the page on a screen.
