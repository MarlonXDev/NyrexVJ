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
