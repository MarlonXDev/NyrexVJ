# Collaboration: two or more people on one project

NyrexVJ can let two or more people edit the same project from their own computers. One computer hosts the session, the others join with a personal invitation. Everyone keeps their own running show: changes from others reach the project, and they reach your picture only when you say so. No cloud, account or internet connection is needed; the computers talk to each other directly over TCP.

Collaboration is **off by default**. While it is off nothing is opened on the network, no frame does any work for it and the live show does not change. When it is switched on it still opens nothing until you start hosting or join, and a host only listens on this computer (loopback) until you allow other computers.

This page says what is shared, how to use it, how conflicts, offline work and undo behave, what is checked, what was measured and what was not tested. The reasons for the design are in [ADR 0072](adr/0072-optional-live-collaboration-on-a-project-document.md). Syncing a running show to a second computer is a different feature ([SYNC.md](SYNC.md), network sync); this page is about editing.

## When to use it

- Two VJs prepare the decks of one show together, each on their own computer, before the event.
- A second person edits the cues or the look of a deck while the first one plays.
- Someone watches (and may take changes) without being able to break anything.

It is not a remote control, and it does not show what the other computer plays. For that use network sync.

## Project and show

The most important idea: a session shares the **project**, not the **show**.

- The **show** is what plays now on your computer: the running decks, the clips that were started, the output.
- The **project** is the document that everyone edits: the names and content of the decks, their layers, effects and modulation, the cues, the LFOs, the deck transition settings and the beats per bar.

A change in the project does not touch your picture by itself.

| Part | Travels in the project | Why |
| --- | --- | --- |
| Deck names, layers, effects, parameters, master effects of every deck | yes | the content people edit |
| Cues (as a list with a stable id each) | yes | edited together |
| LFOs, deck transition settings, beats per bar | yes | part of the show design |
| Show name, tempo (BPM), output size, macros | no | belongs to this computer and this performance |
| Which deck is active, which clip plays in a layer, bypass, solo | no | this is the running show |
| Master level of a deck | no | a fader that is played, not designed |
| Outputs, audio, MIDI, settings | no | not part of a project |

### What happens to a remote change

Every difference between your show and the project is sorted into one of four kinds:

- **Waiting for you.** A change from someone else to the **live** part waits in the list **Waiting for you to take them** (Changes tab). The live part is the active deck, the cues, the LFOs, the transition settings, the beats per bar and adding or removing a deck. Your picture stays as it is. **Take into the show** brings all of them in at once.
- **Taken at once.** A change to a deck that is **not** active is put into your show right away. It does not change the picture now; it is there when you switch to that deck.
- **Yours, not shared yet.** Your own changes stay with you. They are shared when you press **Share my changes** or when **Share my changes automatically** is on (off by default).
- **Clashes.** If you and someone else changed the same value, nothing is overwritten. Both values are listed. **Take theirs** puts the other value into your show, **Keep mine** shares yours (and overwrites theirs).

**Keep the live deck as it is** (on by default) is the switch behind the first kind. Switching it off lets changes to the live part flow into your show without waiting; it is meant for a computer that is not playing.

If a value that arrives cannot be used by your program (a number outside its range, a name it does not know), the program keeps what it has, counts the value under **Values this program changed** and does not send it back as an edit of yours.

## Start

### As the host

