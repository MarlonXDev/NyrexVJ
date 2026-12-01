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
4. Leave **Allow other computers to join** off if everybody is on this computer (for example for a test). Switch it on to let other computers on the network reach the port; the window then warns you.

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
- **Where it listens.** Only on this computer unless you allow other computers.
- **Wrong invitations.** Five failed attempts from one address within 60 seconds lock that address out for 60 seconds.
- **Limits.** At most 8 invited people and 16 connections at a time. A change batch has at most 128 changes, the project at most 1 MiB and 60,000 nodes, one value at most 32 KiB and 4,096 nodes, a path at most 10 levels and 240 bytes, a message at most 2 MiB. An editor may send 400 changes per second (a burst of 800). A host or guest drops a link that is silent for too long or that sends damaged frames.
- **Versions.** Every message carries the protocol version (1). A host and a guest agree on a version both can speak, or the guest is refused with the versions it could use.
- **Private file.** The invitations are stored in `collab_users.json` in the NyrexVJ data folder. On Linux and macOS the file is readable by its owner only; on Windows it has the permissions of the data folder. Do not put it in a repository or a shared folder.

## Settings

All settings are in **Output, Collaboration...** and in `settings.json`; each is stored only when it differs from its default.

| Setting | Default | Meaning |
| --- | --- | --- |
| `collabEnabled` | off | The master switch. |
| `collabPort` | 9040 | Port of the host and of the guest's connection (1024 to 65535). |
| `collabAllowRemote` | off | Allow other computers to reach the host. |
| `collabHost` | 127.0.0.1 | The host address that the guest last used. |
| `collabName` | empty | Your name in the session (the host's name for the owner). |
| `collabAutoShare` | off | Share your changes without pressing the button. |
| `collabProtectLive` | on | Keep the live deck as it is. |

Whether you host or join is not stored: after a restart you are in no session.

## Self test and tests

`NyrexVJ --collab-selftest [--bench-out file.json]` runs 37 checks with the real program: the defaults and the idle program, hosting on a real TCP port, an editor and a viewer, a wrong invitation, the hold and take of live changes, concurrent edits, clashes settled in both ways, a network outage in the middle of work, undo, 40 timed round trips and a bulk change of 60 values in a 16 deck show. It needs OpenGL (software OpenGL is enough) and uses a temporary file for the invitations, so it never touches yours.

Unit tests: `nvj_collab_tests` (1,066 checks: the document, the wire format, the session between a host and a client in memory), `nvj_collab_bridge_tests` (260 checks: the link between show and project, including a randomized convergence test) and `nvj_collab_net_tests` (78 checks: real TCP on the loopback address). 40 deliberate faults were built into the code one at a time and every one is caught by a test; 11 of them needed a new test first (see the ADR). See [TESTING.md](TESTING.md).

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

A second real computer and a real network (Wi-Fi, switches, a VPN, packet loss, delay), Windows at run time, a session of hours, more than three connections at once, a show that is played while a collaborator edits, and what a person does with the interface in a real session. The manual test is `M-COL-1` in [TESTING.md](TESTING.md).
