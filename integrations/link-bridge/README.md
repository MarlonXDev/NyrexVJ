# NyrexVJ Link bridge

A small program that joins an Ableton Link session and passes tempo, beat position and play state to NyrexVJ over a connection on `127.0.0.1`. NyrexVJ reads them through the plugin `plugins/link-bridge-adapter`. The full guide with the protocol, the limits and the test list is `docs/LINK_BRIDGE.md` in the NyrexVJ repository.

## License and source

**This program is licensed under the GNU General Public License, version 2 or (at your option) any later version**, because it contains the Ableton Link SDK. The text is in `LICENSE`. `nyrexvj-link-bridge --license` prints a short notice.

Whoever passes a binary of this program on must offer the matching source. The source of this program is:

- everything in this folder (`integrations/link-bridge`), and
- the protocol header `plugins/link-bridge-adapter/nyrexvj_link_ipc.h` of the same NyrexVJ repository, which the build includes (MIT license, which can be combined with GPL code), and
- the Ableton Link SDK, version 4.1.1 when this was written, from https://github.com/Ableton/link, with its submodules (GPL v2 or later; its standalone asio library is under the Boost Software License 1.0).

If you pass a binary on, give the people who receive it a written offer or a link to exactly this source, at the same version as the binary, and keep `LICENSE` with it. This README is a description of how the project is set up, not legal advice and not a guarantee that a distribution meets the GPL. Ask a lawyer if it matters to you.

The NyrexVJ program and its release files do not contain this program or the Link SDK and do not start it. The two programs only talk over a local connection.

Ableton Link is a technology of Ableton AG. NyrexVJ is not affiliated with Ableton.

## Build

You need CMake 3.16 or newer, a C++17 compiler, and your own copy of the SDK:

```
git clone --branch Link-4.1.1 --recurse-submodules https://github.com/Ableton/link /path/to/link
cmake -S integrations/link-bridge -B build-bridge -G Ninja -DCMAKE_BUILD_TYPE=Release -DLINK_SDK_DIR=/path/to/link
cmake --build build-bridge
ctest --test-dir build-bridge --output-on-failure
```

`-DLINK_BRIDGE_NO_SDK=ON` builds only the bridge server and its test, without the SDK and without the program. `-DNYREXVJ_LINK_PROTOCOL_DIR=<folder>` points to the folder with `nyrexvj_link_ipc.h` if the project is built outside the NyrexVJ repository.

This project has its own `CMakeLists.txt` and is not part of the NyrexVJ build.

The test `link_bridge_peer_test` starts two real Link instances in one process. If they do not find each other within 12 seconds (for example in a container without multicast), the test ends with exit code 77, which CTest reports as skipped. Set `NYREXVJ_LINK_REQUIRE_DISCOVERY=1` to make that a failure.

The programs `link_peer_probe` and `link_peer_script` (built next to the bridge with the SDK, not run by ctest) are real Link peers in a process of their own. `link_peer_script` takes its commands from standard input and is what `scripts/link_real_peer.py` of the NyrexVJ repository drives; see [docs/LINK_BRIDGE.md](../../docs/LINK_BRIDGE.md).

## Run

```
nyrexvj-link-bridge [--port N] [--quantum N] [--tempo BPM] [--allow-tempo] [--start-stop] [--quiet]
```

| Option | Meaning |
| --- | --- |
| `--port N` | TCP port on `127.0.0.1`, 1024 to 65535, default 20812 |
| `--quantum N` | Beats per bar until NyrexVJ says otherwise, 1 to 16, default 4 |
| `--tempo BPM` | Tempo if this program starts a new session, 20 to 999, default 120 |
| `--allow-tempo` | Let NyrexVJ change the tempo of the Link session. Off by default |
| `--start-stop` | Take part in Link start and stop sync and let NyrexVJ start and stop the session. Off by default |
| `--quiet` | Print only errors |
| `--version`, `--license`, `--help` | Information, then exit |

Without `--allow-tempo` and `--start-stop` the bridge only listens. It accepts one client at a time and listens on the loopback interface only. There is no password: every program on the same computer can connect to it.

Exit codes: 0 normal, 2 wrong options, 3 the port could not be opened.
