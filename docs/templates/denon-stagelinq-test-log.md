# Denon StageLinq test log

Copy this file, fill it in on the machine while you test, and keep it with the capture files. Write only what you saw. Leave a field empty rather than guessing it.

Every step starts as `nicht ausgeführt` (not run). Change it to `bestanden` (passed) or `fehlgeschlagen` (failed) only for a step you ran with a real Denon DJ device on the network, and write what you saw next to it. The frames of `nvj_stagelinq_tests`, of the 22 synthetic fixtures and of `nvj_dj_sync_tests` are made from the public description of one device and do not belong on this sheet. No Denon device was ever used for NyrexVJ, so every line below is `nicht ausgeführt` today.

The steps are the ones of the manual tests `M-STAGELINQ-1`, `M-STAGELINQ-2` and `M-STAGELINQ-5` in `tests/hardware/matrix.json`. `M-STAGELINQ-3` and `M-STAGELINQ-4` need a client that is not built ([STAGELINQ.md](../STAGELINQ.md), step B) and have no sheet.

Keep a capture only with the permission of the owner of the device. Anonymise it with `scripts/stagelinq_anonymise.py` before it is shared, and look at the result by eye.

## The machine

| Item | Value |
| --- | --- |
| Tester | |
| Date | |
| NyrexVJ version and build number | |
| File tested (name and SHA-256) | |
| Operating system and version | |
| Network adapter used (cable or Wi-Fi) and the switch or router | |
| Wireshark version and the capture filter | |
| Other programs on the computer that listen on UDP port 51337 | |

## The Denon device

| Item | Value |
| --- | --- |
| Device (Prime Go, Prime 4, SC6000, X1850, other) | |
| Firmware version | |
| Addressing (link local or DHCP) and the subnet | |
| Other StageLinq programs or devices on the network | |
| Permission to keep the frames as test data (who gave it) | |

## M-STAGELINQ-1 A capture of the announcements of a real device

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Five minutes captured with the device on and a track playing, NyrexVJ not running, filter UDP port 51337 | nicht ausgeführt | | |
| 2 The layout of one frame written down: byte order, the unit of the string lengths, the strings, the port, any bytes after the port, the time between frames, the addressing | nicht ausgeführt | | |
| 3 The anonymised frames kept as a fixture and compared with the parser of `nvj_stagelinq_tests` | nicht ausgeführt | | |

| Question | Answer |
| --- | --- |
| Do the frames start with the characters `airD` and the 16 byte token? | |
| Are the four strings and the port where ADR 0095 says? | |
| How often does the device announce itself? | |
| Does anything follow the port? | |

## M-STAGELINQ-2 The listener next to a real device

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Listen for StageLinq devices on: time until the device appears, its name, software, address and port, against Wireshark | nicht ausgeführt | | |
| 2 Device powered off and on, then its cable pulled: time until it leaves the list (10 s is the limit of the list) and until it returns | nicht ausgeführt | | |
| 3 Another program on port 51337 first, then NyrexVJ, and the reverse: the message, and Wireshark shows no packet from NyrexVJ | nicht ausgeführt | | |

Do this once on Windows and once on Linux and write the system on each sheet.

## M-STAGELINQ-5 A real capture as a fixture

| Step | Result | What I saw | Numbers with unit |
| --- | --- | --- | --- |
| 1 Every distinct announcement exported as hex, the `@` lines written from what Wireshark shows, `scripts/stagelinq_anonymise.py` run with `--out-dir tests/data/stagelinq/captured` | nicht ausgeführt | | |
| 2 The anonymised files read by eye: no name, token, address or other text of the original is left; the bytes after the port that the tool warns about | nicht ausgeführt | | |
| 3 `ctest -R nvj_stagelinq_tests`: the line about real captures names the number of files added, none is malformed or differs from its `@` lines | nicht ausgeführt | | |

## What the page showed

Paste what the list on the Sync page showed (name, software, address, port, the counters for frames, malformed and ignored) and any text that the page gave, one block for each step.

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

List every manual test or step that stayed `nicht ausgeführt`, and why (no Denon device, no second PC, no Windows, no permission to keep a capture). This list goes into the report and into `KNOWN_ISSUES.md` (KI-38) as it is.

## Entry for tests/hardware/results.json

Make an entry only for a manual test that was run on real hardware with a real Denon device, as `docs/TESTING.md` describes, and run `python3 scripts/check_test_matrix.py --write` afterwards. A test that has any step left at `nicht ausgeführt` has no entry yet, and a run with synthetic frames never has one.
