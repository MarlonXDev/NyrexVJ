# Measuring on a real HDR display

Status: **nicht durchgeführt, not run.** No HDR screen, no Windows PC, no colorimeter and no graphics card were available when this page was written. Every result column below is empty on purpose. Nothing on this page has been measured, and nothing here says that a real display agrees with the program.

This is the protocol for the day a person with the hardware runs it. It belongs to [ADR 0133](adr/0133-colour-reference-source-colour-tags-and-lut-dither-without-an-hdr-output.md), [COLOR.md](COLOR.md), KI-15, KI-16 and KI-49, and to the manual test `M-COLOR-6` in [TESTING.md](TESTING.md).

## What can be measured today and what cannot

NyrexVJ draws an 8 bit, sRGB encoded, Rec. 709 picture and sends exactly that to every window, NDI, Spout and the recorder. It does not ask the system for an HDR or 10 bit window and writes no HDR metadata. So there is no HDR output to measure. What a real HDR display can still show is:

- what the operating system does with the 8 bit SDR picture of NyrexVJ while its HDR mode is on (white level, tone curve, gamut);
- whether a 10 bit chain shows less banding than an 8 bit one on a long grey ramp (the picture itself is 8 bit, the dither of the colour stage is the only thing that can change a ramp);
- how a PQ or HLG test clip, tone mapped to SDR by NyrexVJ, compares with the same clip in a reference player;
- what the colour tag notes of the Video monitor say about the same files, against ffprobe.

Steps 7 and 8 need an HDR output that does not exist; they are written down so the numbers are ready when it does, and they stay blocked until then.

## Equipment and record

Write down before the first step, once per run:

| Item | Value |
| --- | --- |
| Date, person | |
| NyrexVJ version and build (`NyrexVJ --version`), data folder | |
| Operating system and version, graphics card, driver version | |
| Display model, panel type, connection (HDMI version, DisplayPort version), cable | |
| Display mode names used (HDR on or off, picture mode, local dimming, ABL setting) | |
| Operating system HDR setting (Windows: HDR on or off, "SDR content brightness" value; Linux: compositor, version, HDR on or off) | |
| Measuring device and software, with its calibration date | |
| Room light | |

The device must be able to read up to the peak of the display (a colorimeter that stops at a few hundred nits is not enough for the PQ patches). A spectroradiometer or a colorimeter with an HDR capable profile is meant. Measure on a 10 percent window for the peak (large white areas pull the display down through its power limit) and on a 100 percent window for the full field level, and say which one each number is.

## Where the test pictures come from

- The ramp and the colour bars: the test pattern of an output (Output page) and the own generators of NyrexVJ. They are SDR.
- A grey ramp with 256 steps: `ffmpeg -f lavfi -i "gradients=s=1920x1080:c0=black:c1=white:x0=0:y0=0:x1=1920:y1=0:nb_colors=2:duration=1:rate=25" -frames:v 1 ramp.png`. Any long smooth ramp works; say which one was used.
- PQ and HLG clips: `tests/data/test_hdr_pq.mp4`, `test_hdr_hlg.mp4`, `test_hdr_pq_meta.mp4`, `test_hdr_hlg_meta.mp4`, `test_hdr_pq_709.mp4` (128x72, made by the commands in [COLOR.md](COLOR.md), synthetic, no third party material), and the colour tag clips `test_color_sdr2020.mp4`, `test_color_odd.mp4` and `test_hdr10plus_synthetic.mp4`, made by `scripts/make_color_test_clips.py`.
- Real footage from a camera or a phone for the last step, if the person has it.

## Steps

Each step has an expected result that comes from the code of NyrexVJ or from a published number, so that a wrong result is easy to see. The "Result" column is filled in by whoever runs it.

### 1. The depth NyrexVJ reports

Run `NyrexVJ --fresh --no-update-check --no-welcome --color-selftest tests/data --bench-out color.json` on the PC with the real graphics card, once with the driver setting for 10 bit or 30 bit colour off and once on. Read `windowDepth` and `tenBitRequest` in the report and the depth line in Settings, Performance, Colour.

