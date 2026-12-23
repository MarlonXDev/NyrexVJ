# Architecture overview and proposals

> **Working document.** Current facts below come from the project's README; proposed components are not yet implemented or approved. Verify all interfaces against source before coding.

## Documented current architecture
- C++20 native Windows application, CMake build.
- OpenGL 3.3 renderer, GLSL clips/effects, Dear ImGui UI.
- `src/app`: user interface and application orchestration.
- `src/audio`: capture of devices, system sound and single programs, analysis (spectrum, beat, drums, sections), mix and clip sound, see [AUDIO.md](AUDIO.md).
- `src/core`: shared application logic and state.
- `src/render`: rendering, clips, and effects, including the 3D scene player (`scene_player.*`) and the 3D renderer (`scene_renderer.*`, `scene_shaders.*`, `scene_targets.*`, `scene_shadows.*`, `scene_post.*`).
- `src/scene3d`: glTF/GLB loader with safety limits, scene model, built-in 3D scenes (no OpenGL, unit tested).
- `src/platform`: platform-specific integration.
- `src/update`: updater.
- Live recording (v0.35.0, see [ADR 0028](adr/0028-live-recording.md) and [RECORDING.md](RECORDING.md)): `src/render/recorder.*` does the OpenGL part on the render thread (one scaled copy and an asynchronous read back with a fence), `src/media/video_recorder.*` runs the colour conversion, the encoding and the writing on one thread at background priority and has no OpenGL, `src/core/record_plan.*` holds the formats, the checks, the frame schedule and the audio sync as plain code that is unit tested, and `AudioSystem` gives the samples of a real input to the recorder through `AudioSink`.
- Video routing (v0.47.0, see [ADR 0040](adr/0040-video-routing.md) and [OUTPUTS.md](OUTPUTS.md)): `src/core/routing.*` holds the sources, the rules, the plan per frame, the surface checks and the cache tracker (no OpenGL, unit tested), `src/render/routing_engine.cpp` copies pictures with `glBlitFramebuffer` at fixed points in `Engine::renderDeck` and draws them for the clips of kind `RouteSource` and for the senders, and `src/app/ui_routing.cpp` is the window.
- Network sync (v0.48.0, see [ADR 0041](adr/0041-multi-pc-sync.md) and [SYNC.md](SYNC.md)): `src/core/netsync.*` is the protocol (packets, signature, negotiation, the master and follower state machines, the clock estimator) with an injected clock and random numbers and no sockets, tested through `netsync_link.hpp`; `src/control/netsync_show.*` maps the show onto a state vector and applies it, `netsync_transport.*` runs it over a UDP socket, `netsync_key.*` keeps the key, and `src/app/netsync_system.*` ties it to the engine, the controls, the beat clock and the timecode once per frame.
- Hot standby (v0.49.0, see [ADR 0042](adr/0042-hot-standby.md) and [SYNC.md](SYNC.md)): `src/core/failover.*` holds the eleven readiness checks, the state machine (`failover::Machine`) and the measures of a takeover with a clock that is passed in and no sockets or OpenGL; `src/core/netsync.*` got protocol version 2 (epoch, health, readiness and show fingerprint tails, the `Takeover` message, a Bye reason). `src/app/failover_system.*` gives the machine its facts once per frame (the engine's decoder faults, open outputs, the age of the last session snapshot, the follower state of `NetSyncSystem`), holds the master output black while a standby follows (`Engine::holdOutput`) and carries out a takeover through `NetSyncSystem::becomeLeader` and `stepDown`. `src/app/ui_failover.cpp` is the window Output, Hot standby..., `failover_selftest.*` the self test and `scripts/test_failover_two_instances.py` the test with real programs.
- Event automation (v0.72.0, see [ADR 0066](adr/0066-event-graph-visual-scripting-on-control-targets.md)): `src/control/event_graph.*` is the model (seven node kinds), the compiler (loops and depth) and the JSON; `event_runner.*` runs it with an injected host, a clock and a frame description, and has no sockets, no OpenGL and no thread; `event_system.*` connects it to `ControlSystem` and `TimelineSystem` and keeps `events.json`; `src/app/ui_events.cpp` is the window. Writes carry a source (`WriteSource` in `control_targets.hpp`) so the runner can tell a hand move from the timeline and from itself.
- Pixel mapping (v0.73.0, see [ADR 0067](adr/0067-fixture-and-led-pixel-mapper-on-top-of-art-net.md)): `src/core/pixel_map.*` is the model (fixtures, groups, limits), the wire order and placement, the compiler that turns a layout into slots on universes and channels, the compose step (sampling, levels, power limit) and the test patterns, and has no sockets and no OpenGL; `pixel_map_json.cpp` is the strict JSON reader and writer; `src/render/pixel_sampler.*` halves the output texture on the graphics card and reads it back through two pixel buffers; `src/control/pixel_out.*` is the output (modes, the Art-Net socket, change-only sending, the blackout, the statistics); `pixel_system.*` loads and saves `pixelmap.json`; `src/app/ui_pixelmap.cpp` is the window. The Art-Net packet and the socket are those of the stage output, and the address check is shared. The mapper runs on the main thread in `App::updatePixelMap`, one frame behind the picture, and has no thread of its own.
- Stage simulator (v0.74.0, see [ADR 0068](adr/0068-stage-simulator-on-existing-output-and-mapping-data.md)): `src/core/stage_sim.*` is the model (room, platforms, LED walls, saved views, limits), the scene built from the real `OutputSet` and the pixel mapper (`buildStageScene`), the cameras, the coverage report, the test pictures and the plan export, and has no OpenGL; `stage_sim_json.cpp` is the strict JSON reader and writer; `src/core/spatial_mesh.*` gained `buildSpatialWorldMesh` (the world position and the same projective coordinates as the output window) and `src/core/pixel_map.*` gained `pixelPanelPositions`; `src/render/stage_sim_view.*` draws the scene into a framebuffer of its own and gives every GL state back; `src/control/stage_sim_store.*` loads and saves `stagesim.json`; `src/app/ui_stagesim.cpp` is the window. It reads the 3D mapping, the venue setups and the pixel mapper and writes nothing back. The view exists only while the window is open, and it draws on the main thread, one picture per preview interval. At 0.109.0 ([ADR 0124](adr/0124-3d-mapping-depth-cpu-reference-and-fitted-planes.md)) `src/core/spatial_depth.*` was added to the core (no OpenGL): the depth maths, the fitted near and far planes, the paint order of the sorted drawing, the checks of a camera and `renderStageReference`, a CPU picture of what is visible that the self test compares the view against; `stage_sim_view.*` has three depth orders and works without a depth attachment.
- VRChat stage toolkit (v0.75.0, see [ADR 0069](adr/0069-vrchat-stage-toolkit-on-existing-dmx-and-osc.md)): `src/core/stage_toolkit.*` is the channel report, the checks, the parameter preview, the pattern fills, the profiles, the ArtPoll packet and the reply parser, and has no input or output; `stage_toolkit_json.cpp` is the strict JSON reader and writer of profiles; `src/control/stage_probe.*` is the only new class that opens a socket (one ArtPoll, a listener on port 9001 and one OSC test value, each on a button and with a time limit); `stage_profile_store.*` keeps `stageprofiles.json`; `src/app/ui_stagetool.cpp` is the window. `vrchatWire`, `vrchatAddress` and `vrslChannelOfCell` in `src/core/stage.*` are shared by the sender and the preview, and `StageOutput` got three test patterns. There is no second DMX or OSC engine.
- DJ show automation (v0.76.0, see [ADR 0070](adr/0070-dj-show-automation-on-existing-clock-cues-and-events.md)): `src/core/dj_show.*` is the data (sets, songs, cue sets, triggers, commands), the matching, the tempo hint and the checks, `dj_show_json.cpp` is the strict JSON reader and writer, and `dj_show_runner.cpp` is `DjShowRunner`, which gets a `DjFrame` (the beat clock's beat, tempo, lock, source, jumps and phase error, the timecode, whether automation is allowed) and writes through a `DjShowHost`; none of them has input or output. `src/control/dj_show_system.*` connects the runner to the real `ControlSystem` as a `ControlTap` (a read-only listener for MIDI and OSC) and writes with `WriteScope(Timeline)` and `fireTarget`, and keeps `djshow.json`. `Engine::setExactLaunch` lets one write bypass the launch quantizer. `src/app/ui_djshow.cpp` is the window. There is no second clock, timeline or event engine, and the show makes no GL object.
- Offline render and render queue (v0.77.0, see [ADR 0071](adr/0071-offline-render-and-render-queue-on-the-existing-recorder.md)): `src/core/offline_render.*` is the data and the rules without input or output (`JobSpec`, `Job`, the seven states, the frame and audio sample schedule, `checkSpec`, `auditShow`, the file size estimate, `Queue`), `offline_render_json.cpp` is the strict JSON reader and writer, and `src/audio/offline_audio.*` reads WAV files and feeds the audio analyser one frame at a time. `Engine::beginOffline`, `restartOffline`, `settleOffline` and `endOffline` in `src/render/engine_offline.cpp` give the engine a virtual clock, a cold start and a wait for pictures, and `Recorder::startExact` and its relatives take numbered frames and wait instead of dropping them. `src/app/offline_system.*` runs one job at a time with a work budget per tick and keeps `offline_queue.json`, `ui_offline.cpp` is the window, and `offline_selftest.cpp` is `--offline-selftest`. There is no second encoder; live recording, Spout, NDI and the output windows run through the same code as before.
- Live collaboration (v0.78.0, see [ADR 0072](adr/0072-optional-live-collaboration-on-a-project-document.md)): `src/core/collab_doc.*` is the project document (paths, values, the operations and the three-way comparison), `collab_wire.*` the framed messages with the tag, `collab_users.*` the invitations and roles, `collab_host.cpp` and `collab_client.cpp` the two sides of a session with the change log, and `collab_session.hpp` the interface between them; none of it knows a socket or the engine. `collab_bridge.*` links the project to the show (what is live, what waits, what is shared, undo and redo) through the functions of `preset_json.hpp` and `preset.cpp`, `src/control/collab_net.*` carries the frames over TCP with a worker thread and `tcpConnect` in the existing `tcp_socket*`, `src/app/collab_system.*` runs it once per frame and keeps `collab_users.json`, `ui_collab.cpp` is the window and `collab_selftest.cpp` is `--collab-selftest`. Network sync, the recorder and the outputs are not touched; the system returns before it does anything while the feature is off.
- Settings window, tool windows and messages (v0.137.0): `src/app/settings_pages.hpp` names the pages and their groups. `src/app/settings_index.cpp` lists every section and every single setting for the search; a new setting needs a line there, and the section `settings` of `--interface-uitest` compares the list with the pages in both directions. `src/app/settings_reset.cpp` holds the values that Reset this page puts back. `ui_settings.cpp` draws the window, the search and the page list, `ui_settings_*.cpp` and the files of the areas draw the pages. On a settings page the labels stand in one column on the left: `ui::fieldLabel`, the `ui::` versions of sliders, lists and text fields, `ui::section` and `ui::switchSection` in `ui_common.hpp` do that by themselves. A button after a full width control belongs below it with `ui::fieldLabel("")`, not next to it with `SameLine`, where it is outside the window. `App::toolWindows()` in `ui_windows.cpp` is the one list of tool windows; the menu Window and Find an action use it. In `ui_messages.cpp`, `toast` shows a message for four seconds, `warn` keeps it until it is closed or its problem is over (`warningOver`), and `ask` opens a question before something that cannot be taken back.
- Spout sender, a Spout receiver with four input slots (v0.10.0, see [ADR 0007](adr/0007-spout-receiver.md)) and the fullscreen output are documented.

Inspect source and tests before claiming exact internal ownership, threading, or data flow.

## Proposed modular direction

```text
Sources (generative / video / images / native 3D / Spout / future NDI)
    -> Clip and layer composition
    -> Effects + unified parameters + audio/tempo modulation
    -> Master composition
    -> Preview / fullscreen / Spout / future mapping & other outputs
```

The diagram is a target abstraction, not a description of existing code.

## Native 3D runtime and Clip Creator

**Implemented as a prototype (v0.6.0, Issue #6):** glTF/GLB loading on a worker thread, node animation, base colour textures, fixed lighting, rendering into the layer texture (with one depth buffer per shared world since v0.70.0), geometry built from an optional node graph (since v0.71.0), built-in 3D clips and user models from a folder. Details, limits and measurements: [SCENE3D.md](SCENE3D.md). Everything below that is not listed there is still a proposal.

- Prefer a focused native renderer integrated with the existing graphics backend, not an embedded game engine.
- Investigate glTF/GLB loading, scene graph, cameras, materials, simple lights, reusable GPU resources, and shader caching.
- Render 3D clips into offscreen framebuffers/textures for the existing compositor.
- Keep the Creator UI separate from the scene runtime so saved scenes play without the editor.
- Plan for versioned scene serialization and safe handling of missing assets.
- Benchmark before choosing more complex rendering technology.

## Unreal Engine interoperability
- Keep Unreal as a separate process.
- First validate a Windows proof of concept for Unreal-rendered video -> Spout -> NyrexVJ Spout receiver.
- Investigate interoperability between Unreal's graphics backend and NyrexVJ's OpenGL rendering, including GPU sharing, synchronization, and fallback behavior.
- Use OSC for parameter control, tempo/beat and audio analysis values; define a versioned protocol before building a public SDK.
- Since v0.10.0 the Spout receiver and a versioned OSC output (schema 1, [ADR 0008](adr/0008-osc-output-protocol.md)) exist and are described in [UNREAL.md](UNREAL.md). They were tested without Unreal Engine and without Windows hardware, so the proof of concept is not finished.
- A future Unreal plugin could expose Blueprint nodes and controllable parameters, but these are proposals, not existing APIs.
- Consider a reusable NyrexVJ control protocol for other creative tools.

## Performance and reliability requirements to validate
- What the renderer skips, the optional reduced layer resolution, the pass profiler and the measurements are in [PERFORMANCE.md](PERFORMANCE.md) and [ADR 0011](adr/0011-render-pipeline-optimisation.md).
- Never block the render loop on video decoding, file I/O, or network operations.
- Specify GPU/CPU memory budgets and test under multi-layer load.
- Handle lost Spout senders, missing media, GPU resource failures, and app restart gracefully.
- What is tested automatically, what needs real hardware, the long run test (`--soak`) and the measuring script are in [TESTING.md](TESTING.md) and [ADR 0027](adr/0027-live-stability-and-hardware-test-matrix.md).
- Preserve preset/session compatibility when evolving clip types and parameters.
- Validate third-party licenses and binary distribution constraints before adding dependencies.

## Open design questions
1. Existing layer/clip API boundaries and compatibility requirements.
2. Texture format, color space, alpha, and synchronization across sources.
3. Media decoding strategy and HAP availability.
4. Stable scene/clip file format and asset packaging.
5. OSC schema, transport, security, and discovery behavior.
6. Scope and performance budgets for mapping and multi-output.

Resolve these through focused issues and maintainer-reviewed decisions.