1. Open **Output, Collaboration...** and tick **Allow collaboration**.
2. On the **Users** tab type a name, choose Viewer or Editor and press **Invite**. The invitation text is shown once and can be shown again later. Send it to that person only. It works like a password.
3. On the **Session** tab press **Start hosting**. The port is 9040 unless you change it before starting.
4. Leave **Allow other computers to join** off if everybody is on this computer (for example for a test). Switch it on to let other computers on the network reach the port; the window then warns you in orange that the port can be reached and that the connection is not encrypted. Read [Network sharing and remote access](#network-sharing-and-remote-access) before you do.

### As a guest

1. Tick **Allow collaboration**.
2. On the **Session** tab type the address of the host and your invitation, and press **Join**. The port is the one in your own settings (9040 unless the host chose another).
3. **Take the shared project into my show** decides what happens to your own project on the first connection. On: your decks that are not live are replaced by the shared ones. Off: your own project stays and you decide what to share.

The first connection takes the non-live parts at once and leaves the live parts waiting, so a guest never has the picture changed under their hands by joining.

## Roles

| Role | May | Notes |
| --- | --- | --- |
| Owner | everything | Only the computer that hosts. It is not an invitation. |
| Editor | change the project | Subject to the limits below. |
| Viewer | watch, take changes into their own show | A viewer's edits are refused by the host. |

The host can change a person's role at any time (the change takes effect at once for a connected person), remove a person from the session (**Remove from the session**) and delete an invitation (**Remove** on the Users tab), after which it no longer works. At most eight people can be invited.

## People and presence

The **People** tab shows who is in the session, their role, the deck they are looking at and a mark while they are changing something. People who are not connected are listed as offline. The list of recent events says who joined or left, who could not sign in, who is locked out, who tried to change something without permission and who sent too many changes.

## Undo and redo

**Undo my last change** takes back your last shared change and shares the take-back at once. It only undoes your own changes, and only where nobody changed the value after you; a value that someone else changed since is left as it is and counted as skipped. **Redo** works the same way in the other direction. At most 64 steps are kept, and they are forgotten when you leave the session.

This is separate from the undo of the editor (Edit, Undo). That one records the changes that arrive from others as a step of your own, because it watches the show and cannot tell where a change came from, but it puts back only the parts of a step that still have the value that the step left. A part that someone else changed after your step is kept and counted in the message, so your Ctrl+Z does not overwrite their change. A layer is one part, so a change of another person to any field of that layer keeps the whole layer. The editor's undo never changes the playing column of a layer. Undoing a step in the editor is a local change that you can share or not.

## Offline work and reconnecting

A guest keeps working when the network breaks. The window shows **Connection lost, trying again**, the program retries (after 1 second, doubling up to 15 seconds), and the project and your show are not touched. What you change meanwhile stays in your list **Yours, not shared yet**.

After a reconnect the program compares three things: the project as you last knew it, your show and the project as it is now. Changes that do not touch the same values are merged without asking. Changes to the same value are listed as clashes. If the host restarted with another project, the guest keeps its show, and the comparison goes on against the new project: the differences show up as changes waiting for you, changes of yours and clashes.

A guest that was refused (a wrong invitation, an incompatible version, a full session) does not retry on its own.

## What is checked

- **Invitations.** An invitation has the form `nvjc1-<id>-<key>`. The key has 256 random bits and exists once per person. The guest proves that it has the key (an HMAC-SHA256 over both sides' random numbers); the key itself is never sent. Every later message in both directions carries a 128 bit tag (HMAC-SHA256 over the direction, a counter and the message), so a message that is changed, repeated, reordered or reflected is dropped.
- **Not encrypted.** The tags prove who sent a message and that it is unchanged. They do not hide it. Someone who can read the network can read the project. Use it on a network you trust or inside a VPN, and see the settings below.
- **Network access list.** The page **Control** of the settings has a section **Network access** at the top that lists every part of the program that accepts connections from other computers right now (the web interface and its stream, collaboration, network sync, OSC input and DMX input) with the port and with what protects it, and says that none of them is encrypted and that the program has no TLS of its own. With nothing open it says so. The list is read from the state of the listeners, not from the switches, so a listener that failed to start is not listed.
- **Where it listens.** Only on this computer (`127.0.0.1`) unless you allow other computers. The switch is off for a new installation, and no release changed that default. A `settings.json` of an earlier release is read as it was: `collabAllowRemote` that is on stays on and nothing asks again, one that is off or missing stays on this computer only, and nothing in an old project or settings file is changed by this release. The listener is IPv4 only: `::1` and other IPv6 addresses are never opened, with the switch on or off. The switch and the port cannot be changed while hosting, and the window shows the warning only while the switch is on.
- **Wrong invitations.** Five failed attempts from one address within 60 seconds lock that address out for 60 seconds; the guest is told "Too many wrong attempts, try again later", and during the lockout even the right invitation is refused. An unknown person and a wrong key get the same answer, so the answer does not say which names exist.
- **Limits.** At most 8 invited people and 16 connections at a time. Of these at most 4 from one address may be connections that have not finished signing in; a fifth is closed at once, and the events list shows "connections" once in 5 seconds, not once per attempt, so a computer that opens connections and says nothing cannot fill the places that guests from other addresses need. A connection that does not finish signing in within 5 seconds is closed, and the listener holds at most 32 open sockets. A change batch has at most 128 changes, the project at most 1 MiB and 60,000 nodes, one value at most 32 KiB and 4,096 nodes, a path at most 10 levels and 240 bytes, a message at most 2 MiB. An editor may send 400 changes per second (a burst of 800). A host or guest drops a link that is silent for too long or that sends damaged frames.
- **Limits per person.** Besides the limits per address, the host counts per invited person. The limit of 400 changes a second (burst 800) belongs to the person and not to the connection, so dropping the connection and signing in again does not give a fresh burst. A person may sign in at most 30 times in 60 seconds; the 31st is answered with `locked` and the events list shows "signins". Only a sign in with a valid proof counts, so somebody who tries wrong keys with the name of a person cannot use up that person's sign ins (the wrong attempts count against the address, as before). The numbers are in the code (`maxSignInsPerUser` and `userSignInWindow` in `HostConfig`) and are not settings.
- **Replay, a second use and an abort.** The host sends a new random number with every challenge, so the proof of an earlier connection is useless on another one: a recorded hello and auth sent on a new connection get `auth`, count as one wrong attempt and do not disturb the person who is signed in. A recorded sealed frame is dropped on every other connection, also on a later one of the same person (the session key differs). The same invitation in two connections is allowed: the second replaces the first, which is told `replaced`. A connection that is dropped after the hello or after the challenge is not a wrong attempt and counts only against the limit on unfinished connections, and one that stays silent after the challenge is closed after 5 seconds. An invitation has no expiry date; it ends when you remove the person (the connection is closed and the old invitation is refused with the same answer as a wrong key).
- **Versions.** Every message carries the protocol version (1). A host and a guest agree on a version both can speak, or the guest is refused with the versions it could use.
- **Secrets stay out of logs.** The log file, the crash report and the text under **Details for bug reports** in the recovery window go through one function (`src/core/redact.cpp`). It hides invitations (`nvjc1-...`), the keys that the program holds (the invitations of everybody it hosts and the one you joined with), the token of the web interface, stream passwords, `Authorization` headers and values such as `password=`, `token=` or `passphrase=` in an address or a line, and writes `[hidden]` in their place. A guest types its invitation into a password field that is kept in memory only; `settings.json` has no invitation and no key. The only report that the program puts together for a bug report is the text in the Details window (the crash report and the end of the previous log); the other copy buttons copy the one value you asked for (an invitation, the token of the web interface, the key of network sync) and are not filtered on purpose. The key of network sync is not in the list of keys that the filter knows (the code does not write it to the log). This is a filter on the text: a secret in a form it does not know (for example an invitation split over two lines) would pass it.
- **Private file.** The invitations are stored in `collab_users.json` in the NyrexVJ data folder. On Linux and macOS the file is readable by its owner only; on Windows it has the permissions of the data folder. Do not put it in a repository or a shared folder. When the program reads the file on Linux and other users can read it (a mode looser than 0600, for example after a copy), it sets 0600 and writes one line to the log; if that fails the line says so. On Windows nothing is checked or changed (see [KNOWN_ISSUES.md](KNOWN_ISSUES.md), KI-20).

## Network sharing and remote access

**Built-in TLS (0.121.0).** **Encrypt the connection with TLS** is on by default ([ADR 0164](adr/0164-built-in-tls-for-collaboration-with-the-certificate-fingerprint-in-the-invitation.md)). When you host, NyrexVJ uses OpenSSL 3 from this computer (it is loaded while the program runs and is not part of NyrexVJ: on Linux `libssl.so.3`, on Windows `libssl-3-x64.dll` next to the program or on the `PATH`). It makes a certificate of its own for this computer (an ECDSA P-256 key and a self-signed certificate for 825 days in the folder `collab-tls` of the data folder, the key readable by you only on Linux and macOS), or uses the PEM files you give in **Certificate file** and **Key file**. Then:

- every guest from **another computer** must use TLS 1.2 or newer; a plain connection from another address is closed before it is read;
- a program on **this computer** may still join without TLS, so local sessions and older tools keep working;
- every invitation carries the SHA-256 fingerprint of the certificate after `-tls-`, and the guest checks exactly that fingerprint, so it talks only to this computer even with a self-signed certificate. The invitation stays a secret because of the key in it; the fingerprint alone is not secret;
- a guest whose invitation has no fingerprint can tick **Use TLS even when the invitation has no fingerprint**, for a host behind a TLS proxy whose certificate this computer trusts and that fits the address (checked against the certificates of the operating system);
- the page shows **Connection**: Encrypted with TLS (host, with the fingerprint and how many connections used TLS, came from this computer without it, were refused or failed), Encrypted with TLSv1.3 (guest, only after the handshake and the check of the certificate), Setting up encryption, Encryption failed with the reason, or Not encrypted. It never says encrypted before the handshake is done.

If OpenSSL 3 is not found, hosting still works without encryption and the page says so; joining with an invitation that carries a fingerprint is then refused with that reason. If your own certificate or key cannot be read, or they do not belong together, hosting does not start and says why. The HMAC proof and the signed frames stay the same inside TLS. Through a Cloudflare tunnel a guest with such an invitation talks TLS with the host from end to end, so Cloudflare cannot read the project either.

An invitation with a fingerprint cannot be read by a version before 0.121.0. Turn TLS off on the host if a guest still uses an older version, or let the guest join through a VPN or a tunnel.

**Same room or same network.** Tick **Allow other computers to join**, press **Start hosting** and tell the guest the IPv4 address of the host computer (the operating system shows it in its network settings) and the port. The operating system may ask whether to allow the program; allow it for private networks only, or open the TCP port in the firewall for your own network. NyrexVJ does not open a firewall port, does not forward a port on a router and does not announce itself (no mDNS, no UPnP). Everybody who can reach the port can try an invitation, and everybody who can read that network can read the project, because nothing is encrypted.

**Do not forward the port on a router to the internet without TLS.** Without the built-in TLS the invitation protects who may join, but the project and every change travel in clear text, and the lockout (5 wrong attempts a minute per address) is no defence against a person who has the time. Use one of the following instead.

- **A VPN** that both computers are in (a VPN you run or trust). The host keeps **Allow other computers to join** on and uses the address that the VPN gives it, or it stays off and the VPN is the only door.
- **An SSH tunnel.** The host keeps **Allow other computers to join** off, so the program listens on this computer only, and runs an SSH server. The guest opens the tunnel and joins itself:

```
ssh -N -L 9040:127.0.0.1:9040 you@host.example.org
```

  Then the guest joins the address `127.0.0.1` with the port 9040 (the port in the guest's own settings is the one the tunnel uses on its side; if the host chose another port, use that number on both sides of the `-L`). The SSH connection is then the only thing that reaches the network and carries the encryption and the login of SSH.
- **A TLS wrapper at both ends** (before 0.121.0 the only way to TLS, now for a host that keeps the built-in TLS off). The collaboration protocol is its own framing over TCP and not HTTP, so this needs a wrapper at both ends: a TLS terminator on the host computer that forwards to the port of the program (which then keeps **Allow other computers to join** off and listens on this computer only), and a TLS client on the guest computer that listens on `127.0.0.1` and that the guest joins in place of the address of the host. `scripts/test_collab_tls.py` tests exactly this arrangement with two stand-ins written in Python (a terminator with a certificate that the script makes with `openssl`, and a client that does what the wrapper on the guest side does) against the real `nvj_collab_serve`: the sign in with the HMAC proof, an edit and the project that comes back go through TLS 1.3; a capture of the bytes between the two ends holds neither the text of the edit nor the user id nor the session (the same capture without TLS holds all three); a client that does not trust the certificate, one that asks for another name and one that speaks the plain protocol to the TLS port are not served and the host sees none of them. A wrapper that was not written for this test was not run. A sample for `stunnel`, written from its manual page and **never started here**:

```
[collab-host]
accept = 0.0.0.0:9041
connect = 127.0.0.1:9040
cert = /etc/stunnel/show.pem
key = /etc/stunnel/show.key
sslVersionMin = TLSv1.2
```

  and on the guest, which then joins `127.0.0.1` with the port 9040:

```
[collab-guest]
client = yes
accept = 127.0.0.1:9040
connect = host.example.org:9041
verifyChain = yes
CAfile = /etc/stunnel/show-ca.pem
checkHost = host.example.org
sslVersionMin = TLSv1.2
```

  Behind the terminator every guest has the address `127.0.0.1` for the host, so the lockout and the limit on unfinished connections are shared by all of them: five wrong attempts of one person lock out everybody for a minute (the script checks this). Limit the connections per client in the terminator as well, and keep the key of the certificate private.

- **A Cloudflare quick tunnel**, which needs no router setting and no account, see the next section.

None of the first three was run: no VPN, no SSH tunnel, no router, no firewall, no `stunnel` and no `nginx` took part in any test of this page (the TLS stand-ins above are the only part that ran). This is not legal advice and not a promise of security; who may reach your show, and what a network of a venue or a country allows, is for you to decide.

## A public address through Cloudflare

Added in 0.117.0 ([ADR 0146](adr/0146-collaboration-through-a-cloudflare-quick-tunnel.md)). It is off until the host presses **Open the public address** in the section **Public address through Cloudflare** of the Session tab, which is there while hosting.

**How it works.** A quick tunnel of Cloudflare (`trycloudflare.com`) carries HTTP and WebSocket to a local origin and not raw TCP, and the collaboration protocol is TCP. So NyrexVJ puts a small bridge in between (`src/control/ws_bridge.cpp`). It listens on a random port of `127.0.0.1` (20000 to 60000), accepts a WebSocket upgrade and relays the bytes of binary messages to the collaboration port of the host and back. The host runs `cloudflared tunnel --no-autoupdate --url http://127.0.0.1:<bridge port>` and reads the address (`https://<words>.trycloudflare.com`) from its output. A guest types that address into **Address of the host** under **Join a session**; NyrexVJ then runs `cloudflared access tcp --hostname <words>.trycloudflare.com --url 127.0.0.1:<port>` on the guest's computer with a random port and joins `127.0.0.1:<port>`. The invitation, the proof of the key and the signed frames described above are unchanged and run inside the tunnel.

**The child program.** `cloudflared` runs as a child of NyrexVJ with no window and no input. The program ends it when the public address is closed, when hosting or the session ends and when NyrexVJ ends (on Linux the kernel ends it if NyrexVJ dies, on Windows a job object does). The output is read only to find the address and to say why it stopped.

**Getting cloudflared.** It is not part of the program. After you tick **I agree that NyrexVJ connects to github.com once to download cloudflared** and press **Download cloudflared**, NyrexVJ downloads one fixed version (2026.10.7) for Windows or Linux (64 bit) from `https://github.com/cloudflare/cloudflared/releases/download/`. It accepts only that address, a size between 1 MiB and 120 MiB and one fixed SHA-256 value per system (`src/control/tunnel_logic.cpp`), writes the file to the folder `tunnel` in the data folder and makes it executable. A file that does not match is deleted. For other systems (macOS) there is no ready made file: set the path of your own copy in the environment variable `NYREXVJ_CLOUDFLARED`, which is then used as it is and is not checked. Nothing is downloaded, started or opened before.

**The bridge.** It listens on `127.0.0.1` only and handles at most 16 connections at a time. A message may be up to 256 KiB, the handshake must finish within 5 seconds, text messages and unmasked messages are refused, an ordinary web request gets a short page, and a guest gets 503 when the collaboration port is not open. It passes bytes and decides nothing: who may join is decided by the host with the invitation, as before.

**What it means for security.** Anyone who knows the address can reach the bridge and try an invitation. The address is long, random and different every time, but the invitation is the secret. The traffic between the guest and Cloudflare and between Cloudflare and the host is TLS, but Cloudflare ends it and can read the project. Every guest appears to come from the host computer (`127.0.0.1`), so the lockout is shared, as behind a TLS wrapper. The section **Network access** lists the open address on a line of its own. Cloudflare's terms for quick tunnels apply; they come without a guarantee of uptime, allow 200 requests in flight and do not carry server-sent events, which the collaboration does not use. A `config.yaml` in the `.cloudflared` folder of the person stops `cloudflared` from opening a quick tunnel.

**Tests.** `nvj_tunnel_tests` (211 checks) covers the address rules and the parsing of the output, the choice and the trusted address of the packages, the download with a fake fetcher (hash, size, cancel, an address that is not trusted), the bridge with real sockets (the page, refusals, 100 KB in both directions, ping, close, text messages, oversized messages, the limit on connections, a closed collaboration port), the child program (exit code, output, ending it), the failures of `TunnelSystem` and a whole session: a real host and a real guest of the collaboration code, the bridge and a stand-in for `cloudflared` that is the test program itself (it plays `tunnel` and `access tcp` with a WebSocket client written for the test).

**What was not tested.** The real `cloudflared` and the real Cloudflare network: how `cloudflared access tcp` behaves with a quick tunnel address, and the format of the line that holds the address (it is read like the lines in the public documentation). The real download and its SHA-256 values (taken from the release page and a second source on 2026-12-05; the program did not download them in any test). `cloudflared` as a child program on Windows (the code is compiled by the build and never ran). How long a quick tunnel stays up.

## Settings

All settings are in **Output, Collaboration...** and in `settings.json`; each is stored only when it differs from its default.

| Setting | Default | Meaning |
| --- | --- | --- |
| `collabEnabled` | off | The master switch. |
| `collabPort` | 9040 | Port of the host and of the guest's connection (1024 to 65535). |
| `collabAllowRemote` | off | Allow other computers to reach the host. Written only when on. A file from an earlier release is read as before. |
| `collabHost` | 127.0.0.1 | The host address that the guest last used. |
| `collabName` | empty | Your name in the session (the host's name for the owner). |
| `collabAutoShare` | off | Share your changes without pressing the button. |
| `collabProtectLive` | on | Keep the live deck as it is. |
| `collabTls` | on | Use the built-in TLS when hosting (0.121.0). Written only when off. |
| `collabTlsCert`, `collabTlsKey` | empty | PEM files of your own certificate and key. Empty means the certificate NyrexVJ made in `collab-tls`. |
| `collabJoinTls` | off | As a guest, use TLS and the certificates of the system when the invitation has no fingerprint. |

Whether you host or join is not stored: after a restart you are in no session.

## Self test and tests

`NyrexVJ --collab-selftest [--bench-out file.json]` runs 40 checks with the real program: the defaults and the idle program, hosting on a real TCP port that listens on this computer only until the switch is on (and for other computers after it), an invitation and its key hidden in the log file, an editor and a viewer, a wrong invitation, the hold and take of live changes, concurrent edits, clashes settled in both ways, a network outage in the middle of work, undo, 40 timed round trips and a bulk change of 60 values in a 16 deck show. It needs OpenGL (software OpenGL is enough) and uses a temporary file for the invitations, so it never touches yours.

Unit tests: `nvj_collab_tests` (1,081 checks: the document, the wire format, the session between a host and a client in memory, the limit on connections that have not signed in), `nvj_collab_bridge_tests` (260 checks: the link between show and project, including a randomized convergence test) and `nvj_collab_net_tests` (78 checks: real TCP on the loopback address). `nvj_redact_tests` (116 checks) covers the filter for secrets and scans the log and the files of a data folder after a run for the planted secrets. 40 deliberate faults were built into the code one at a time and every one is caught by a test; 11 of them needed a new test first (see the ADR). For this page two more were built in by hand and caught: a log line written without the filter (11 of the 116 checks of `nvj_redact_tests` failed) and the limit on unfinished connections switched off (5 of the 1,081 checks of `nvj_collab_tests` failed and the flood scenario of the script below failed). See [TESTING.md](TESTING.md).

Added with [ADR 0141](adr/0141-allowed-web-origins-limits-per-person-secret-file-rights-reports-without-secrets-and-a-tls-proxy-check.md): `nvj_collab_security_tests` (212 checks: a recorded hello and auth and a recorded sealed frame on another connection, the same invitation in two connections, an abort in the handshake, a removed invitation, the limit on changes that survives a reconnect, the limit on sign ins per person, wrong keys that do not use up the sign ins of a person, and the limits per address that still hold beside the ones per person) and `nvj_redact_report_tests` (208 checks: the list of what accepts connections from other computers, the rights of the secret files, the video path report and the Mixxx diagnostics without secrets, secrets planted in the log, the settings, an address, the token, an invitation, the crash report, the end of the previous log and the Details text and then searched for in every file of a data folder, a crash of a real process, the old network settings, and frozen settings files of release 0.111.0 that the current code writes again).

**A client written separately.** `scripts/test_collab_wire.py` (Python, standard library only) speaks the wire format on real TCP sockets to the real host and network code, started as `nvj_collab_serve` (`tests/collab_serve.cpp`, which prints the invitations as JSON). The script has its own framing, its own HMAC proof, session key and frame tags and shares no code with the program. It runs 85 checks in about 45 seconds on the loopback address and on the address of the network card of the test machine: a normal session with an editor and a viewer, wrong, unknown and malformed proofs and the lockout, a plain HTTP request, a form post and a WebSocket handshake with a foreign `Origin` sent to the port (none gets any answer), a reconnect with the session and the last sequence number, a second sign in that replaces the first, the host reachable on the network card only with the switch on, damaged, oversized, replayed, reflected and wrongly tagged frames, frames cut in the middle and silent guests (dropped after 5 and 15 seconds), and floods of silent connections, half finished sign ins and 1,200 changes in a burst. It does not need a window or OpenGL. Usage: `python3 -B scripts/test_collab_wire.py build/nvj_collab_serve [--only normal,wrong,web,reconnect,reach,garbage,flood,cut] [--output result.json]`.

**A TLS wrapper in front of the host and of the stream.** `scripts/test_collab_tls.py` (Python, standard library and the `openssl` program) runs 51 checks in a few seconds: 21 with `nvj_collab_serve` (part `collab`) and 30 with the real program on a virtual screen (part `web`: HTTPS and `wss://` through a terminator that rewrites `Host` and `Origin` like the nginx example of [API.md](API.md)). Every part first shows, without TLS, that a person who reads the wire sees the text of an edit or the token, so that the later "not in the capture" checks are not blind. It exits with 77 and a list when `openssl`, a binary, a display or a loopback address is missing. The proxy is a stand-in written in the script; `--proxy-port`, `--backend-port` and `--cafile` point the same checks at a proxy that you started yourself (nginx, Caddy, stunnel), but the checks that look at what the proxy forwards are left out in that mode, and it was run only against a second copy of the stand-in that was started separately (20 and 27 checks), never against nginx, Caddy or stunnel. Usage: `python3 -B scripts/test_collab_tls.py [--only collab,web] [--output result.json]`.

## Measured

All numbers come from a shared machine with two processor cores and a software OpenGL renderer, over the loopback address, so they say nothing about a real network or a show computer.

- **Idle.** With the feature off one frame costs 0.03 microseconds; nothing is opened (checked by the self test).
- **Size.** A 16 deck show with every effect slot filled is a project of 90 KB. Joining it (connect, sign in, load) took 0.05 s.
- **Round trip.** A single change from a guest to the host took 30 to 37 ms on average over three runs, and from the host to a guest 31 to 38 ms, including the check interval of the program (0.25 s on the host, 0.05 s on the guest in the test).
- **A bulk change.** 60 values in 15 decks arrived complete in 0.05 s.
- **Cost on the frame.** A guest that has nothing to do costs 0.3 to 0.4 ms of a frame on average (a comparison of the whole 16 deck project, run at most every 0.25 s and only when something changed). The first comparison after joining and a comparison that applies remote changes cost more: 12 to 26 ms at worst for the heavy 16 deck show in three runs. That is a hitch of one frame at 60 fps on this machine. See Known limits.
- **Compared with the first version.** The first version of the comparison turned the show into a text and back, which cost up to 41 ms for the same show. It now builds the data directly and keeps the part of every deck that did not change, which brought the worst case in the test to 12 to 26 ms.

## Known limits

- **A remote change that is applied can cost one frame.** Applying a change builds the whole composition again (12 ms for the heavy test show on this machine). It happens once per batch of remote changes, at most every 0.25 s. A show that is played while a collaborator drags a slider in a deck that is not live can therefore stutter slightly. Applying only the deck that changed would remove most of it; this is an open question in the ADR.
- **Not encrypted.** See above.
- **The star topology.** Everything goes through the host. If the host leaves, the session ends; the guests keep the project they have as their own show.
- **One host, one project at a time.** There is no merging of two independent projects.
- **A clip file is not shared.** The project names a clip by its library number; every computer must have the same media.
- **Windows.** The connect function for Windows (`tcpConnect`) is compiled by the build but was not run on Windows.

## What was not tested

A second real computer and a real network (Wi-Fi, switches, a VPN, an SSH tunnel, a router, a firewall, packet loss, delay), a TLS wrapper or proxy that somebody else wrote (nginx, Caddy and stunnel were not started; only the stand-in of `scripts/test_collab_tls.py` ran), the real guest of the program joining through a wrapper (the TLS client of the test is a script), the rights of the secret files on Windows (nothing is checked or changed there), a person reading the new section **Network access** on a screen, Windows at run time (the new script and `nvj_collab_serve` were only compiled by the Linux build; the Windows build was not run), a real browser trying to reach the port (the script sends the bytes of a handshake with a foreign `Origin`, a browser was not used), the second address of the test was a network card of a container and not a second computer, a session of hours, more than three connections at once, a show that is played while a collaborator edits, and what a person does with the interface in a real session. The manual tests are `M-COL-1` to `M-COL-4` in [TESTING.md](TESTING.md).