| Run | Expected | Measured | Result |
| --- | --- | --- | --- |
| Driver 10 bit setting off | window 8/8/8/8, master 8/8/8/8 integer, float target 16/16/16/16 | | nicht durchgeführt |
| Driver 10 bit setting on | the window depth is whatever the driver gives, reported honestly; the master stays 8/8/8/8 | | nicht durchgeführt |

### 2. The 8 bit SDR picture with the operating system in SDR mode

Set the display to its SDR mode and the operating system to HDR off. Open an output window on it with the default display setting (Rec. 709, sRGB), show the test pattern and measure the patches below with the master grade, the output grade and the LUT stage all off.

| Patch (8 bit sRGB value) | Expected luminance fraction of white (sRGB curve) | Measured Y (nits) and xy | Result |
| --- | --- | --- | --- |
| 0, 0, 0 | 0 | | nicht durchgeführt |
| 32, 32, 32 | 0.0144 | | nicht durchgeführt |
| 64, 64, 64 | 0.0513 | | nicht durchgeführt |
| 128, 128, 128 | 0.2159 | | nicht durchgeführt |
| 192, 192, 192 | 0.5271 | | nicht durchgeführt |
| 255, 255, 255 | 1 (white point D65, x 0.3127, y 0.3290) | | nicht durchgeführt |
| 255, 0, 0 | primary R (x 0.640, y 0.330) | | nicht durchgeführt |
| 0, 255, 0 | primary G (x 0.300, y 0.600) | | nicht durchgeführt |
| 0, 0, 255 | primary B (x 0.150, y 0.060) | | nicht durchgeführt |

The fractions are `((v/255 + 0.055) / 1.055)^2.4` for v above 10 and `v/255/12.92` below, the curve of the colour model. A display set to gamma 2.2 or 2.4 will differ from them; that difference is the reason for the display setting of an output, so record the mode the screen was in.

### 3. The same picture with the operating system in HDR mode

Switch the operating system HDR mode on and show the same patches. The system now maps the 8 bit SDR picture into its HDR signal by its own rules. This step is only about measuring those rules, not about changing NyrexVJ.

| Question | How | Measured | Result |
| --- | --- | --- | --- |
| White level of 255, 255, 255 at the lowest, a middle and the highest "SDR content brightness" setting (Windows) or the corresponding setting of the Linux compositor | Y of the 100 percent white field | | nicht durchgeführt |
| Is the tone curve of an 8 bit SDR window the piecewise sRGB curve or a pure power law 2.2 (the dark patches 32 and 64 show it) | the patches of step 2, compared with both curves | | nicht durchgeführt |
| Is the gamut of the SDR picture kept at Rec. 709 or widened to the display gamut | xy of the three primaries | | nicht durchgeführt |
| Does the picture of a window that is in fullscreen change against the same picture in a normal window | the same patches in both | | nicht durchgeführt |

Expected: no number is claimed here. Which of the options the system uses is the finding. If the primaries or the curve move, the display setting of the output (gamut and curve) can compensate in part; the measured numbers show how much.

### 4. Banding on a long ramp

Show a full width grey ramp (a video or an image layer, 1920 pixels wide) on the output in three states: no colour stage, the colour stage on with an identity LUT and **Dither the LUT output** off, and the same with it on. Look from a normal viewing distance and from close. Record what is seen; if a camera is used, fix the exposure and take one photo per state.

| State | Expected | Observed | Result |
| --- | --- | --- | --- |
| No colour stage | 256 steps of one level each; steps visible or not depends on the screen and the room | | nicht durchgeführt |
| Colour stage, identity LUT, dither off | the same picture, bit identical | | nicht durchgeführt |
| Colour stage, identity LUT, dither on | the same picture, because an 8 bit ramp holds exact 8 bit levels and the dither leaves them alone (0 levels difference on the software renderer; a graphics card may round the half float LUT texture differently) | | nicht durchgeführt |
| Colour stage with a LUT that bends the ramp (for example a contrast curve), dither off and on | with dither on the new steps are broken up by a fixed 8 by 8 pattern, with it off they are bands | | nicht durchgeführt |

If the system or the driver dithers the picture itself on a 10 bit chain, say so: it hides the effect of the dither of NyrexVJ.

### 5. A tone mapped PQ and HLG clip against a reference player

