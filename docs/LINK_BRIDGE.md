# Ableton Link bridge

NyrexVJ can follow an Ableton Link session through a small separate program, the **Link bridge**, and a plugin, the **Link bridge adapter**. This is the way to use Link without the Link SDK inside the NyrexVJ program: the SDK is GPL v2 or later, NyrexVJ is MIT, and the official release files never contain Link. Since 0.120.0 the bridge lives in its own repository, https://github.com/MarlonXDev/nyrexvj-link-bridge (GPL v2 or later, copyright MarlonXFurry), and NyrexVJ downloads it on request after the user has accepted its license. The decisions and the alternatives are in [ADR 0104](adr/0104-ableton-link-through-a-separate-bridge-program.md) and [ADR 0152](adr/0152-the-link-bridge-in-its-own-repository-downloaded-on-request.md). The sync plugin interface it builds on is in [PLUGINS.md](PLUGINS.md), the beat clock in [SYNC.md](SYNC.md).

The built-in Link source (a build with `-DNYREXVJ_ABLETON_LINK=ON`, [ADR 0074](adr/0074-optional-ableton-link-beat-source.md)) is not replaced and works as before. The bridge is the alternative for people who want the official, MIT-only NyrexVJ build.

## What was checked, and what was not

Checked on Linux in a container with two processor cores, with the Link SDK 4.1.1 (tag `Link-4.1.1`, commit `5ba907a`) cloned with its submodules:

