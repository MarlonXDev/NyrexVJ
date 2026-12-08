# ADR 0152: The Link bridge in its own repository, downloaded on request after the GPL is accepted

- **Status:** Accepted (0.120.0). Checked on Linux: the download from the real release with the built-in checksum, and the whole program starting the bridge next to a real Link peer of the SDK. The bridge was built and its tests passed on Windows in the CI of its repository. **Not checked:** NyrexVJ with the bridge on a real Windows PC, Ableton Live or another Link program, two computers. **Not claimed:** that this arrangement meets the GPL.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0104](0104-ableton-link-through-a-separate-bridge-program.md), [ADR 0138](0138-dj-sync-against-real-mixxx-and-link-peers-and-the-sync-cases-that-need-no-third-party-program.md), [LINK_BRIDGE.md](../LINK_BRIDGE.md), https://github.com/MarlonXDev/nyrexvj-link-bridge

## Context

ADR 0104 put the bridge into `integrations/link-bridge` of this repository, outside the NyrexVJ build, never built by CI, never shipped and never started by NyrexVJ. Using Link with the official build meant cloning the SDK, building the bridge, building NyrexVJ with tests for the adapter and copying folders by hand. The bridge had never been compiled on Windows. The maintainer wanted the bridge in its own repository with its own GPL license and NyrexVJ able to load it with one button, like FFmpeg, after the user has accepted the GPL.

## Decision

1. **Own repository.** `MarlonXDev/nyrexvj-link-bridge`, public, GPL-2.0-or-later, copyright MarlonXFurry. It holds the bridge code (moved from `integrations/link-bridge`, which is removed here), a copy of the MIT protocol header, the Link SDK 4.1.1 as a submodule, `LICENSE`, `THIRD_PARTY_NOTICES.md` (Link, asio), a two line SPDX and copyright notice in each source file, and its own CI for Windows and Linux. When the version in its `CMakeLists.txt` has no release yet, the CI creates the tag and a release with one zip per system, a source archive that includes the SDK and asio, and `SHA256SUMS.txt`.
2. **One pinned version in NyrexVJ.** `linkbridge::kBridgeVersion` names the release; the size and SHA-256 of the Windows and Linux zips are built into NyrexVJ. Only `https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/` is accepted. The checksum list of the release is not read: a checksum from the same place as the file proves nothing about the file. A new bridge release needs a NyrexVJ release that names it.
3. **Consent first.** Settings, Sync, Ableton Link shows Install Ableton Link... in a build without the SDK. The window shows the full GPL version 2 text (built into NyrexVJ), the version and the release page. Nothing is downloaded until the box is ticked and Accept and install is pressed. The consent is stored as `GPL-2.0-or-later <version>`; a new version asks again.
4. **Install.** Download into a `.part` file, size and SHA-256 check, unpack only the files inside the top folder of the zip into a staging folder, require the program and `LICENSE`, then swap it in for `<data folder>/link-bridge` so that a failed update keeps the old bridge.
5. **The adapter is inside the program.** The MIT adapter is always built, and `cmake/embed_link_adapter.cmake` puts its library and manifest into the program. NyrexVJ writes them into `<data folder>/plugins/nyrexvj-link-bridge` at start (before the plugin host loads them) and after a download. Reason: the updater replaces only the executable, so a folder next to it would be missing or old after an update.
6. **NyrexVJ starts the bridge.** With Use Ableton Link on, NyrexVJ switches the adapter on, chooses it under Plugin sync when no other sync plugin is chosen, and starts the bridge on port 20812 with `--allow-tempo` and `--start-stop` only when the matching Plugin sync options are on; a change restarts it. A bridge that stops is started again after 2, 4, 6 and 8 s, then NyrexVJ shows the last line it printed. The child process ends with NyrexVJ (job object on Windows, `PR_SET_PDEATHSIG` on Linux). This answers open question 4 of ADR 0104.
7. **Remove.** Remove the Link bridge stops it, deletes its folder and switches the adapter off.

## Alternatives considered

- **Ship the bridge in the NyrexVJ release.** Rejected: it would put a GPL program into every MIT download without asking.
- **Read the checksum list of the release.** Rejected as the only check (see 2). A key signature would allow new bridge versions without a NyrexVJ release; not done for one program of 220 KB.
- **A folder with the adapter next to the executable.** Rejected because of the updater (see 5).
- **Put the adapter into the bridge zip.** Rejected: the adapter belongs to NyrexVJ, is MIT and must match the plugin API of the NyrexVJ that loads it.
- **Authentication on the loopback port.** Not done yet (ADR 0104 question 3). Sending stays off by default.

## Consequences

- The built-in Link source of a build with `NYREXVJ_ABLETON_LINK=ON` is unchanged; such a build does not offer the download.
- `scripts/link_real_peer.py` takes `--bridge-source`, a clone of the bridge repository.
- Fourteen new interface texts in all fifteen tables, `nvj_link_bridge_setup_tests` and three UI test records.
- Whoever changes the bridge has to release it in its repository first and then update the version, sizes and hashes in `src/control/link_bridge_setup.cpp`.
