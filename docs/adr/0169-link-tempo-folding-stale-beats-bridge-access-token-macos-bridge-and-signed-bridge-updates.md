# ADR 0169: Link tempo folding, stale beats, an access token for the bridge, a macOS bridge and signed bridge updates

- **Status:** Accepted (0.134.0). Unit tests and the model peers of `nvj_dj_sync_tests` on Linux, the bridge server tests of the bridge repository on Linux, and the CI of the bridge repository on Linux, Windows and macOS (build and tests, two architectures checked with `lipo`). Not run with Ableton Live, on a real Windows PC, on a real Mac or on a real network.
- **Date:** 2026-12-16
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0104](0104-ableton-link-through-a-separate-bridge-program.md), [ADR 0138](0138-dj-sync-against-real-mixxx-and-link-peers-and-the-sync-cases-that-need-no-third-party-program.md), [ADR 0152](0152-the-link-bridge-in-its-own-repository-downloaded-on-request.md), [LINK_BRIDGE.md](../LINK_BRIDGE.md), [SYNC.md](../SYNC.md), KI-42, KI-72

## Context

ADR 0138 left three questions open: whether to widen the tempo range of the beat clock, to fold half and double time, or to treat a source without a usable tempo as absent (KI-72). KI-42 named a source that keeps sending while its beat stands still, and a bridge port that any program on the computer can use. macOS has had NyrexVJ since 0.130.0 but no bridge, and every bridge version needed a NyrexVJ release because the checksums are built in.

## Decision

1. **Fold, do not widen.** The beat clock stays at 40 to 240 BPM; every effect, LFO and test is built on that range. The Link tracker, which serves the built-in Link source and every sync plugin, follows a peer from 20 to 999 BPM at a power of two of its tempo (setting Half and double time: Automatic, Off, Half time, Double time). The beat position and the bar length are scaled by the same factor, so the bar stays in step. Automatic keeps the current factor near the edges of the range (5 % margin) so that a session at 238 to 245 BPM does not flip. A change of the factor re-aligns the clock once (a phase jump), because the bar of the clock has a different length afterwards. Tempo sent back to the session is unfolded.
2. **Off means absent.** With Off, or a tempo outside 20 to 999, the tracker sends nothing to the clock. The source then times out like a lost source and the clock goes to the next one; it can no longer say locked to a session it does not follow.
3. **A standing beat is a fault, a stopped transport is not.** When the beat has not moved for 0.75 s and one beat of expected movement while states keep coming and the transport is playing or unknown, the source is stale and sends nothing, so the clock leaves it. It returns only after 0.5 s of movement that matches the tempo within 25 %, without a forced jump. When the transport is known to be stopped, the source sends its tempo only and marks the phase as lost, so the clock keeps the tempo and does not claim a lock.
4. **Access token.** NyrexVJ makes a random 32 byte token at every start and puts it into its own environment (`NYREXVJ_LINK_BRIDGE_TOKEN`). The bridge and the adapter, also in its own process, inherit it. The bridge (1.1.0 and newer) asks for it in its hello (capability 4) and gives states and accepts requests only after an AUTH frame with the token; a client without the token is replaced by the next connection. The protocol number stays 1 (revision 2), unknown frames and capabilities are ignored by older peers. The token keeps out other users and programs that only know the port; it does not protect against programs of the same user.
5. **macOS bridge.** The bridge repository builds one universal program (arm64 and x86_64, macOS 11) on a macOS runner, signs it ad hoc and checks both architectures. The plugin platform keys on macOS are `macos-arm64` and `macos-x64` (before, macOS used the Linux key); the adapter manifest names both.
6. **Signed release index.** Every bridge release has `bridge-index.json` (version, protocol, revision, lowest adapter revision, name, size and SHA-256 per package). An Ed25519 signature `bridge-index.json.sig` is made in CI with a secret key, or outside CI and attached by a workflow that checks it. NyrexVJ carries the public key and its own Ed25519 check (no new library). The version built into NyrexVJ stays the default and needs no network; a newer version is offered only on request (Look for a newer Link bridge), only with a valid signature, the same protocol and an adapter revision that is new enough, and only after the license of that version was accepted. The installed version is kept next to the new one and comes back on its own when the new one stops three times after an update.

## Alternatives considered

- **Widen the clock to 20 to 999 BPM.** Many effects and the audio tracker assume 40 to 240; a VJ show at 999 clock BPM is not useful.
- **Token on the command line.** Every user of the computer can read command lines; the environment of a process is readable only by the same user and administrators.
- **Challenge and response with an HMAC.** It adds hashing to both sides and protects only against a reader of the loopback traffic, which needs administrator rights.
- **Trust HTTPS and the checksums of the release.** The checksums come from the same place as the files; a signature with a key that is not on GitHub proves the origin.

## Consequences

- A session at 30 BPM is followed at 60, one at 174 can be followed at 87 with Half time.
- The signing key has to be stored by the maintainer and added to the bridge repository as the secret `LINK_BRIDGE_SIGNING_KEY`; without it, new releases are not offered by older NyrexVJ versions until a signature is attached by hand.
- A bridge started by hand without the variable works as before, without the check.
