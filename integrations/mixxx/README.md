# NyrexVJ bridge for Mixxx

This mapping makes Mixxx tell NyrexVJ the tempo, the beat position, the play state and the crossfader of its decks over a MIDI port. NyrexVJ reads them and can follow the beat of a Mixxx deck. The script only reads from Mixxx and only sends MIDI control change messages. It never changes anything in Mixxx.

Needs Mixxx 2.4 or newer (the control `sync_leader` and `[App],num_decks` were added in 2.4.0).

## Install

1. Copy `NyrexVJ-Bridge.midi.xml` and `NyrexVJ-Bridge-scripts.js` into the controllers folder of the Mixxx settings directory:
   - Windows: `%LOCALAPPDATA%\Mixxx\controllers`
   - Linux: `~/.mixxx/controllers`
   - macOS: `~/Library/Application Support/Mixxx/controllers`
2. Make a MIDI port that only the two programs use.
   - Windows: a virtual loopback port, for example the free loopMIDI, with one port named `NyrexVJ Bridge`.
   - Linux: `sudo modprobe snd-virmidi` gives four virtual ports; or use an ALSA virtual port from a tool you already have. The port must show up in both programs.
3. Start Mixxx, open Preferences, Controllers, choose the loopback port as a controller, load the mapping `NyrexVJ Bridge` and tick Enabled.
4. In NyrexVJ open Settings, Sync, tick Follow Mixxx, choose the same port in MIDI port and the deck (Automatic follows the deck that is audible).

The full guide with the signal table, the limits and the fallback is `docs/MIXXX.md`.

## What it sends

All messages are control changes. Channel 16 is for the whole of Mixxx, channels 1 to 4 are the decks 1 to 4. There is no output from NyrexVJ to Mixxx.

| Message | Meaning |
| --- | --- |
| channel 16, CC 3, value 65 | heartbeat and protocol version 1, once a second |
| channel 16, CC 1 and CC 33 | crossfader, 14 bit (0 is left, 16383 is right) |
| channel n, CC 20, 21, 22 | tempo of the deck in thousandths of a BPM, 21 bit |
| channel n, CC 23 and 24 | position inside the beat (`beat_distance`), 14 bit, about every 33 ms while the deck plays |
| channel n, CC 25 | flags: 1 playing, 2 track loaded, 4 sync leader, 8 cue |
| channel n, CC 26 | channel volume 0 to 127 |
| channel n, CC 27 | crossfader side: 0 left, 64 center, 127 right |

Changes are sent when they happen, and the whole state again every two seconds.