Play `test_hdr_pq.mp4` and `test_hdr_hlg.mp4` in NyrexVJ with **Tone map HDR videos to SDR** on, once on an SDR screen or with the system in SDR mode and once with the system in HDR mode. Play the same clip in a reference player that does its own tone mapping (for example mpv with its gpu-next video output, or a mastering tool). Use the same display and the same room.

| Clip and setting | Measured (grey ramp patches in the clip, nits) | Reference player | Result |
| --- | --- | --- | --- |
| PQ, soft shoulder, reference white 203, peak 1000 | | | nicht durchgeführt |
| PQ, filmic, reference white 203, peak 1000 | | | nicht durchgeführt |
| HLG, soft shoulder, reference white 203 | | | nicht durchgeführt |

NyrexVJ turns the video into an SDR picture. The numbers show how close that picture is to a good reference conversion on this display. They are not a statement about HDR output.

### 6. The colour tags of the files against ffprobe

For each file of the list above and for every real file the person has, run `ffprobe -v error -select_streams v:0 -read_intervals "%+#1" -show_entries stream=color_space,color_transfer,color_primaries,color_range -show_entries frame_side_data=side_data_type -of default=nw=1 file` and compare it with the notes of the Video monitor on the Performance page and the tooltip of the clip in the Library.

| File | ffprobe: transfer, primaries, matrix, range, side data | NyrexVJ says | Equal | Result |
| --- | --- | --- | --- | --- |
| Each file | | | | nicht durchgeführt |

Expected from the code: transfer codes 14, 15, 16 and 18 are named; 14 and 15 are shown as SDR with the BT.2020 curve, 16 and 18 as HDR; codes that are not handled (for example 5, 8, 9, 10, 11, 12, 17 and reserved values) are reported and not guessed; a Dolby Vision or HDR10+ stream is reported as found and is not played back as such.

### 7. A PQ patch series (blocked)

Blocked until an HDR output of NyrexVJ exists. When it does: show patches of the PQ code values below, measure each, and compare with the nits column. The code values are the PQ curve of SMPTE ST 2084 at 10 bit, full range (value times 1023) and limited range (64 plus value times 876), rounded.

| Nits | PQ value | 10 bit full | 10 bit limited | Measured | Result |
| --- | --- | --- | --- | --- | --- |
| 0.005 | 0.0151 | 15 | 77 | | blockiert, nicht durchgeführt |
| 1 | 0.1499 | 153 | 195 | | blockiert, nicht durchgeführt |
| 10 | 0.2997 | 307 | 327 | | blockiert, nicht durchgeführt |
| 48 | 0.4364 | 446 | 446 | | blockiert, nicht durchgeführt |
| 100 | 0.5081 | 520 | 509 | | blockiert, nicht durchgeführt |
| 203 | 0.5807 | 594 | 573 | | blockiert, nicht durchgeführt |
| 400 | 0.6526 | 668 | 636 | | blockiert, nicht durchgeführt |
| 1000 | 0.7518 | 769 | 723 | | blockiert, nicht durchgeführt |
| 4000 | 0.9026 | 923 | 855 | | blockiert, nicht durchgeführt |
| 10000 | 1 | 1023 | 940 | | blockiert, nicht durchgeführt |

### 8. Metadata handed on (blocked)

NyrexVJ passes no HDR metadata to any output and says so; nothing is faked. When an HDR output exists, check with the display's information screen and an HDMI or DisplayPort analyser (if available) that the signal carries the transfer, the primaries and the light level that the program claims, and that it carries none when the program claims none.

## What a finished run delivers

- The filled record table, the tables of the steps with numbers, the screenshots or photos, and a line for each step that could not be done and why.
- A results entry for `M-COLOR-6` in `tests/hardware/results.json` (platform, graphics card, display, outcome, date, build) written only by the person who ran it.
- Any new fact about the operating system HDR mapping goes into KI-15 and KI-16 with its source, not into this page as a guess.

Linux note: compositor support for HDR and for the Wayland colour management protocol differs by version and desktop and was not looked at for this page. A Linux run states the compositor, its version and how HDR was switched on, and steps 3, 7 and 8 may be impossible there; say so in the record instead of leaving them out.
