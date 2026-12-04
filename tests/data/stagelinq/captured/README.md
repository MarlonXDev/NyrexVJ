# Real StageLinq captures

This folder is empty on purpose. `nvj_stagelinq_tests` replays every `*.hex` file in it and prints how many real captures it found. While the folder is empty the test says `0 real captures, not verified against any real device`, and that is the honest state: no Denon device was available when the parser was written ([ADR 0095](../../../../docs/adr/0095-stagelinq-passive-discovery-listener.md), [ADR 0112](../../../../docs/adr/0112-stagelinq-stage-0-replay-fixtures-characterised-assumptions-and-an-anonymiser.md), KI-38).

What belongs here: announcements captured from the maintainer's own Denon DJ equipment, anonymised with `scripts/stagelinq_anonymise.py`. What does not belong here: synthetic or made-up frames (they live in `../synthetic`), captures of other people's equipment, pcap files, and any file that was not anonymised.

## Adding a capture (`M-STAGELINQ-5`)

1. Capture with Wireshark on the network of the device, with NyrexVJ not running, filtered on `udp.port == 51337` (`M-STAGELINQ-1`). Write down the model, the firmware version and the addressing (link local or DHCP).
2. For every distinct announcement, select the packet, choose Copy, as a Hex Stream, and paste it into a file `name.hex`. A whole Ethernet frame and the UDP data alone are both read.
3. Under the hex add the fields that **Wireshark** shows, as `@` lines, not the ones NyrexVJ shows. A test that expects what the parser says proves nothing.
4. Anonymise, one run for all files of a device so that one token keeps one placeholder:

   ```
   python3 scripts/stagelinq_anonymise.py capture/*.hex --out-dir tests/data/stagelinq/captured --label "own Prime Go, firmware x.y.z, 2026-12-03"
   ```

   The tool refuses a frame it cannot read, data of other protocols, an `@` line that does not match the data and an unknown `@` key, and writes nothing in that case. It keeps every length, keeps the top bit of the token, keeps software name, version, connection type and port, and prints a warning for bytes after the port, which it cannot judge. Open the files and check by eye that no name, token, address or other text of the original is left.
5. Run `ctest -R nvj_stagelinq_tests` (or `build/nvj_stagelinq_tests`). The line `StageLinq replay:` must name the number of files you added, and no check may fail. A failure is a finding: write it in `docs/KNOWN_ISSUES.md` (KI-38) and correct the parser or the description before anything is built on it.

## File format

One UDP payload per file, as hexadecimal text. Whitespace is ignored, everything after `#` on a line is a comment, and a line that starts with `@` is an expected field:

| Line | Meaning |
| --- | --- |
| `@result` | `Frame`, `Other` (well formed, unknown connection type), `Malformed` or `NotStageLinq` |
| `@announcement` | `Ready` or `Leaving` (only for `Frame`) |
| `@token` | the 16 bytes as 32 lowercase hex digits (only for `Frame`) |
| `@deviceName`, `@connectionType`, `@softwareName`, `@softwareVersion` | the text as the parser gives it: UTF-8, control characters shown as `?` (only for `Frame`) |
| `@servicePort` | the number (only for `Frame`) |
| `@tracker` | the counters after one such datagram reached a new device list: `devices`, `frames`, `other`, `malformed`, `left` |
| `@note` | free text for people, not read by the test, dropped by the anonymiser |
