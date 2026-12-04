# Ableton Link test log

Copy this file, fill it in on the machine while you test, and keep it with the logs and the recordings. Write only what you saw. Leave a field empty rather than guessing it.

Every step starts as `nicht ausgeführt` (not run). Change it to `bestanden` (passed) or `fehlgeschlagen` (failed) only for a step you ran with a real Link program, and write what you saw next to it. A number from `scripts/link_real_peer.py`, from `nvj_dj_sync_tests` or from a test with a fake bridge does not belong on this sheet: those peers are the Link SDK itself on one computer and models, and [LINK_BRIDGE.md](../LINK_BRIDGE.md) and [SYNC.md](../SYNC.md) say what they showed. This sheet is for Ableton Live, a phone app, another computer, a real network and Windows.

The steps are the ones of the manual tests `M-LNK-1` (built-in Link, a build with the SDK), `M-LB-1` (the bridge with Ableton Live on one Windows computer) and `M-LB-2` (the bridge with a second computer or a phone over a real network) in `tests/hardware/matrix.json`. Use the sheet of the test you ran and leave the others as they are.

## The machine

| Item | Value |
| --- | --- |
| Tester | |
| Date | |
| NyrexVJ version and build number | |
| File tested (name and SHA-256) | |
| Operating system and version | |
| Processor and memory | |
| Network (cable, Wi-Fi, switch, router, firewall) | |
| Other programs running | |

## The Link side

| Item | Value |
| --- | --- |
| Link program and version (Ableton Live, app, Mixxx build with Link, other) | |
| Operating system of the second device | |
| Link SDK version of NyrexVJ's build or of the bridge (tag and commit) | |
| Bridge options used (`--allow-tempo`, `--start-stop`, `--port`) | |
| SHA-256 of the bridge program and of the adapter plugin as used | |
| Beats per bar (quantum) in both programs | |
| Latency offset in NyrexVJ at the start | |
| Tool used to record both beat counters or screens | |

## M-LNK-1 Built-in Link with another program on a second computer

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Follow Ableton Link on, the second program on Link: time until Connected with one peer, No peers before, the clock source was not Link then | nicht ausgeführt | | |
| 2 Automatic, tempo from 100 to 140 BPM in steps and by a jump: time to show the tempo, a jump or a slide of the picture | nicht ausgeführt | | |
| 3 Ten minutes of both beat counters: the phase error, the Latency offset that puts the picture on the sound | nicht ausgeführt | | |
| 4 Beats per bar 3 against 4: what happens to the bar start, set back to 4 | nicht ausgeführt | | |
| 5 Share play and pause, both directions, any answer in a loop | nicht ausgeführt | | |
| 6 Send my tempo to Link on Manual, then Automatic: nothing sent while following | nicht ausgeführt | | |
| 7 Cable pulled for a minute, then Wi-Fi off: time to No peers, the source that took over, time to return | nicht ausgeführt | | |

## M-LB-1 The bridge with Ableton Live on one Windows computer

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 The bridge built on Windows, ctest of the bridge project, every compile error and every test that passed, failed or skipped | nicht ausgeführt | | |
| 2 Bridge started without options, Windows asks for network access or not, adapter enabled, source chosen, Live on Link: time until the page says connected | nicht ausgeführt | | |
| 3 Live tempo from 90 to 150 BPM in steps and by a jump: time to follow, the picture | nicht ausgeführt | | |
| 4 Ten minutes of both beat counters, the Latency offset, Beats per bar 3 against 4 | nicht ausgeführt | | |
| 5 Nothing reaches Live with the bridge started without options; with `--allow-tempo --start-stop` the tempo and the transport go through, no loop | nicht ausgeführt | | |
| 6 Bridge closed while the show runs: time to Offline, the source that took over, the picture, the time to return without restarting NyrexVJ; then Live closed | nicht ausgeführt | | |
| 7 A second bridge on the same port stops with an error and the first one keeps running | nicht ausgeführt | | |

## M-LB-2 The bridge with a second computer or a phone over a real network

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Time until one other participant shows, over a cable and over Wi-Fi | nicht ausgeführt | | |
| 2 Tempo change on the second device: time to follow, ten minutes of both screens, the phase error | nicht ausgeführt | | |
| 3 Cable of the second device pulled for a minute, then Wi-Fi off: time to no peers (the SDK has its own timeout), the picture, the source, the time to return | nicht ausgeführt | | |
| 4 Multicast or UDP blocked in the firewall of the computer with the bridge: what the page and the bridge window say, the return | nicht ausgeführt | | |
| 5 Two hours with a tempo change every few minutes: processor use of both programs, every reconnect in the plugin log, any drift | nicht ausgeführt | | |

## Logs

Paste the lines of the bridge window, the plugin log of NyrexVJ and the Link block of the Sync page here, one block for each step they belong to.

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

List every manual test or step that stayed `nicht ausgeführt`, and why (no Live, no second computer, no Windows, no time). This list goes into the report and into `KNOWN_ISSUES.md` (KI-41) as it is.

## Entry for tests/hardware/results.json

Make an entry only for a manual test that was run on real hardware with a real Link program, as `docs/TESTING.md` describes, and run `python3 scripts/check_test_matrix.py --write` afterwards. A test that has any step left at `nicht ausgeführt` has no entry yet, and a run with the SDK as the only peer, with a fake bridge or with a model never has one.
