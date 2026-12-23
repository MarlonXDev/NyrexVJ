# Show sync

Since v0.24.0 NyrexVJ has one beat clock that every part of the program reads (effects, clip speed in beats, modulation, OSC output, the deck BPM display). Several sources can feed it: tapping, the audio analysis, MIDI clock, timecode (LTC or MTC), the beat packets of Pro DJ Link players, the decks of Mixxx through a small controller script, a sync plugin (API 1.2, see [Plugin sync](#plugin-sync-api-12)) and, in a build that contains the Link SDK, Ableton Link. Timecode can also start cues. Outputs can be locked to show the same frame. All settings are on one page: Settings, Sync (output settings are in Settings, Output, Frame lock).

Design and reasons: [ADR 0016](adr/0016-show-sync.md). The numbers in this file come from tests with generated signals and a packet simulator. Nothing was tried with real players, mixers, timecode generators or projectors, see [What was not tested](#what-was-not-tested).

## The beat clock

The clock holds a beat position and a tempo. It is advanced by the frame time and corrected by observations that sources report. An observation can carry a phase (a beat position, with the length of the bar it is counted in), a tempo, or only the fact that the source is present.

- **Phase continuity.** The clock never jumps while a source is stable. A phase error is removed gradually: each observation corrects at most a quarter of the error, so a picture that follows the beat does not stutter. Only an error of more than one beat, or a source that says "the position jumped" (a start, a song position, a timecode jump), moves the clock at once.
- **Tempo.** A reported tempo is blended in with a source specific gain, and when the clock is within 0.01 BPM of the reported value it takes the value exactly, so a steady source shows a steady number.
- **Latency offset.** Settings, Sync, Latency shifts the clock by -500 to +500 ms. A positive value moves the beat forward. Use it for the delay in cables, a network, an audio interface or the screens.
- **Lock indicator.** The state is Free running (Automatic or Manual and no source is present, only the manual clock), Searching (a fixed source was chosen and was never seen), Acquiring (a source is present, but the phase error is not yet small), Locked (at least three observations in a row within 0.06 beat of the clock) or Lost (a fixed source was seen before but is gone). In Automatic a lost source simply hands over to the next one, or to Free running. The page shows the active source, the state, the BPM, the phase error in milliseconds and a lock quality bar.
- **Bar alignment.** Sources that know the position inside the bar (Pro DJ Link, Ableton Link, MIDI clock after a start, timecode) also set the bar start. Mixxx knows only the position inside the beat. Turn off Align to the bar start to follow only tempo and beat.

### Sources and priority

Settings, Sync, Clock source chooses one source or Automatic. Automatic uses the first source that is present in this order:

| Priority | Source | Present while | Provides |
| ---: | --- | --- | --- |
| 1 | Network (follower of another NyrexVJ, [below](#network-sync-several-pcs)) | the master's clock is live | tempo, beat, jumps |
| 2 | Pro DJ Link | a beat packet arrived in the last 2 s | tempo, beat in the bar, phase |
| 3 | Mixxx ([below](#mixxx)) | the bridge script of Mixxx sends its heartbeat (last one within 3 s) and the followed deck plays (last report within 1 s) | tempo, position inside the beat |
| 4 | Timecode (LTC or MTC) | a timecode fix arrived in the last 0.5 s | position, so phase and bar |
| 5 | Plugin sync ([below](#plugin-sync-api-12)) | the chosen sync plugin reports a tempo as active (at least one other participant) and its data arrived in the last 1.5 s | what the plugin says it has: tempo, beat position, play state |
| 6 | Ableton Link ([below](#ableton-link)) | at least one other program is connected, observed every frame (last report within 1 s) | tempo, position inside the bar |
| 7 | MIDI clock | a clock tick arrived in the last 1 s | tempo; phase after a Start |
| 8 | Audio | the audio analysis is running and Sync BPM to audio is on, or Audio is the chosen source (last report within 3 s) | tempo and phase of every beat it trusts, see [AUDIO.md](AUDIO.md#analysis) |
| 9 | Manual | always | tap tempo, BPM field, Resync |

The beat clock takes tempos from 40 to 240 BPM. Since 0.134.0 the Link tracker, which serves the built-in Link source, sync plugins and the Link bridge, takes a peer from 20 to 999 BPM and folds it by a power of two into the clock range (setting `syncTempoFold`: Automatic, Off, Half time, Double time; [ADR 0169](adr/0169-link-tempo-folding-stale-beats-bridge-access-token-macos-bridge-and-signed-bridge-updates.md)). The beat position and the bar length are scaled by the same factor, so a 30 BPM session is followed at 60 BPM with eight clock beats to its bar of four. Automatic keeps the factor while the folded tempo stays inside the range and goes back to the plain factor once that tempo is more than 5 % inside the range, so a session near 240 BPM does not flip. A change of the factor makes the clock align once (one phase jump). With Off, a session outside 40 to 240 is not reported at all, so the clock leaves the source after its timeout and cannot say locked to it. A tempo request to the session is divided by the factor and limited to 20 to 999. MIDI clock, Pro DJ Link, Mixxx and timecode keep their own limits.

When a chosen source is lost, Automatic falls back to the next one and returns when the better source is back; a fixed choice stays on its source and shows Searching or Lost. The old setting "Sync BPM to audio" still works: with the clock source on Manual the audio corrects tempo and beat of the manual clock.

### Audio analysis 2

Settings, Audio, Beat tracking chooses how the audio source finds the beat. **Classic** is the detector that was there before (a kick found from the low band, the tempo from the median of the last intervals) and is the default. **Improved** adds a tracker next to it, see [ADR 0058](adr/0058-audio-analysis-beat-tracker-latency-bands-and-channels.md):

- **What it reports.** Tempo from all pairs of onsets of the last 10 s (so a missing beat does not break it), the phase inside the beat, a tempo confidence, a beat confidence over the last four beats and a locked state (on at 0.4, off below 0.25). While it is locked the beats come from a steady grid, one period apart, and the grid goes on through a short break; after 1.5 s of silence it stops and keeps the tempo for 10 s. While it is not locked the classic detection gives the beats as before.
- **How the clock uses it.** Every beat that the analysis trusts is an observation with a phase, a tempo and a confidence. The confidence scales the correction, and the clock takes it out at no more than a tenth of its speed, so it catches up softly. In a breakdown nothing is reported except that the audio is there, and the clock runs on freely. Because the clock is NyrexVJ's own while audio leads, quantised starts always wait for its beat, also before it is locked. OSC `/nyrex/out/onset` follows the beats of whichever method is active. MIDI clock, LTC, MTC and Pro DJ Link are not touched.
- **Audio latency** (-250 to +250 ms, only with Improved) moves the beats earlier (positive) or later (negative). It is separate from the Sync latency above, which shifts the whole clock. Use it for the delay of the audio device or of a loopback.
- **Band split.** Bass and mid split (60 to 400 Hz, default 150) and Mid and high split (800 to 6000 Hz, default 2000) move the borders of the three bands for both methods. The defaults are the old values.
- **Channel.** Mix (default), Left or Right, for the analysis only. The inputs always deliver both sides.
- **Cost.** The analysis runs 187.5 times a second whatever the frame rate is, see [AUDIO.md](AUDIO.md#analysis).
- **Limits.** Tested on synthetic tracks only (see the numbers in the ADR). Not run with a real DJ mix, a real audio interface or a loopback; a track without a steady beat gets low confidence and no grid beats.

## MIDI clock

MIDI clock needs the MIDI device chosen on the Control page. Ticks (24 per quarter note) are time stamped in the input thread, not when the frame is drawn, so the frame rate does not add jitter. The tempo comes from the interval of the ticks of a short window. Start and Continue make the position known (phase), Stop ends the observations, and a song position pointer sets the position. Without a Start only the tempo is used. The page shows whether clock is received, the tempo, running or stopped, whether the position is known, and counts ticks and gaps.

## Timecode

Timecode gives a position in seconds. The clock maps it to beats as `beat = seconds x BPM / 60`, counted from zero. The BPM should stay constant while a timecode runs (a tempo change in the middle of a show would move all later positions). The timecode is also a modulation source (Timecode second and Timecode minute in the modulation bands) and starts cues.

Supported frame rates: 24, 25, 29.97 drop frame and 30. 29.97 non-drop shows as 30 and drifts against the real time by 0.1 %.

### LTC (audio)

LTC is read from an audio input of its own (Settings, Sync, LTC input). It does not use the device of the audio analysis, and it reads both sides of the device mixed, so a line input that carries only the timecode is the right choice. The decoder follows the biphase mark code with a zero crossing detector with hysteresis and a bit length estimate that follows the signal, finds the sync word (0011111111111101) and accepts a frame only when it follows the previous one, so one corrupted word does not move the position. The position is computed from the sample at which a frame ended, so it is not limited to whole frames.

- Measured with generated signals: all four frame rates decode, also in 1 to 4096 sample chunks; filtered and noisy signals decode with a position error of 0.2 to 0.7 samples; a jump is accepted after one consecutive frame, damaged words cost 2 to 3 frames; in the system test a generated signal that starts at one hour is read as 3602.017 s where about 3602.000 s is expected after two seconds, so within 17 ms.
- The frame rate is recognised from the measured speed (below 24.5 frames a second is 24, below 27.5 is 25, otherwise 30; the drop frame flag gives 29.97 drop). 25 frames a second played 4 % slow looks like 24 and cannot be told apart. Varispeed of 1.5 % is followed, more is not guaranteed.
- Reverse playback of LTC is not supported. A sample rate of 44.1 kHz or more is recommended.
- A missing or wrong device shows the error from the audio system, and a device with no signal shows No signal. A device that disappears while it runs is not reopened by itself: set the input to Off and back to the device.

### MTC (MIDI)

MTC arrives as quarter frame messages on the MIDI port chosen on the Control page. Eight pieces make one position. The last piece arrives 1.75 frames after the first, so the position is the decoded frame plus 1.75 frames at that moment. Pieces out of order are dropped and counted. If LTC and MTC both run, LTC is used.

## Cues

The cue list (Settings, Sync, Cue list, saved in `cues.json` in the user data folder) holds up to 512 cues of a timecode time, a target and a value. A target is any control target of the Control page (a clip, a column, a layer or master level, an effect parameter, a macro, blackout and so on); a trigger needs no value, a toggle on or off, a value 0 to 1. A cue fires once when the timecode passes its time. After a jump or a gap of more than 0.5 s the cues in between are skipped and counted, so jumping in the timeline does not fire a burst of cues. Times are written like `00:01:12:05` and use the frame rate of the timecode that was seen last (25 frames a second before any timecode). Test fires a cue by hand. Cues work the same from LTC and MTC and do nothing while no timecode runs. Since 0.38.0 the optional show timeline ([TIMELINE.md](TIMELINE.md)) draws the same list on a ruler next to keyframe lanes and fires it while its own transport runs; there is still only one list and one cue runner at a time.

## Pro DJ Link

NyrexVJ can follow the beat packets that Pioneer DJ players send on the network (UDP port 50001). It is a listener only: it does not announce itself as a player, takes no player number, sends nothing and so cannot disturb a show. Because of that it receives the broadcast beat packets, not the unicast status packets, so there is no play state and no master flag. The mixer's own packets are ignored.

- Beat packets give the pitch adjusted tempo, the beat in the bar and the time to the next beat and bar. The clock follows the player chosen in Settings, Sync, Follow player: Automatic takes the first player that is heard and sticks to it, 1 to 6 follows that player only.
- Packets are handled when a frame is drawn, so the position has up to one frame of jitter; the clock smooths it (the simulator test reaches 0.04 beat phase offset).
- Port 50001 is opened only when Listen for Pro DJ Link beats is on. It is opened shared, so other programs that listen on the same port can run at the same time. The page shows whether the listener runs, whether beats arrive, the player, the tempo, the beat in the bar, the players heard and the packet counts (packets, ignored, malformed). A port that cannot be opened shows an error.
- A firewall that blocks incoming UDP on port 50001 stops it, and the players must be on the same network segment (broadcast packets are not routed).

Reference for the packet layout: the public analysis of the protocol by Deep Symmetry (<https://djl-analysis.deepsymmetry.org/>). NyrexVJ contains no code from it.

## StageLinq (evaluation)

StageLinq is the network protocol of Denon DJ players and mixers (Prime series, SC5000 and SC6000, X1800 and X1850). **It is not a sync source and no beats are read from it;** since 0.101.0 only a passive listener for the discovery announcements exists (see below). The reasons:

- There is no published specification. Everything known comes from reverse engineering by the community, and the libraries state that they were tested only with a few devices (for example Prime 4, Prime 2, Prime Go, two SC6000 with an X1850), with differences between players and mixers. A parser written from those notes could not be checked here.
- A device only talks to a program that announces itself. A StageLinq client has to send discovery frames to UDP port 51337 (a frame starting with the characters `airD` and a token), and open TCP connections to the services of the devices. Whether it also has to accept connections from the devices and offer services of its own (the libraries list state map, beat info and file transfer) differs between the sources and is not verified ([STAGELINQ.md](STAGELINQ.md), "Who connects to whom"). That is the opposite of the passive listener above: NyrexVJ would take part in the network of the show, and a mistake can be seen by the DJ's equipment.
- The beat information needs a long, stateful TCP exchange; the safe subset (listen only, no file transfer, no state writes) is not small, and a wrong implementation could confuse the players of a live set.
- It cannot be tested without a Denon player and mixer.

Since 0.101.0 Settings, Sync, StageLinq can list the Denon devices that announce themselves on UDP port 51337 (a listener that sends nothing, off by default, see [ADR 0095](adr/0095-stagelinq-passive-discovery-listener.md)). It shows that a device is there. It reads no beats and is not a sync source.

What works today for Denon gear: send MIDI clock from the mixer or a DAW, or use the audio analysis.

**Analysis at 0.56.0.** The evaluation above was checked again and extended with sources in [STAGELINQ.md](STAGELINQ.md) (risks, what the public descriptions say and do not say, a proposal in steps, the tests and the hardware checks each step would need) and [ADR 0050](adr/0050-stagelinq-analysis-first.md). The conclusion at 0.56.0 was that nothing is built. Since 0.101.0 only step A exists, the passive listener above, and it was never run against a real device (KI-38); a client that announces itself, any beat and any source are still not built, nothing is implemented without the maintainer's approval, and nothing is sent to DJ equipment before a Denon device was available to check it. If a small, safe, passive subset becomes possible (for example from a published protocol description or captured traffic from a real device), it can be added as a new source behind the existing beat clock without changing anything else: a source only has to report `SyncObservation`s.

## DJ show automation (0.76.0)

A show can follow a DJ set with songs and cue sets ([ADR 0070](adr/0070-dj-show-automation-on-existing-clock-cues-and-events.md)). It reads the beat clock every frame and does not change it. What it does with the clock:

- **Song start.** A song waits for the next bar line of the clock and counts its cue beats from there. If the clock cannot be used (paused, tempo under 1, lock lost, searching or acquiring) or the wait is too long (at most 30 seconds), the song starts at once and is counted as started without a usable bar line.
- **Jumps.** A change of the clock's jump counter, or a step of more than half a second of music in one frame, skips the cues in between (forward) or arms them again (back). Nothing is played late and no burst follows.
- **Loss and return.** The show notes that a source was locked at least once. When the lock is lost or goes searching, or the source falls back to manual, it counts the time. After the hold time (20 seconds at the start) it writes nothing and skips due cues. When the lock returns, the position is aligned again, because the absolute beat of a clock that locked again means nothing: a song that began on a bar line snaps to a bar line, and any jump within the lost time and the ten seconds after is treated as the clock changing and not as a jump of the DJ.
- **Drift.** A phase error above 0.1 beat for two seconds shows a warning. Nothing else changes.
- **Pro DJ Link.** The show uses the beats and the tempo it gets and nothing else. Pro DJ Link gives no title and no track, so no track is recognised. The tempo hint of a song is compared with the live tempo for display only.
- **Not used.** StageLinq (which can only be listed, never followed) and Rekordbox are not used. A song is never chosen from a tempo.


## Output frame lock

Settings, Output, Frame lock. Several output windows are separate windows with their own graphics context; with one picture per frame they can still change a frame apart. NyrexVJ does three things:

1. **Same frame on all outputs.** All open output windows are drawn first and then swapped one right after the other (before, each window was swapped right after it was drawn, so the swap of window 2 came a whole draw time after window 1). It is on by default and can be turned off to get the old behaviour.
2. **Delay per output.** Every output has a delay of 0 to 8 frames. The picture of a slower projector or a path with more processing delay can be matched by delaying the faster outputs. Delayed outputs read the picture from a ring of copies that is shared by all outputs, filled only while at least one open output has a delay. At 1920 x 1080 with a delay of 2 the ring is 3 pictures, 23.7 MiB of video memory and 0.6 ms a frame for the copy (software OpenGL). With no delay set, nothing is allocated and nothing is copied. The first frames after a change show the oldest picture that exists.
3. **Sync bars.** The Sync bars switch shows on every open output a frame counter (12 bars, binary), a flash that changes every frame, a bar that moves 60 positions and green guide marks, instead of the picture. Film several screens with one camera: equal counters mean the same frame, a different counter shows how many frames apart two outputs are, and the delay of each output is already counted in. With a delay of 2 on one output and a path that is 2 frames slower, the counters match.

**Swap skew.** The program measures the time between the first and the last swap of every frame while two or more outputs are open and shows the last, average and longest value over the last 120 frames. Measured with the self test (two 1280 x 720 windows, software OpenGL, three runs): 0.34 to 0.35 ms with the frame lock, 4.5 to 5.1 ms with one by one swapping.

**Refresh rate and swap timing (at 0.107.0).** Below the swap skew, the Output page lists every open output with the refresh rate the system reports for its screen, the swap rate measured over the last 240 swaps, the drift and the phase against the first output (parts per million with their uncertainty, milliseconds) and the number of outliers, and it warns when the reported rates differ or the drift is significant. All of it is computed from the times at which the swap call returned, by `SwapTimingTracker` next to `SkewTracker`; it is not the drift of the screens, and a value near zero is no proof of a lock. Details, limits and what was not tested: [GENLOCK.md](GENLOCK.md).

**What this is not.** It is not a hardware genlock. The swap skew is the CPU time when the swaps are handed to the graphics driver; the driver, the graphics card, the display and the projector add their own time, and the windows are not locked to the vertical blank of each other. Windows on different graphics cards or at different refresh rates still drift. For tear free output on several cards, use a card with a frame lock option (for example NVIDIA Quadro Sync or AMD FirePro S400) and its driver tools; NyrexVJ does not control them. Use the sync bars with a camera to see what you get on your hardware.

**Hardware status (since 0.57.0, reasons added after 0.111.0).** Below the swap skew, Settings, Output shows the line "Genlock", which always reads "Not active" and gives the reason: the driver was not asked, it cannot be detected here (Wayland or EGL), reading the driver failed (with the error), this computer draws with a software renderer, the driver lists no swap group or genlock extension, or the driver lists them but NyrexVJ does not use them. It also lists the extension names the driver reports and says whether the software frame lock is on. No swap group is joined, no barrier is bound and no driver setting is changed, so the software frame lock above is still the only lock that runs, and the line never says that a lock is active. A listed extension does not mean that a sync board is connected or locked. What was checked, what was not and why joining is held back: [GENLOCK.md](GENLOCK.md), [ADR 0051](adr/0051-hardware-sync-status.md) and [ADR 0140](adr/0140-genlock-status-reasons-drift-bench-and-measurement-protocol.md).

**Screens with different refresh rates and frame limits.** The outputs swap with interval 0, so screens that really differ in rate slip against each other by the difference of the rates (3.6 pictures per minute for 60 against 59.94 Hz, a calculation). A frame limit that is not a divisor of the display rate gives an uneven cadence: in the model of the pacer, 60 on a 144 Hz display holds pictures for 2 and 3 blanks and 120 on 144 Hz gives 115.2 pictures per second; a late frame is shown for one more blank and the pacer does not run ahead to catch up. Tables: [GENLOCK.md](GENLOCK.md), "Frame pacing and different display rates".

## Ableton Link

Settings, Sync, Ableton Link. Optional and off by default, and only in a build that contains the Link SDK (`-DNYREXVJ_ABLETON_LINK=ON`, see [DEPENDENCIES.md](DEPENDENCIES.md)). The SDK is GPL v2 or later, so it is not in the repository and not in the release files, and a program built with it is GPL. The decision, the licence and the alternatives are in [ADR 0074](adr/0074-optional-ableton-link-beat-source.md).

- **What it follows.** The tempo of the Link session and the phase inside the bar. The bar is the quantum, Beats per bar, 1 to 16, default 4. With Align to the bar start off, the bar is one beat. The first report after a join, after a change of the quantum and after a jump of more than a quarter of a beat is marked as a jump, so the clock moves at once.
- **Present only with a peer.** The source reports only while at least one other program is connected. An enabled Link without a peer shows No peers and never takes over from MIDI clock or audio in Automatic. When the network is lost the SDK keeps the peer for up to five seconds and the session keeps running at its last tempo; after that the source is not present and Automatic falls back (Link's report timeout in the clock is 1 s).
- **Nothing is sent by default.** NyrexVJ takes part in the session as a peer, which other Link programs can see. It sends a tempo only with **Send my tempo to Link** and play or pause only with **Share play and pause**, both off by default.
- **Send my tempo.** The tempo of the beat clock is sent once when the option is turned on and again when it changes by 0.1 BPM or more, at most twice a second. It is never sent while Link is the source the clock follows or the chosen mode, never when the session already has that tempo, and a tempo that came from a peer is not answered until the local tempo changes again, so two programs with this option on cannot fight. The beat position of the peers is never changed. For a PC that should lead the tempo use a fixed source, because Automatic follows Link as soon as a peer is connected.
- **Share play and pause.** Turns on the start and stop synchronisation of the SDK and maps it to the pause of the Play and Pause buttons (`Engine::paused`), both ways, on changes only. A peer that is already playing when NyrexVJ joins changes nothing, and what came from the session is not sent back. Peers that did not turn on start and stop sync do not take part.
- **No song position, no track.** Link has neither, so the DJ show automation gets only the tempo and the beat of the clock.
- **The page.** Status (Connected, No peers, Not available), peers, tempo, beat in the bar, transport (with Share play and pause), and counters for peers that joined and left, tempo changes and phase jumps.
- **Session merge.** When two sessions meet, Link decides which tempo is kept. In the test with two instances the tempo of the later one won, so NyrexVJ cannot count on keeping its own tempo when it joins a running session.
- **Network.** UDP multicast to 224.76.78.75, port 20808, and UDP between the peers, by the SDK. A firewall or Wi-Fi that blocks multicast hides the peers.

## Mixxx

Settings, Sync, Mixxx. Optional and off by default. Mixxx has no MIDI clock output and no Ableton Link in a stable release, and gives no track name or id to scripts, so NyrexVJ reads a small controller script that runs inside Mixxx and sends the tempo, the position inside the beat, the play state, the cue, the channel volumes and the crossfader as MIDI control changes to a port that the two programs share. The two files are in `integrations/mixxx` (folder Mixxx in the download packages). The full guide, the signal table, the protocol and what is missing is [MIXXX.md](MIXXX.md), the decision [ADR 0075](adr/0075-mixxx-bridge-over-a-midi-port-as-a-beat-source.md).

- **What it follows.** The tempo and the position inside the beat of one deck, chosen automatically (the playing deck that is the most audible, with a hysteresis) or fixed to deck 1 to 4. Mixxx has no bar information, so the clock keeps its own bar start.
- **Present only with a heartbeat and a playing deck.** The script sends a heartbeat every second; nothing of a port is accepted before the first one, and without one for 3 seconds the source is lost and Automatic falls back. A port that carries other MIDI is ignored.
- **Nothing is sent to Mixxx.** The class that reads the port has no function to send, and the page says so.
- **Modulation.** Mixxx crossfader, Mixxx playing and Mixxx cue, in the list only with Follow Mixxx on and 0 while Mixxx is not connected.
- **Priority.** Above timecode, below Network and Pro DJ Link: it is the program that makes the music. A show that needs timecode first fixes Timecode as the source.
- **Hint and diagnostics.** When the page can tell what is missing (the port does not open, nothing arrives, no heartbeat, a wrong script version, no deck loaded or playing) it shows one line of advice, and a closed block Mixxx diagnostics with the counters and intervals has a button that copies them as text for a bug report. Details in [MIXXX.md](MIXXX.md).
- **Tested with a real Mixxx only headless.** A real Mixxx 2.4.0 ran on Linux without a sound device and with a stand-in for its MIDI library; its recording is replayed by `nvj_mixxx_real_tests`. The four deck, cue preview, empty track and controller reload cases ran only against the emulator, and its numbers are labeled emulated. See [MIXXX.md](MIXXX.md) and KI-46 in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## Plugin sync (API 1.2)

Settings, Sync, Plugin sync. A plugin with a sync source ([PLUGINS.md](PLUGINS.md), [ADR 0097](adr/0097-plugin-api-1-2-sync-providers-and-typed-parameters.md)) can feed the beat clock with the tempo, the beat position and the play state of another program or device. Nothing is on by default: the plugin must be enabled in Settings, Plugins, and a source chosen on this page.

- **One clock.** The plugin is one source of the table above, between timecode and Ableton Link, or it is chosen as the fixed source (Clock source, Plugin sync). The clock, its priority, smoothing, bar alignment and fallback are the same as for every source; a plugin never sets the tempo while another source is the one the clock follows.
- **What it follows.** Only what the plugin says it has. A source without a beat position gives a tempo and nothing else, and the clock keeps its own phase. The bar is Beats per bar (1 to 16). The first report after a join, after a change of the bar length and after a jump of more than a quarter of a beat is a jump, so the clock moves at once.
- **Present only with data.** The source drives the clock while the plugin says *active* (at least one other participant) with a tempo. *Alone* is shown on the page but never takes the clock over, like Ableton Link without a peer. A plugin that goes offline, fails, is switched off or does not change its data for one second is *No answer*. Automatic then falls back to the next source 1.5 s after the last data, without a jump of the tempo. That is the same for all three cases (measured 1.5 s with a simulated plugin and 1.48 s with a peer process over loopback, both on Linux).
- **Time stamps.** The phase is carried to the present moment by the age the plugin reports (at most 1 s) plus the time since NyrexVJ received the update, which is up to 10 ms of the plugin's call interval and up to one frame, and more when the call goes through a process of its own. Data that stops changing is extrapolated at its last tempo until the source is *No answer*, so a stalled plugin does not slow the clock down. Earlier versions only recorded the age, so the clock was late by it, and a stalled plugin made the clock run at about three quarters of the tempo for up to a second.
- **Limits of the check for stale data.** The counter of updates is watched, and since 0.134.0 also the beat itself: when it has not moved for 0.75 s and for one beat of expected movement while the transport is playing or unknown, the source is stale, sends nothing to the clock and is left after its timeout. It is used again after 0.5 s of movement within 25 % of its tempo, without a forced jump. A beat that stands still while the transport of the source is known to be stopped is a pause: the source sends its tempo only and the clock does not count it as locked. A peer that moves at a wrong speed is not detected, and a source that reports playing but sends a frozen beat with a growing age looks like a pause of the sender.
- **Nothing is sent by default.** With **Send my tempo to the plugin** the tempo of the beat clock is passed once and again at a change of 0.1 BPM or more, at most twice a second, never while the plugin is the source the clock follows. With **Share play and pause** the play state follows the plugin and a play or pause in NyrexVJ is passed on. Both only when the plugin says it can; the page counts what was sent. The beat position of the plugin is never changed. A pause and a play that follow each other faster than the plugin answers are both passed on and the answer to the first one is ignored for up to 2 s, so the last action wins. A plugin that drops *has transport* for a moment does not stop the play state. The play state follows the plugin also while another source leads the clock, as it does with Ableton Link.
- **A crash** of a plugin in a process of its own restarts the process (at most 3 times in 60 seconds); the source is *No answer* while it is down and returns when the plugin reports again. A hang is stopped with the process and fails the source.
- **The page** shows the status (no answer, offline, connecting, no peers, connected), participants, tempo, the beat in the bar, the transport, where the plugin runs, the time of its last call, restarts, requests sent and the joins, leaves, tempo changes and phase jumps.
- **Ableton Link and Mixxx.** Mixxx is not a sync plugin in this version; what a Mixxx plugin can honestly report is in [PLUGINS.md](PLUGINS.md). Ableton Link can be a sync plugin without GPL code in the MIT program, through a separate bridge program and an adapter plugin ([LINK_BRIDGE.md](LINK_BRIDGE.md)). While a build that contains the Link SDK has its own Link source on and a sync plugin source chosen, neither of the two sends tempo or play state (the page says so). The bridge has been tried on Linux with the Link SDK itself as the peer, never with Ableton Live, another computer or Windows.

## Network sync (several PCs)

Settings, Sync, Network sync. Off by default. One NyrexVJ is the **master** and up to eight others are **followers**. The decision and the alternatives are in [ADR 0041](adr/0041-multi-pc-sync.md).

**What a follower takes over** (three ticks, each can be off):

- *Follow the controls:* every control that is not a trigger and not the tempo (150 values: master, layer, colour, effect and macro controls, blackout). While this is on the timeline and the cue list of the follower are paused so that they do not fight the master.
- *Follow decks and clips:* the active deck and the clip that plays on each layer. A clip started again on the master restarts on the follower.
- *Follow beat, tempo and timecode:* the beat clock (a new source `Network`, first in Automatic), the tempo, play and pause, the timecode (a fifth timecode source, so cues work) and jumps of the beat. A PC set to Manual takes Network while it follows; a PC set to another fixed source keeps it and the page says so.

**What it never does.** It never sends media: images, videos, 3D models and shaders must exist on every PC; a show package ([ADR 0034](adr/0034-show-packages.md)) is the way to get the same files everywhere. A follower never changes the master. It does not send audio, and it does not share the timeline, the presets or the settings.

**Setting it up.** Master: Role Master, tick Allow other PCs in the network if the followers are other computers, press Copy key. Follower: Role Follower, type the IPv4 address of the master (`127.0.0.1` for two programs on one PC), the same port (default 9030), paste the key and press Use this key. Both pages show the same Key check code. Allow the UDP port in the firewall of the master. The follower goes through Connecting and Getting the show state to In sync, and the page shows offset, round trip and jitter of the clock, the tempo and what was applied.

**The protocol** (version 1, details in the ADR). UDP datagrams of at most 1200 bytes with a header of 26 bytes and a 16 byte HMAC-SHA256 tag. Messages: Hello, Welcome, State, Delta, Clock, Ping, Pong, Resync, Manifest, Bye, Reject. The state is a vector of 159 floats (150 controls, the deck, and for each layer the active column and a start counter). The master sends a Delta of what changed at most 30 times a second, a full State as a keyframe every 5 s and when asked, a Clock beacon every 0.1 s and the manifest every 5 s and when it changes. Every packet of a session has a sequence number that only grows; duplicates and old packets are dropped and counted, a gap makes the follower ask for a resync until a State arrives, and a tail check catches a lost last packet. Hello and Welcome repeat until the handshake is confirmed.

**Versions.** The Hello carries the protocols the follower speaks and a hash of the list of control ids. Same hash: Full. Different hash with a common protocol: **Clock only**, so only the beat is followed and the page says why. No common protocol: refused with a reason. A packet with a wrong tag gets no answer.

**The clock.** The follower pings once a second and keeps the last 40 round trips. It uses the lowest third by round trip time, takes the mean offset and fits a drift only when the samples span at least 10 s and the slope is more than three standard errors from zero (clamped to plus or minus 200 ppm). The master beat is predicted as the last beacon plus the time since then times the tempo while the master plays, and given to the beat clock as a phase observation once per frame, so the clock's smoothing and lock states apply. A jump of the beat on the master is counted in the beacon and the follower jumps with it.

**Conflict rules.** (1) The master wins: a value that changes on the master is applied. (2) The first connection applies the whole state. (3) After a reconnect only values that changed on the master are applied; a value edited on the follower that did not change on the master stays. (4) A deck switch is applied before the controls that came with it. (5) A clip is not started when the local cell holds a clip with another name than the master's, and a deck is not switched when it is not in use here; both are shown. (6) After 3 s without packets the follower is Lost: it holds the last values, the beat keeps running at the last tempo, the timeline and cues stay paused and it reconnects with a backoff of 0.5 to 5 s.

**Missing media is shown.** The manifest holds the names of the used decks and of the 32 clip cells of the active deck. The page lists up to 10 differences: a clip only the master has (missing here), a cell that holds another clip here, a deck not in use here, a deck with another name.

**Safe defaults.** Off, no socket, no key. The master listens on this PC only until Allow other PCs in the network is ticked. A follower connects only to the address that you typed. No discovery. The key comes from the secure random source, lives in `netsync_key` in the data folder, is hidden on the page until you press Show, and is not part of settings, presets, packages or the log. A new key disconnects every follower. At most 8 followers; each address is limited to 400 packets a second. It is **signed and not encrypted**: someone on the network can read the show state but cannot change it or join without the key. Use it in a network you trust.

**What this is not.** It is not a hardware frame lock. Each PC draws at its own frame time, so two outputs can differ by about one frame, and cards, displays and projectors add their own delay. The beat of a follower is accurate to within the frame time and the network jitter. For tear free output across machines use hardware genlock (prompt 12, not built).

**Measured here** (Linux, Mesa software renderer, loopback network, two programs or one program with a relay; see [PERFORMANCE.md](PERFORMANCE.md)): beat of a follower within 2 to 17 ms mean and 31 ms worst of the master, including 25 percent packet loss, up to 25 ms added delay and a 6 s outage; the update step costs 10 to 18 microseconds a frame on average; one follower takes about 1.1 kB/s idle and 2.9 kB/s with three faders moving.

**Measured in a simulation** (`nvj_netsync_drift_tests`: the real protocol classes, a model of the clocks, the frame loops and the network; details in [GENLOCK.md](GENLOCK.md), "Several computers: the drift bench"). With clock differences of up to 200 ppm in either direction, followers at 30, 60, 120 and 144 fps, 59.94 against 60 fps, a wireless and a bad network, an asymmetric path and a follower that misses frames, the beat of the follower stayed within 14.3 ms (0.86 frame) of the master in every row and within 9 ms for followers at 60 fps or more on a wired or wireless network, with the correction within 16 ppm of the injected difference, no pumping and no correction beyond the drift. In one simulated hour with a drift ramp, a jump of 16 beats, two tempo changes, a delay spike of 200 ms and an outage of 4 s the mean error was 2.18 ms, and after every event the beat was back under 5 ms within 0.13 s. A constant offset of 1 to 6 ms remains because the time stamps are taken at frame boundaries and from asymmetric paths. The timecode over the network stops at the last fix (plus 0.15 s) and, in the simulation, took about 8 s to return after an outage of 4 s. The clock check of the hot standby warned above 50 ms round trip or 15 ms jitter on the bad network and the far network, not on a wired or a wireless one; a wired LAN reads about 16 ms at 60 fps because the round trip includes both frame loops. Real computers, real quartz clocks and a real network were not measured; the protocol for that (1 h and 8 h runs, the evaluation script `scripts/genlock_evaluate.py`) is in [GENLOCK.md](GENLOCK.md) and has not been run.

## Hot standby (a backup PC)

Output, Hot standby... Off by default. The standby is the follower of [Network sync](#network-sync-several-pcs) with one more option, Use hot standby. It follows the show, proves with eleven checks that it could play it, holds its own output black, and can take over when the primary stops. The decision and the alternatives are in [ADR 0042](adr/0042-hot-standby.md).

**What it needs.** Two PCs with NyrexVJ 0.49.0, the same show files in the same folders (a show package, [ADR 0034](adr/0034-show-packages.md), is the way), the output windows already open on the standby (Output page), the same key, and protocol 2 on both sides. Against a v0.48.0 master the standby can still follow, but no fingerprint and no health arrive (Show only warns, Primary cannot see a fault), and a v0.48.0 master does not know the Takeover message and would not step down; that combination was not run. The standby needs its own video path to the audience: one input on a video switcher, a matrix, an NDI router or a capture device per PC.

**Readiness.** The page shows eleven checks, each Ok, Warn or Fail with the number behind it:

| Check | Fails when | Warns when |
| --- | --- | --- |
| Link | no master, or not in sync yet | |
| Version | the control list of the master differs (Clock only) or there is no common protocol | |
| Clock | no usable offset | round trip over 50 ms or jitter over 15 ms |
| State | no state yet, or the newest is older than 1 s | |
| Assets | a clip named in the cells of the master is missing here | another clip in a cell, a deck not in use here |
| Files | a clip file of this PC is missing on its disk | |
| Show | the fingerprint of the deck and clip names differs | the primary does not report one yet |
| Outputs | outputs are wanted and none is open | fewer are open than wanted, or none wanted |
| Decoders | a clip that plays failed to open or to run | |
| Primary | | the primary reports a fault of its own |
| Snapshot | | no session snapshot yet, or older than 150 s |

A single Fail makes the standby Not ready and blocks the automatic takeover; the primary sees the readiness of the standby in its own window. The fingerprint compares **names**: two files with the same name and different content pass. The output check is conservative: a PC that wants its output and has no window open is not a standby.

**Takeover.** Two ways, one gate.

- *By hand:* Take over... asks again; if the primary still answers, the dialog says that two PCs would play and the confirm button is disabled for 0.6 s.
- *Automatic:* only if Take over automatically is ticked, and only when the standby was Ready for at least 10 s before the loss, no clean goodbye arrived (a primary that is closed on purpose is **not** replaced), this PC has no decoder fault and has its output open, and no automatic takeover was used since the standby was armed (one shot; Arm again resets it). The time without packets that counts as lost is a setting, 3 to 60 s, default 5.

**What happens.** The standby becomes the leader with the epoch of the lost master plus 1, opens the leader port (the setting Port as leader, 0 = the port of the old master; use another one when both PCs share one address), releases its output and announces itself with a signed Takeover message to the old master's address until it joins, at most every 5 s. When the old master is gone again, the messages start again, so it also steps down when it is restarted a second time. A master that gets a Takeover with a higher epoch steps down: it sends Bye with the reason Superseded to its own followers and follows the new leader. A Takeover whose epoch is not higher than the master's own, or than one already seen, is ignored. The old master therefore comes back as a follower and the former standby leads; the page and the report show the epoch.

**Light and LEDs while it waits.** With Keep the outputs of the standby black on, a standby sends no Art-Net, no ArtSync, no sACN, no LED pixel data and no text for the VRChat chatbox, from its first frame on. It goes quiet without a blackout packet and without the sACN end of stream, so nothing it sends can disturb the light of the primary, and the pages show Standby (follower) in place of Sending to. It starts to send in the frame in which it takes over, the LED pixels with the first picture after it. An old primary that steps down goes quiet in the same way. Not held back are the VRChat parameters over OSC, the answers of the Art-Net input to polls and the ArtPoll button of the stage toolkit.

**An offline render on the standby.** The file gets the real pictures, while the output windows of the standby stay black. The network sync rests during a render, so the standby does not hear the primary. It takes this silence for no loss, and it does not take over by itself until it has been ready for ten seconds again. When the primary really stops in that time, a person has to take over. A render on the primary makes the primary silent too, and that does count as a loss for the standby.

**What it does not do.** It never opens windows, changes monitors or touches a switcher. It does not move OSC, MIDI or the web interface: controllers must be pointed at the new leader (the page shows its address). It does not copy media, the timeline position, presets or settings, and it has no third voter: during a real network split both PCs may think they lead.

**RTO and RPO as criteria.** These are the definitions used by the tests; they are measured and not promised.

- *RTO (the time until the leader serves).* From the last packet of the old master to the moment the leader answers a follower. It has three parts: detection (the lost-after time plus at most one frame), decision (zero for automatic, the time of the person for manual, at least 0.6 s because of the confirm delay) and serving (from the decision to the leader socket answering).
- *RPO (the data the new leader may be behind).* The age of the newest state the standby had. It is bounded by the delta interval (1/30 s), the network time, a frame and lost packets (a missing last packet is noticed after 0.4 s and resynced). Media, timeline position, presets, settings and the cue list state are not replicated at all.

| Criterion | Measured here | Conditions |
| --- | --- | --- |
| Detection | 3.02 s | lost-after 3 s (the minimum), simulated primary, real engine |
| Serving after the decision | 0.035 s (self test), 0.08 to 0.13 s (real programs) | loopback network |
| Frozen primary (SIGSTOP) to a serving leader | 3.2 to 3.6 s | two real programs, polled every 0.5 s, so an upper bound |
| Killed primary (SIGKILL) to a serving leader | 3.3 to 3.5 s | same |
| Standby ready before the loss | 10.5 s | rule: at least 10 s |
| Last control change before the kill | a change 0.15 s before the kill was on the leader | one value, not a statistic |
| Held output of the standby | brightness 0.0, against 169.6 on the primary before and 167.8 as the leader | software rendering |

Not measured: the default lost-after time of 5 s (it follows the same rule, 5 s plus a frame), a pulled cable, a switch that dies, two real PCs, real projectors, 60 frames a second.

**Simulated faults.** `--failover-selftest` and `scripts/test_failover_two_instances.py` run: an app crash (SIGKILL of the primary), a frozen primary (SIGSTOP, then SIGCONT to see the old master step down), a clean close (no automatic takeover, manual takeover works), a decoder failure on the standby (an unreadable image file in a playing cell: no automatic takeover, manual works), a show that differs (the check fails and recovers), and a network cut (the primary is silent while the process lives). A network cut by pulling a real cable was **not** run; a frozen process is the closest thing here and is not the same.

**What you need outside NyrexVJ for a seamless switch.** NyrexVJ switches no video. What the audience sees changes only if something outside selects the other PC:

- a video switcher, matrix or NDI router with an input for each PC (for example a Blackmagic ATEM, an HDMI matrix, an NDI router or a capture based switcher), set up by a person with a rule for who selects what;
- both PCs on the same resolution, refresh rate and output mapping, or the picture jumps at the switch;
- if the switch must not tear, a frame synchronised path (genlock on the switcher and on the cards, see [Output frame lock](#output-frame-lock)); NyrexVJ does not build it;
- a decision about tally, GPIO or a control command from NyrexVJ to the switcher: **not built**. The person or an operator presses the button on the switcher, after the page says that the standby is the leader.

## Sync cases tested without third-party software

`nvj_dj_sync_tests` (`tests/test_dj_sync.cpp`, 698 checks, 0.05 s, [ADR 0138](adr/0138-dj-sync-against-real-mixxx-and-link-peers-and-the-sync-cases-that-need-no-third-party-program.md)) runs the real `SyncSystem` and `BeatClock` with a peer model on two paths: the built-in Link session and the plugin sync session (with the host's own check of the state, `plugintable::sanitizeSyncState`). The clock is stepped at 60 frames a second, or with frames of 8 to 30 ms where the case says so. The peer is a model, not a Link program: its time stamps come from the clock of the test. The real peers are in [LINK_BRIDGE.md](LINK_BRIDGE.md#with-real-link-peers) and the real Mixxx is in [MIXXX.md](MIXXX.md#against-a-real-mixxx-240-headless-since-01110).

| Case | What the test checks | Numbers of the run (Linux, one core used) |
| --- | --- | --- |
| 40, 60, 120 and 240 BPM, both paths | the clock takes the tempo within 0.1 BPM, is locked and the phase error stays under 0.05 beats over 2 s | 0.0000 beats, one source change |
| 20, 30, 300 and 999 BPM, 174 with Half time, 70 with Double time, 30 and 300 with Off | Automatic, Half and Double: the clock follows at the folded tempo, locked in every frame of the last 6 s, distance to the folded peer below 0.06 beats, no jump after settling; Off: never locked, the source is left | all cases passed on the Link and the plugin path since 0.134.0 (`foldedTempo` in `nvj_dj_sync_tests`) |
| Tempo jumps 120, 60, 120, 90, 240, 40, 120, 180, 60 | each jump is followed within 3 s, phase error under 0.06 beats afterwards, the source does not change | the slowest return to a locked clock 0.02 s |
| Forty jumps between 60 and 120 BPM, one every 0.5 s | back on the peer tempo within 8 s, at most two source changes | phase error 0.0000 beats, one source change |
| Phase shifts of the peer (+0.4, +1.3, +2.7, -0.9, +3.9 beats) | the clock is back within 0.05 beats and locked within 3 s each time | passed |
| The ladder of sources | with all eight sources reporting, each one that is removed hands over to the next one in the order of the table above, and never earlier than its time limit | Network to Pro DJ Link after 2.00 s, to Mixxx 2.00 s, to Timecode 0.98 s, to Plugin 0.48 s, to Link 1.48 s, to MIDI clock 1.00 s, to Audio 1.00 s, to Manual 3.00 s |
| Loops: 64 runs of 58 s with a peer that obeys, one that sets the tempo back (fights), one that inverts the transport and one that does not answer; sending on and off; Automatic and Manual | the number of requests is bounded and nothing happens in the last 30 s | at most 3 tempo requests, 2 transport requests and 3 answers of the peer in a run, none in the last 30 s |
| Two NyrexVJ programs on one session (both Share play and pause), 12 local changes | the requests stay bounded, nothing in the last 20 s, both end paused | 10 transport requests and 0 tempo requests in total, both paths |
| 20 outages of 0.2 to 5 s with frames of 8 to 30 ms | the clock relocks every time and the phase error after a return stays small | relocked 20 times, the slowest after 0.07 s, at most 0.0226 beats (Link) and 0.0221 beats (plugin) in the 2 s after a return |
| StageLinq announcements on the real port 51337 | the device is listed, the clock stays on Manual with its tempo and no source is present | 13 datagrams, 1 device, the clock unchanged |

Both built-in sending options are held off while the built-in Link source and a plugin source are on together ([LINK_BRIDGE.md](LINK_BRIDGE.md#one-link-peer-only)); the loop cases above run with only one of them on. The test opens UDP port 51337 for the StageLinq case; when another program holds the port it prints "not run" for that case and goes on, and ctest runs it by itself (`RUN_SERIAL`).

## Files

- `src/core/beat_clock.*` the clock, `timecode.*` frame maths, MTC decoder and tracker, `ltc.*` the LTC decoder, `midi_clock.*`, `djlink.*`, `cue_list.*`, `frame_lock.*` (delay ring logic, swap skew, swap timing statistics, sync bar numbers).
- `src/control/sync_system.*` ties the sources to the clock, `djlink_input.*` is the UDP listener, `udp_socket*` has a shared open mode.
- Plugin sync: `src/control/plugin_sync_session.*` (the state of a plugin as a Link sample), `src/core/plugin_host.*` (`SyncProvider`, `PluginSyncProvider`), `plugins/example-sync`; the tracker is the same `link_tracker.*`.
- Ableton Link: `src/core/link_tracker.*` (the tracker without the SDK), `src/control/link_session.*` (the small interface and, only with the SDK, the adapter), `cmake/AbletonLink/CMakeLists.txt` (the optional build).
- `src/render/output_manager.*`, `output_window.*` (draw and swap are separate steps), `texture_history.*` (the delay ring).
- `src/app/ui_sync.cpp` the Sync page.
- Network sync: `src/core/netsync.*` (protocol, state machines, clock estimator), `netsync_link.hpp` (simulated network), `src/control/netsync_key.*`, `netsync_show.*`, `netsync_transport.*`, `src/app/netsync_system.*`, `netsync_selftest.*`, `scripts/test_netsync_two_instances.py`.
- Live collaboration (0.78.0, a different thing: edits of a project between people, not the running show): `src/core/collab_*`, `src/control/collab_net.*`, `src/app/collab_system.*`; see [COLLAB.md](COLLAB.md) and [ADR 0072](adr/0072-optional-live-collaboration-on-a-project-document.md).
- Hot standby: `src/core/failover.*` (readiness checks, state machine, measures), `src/app/failover_system.*`, `ui_failover.cpp`, `failover_selftest.*`, `scripts/test_failover_two_instances.py`.
- DJ show automation: `src/core/dj_show.*`, `dj_show_json.cpp`, `dj_show_runner.cpp`, `src/control/dj_show_system.*`, `src/app/ui_djshow.cpp`, `djshow_selftest.*`, with `test_djshow` and the cases of `--djshow-selftest`.
- Tests: `test_beat_clock`, `test_timecode` (LTC, MTC, cues), `test_djlink` with a packet simulator, `test_midi_clock`, `test_plugin_sync` (a plugin as a sync source: mapping, stale data, priority, tempo and transport both ways, outage and return, replacement of the session, with a simulated clock), `test_plugins` (the sync provider with real runner threads and processes), `test_link` (the tracker, the whole sync system with a simulated session and, in a build with the SDK, two real Link instances), `test_sync_system`, `test_frame_lock`, `test_netsync`, `test_netsync_show`, `test_netsync_transport`, `test_failover`, and the cases of `--output-selftest`, `--netsync-selftest` and `--failover-selftest`.

## What was not tested

- DJ show automation with a real Pro DJ Link player or mixer, a real controller or pedal, a real DJ set with jumps, loops and tempo changes, a pulled network cable at the player, Windows at run time and a run next to VRChat (`M-DJS-1`). The outage and return tests use a simulated beat source and a simulator written from the same description of the packets, so a shared misunderstanding would not be found.
- Network sync on a real network: switches, Wi-Fi, a firewall, loss and delay of a real link, a second network segment, three or more real PCs, two different program versions on real PCs, a master that runs for hours, and Windows at run time (the socket code is built in CI; the two program test was run on Linux only). The simulated and the local tests share one author, so a shared misunderstanding of the protocol would not be found. No encryption, no discovery, no IPv6.
- Hot standby on two real PCs: a pulled network cable, a switch that dies, a power loss, a real projector or capture card on the standby, a real video switcher, matrix or NDI router and the person who presses its button, a graphics card, hardware decoders that fail in their own ways, a show of hours, Windows at run time, and a v0.48.0 master against a v0.49.0 follower. A network split in which both PCs lead was reasoned about and not run. The times above are those of one container with software rendering.
- Ableton Link with another program (Ableton Live, a phone app; Mixxx has no Link) and on two computers: a real network with a switch, Wi-Fi or a firewall that blocks multicast, a long session with a tempo ramp, Windows at run time and with MSVC (`M-LNK-1`). A peer that disappears without a goodbye was measured once with a real SDK peer on one computer (5.87 s until the SDK drops it, [LINK_BRIDGE.md](LINK_BRIDGE.md#with-real-link-peers)). The real SDK was only tried with two instances inside one test program on Linux, so a misunderstanding that both instances share would not be found.
- A sync plugin with a real program or device. The example plugin (a simulated session), test plugins and a test plugin that talks over UDP on `127.0.0.1` to a peer written for the test (`peer_sim`, a process with its own clock, with seeded loss, jitter, duplicates and a clock that runs a little fast or slow) ran, with real runner threads and processes on Linux. That is a process peer over loopback and not a real peer: no Link peer, no Mixxx, no DAW, no hardware source and no second computer was connected through a sync plugin (`M-PLG-1`), the plugin and the peer share one author and one description of the datagrams, and Windows ran in CI only (the peer tests are not built there). The timings were measured on a Linux container with two cores and no other load.
- Mixxx: a real Mixxx on Windows, a real operating system MIDI port (loopMIDI, Midi Through, `snd-virmidi`), the delay between the sound card and the picture, four decks, a cue preview deck and a long set (`M-MIX-1` to `M-MIX-4`). A real Mixxx 2.4.0 ran headless on Linux without a sound device, with a stand-in for its MIDI library, and its messages were recorded and replayed ([MIXXX.md](MIXXX.md#against-a-real-mixxx-240-headless-since-01110), KI-46); the four deck, cue preview, controller reload, jitter and loss cases still ran only against the emulator.
- Real Pioneer players or mixers, real Denon gear, a real network with switches, a firewall or a second network segment. The packet layout comes from the public analysis; the simulator was written from the same description, so a shared misunderstanding would not be found.
- The improved beat tracker on real music and real audio devices: real DJ mixes with long tempo changes, live bands, a loopback measurement of the audio latency, the left and right channel of a real device on PulseAudio and WASAPI (the Windows capture was changed and built in CI but not run), other frame rates and other machines for the CPU numbers. The tests use synthetic tracks, see `M-AUD-1`.
- Real LTC or MTC sources: timecode generators, DAWs, hardware that sends timecode, audio interfaces and their line levels, cables, drop frame material at 29.97 and any reverse or varispeed playback.
- Real MIDI clock hardware and USB MIDI jitter, and MIDI clock over network MIDI.
- The hardware frame lock status on any real graphics card (it was only run on a software renderer), the reasons for Wayland, EGL and a failing driver query with real driver answers (they were tested with made-up answers), and everything about sync boards and swap groups ([GENLOCK.md](GENLOCK.md)). The clock sync of two real computers over a real network, its long-term drift over 1 h and 8 h and the measurement protocol for them ([GENLOCK.md](GENLOCK.md)); the simulation of master and follower is a model, not a measurement of real clocks. Frame lock and delay on real graphics cards, several cards, real projectors, real displays with different refresh rates, tear free output, and the photographed sync bars. Everything above was measured with software OpenGL (llvmpipe) under a virtual display.
- Windows at run time: the code is built for Windows in CI, but the shared UDP port, the audio input for LTC and the output windows were not run there.
- Next to VRChat: the cost of the sync system (a few small updates a frame, the timecode decoding on the render thread, and a capture thread of the audio input only while a timecode device is chosen) and of the output changes was not measured while VRChat runs.
