# Mixxx test log

Copy this file, fill it in on the machine while you test, and keep it with the diagnostics texts. Write only what you saw. Leave a field empty rather than guessing it.

Every step starts as `nicht ausgeführt` (not run). Change it to `bestanden` (passed) or `fehlgeschlagen` (failed) only for a step you ran with a real Mixxx, and write what you saw next to it. A number that comes from the emulator, from `nvj_mixxx_e2e_tests` or from a test without Mixxx does not belong on this sheet: those numbers are labeled emulated in [MIXXX.md](../MIXXX.md) and are not a measurement of Mixxx.

The steps are the ones of the manual tests `M-MIX-1` to `M-MIX-4` in `tests/hardware/matrix.json`. Use the sheet of the test you ran and leave the others as they are.

A headless run of a real Mixxx 2.4.0 on Linux exists (`scripts/mixxx_real_session.py`, [MIXXX.md](../MIXXX.md#against-a-real-mixxx-240-headless-since-01110)). It used a stand-in for the MIDI library instead of an operating system port, no sound device and no Windows, so its numbers do not belong on this sheet and none of the steps below is `bestanden` because of it.

## The machine

| Item | Value |
| --- | --- |
| Tester | |
| Date | |
| NyrexVJ version and build number | |
| File tested (name and SHA-256) | |
| Operating system and version | |
| Processor and memory | |
| Sound card and driver | |
| Other programs running | |

## Mixxx and the port

| Item | Value |
| --- | --- |
| Mixxx version and where it came from (installer, package, Flatpak, build) | |
| Sound API and audio buffer in Mixxx | |
| Number of decks in Mixxx | |
| SHA-256 of `NyrexVJ-Bridge.midi.xml` as copied | |
| SHA-256 of `NyrexVJ-Bridge-scripts.js` as copied | |
| Virtual port (loopMIDI, Midi Through, snd-virmidi) and its name as NyrexVJ lists it | |
| Port that Mixxx sends to | |
| MIDI monitor used | |
| Line of the Mixxx log about the script (copy it, or write "none") | |

## M-MIX-1 Windows with loopMIDI

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 The mapping is listed, the script loads, the monitor shows control changes and a heartbeat | nicht ausgeführt | | |
| 2 The line of advice before the mapping is on, Connected, no deck playing, Ignored 0 | nicht ausgeführt | | |
| 3 Deck 1 plays, Following, tempo against Mixxx, the Latency value | nicht ausgeführt | | |
| 4 Deck 2, the crossfader, a fixed deck | nicht ausgeführt | | |
| 5 Pitch fader, sync, hot cue, loop and seek | nicht ausgeführt | | |
| 6 The three modulation sources | nicht ausgeführt | | |
| 7 Script off and on, the port closed and opened, Lost and the return | nicht ausgeführt | | |
| 8 Nothing comes from NyrexVJ, Copy diagnostics pasted below | nicht ausgeführt | | |

## M-MIX-2 Linux with Midi Through or snd-virmidi

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 The mapping is listed, the script loads, the monitor shows control changes and a heartbeat | nicht ausgeführt | | |
| 2 The line of advice before the mapping is on, Connected, no deck playing, Ignored 0 | nicht ausgeführt | | |
| 3 Deck 1 plays, Following, tempo against Mixxx, the Latency value | nicht ausgeführt | | |
| 4 Deck 2, the crossfader, a fixed deck | nicht ausgeführt | | |
| 5 Pitch fader, sync, hot cue, loop and seek | nicht ausgeführt | | |
| 6 The three modulation sources | nicht ausgeführt | | |
| 7 Script off and on, Lost and the return | nicht ausgeführt | | |
| 8 The port removed: Lost, the attempts every 5 seconds, the frame time at each attempt, the return | nicht ausgeführt | | |
| 9 Nothing comes from NyrexVJ, Copy diagnostics pasted below | nicht ausgeführt | | |

## M-MIX-3 Four decks, cue preview, empty track, tempo ramp

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Four decks, Decks reported 4, deck 3 and deck 4 fixed and followed | nicht ausgeführt | | |
| 2 All four decks play, faders and crossfader, Automatic does not flicker | nicht ausgeführt | | |
| 3 Two decks without a reload, deck 4 fixed, the advice before and the result after the reload | nicht ausgeführt | | |
| 4 Deck in cue preview with the crossfader cutting it, equally loud, and alone | nicht ausgeführt | | |
| 5 Eject while playing, a track without a beat grid | nicht ausgeführt | | |
| 6 Pitch fader over its range in about six seconds and back | nicht ausgeführt | | |
| 7 Copy diagnostics pasted below | nicht ausgeführt | | |

## M-MIX-4 Delay, jitter under load, diagnostics export

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 The Latency value at about 5 ms, 10 ms and 20 ms audio buffer | nicht ausgeführt | | |
| 2 Four decks with effects and keylock, the intervals after one minute, any Lost | nicht ausgeführt | | |
| 3 Copy diagnostics at the start, after one minute and after ten minutes | nicht ausgeführt | | |
| 4 The load of Mixxx with the mapping on and off | nicht ausgeführt | | |
| 5 A set of about one hour, every time the page left Following | nicht ausgeführt | | |

## Diagnostics texts

Paste the text of Copy diagnostics here, one block for each time you pressed it, with the step it belongs to. The text contains the name of the MIDI port. Take that out before you share the sheet if the name tells something you do not want to share.

```
Step:
Time:

```

## If something failed

What I expected and what happened instead:

How to make it happen again:

1.
2.
3.

## What was not run

List every manual test or step that stayed `nicht ausgeführt`, and why (no Mixxx, no second computer, no loopback port, no time). This list goes into the report and into `KNOWN_ISSUES.md` (KI-46) as it is.

## Entry for tests/hardware/results.json

Make an entry only for a manual test that was run on real hardware with a real Mixxx, as `docs/TESTING.md` describes, and run `python3 scripts/check_test_matrix.py --write` afterwards. A test that has any step left at `nicht ausgeführt` has no entry yet, and a run with the emulator never has one.