- The bridge built with the real SDK and ran as a separate process, next to a real Link peer in another process (`link_peer_probe`, built on the same SDK), and the adapter ran in NyrexVJ's plugin host (inside a test program, not the full application) against it. The bridge and the peer were already running when the test program started. The adapter locked the beat clock 0.06 s after the test program started, followed a tempo change of the peer from 120 to 98 BPM within about 0.1 s and a stop of the peer within about 0.1 s (both read from logs with a half-second raster, so they are upper bounds), and a tempo request of NyrexVJ (110 BPM) reached the peer. Comparing the phase that NyrexVJ reported with the phase that the peer printed, interpolated to the same time, the largest difference over 39 samples was 0.0017 beats. The clocks of the two processes are the same clock, because both ran on one computer. A second run with the adapter in a plugin process of its own (`isolated`) also ended with `live result ok` (locked after 0.07 s, the tempo change followed, the request of 110 BPM reached the peer); its phase was not compared.
- The bridge's own tests (`ctest` in the bridge build folder, 6 tests) passed with the SDK 4.1.1 and also with the SDK 5.0 beta 3 (commit `8f92524`), and the server test passed in a build without any SDK (`-DLINK_BRIDGE_NO_SDK=ON`). All of these were built with GCC on Linux.
- Two instances of the SDK in one program found each other on the loopback interface of this container, so Link discovery works here. That is a statement about this container, not about every computer.
- The protocol, the bridge server and the adapter have automated tests that need no SDK: a fake bridge with injected packet loss, jitter, a cut connection, a bridge that is gone and comes back, a wrong protocol version, a flood, truncated frames, garbage, duplicates and replayed frames, with the adapter in the program and in a process of its own. See [Tests](#tests).

Checked again at 0.111.0 with real peers from the same SDK, by a script that can be repeated ([ADR 0138](adr/0138-dj-sync-against-real-mixxx-and-link-peers-and-the-sync-cases-that-need-no-third-party-program.md), [With real Link peers](#with-real-link-peers)): lock, tempo jumps, 30 BPM, a peer that is killed without a goodbye, a bridge that is killed and started again, tempo and transport in both directions and a peer that fights back. 46 checks, 0 failed, 187 s, on one computer over the loopback interface.

**Not checked, and not claimed:**

- Ableton Live, a phone app or any other real Link application as the peer. Only the SDK itself was the peer. The manual checklist entries `M-LB-1` and `M-LB-2` in `tests/hardware/matrix.json` are **not run**.
- Two computers, a real network, Wi-Fi or a switch that blocks multicast, a long session with a tempo ramp. A peer that disappears without saying goodbye was measured on one computer (below).
- Windows on a real PC. Since 0.120.0 the CI of the bridge repository builds the bridge with MSVC and runs its tests on a Windows runner, where `link_bridge_peer_test` passed with two real Link instances, and the NyrexVJ CI builds the adapter for Windows. Nobody has run NyrexVJ with the bridge on a real Windows PC.

Checked at 0.120.0 on Linux: the download through NyrexVJ's own HTTP code from the release of the bridge repository with the checksum built into NyrexVJ (`nvj_link_bridge_setup_tests --real <folder>`), and the whole program with its window, started with the bridge installed and Use Ableton Link on, next to a real Link peer of the SDK at 133 BPM: NyrexVJ wrote the adapter, switched it on, chose it under Plugin sync, started the bridge, and the transport bar showed 133.0 BPM. The release zip of the bridge was also run by hand against a real peer with `nvj_link_bridge_tests --live` (`live result ok`).

## The parts

| Part | Where | License | Contains |
| --- | --- | --- | --- |
| Bridge program `nyrexvj-link-bridge` | its own repository, https://github.com/MarlonXDev/nyrexvj-link-bridge | GPL v2 or later | Link SDK 4.1.1 as a submodule, a small TCP server, a copy of the protocol header |
| Adapter plugin `nyrexvj-link-bridge` | `plugins/link-bridge-adapter`, built into `NyrexVJ.exe` | MIT | no Link code, the protocol header |
| Protocol header `nyrexvj_link_ipc.h` | `plugins/link-bridge-adapter` (and `protocol/` in the bridge repository) | MIT | the frame format, the encoders and decoders, the limits |
| Download and start | `src/control/link_bridge_setup.*`, `src/control/link_bridge_runner.*`, `src/app/ui_link_bridge.cpp` | MIT | the pinned release, the checksum check, the GPL text, the process |

The bridge repository has its own CMake project and its own CI, which builds Windows and Linux, runs the tests and, when the version in its `CMakeLists.txt` has no release yet, creates the tag and a release with one zip per system, a source archive that contains the SDK and asio at exactly the built version, and `SHA256SUMS.txt`. NyrexVJ names one version of the bridge (`linkbridge::kBridgeVersion`) with the size and SHA-256 of each zip; a new bridge release needs a NyrexVJ release that names it. The adapter is always built with the program (`nyrexvj_link_bridge_adapter`); `cmake/embed_link_adapter.cmake` puts the library and its manifest into the program, so a NyrexVJ that was updated by replacing only its executable still has the matching adapter.

```
Link peers (Live, apps, other computers)
        |  Link (UDP, multicast discovery)
  nyrexvj-link-bridge          GPL v2 or later, contains the Link SDK, started by NyrexVJ
        |  TCP, 127.0.0.1 only, protocol version 1
  adapter plugin               MIT, in NyrexVJ or in its plugin process
        |  NvjSyncState (plugin API 1.2)
  NyrexVJ beat clock           the one place that decides
```

## Set it up

In NyrexVJ (official build, without the Link SDK inside):

1. Settings, Sync, Ableton Link, **Install Ableton Link...**. The window shows the full text of the GPL version 2 (built into NyrexVJ, `linkbridge::gplText()`), the version and the release page. **Accept and install** stays off until **I accept the GNU GPL v2 or later for the Link bridge** is ticked. Accepting stores `GPL-2.0-or-later <version>` as `linkBridgeConsent` in the settings; a new bridge version asks again.
2. NyrexVJ downloads `nyrexvj-link-bridge-<version>-<system>.zip` from `https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/v<version>/` (no other address is accepted), checks its size and SHA-256 against the values built into NyrexVJ, unpacks only the files inside the top folder of the zip into `<data folder>/link-bridge` (through a staging folder, the old folder is kept until the new one is complete) and writes `version.txt`.
3. **Use Ableton Link** is then on. NyrexVJ writes the adapter into `<data folder>/plugins/nyrexvj-link-bridge` (at start, before the plugin host loads it, and after a download), switches it on, chooses its source under Plugin sync when no other sync plugin is chosen, and starts `nyrexvj-link-bridge --port 20812 --quiet`, with `--allow-tempo` and `--start-stop` when Send my tempo to the plugin and Share play and pause are on (a change restarts the bridge). A bridge that stops is started again after 2, 4, 6 and 8 s, then NyrexVJ gives up and shows the last line it printed. On Windows the bridge is in a job object and on Linux it gets `PR_SET_PDEATHSIG`, so it ends with NyrexVJ.
4. **Remove the Link bridge** stops it, deletes the folder and switches the adapter off. **Source and license** opens the source of the pinned version.

By hand, for development or another system:

1. Clone and build the bridge (Linux and Windows, CMake 3.16, a C++17 compiler):

   ```
   git clone --recurse-submodules https://github.com/MarlonXDev/nyrexvj-link-bridge
   cmake -S nyrexvj-link-bridge -B build-bridge -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build-bridge
   ctest --test-dir build-bridge --output-on-failure
   ```

   `-DLINK_BRIDGE_NO_SDK=ON` builds only the bridge server and its tests, without the SDK and without the program.
2. The adapter is in `build/plugins/nyrexvj-link-bridge` of a NyrexVJ build. Copy that folder into the `plugins` folder of NyrexVJ (Settings, Plugins, **Open plugins folder**) and press **Rescan**, if NyrexVJ has not written it already.
3. Start the bridge: `nyrexvj-link-bridge` (options below). It prints that it listens on `127.0.0.1:20812`.
4. In NyrexVJ: Settings, Plugins, tick **Enable** for **Ableton Link bridge**. In Settings, Sync, Plugin sync, choose the source of that plugin, and set the clock source to Automatic or Plugin sync. Leave **Use Ableton Link** off, or NyrexVJ starts its own bridge on the same port.

Start the bridge before or after NyrexVJ, it makes no difference: the adapter tries again, first after 0.2 s, then 0.4, 0.8, 1.6 and every 2 s. The port can be changed in the plugin manager (parameter **Bridge port**, 1024 to 65535, default 20812) and takes effect at once.

### Options of the bridge

| Option | Meaning |
| --- | --- |
| `--port N` | TCP port on `127.0.0.1`, 1024 to 65535, default 20812 |
| `--quantum N` | Beats per bar until NyrexVJ says otherwise, 1 to 16, default 4 |
| `--tempo BPM` | Tempo if this program starts a new Link session, 20 to 999, default 120. When it joins a session, the tempo of the session counts |
| `--allow-tempo` | Let NyrexVJ change the tempo of the Link session. Off by default |
| `--start-stop` | Take part in Link start and stop sync, report the transport, and let NyrexVJ start and stop the session. Off by default |
| `--quiet` | Print only errors |
| `--version`, `--license`, `--help` | Information and exit |

Without `--allow-tempo` and `--start-stop` the bridge only listens: it joins the session, which other Link programs can see, and sends nothing to it. Exit codes: 0 normal, 2 wrong options, 3 the port could not be opened.

## What is reported

| Link | NyrexVJ (`NvjSyncState`) |
| --- | --- |
| Number of other peers | `participants` is that number plus one (NyrexVJ itself). Status ACTIVE with at least one other peer, ALONE with none |
| Tempo | `bpm`, flag HAS_TEMPO |
| Beat of the session at the quantum (`beatAtTime`) | `beat`, flag HAS_BEAT. The bridge and the adapter pass the number on unchanged; what NyrexVJ makes of it is the job of the plugin sync session ([PLUGINS.md](PLUGINS.md)) |
| Quantum | the bar length of NyrexVJ (Settings, Sync, Plugin sync, Beats per bar), sent to the bridge at every change |
| Start and stop | `playing`, flag HAS_TRANSPORT, **only** when the bridge runs with `--start-stop` |
| Tempo and transport back | flags CAN_SET_TEMPO with `--allow-tempo`, CAN_SET_TRANSPORT with `--start-stop` |
| Age of the data | `age`: the time the bridge needed from taking the sample to sending it, plus the time the data waited in the adapter. NyrexVJ moves the time stamp back by it |

Two switches have to agree for anything to go back to Link, and both are off by default: the bridge option (`--allow-tempo`, `--start-stop`) says that the bridge is allowed to change the session, and **Send my tempo to the plugin** and **Share play and pause** on the Plugin sync page say that NyrexVJ wants to. The adapter also checks the capabilities that the bridge announced in its hello, so a bridge without `--allow-tempo` never receives a tempo request from the adapter.

## One Link peer only

A NyrexVJ build that contains the Link SDK (`NYREXVJ_ABLETON_LINK=ON`) and the bridge would be two Link peers of the same computer. Both can still be switched on and read, and the clock follows only one of them (the plugin source comes first, see [SYNC.md](SYNC.md)). But while both are on, **neither of them sends** the tempo or the play state: the four options (**Send my tempo to Link**, **Share play and pause** in the Link block, and the same two in the Plugin sync block) are held off, and both pages say so. Without a Link SDK in the build, or with no plugin source open, nothing is held off. Tests: `testLinkAndPluginExclusion` in `tests/test_link_bridge.cpp`.

## The protocol

Version 1, in the header `plugins/link-bridge-adapter/nyrexvj_link_ipc.h`. All numbers are little endian, doubles are IEEE 754.

**Transport.** TCP to `127.0.0.1`. The bridge listens on the loopback interface only and accepts one client at a time. A second client gets a goodbye (busy) and is closed; an existing client that has been silent for 5 s is replaced.

**Access token (since 0.134.0 and bridge 1.1.0, protocol 1 revision 2).** NyrexVJ writes 32 random bytes as 64 hexadecimal digits into its own environment variable `NYREXVJ_LINK_BRIDGE_TOKEN` at every start, before any thread or child process exists (`linkbridge::prepareAccessToken`, `platform::setEnvironmentVariable`). The bridge and the adapter, also in a plugin process of its own, inherit it; nothing is put on a command line. The bridge sets capability 4 in its hello, the adapter answers its own hello with an AUTH frame (type 8, 32 bytes), and only then the bridge sends states and accepts quantum, tempo and transport requests. A wrong token ends the connection with goodbye 5 (unauthorized), so does no token within 2 s; a client without the token is replaced by the next connection, a client with the token is not. Against a bridge of revision 1 the adapter sends no token and works as before; a bridge that asks for a token that the adapter does not have makes the adapter disconnect with "the bridge asks for an access token, but NyrexVJ gave none to this plugin". What it does not do: programs of the same user can read the environment of NyrexVJ and of the bridge, and so can every plugin and every child program of NyrexVJ (FFmpeg, workers), which inherit the variable; the adapter cannot tell whether the program on the port is the real bridge. The full protocol text is `docs/PROTOCOL.md` of the bridge repository.

**Updates (since 0.134.0).** The bridge version built into NyrexVJ (1.1.1, pinned with size and SHA-256 for Windows, Linux and macOS) is installed without any network request but the download itself. Look for a newer Link bridge loads `bridge-index.json` and `bridge-index.json.sig` of the latest release (16 KiB at most each), checks the Ed25519 signature with the public key in `src/control/link_bridge_setup.hpp` (own implementation in `src/core/ed25519.cpp`, no new library), the license (`GPL-2.0-or-later`), the protocol number and the lowest adapter revision, and offers the version only when all of it fits and it is newer than the installed and the built-in version. The license of that exact version is shown and accepted before the download; the accepted versions are kept as a list in `linkBridgeConsent` (at most four), so the installed version keeps running while a newer one is only offered. The install unpacks into `link-bridge.staging`, moves the old folder to `link-bridge.previous` and the new one into place. When the new bridge stops three times after an update and the previous version was accepted, NyrexVJ moves it back by itself and says so. The private key is not in any repository; the CI of the bridge signs with the secret `LINK_BRIDGE_SIGNING_KEY`, and a signature made outside CI can be committed to `signatures/<version>/` of the bridge repository, where a workflow checks it against the public key and attaches it.

**macOS (since 0.134.0 and bridge 1.1.1).** The bridge is one universal program for arm64 and x86_64 (macOS 11), built on a macOS 15 runner, signed ad hoc, both architectures checked with `lipo`; the zip is in every release with its checksum. The plugin platform keys on macOS are `macos-arm64` and `macos-x64`, and the adapter manifest names its library for both. Not run on a real Mac.

**Frame.** A 16 byte header and a payload of at most 128 bytes:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | marker `NVLB` |
| 4 | 2 | protocol version, 1 |
| 6 | 2 | type |
| 8 | 4 | payload length, at most 128 |
| 12 | 4 | sequence number, counted per direction and connection, over all frame types |

A wrong marker, a wrong version or a longer payload ends the connection. A hello with another protocol version or an unreadable hello ends it too (goodbye reason 2). Any other payload that is too short for its type or has an impossible value is dropped as one frame, and the connection stays. Frames with an unknown type are ignored, so a later version can add frames without breaking this one.

**Frames.** Offsets are inside the payload.

| Type | Direction | Payload |
| --- | --- | --- |
| 1 HELLO | both | 48 bytes: protocol u16 at 0, capabilities u32 at 4 (1 tempo, 2 transport; set by the bridge, 0 from the adapter), quantum f64 at 8, name at 16 (32 bytes, zero ended). The bridge sends its hello first, the adapter answers, then the bridge starts to send states |
| 2 STATE | bridge to adapter | 40 bytes, about 100 a second: status u8 at 0 (0 offline, 1 connecting, 2 alone, 3 active), playing u8 at 1, flags u16 at 2 (1 tempo, 2 beat, 4 transport, 8 can set tempo, 16 can set transport), other peers u32 at 4, tempo f64 at 8, beat f64 at 16, quantum f64 at 24, age f64 at 32 |
| 3 SET_QUANTUM | adapter to bridge | quantum f64, 1 to 16 |
| 4 REQUEST_TEMPO | adapter to bridge | tempo f64, 20 to 999, honoured only with `--allow-tempo` |
| 5 REQUEST_PLAYING | adapter to bridge | one byte, 0 or 1, honoured only with `--start-stop` |
| 6 HEARTBEAT | both | none, the adapter sends one a second |
| 7 GOODBYE | both | reason u16: 1 busy, 2 protocol, 3 shutdown, 4 timeout |

**Timing and limits.**

| Rule | Value |
| --- | --- |
| Hello of the bridge, expected by the adapter within | 1 s after the connection |
| Hello of the adapter, expected by the bridge within | 2 s after the connection |
| No frame at all from the other side | the connection is dropped after 3 s (adapter) or 5 s (bridge) |
| Adapter, no state for | more than 0.5 s: status CONNECTING, no flags, no beat. The adapter never extrapolates: it reports the last state it got, with a growing `age`, and nothing after 0.5 s |
| Adapter, protocol version wrong | the connection is closed and tried again after 3 s |
| Adapter, more than 500 frames in 0.25 s | the connection is closed (flood), tried again after 2 s |
| Bridge, more than 500 frames in 0.25 s from the client | the client is dropped |
| Bridge, requests | at most 20 tempo and 20 transport requests a second per client |
| Bridge, a client that does not read | states are skipped while 1 KiB is waiting, the client is dropped after 2 s without progress |
| Frames that go missing | a gap in the sequence is counted, the next state replaces the last. A frame with an older or the same sequence number is ignored, so a duplicate or a replayed state never moves the beat back |

## What the adapter does when things go wrong

| Case | Reported state | Then |
| --- | --- | --- |
| The bridge is not running | OFFLINE | tries again every 2 s at most, no error, the plugin does not fail |
| The bridge is cut or ends | OFFLINE at once | reconnects |
| Frames stop but the connection stays | CONNECTING after 0.5 s | after 3 s the connection is closed and opened again |
| The bridge speaks another protocol version | OFFLINE | tries again every 3 s, a message in the plugin log |
| Garbage, an oversize frame, a flood | OFFLINE | reconnects after 0.2 s to 2 s |
| Another program holds the bridge | OFFLINE | tries again every 2 s |
| NaN or 0 as tempo | the state is ACTIVE, HAS_TEMPO is cleared | NyrexVJ does not use the source |
| The plugin is stopped | | stopping ends the reader thread. The test with a bridge that has stopped answering must finish within 2 s and measured 0.000 s in the program and in the plugin process |

Because the adapter reports OFFLINE or CONNECTING by itself, NyrexVJ's beat clock falls back to the next source at once; it does not depend on the host's check for an update counter that stands still. When the bridge is gone the clock keeps its last tempo and the internal sources take over, as with every sync plugin.

## Threads and time

The adapter has one reader thread per instance, which owns the socket, reads, reassembles frames and sends the requests. `sync_update` (about 100 calls a second, 20 ms allowed) only copies the last state and the pending requests under a lock and never touches the network. In the last run of the tests the slowest `sync_update` seen by the host while a flood was running was 0.03 ms in the program and 0.02 ms in the plugin process; those numbers differ from run to run and say nothing about a slower computer. The reader thread never calls the host, it leaves its messages for `sync_update`, so nothing is logged from a foreign thread.

## Tests

| Test | What it covers | Needs |
| --- | --- | --- |
| `nvj_link_bridge_tests` (ctest) | the codec (round trip, byte by byte, bad marker, version, length, 20,000 random buffers), the shipped manifest, the exclusion of Link SDK and plugin sending, and then the adapter in the program against a fake bridge | nothing |
| `nvj_link_bridge_isolated_tests` (ctest) | the same adapter scenarios in a plugin process of its own (`--plugin-isolated`) | nothing |
| `nvj_link_bridge_setup_tests` (ctest) | the pinned package table, trusted addresses, the zip map, the arguments, the GPL text, a download with the right file, a wrong checksum, a wrong size, a changed byte, a zip without license or program, an untrusted address (never fetched), a failed and a cancelled download, files outside the top folder, a broken install folder, and starting, reading and stopping a process | nothing; `--real <folder>` downloads the real release by hand |
| `link_bridge_server_test` (bridge repository) | the bridge server with a fake Link: handshake, the 100 Hz stream, flags, the two gates, request limits, a busy second client, bad data, truncated and split frames, timeouts, a client flood, stop and restart, loopback only, option parsing | nothing (also with `LINK_BRIDGE_NO_SDK=ON`) |
| `nvj_dj_sync_tests` (ctest) | the Link and plugin paths with a model peer: 40 to 240 BPM, tempo jumps, 30 and 300 BPM, outages with jitter, loops with a peer that fights back, inverts or does not answer, two programs on one session | nothing |
| `link_bridge_peer_test` (bridge repository) | the bridge with the real SDK and a second real instance: tempo both ways, start and stop both ways, the quantum, a peer that leaves and comes back, phase against the peer | the SDK. Exit code 77 is a skip (ctest `SKIP_RETURN_CODE`) when the two instances do not find each other in 12 s; `NYREXVJ_LINK_REQUIRE_DISCOVERY=1` turns the skip into a failure |
| `link_bridge_cli_*` (bridge repository) | `--version`, `--license`, a port out of range and an unknown option | the SDK |

The fake bridge in `tests/test_link_bridge.cpp` is scripted: loss rate, jitter, blackout (the connection stays, the frames stop), silent hello, busy, wrong header version, wrong hello protocol, NaN tempo, a status byte that does not exist, fragmentation to single bytes, duplicates and replays with a marker beat, a flood, garbage, an oversize length, a truncated frame, a cut connection, a closed listener and a port change at run time. It checks, among others, that every beat the adapter reports is a beat the bridge really sent (nothing is extrapolated), that nothing goes back in time, that the state leaves ACTIVE after 0.5 s without frames, that the adapter is never marked as failed by any of this, and that the default configuration sends nothing at all.

Run them:

```
cmake --build build --target nvj_link_bridge_tests
ctest --test-dir build -R link_bridge --output-on-failure
```

For the repeatable run against real peers, see [With real Link peers](#with-real-link-peers). By hand, against the real bridge and a real peer in other processes (needs the bridge build; not part of ctest):

```
nyrexvj-link-bridge --port 20899 --allow-tempo --start-stop &
link_peer_probe --tempo 133 --seconds 38 --start-stop --play --change-tempo 98 --change-after 14 --stop-after 22 &
nvj_link_bridge_tests --live 20899 20 98 110 plain
```

The last command locks the clock to the bridge, waits for the tempo 98 of the peer, then requests 110 BPM from the bridge and ends with `live result ok` when the clock was locked and followed the change. What the peer saw is in its own output.

## With real Link peers

`scripts/link_real_peer.py` runs the real bridge, a real Link peer and the adapter in NyrexVJ's plugin host, all as separate processes on one computer. It needs a clone of the bridge repository with its submodules in a folder **outside** this repository (it is GPL code: `git clone --recurse-submodules https://github.com/MarlonXDev/nyrexvj-link-bridge /path/to/bridge`), a C++ compiler, CMake, Ninja and the test program `nvj_link_bridge_tests` of a NyrexVJ test build. It builds the bridge and the two peer programs in a temporary folder and removes it afterwards. The SDK is taken from `external/link` of the clone unless `--sdk` names another one.

```
python3 scripts/link_real_peer.py --bridge-source /path/to/bridge --tests build/nvj_link_bridge_tests --report-out link_report.json
```

`--bridge-build` reuses a build folder of the bridge clone, `--only quick` stops after the tempo steps, `--keep` keeps the logs. When the SDK, a tool or the test program is missing, or when two Link instances on this computer do not find each other within 15 s, it prints "not run" with the reason and ends with exit code 77. Nothing is reported as run then.

The peer program is `link_peer_script` (`test/peer_script.cpp` in the GPL bridge repository): it joins a session, takes commands on standard input (`tempo BPM`, `play 1` or `play 0`, `quit`), has an option that makes it set the tempo one step higher each time somebody else changes it, and prints what it sees. The test program in `--real` mode takes commands on standard input too and prints a sample every 20 ms (time, source, status, tempo, beat, locked, play state).

The run of 0.111.0 (Link SDK 4.1.1, 46 checks, 0 failed, 187 s, Linux container with two cores, loopback, one computer):

| What | Measured |
| --- | --- |
| Lock after the test program started, bridge and peer already running | 0.60 s, two participants, tempo and transport can be set |
| Phase against the peer at 120 BPM, 244 samples | 0.0001 beats at the median, 0.0012 at p95, 0.0021 at most |
| Follow a tempo jump of the peer to 60, 120 and 90 BPM | 0.08, 0.05 and 0.08 s; phase p95 0.0003, 0.0008 and 0.0010 beats |
| Sixteen jumps between 60 and 120 BPM, one every 0.6 s | on the peer tempo again, phase p95 0.0012, at most 0.0032 beats |
| Peer at 30 BPM | the plugin source is left, the clock keeps 90 BPM in Manual (below) |
| Peer program killed without a goodbye | the SDK noticed after 5.87 s, the clock left the plugin source after 7.37 s, kept its tempo while no source was present, and was locked 0.62 s after the peer program was started again |
| Bridge program killed, then started again | the adapter said OFFLINE after 0.013 s, the clock left the plugin source after 1.50 s, locked again 0.81 s after the new bridge started |
| NyrexVJ sends a tempo (Manual, sending on) | exactly one tempo event on the peer (100 BPM) and none in the next 8 s; back in Automatic nothing is sent |
| The peer changes the tempo to 130 BPM | NyrexVJ follows and sends nothing back |
| The peer starts and stops | NyrexVJ plays after 0.02 s and pauses after 0.06 s, one event each, no flapping |
| NyrexVJ starts and stops | the peer gets exactly one start and one stop |
| Both sides change the transport ten times at the same moment | ten events during the contest, none in the following 6 s, both sides agree |
| A second peer sets the tempo back each time somebody else changes it | NyrexVJ sends once, the peer answers once (tempos 110, 111), then quiet; when NyrexVJ only follows and the peer changes the tempo 12 times, there are 12 events and none in the last 5 s |

What these numbers are: the SDK as the peer, on loopback, on one computer. The 5.87 s is the time the SDK of this version takes to drop a peer; another Link application or another SDK version may differ.

**A peer outside 40 to 240 BPM** is followed at half or double tempo since 0.134.0 (setting Half and double time, [SYNC.md](SYNC.md), [ADR 0169](adr/0169-link-tempo-folding-stale-beats-bridge-access-token-macos-bridge-and-signed-bridge-updates.md)). The plugin host accepts 20 to 999 BPM, the Link tracker folds the tempo and scales the bar. With Off the source is left and the clock does not say locked. Tested with model peers only (KI-72); the real SDK peer at 30 BPM of the run above was not repeated.

## Licenses and what this page does not say

- The bridge contains the Link SDK, which is GPL v2 or later (or a separate license from Ableton, link-devs@ableton.com). The bridge is therefore published as GPL v2 or later with its source, copyright MarlonXFurry. Its standalone asio library comes with the SDK under the Boost Software License 1.0. Every release of the bridge repository has a source archive with the SDK and asio at the built version.
- The adapter, the protocol header and the download code are MIT, like the rest of NyrexVJ, and contain no Link code. The bridge includes a copy of the MIT header; MIT code can be part of a GPL program. The GPL text that NyrexVJ shows is the license text itself, which may be copied verbatim.
- NyrexVJ and the bridge are separate programs that talk over a local socket. NyrexVJ does not ship the bridge: it downloads it only after the user has accepted the GPL, from the bridge's own releases, and then starts it as a separate process. That arrangement is meant to keep the two licenses apart. **This is not legal advice, and this repository makes no claim that the arrangement is compatible with the GPL or that a distribution is safe.** Ask a lawyer if it matters to you.
- "Ableton Link" is named as in the Ableton Link Integration Guidelines. The Link badge is not used. NyrexVJ is not affiliated with Ableton.
- The bridge source files carry a two line notice (`SPDX-License-Identifier: GPL-2.0-or-later` and the copyright). The full license is in `LICENSE` of the bridge repository and of every release zip, and `nyrexvj-link-bridge --license` prints a short notice.

## Files

The bridge repository (`src/bridge_server.*`, `src/bridge_options.*`, `src/ableton_backend.*`, `src/main.cpp`, `test/`), `plugins/link-bridge-adapter` (`link_bridge_adapter.c`, `nyrexvj_link_ipc.h`, `plugin.json`), `tests/test_link_bridge.cpp`, `tests/test_link_bridge_setup.cpp`, `src/control/link_bridge_setup.*`, `src/control/link_bridge_runner.*`, `src/control/link_bridge_gpl.cpp`, `src/app/ui_link_bridge.cpp`, `cmake/embed_link_adapter.cmake`, `src/control/sync_system.*` (the exclusion).
