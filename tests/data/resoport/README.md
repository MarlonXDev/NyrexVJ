# ResoPort test files

Two compositions saved by Resolume Arena, read by `nvj_resoport_tests` (`testRealFiles`). Both come from public repositories under the MIT licence; the licence texts are in this folder.

| File | Resolume | Origin | Changed |
| --- | --- | --- | --- |
| `arena-7.22.4-groups-transform-text.avc` | Arena 7.22.4, saved by Resolume | `test-data/111.avc` in [tijnisfijn/resolume-composition-converter](https://github.com/tijnisfijn/resolume-composition-converter), commit `c5a29ef3f6bf79111c8d83663b0c36b61c00a55a`, MIT, copyright 2025 tijnisfijn (`LICENSE-resolume-composition-converter.txt`) | The user name in eight recorded media paths (`/Users/tijn/` became `/Users/example/`). Nothing else. |
| `arena-7.29.0-four-groups-ffgl.avc` | Arena 7.29.0 in the file header, written by a script | `composition/Kosmik Selftest.avc` in [Lucation321/kosmik-vj-pack](https://github.com/Lucation321/kosmik-vj-pack), commit `8525ad0b551794f732adca27dd023214f558e069`, MIT, copyright 2026 Lucation321 (`LICENSE-kosmik-vj-pack.txt`) | Not changed, byte for byte the same as the original. |

SHA-256: `02fcb23b6a8f13ec579289bef8668243f7677945a98b5a3d65af61e3e9ff9dec` and `4bb53e98fb17b887584186bf92c1c6465d5a3e6462d5739cc02d36e3f8172567`.

The 7.29.0 file is not a save by Resolume. Its project generates it, so it shows what Resolume 7.29 accepts, not what Resolume writes. The first file is a real save.

What the tests rely on in these files: the version in the header, the size, the number of decks, layers and columns, `Layer@layerGroup` as the index of a `Group` element, the blend mixer of layers and groups, the empty `TempoController`, the source types, the transform and text effects and the elements of the file that are not read. No effect in either file is a built-in Resolume effect such as Blur, so no effect mapping can be tested with them.

`.gitattributes` sets LF line endings for `*.avc` here (`text eol=lf`), so the files are the same on Windows and Linux.

## Golden files
`golden/arena-7.22.4-transform-transport.json` is the `fields` part of the JSON report of the 7.22.4 file, built the way `nvj_resoport_fields_tests` builds it (placeholders for the media that is not there, approximate values switched on). It is not a Resolume file: the program wrote it, and the test compares it by value, so a change of the mapping, of a reason text or of a count shows up as a difference. After a deliberate change, read the printed difference and write the file again with `nvj_resoport_fields_tests --write-golden`.

`golden/arena-7.22.4-effects.json` and `golden/arena-7.29.0-effects.json` are the `effectMapping` part of the JSON report of the two files, built the way `nvj_resoport_effects_tests` builds it (placeholders for the media that is not there, approximate values switched on). They hold 6 and 2 effects of the effect lists, none of them taken over. They are not Resolume files either: the program wrote them, the test compares them by value, and `nvj_resoport_effects_tests --write-golden` writes them again after a deliberate change.

`golden/arena-7.22.4-automation.json` and `golden/arena-7.29.0-automation.json` are the `automation` part of the JSON report of the two files, built the way `nvj_resoport_automation_tests` builds it (placeholders for the media that is not there). They hold the 2 parameter envelopes with their 23 points and the 3 generator clips of the first file, the 13 FFGL generators of the second, the settings of the composition and the ten areas that were looked for and not found; nothing in them is converted. They are not Resolume files either: the program wrote them, the test compares them by value, and `nvj_resoport_automation_tests --write-golden` writes them again after a deliberate change.
