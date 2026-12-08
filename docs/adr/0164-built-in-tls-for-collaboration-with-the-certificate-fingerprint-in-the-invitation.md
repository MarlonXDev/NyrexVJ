# ADR 0164: Built-in TLS for collaboration with the certificate fingerprint in the invitation

- **Status:** Accepted (0.121.0). Run on Linux with OpenSSL 3.0.13 between programs on one computer, on its loopback address and on the address of its network card. Not run on Windows, between two computers, or with a certificate of a real authority.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0125](0125-collaboration-and-websocket-security-central-redaction-address-cap-and-independent-clients.md), [ADR 0141](0141-allowed-web-origins-limits-per-person-secret-file-rights-reports-without-secrets-and-a-tls-proxy-check.md), [ADR 0146](0146-collaboration-through-a-cloudflare-quick-tunnel.md), [COLLAB.md](../COLLAB.md), [KI-63](../KNOWN_ISSUES.md)

## Context

Collaboration authenticates every frame with HMAC but encrypts nothing; encryption needed a TLS wrapper at both ends (stunnel was documented, never run) or the Cloudflare tunnel, which Cloudflare can read. The task asks for optional TLS or a documented proxy mode, certificate configuration, safe handling of secrets, secure defaults for remote exposure, reconnects, loopback compatibility, and a page that never claims encryption on a plain connection.

## Decision

1. **OpenSSL 3 at run time.** The TLS layer (`src/control/tls_session.*`) loads `libssl` and `libcrypto` 3 while the program runs, like the program already loads libcurl, FFmpeg and NDI. Nothing is linked or shipped, so the build and the licence of NyrexVJ do not change; OpenSSL 3 is under the Apache License 2.0. Windows looks next to the program first, then on the normal search path. Without OpenSSL 3 the feature is unavailable and the page says why.
2. **Below the framing.** TLS runs with memory buffers between the socket and the length-prefixed frames in `collab_net`, on the network thread. The HMAC proof, the signed frames, the limits and the reconnect logic are unchanged above it. TLS 1.2 is the minimum.
3. **Certificate.** The host uses PEM files the user names, or makes its own ECDSA P-256 key and self-signed certificate (825 days) in `collab-tls` in the data folder, the key written with owner-only rights on Linux and macOS. Both are reused; a broken pair of the user's own files stops hosting with the reason.
4. **Trust by fingerprint.** With TLS on, every invitation the host shows carries `-tls-` and the SHA-256 fingerprint of the certificate. A guest with such an invitation uses TLS and accepts only that certificate (compared in constant time after the handshake). A guest without a fingerprint can choose TLS checked against the system's certificates and the host name, for a TLS proxy with a real certificate. Old invitations without a fingerprint stay valid.
5. **Secure default for remote exposure.** **Encrypt the connection with TLS** is on by default. The host tells TLS from plain by the first byte (0x16 starts a TLS handshake record; a plain frame starts with a length below 2 MiB, so with 0x00). A plain connection is served only from a loopback address (127.0.0.0/8); from any other address it is closed before it is read. So local sessions, the test tools and a guest behind an SSH tunnel keep working.
6. **Honest state.** The guest page says encrypted only after the handshake and the certificate check passed, and names the protocol; it shows Setting up encryption, Encryption failed with the reason, or Not encrypted otherwise. The host page shows the fingerprint and counts TLS sessions, plain local connections, refused plain connections and failed handshakes. The Network access list and the Cloudflare notes follow the real state.
7. **WebSocket stream unchanged.** The web interface and its WebSocket stream keep the documented TLS proxy mode of ADR 0141; they get no built-in TLS in this version.

## Alternatives considered

- **Link OpenSSL or mbedTLS into the build.** Rejected for now: a new build dependency on Windows and Linux CI and a new licence in the release, for a feature that is off the path of most shows.
- **Windows Schannel.** Rejected for now: a second implementation that could not be run here.
- **Trust on first use.** Rejected: a fingerprint in the invitation is just as easy for the user and leaves no first connection unchecked.

## Consequences

- Remote sessions are encrypted and authenticated by default where OpenSSL 3 is present.
- A guest on a version before 0.121.0 cannot read an invitation with a fingerprint; the host has to turn TLS off for it.
- Windows needs the OpenSSL 3 DLLs from elsewhere; that path was not run.
