# ADR 0146: Collaboration through a Cloudflare quick tunnel

- **Status:** Accepted (0.117.0). Tried only with a stand-in for `cloudflared` that is part of the tests; not tried against the real Cloudflare network and not on Windows.
- **Date:** 2026-12-05
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0072](0072-optional-live-collaboration-on-a-project-document.md), [ADR 0141](0141-allowed-web-origins-limits-per-person-secret-file-rights-reports-without-secrets-and-a-tls-proxy-check.md), [COLLAB.md](../COLLAB.md)

## Context

Collaboration works on a network that both computers are in. Over the internet the host had to forward a port on a router, which [COLLAB.md](../COLLAB.md) advises against, or set up a VPN or an SSH tunnel. The request was a way for guests to join over the internet without that, with the helper program downloaded from outside like FFmpeg.

A Cloudflare quick tunnel (`cloudflared tunnel --url`) gives a local web server a temporary address on `trycloudflare.com` without an account. The documentation names HTTP origins only, with no server-sent events and a limit of 200 requests in flight. The collaboration protocol is its own framing over TCP.

## Decision

1. **A bridge in front of the collaboration port.** NyrexVJ opens a small server on a random port of `127.0.0.1` (20000 to 60000). It accepts a WebSocket upgrade and relays the bytes of binary messages to the collaboration port and back. It limits itself to 16 connections, 256 KiB per message and 5 seconds for the handshake, refuses text and unmasked messages and answers an ordinary web request with a short page. The protocol on top, with the invitation, the proof of the key and the signed frames, is unchanged.
2. **`cloudflared` as a child program.** The host starts `cloudflared tunnel --no-autoupdate --url http://127.0.0.1:<bridge port>` and reads the address from its output. The guest starts `cloudflared access tcp --hostname <host> --url 127.0.0.1:<port>` on a random port and joins that port. The child has no window and no input, its output is read only for the address and the reason it stopped, and it ends when the public address is closed, when the session ends and when NyrexVJ ends.
3. **Off until the host opens it.** The section appears while hosting, the button Open the public address is the only way to start it, and nothing is stored in the settings.
4. **Downloaded once, with consent.** `cloudflared` is not part of the program. After the person agrees, one fixed version (2026.10.7) is downloaded for Windows or Linux 64 bit from the official release address on `github.com`; only that address, a size between 1 MiB and 120 MiB and one fixed SHA-256 value per system are accepted, and a file that does not match is deleted. The path of a copy of the person's own can be set in `NYREXVJ_CLOUDFLARED` and is then used without a check.
5. **Said plainly.** The section and the page Network access say that the traffic is encrypted on the way but that Cloudflare can read it, that the address changes every time, that quick tunnels come without a guarantee and that all guests appear to come from the host computer, so the lockout is shared.

## Alternatives considered

- **A WebSocket client in NyrexVJ, so a guest needs no `cloudflared`.** Rejected for now: it needs a TLS client in the program, and the program has none. The guest uses the official client.
- **Bundling `cloudflared` in the installer.** Rejected: about 40 MB for a feature most people never use, and a bundled copy ages.
- **Leaving `cloudflared` to update itself.** Rejected: `--no-autoupdate`; a version that was not checked must not replace the checked one.
- **A named tunnel.** Rejected: it needs a Cloudflare account and a domain, which this feature is meant to avoid.
- **Another service (ngrok, Tailscale).** Not chosen; they need an account or a client on both sides, and the request named Cloudflare.

## Consequences

- A guest needs `cloudflared` on their computer too, and NyrexVJ asks to download it there as well.
- The invitation is still the only secret. Anyone who knows the address can reach the bridge and try an invitation, and five wrong tries lock out everybody for a minute.
- Cloudflare can read the project while it passes. A show with private material should use a VPN or an SSH tunnel instead.
- The point most likely to need a fix once somebody tries it against the real network is how `cloudflared access tcp` talks to a quick tunnel address, and the format of the line that holds the address. The tests cover everything on this side of Cloudflare: the bridge, the child program, the download check and a whole session through a stand-in.
