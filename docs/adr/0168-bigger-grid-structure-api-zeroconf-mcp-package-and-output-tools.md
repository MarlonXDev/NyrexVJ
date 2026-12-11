# ADR 0168: Bigger grid, structure changes over the API, Zeroconf, an MCP package and more output tools

- **Status:** Accepted (0.127.0). Unit tests and the selftests of the program on Linux with a software renderer, a syntax check of the changed files with MinGW. Not run on Windows, on a graphics card, with Spout, with a real Art-Net node, with Claude Desktop or Codex, or with a Zeroconf browser on a phone.
- **Date:** 2026-12-11
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0167](0167-variable-composition-size-timeline-tracks-and-the-remaining-resolume-gaps.md), [API.md](../API.md), [INTERFACES.md](../INTERFACES.md), [EFFECT_CATALOG.md](../EFFECT_CATALOG.md)

## Context

The maintainer asked for every item of the second comparison with Resolume (small, medium, large and partly present) in one release, together with better clips and effects, a clearer routing view, a larger node editor, a timeline with its settings in its own window, more languages and a chapter on writing shaders. Version 1 of the API had left changes to the structure of a show to a maintainer decision; this request is that decision.

## Decision

1. **Grid size.** `kLayerCount` is 16, `kColumnCount` 32, `kGroupCount` 8, effect slots 32. The arrays stay fixed as in ADR 0167; only the used part is saved.
2. **Knobs and macros.** 64 knobs in pages of eight. A composition writes the macro list only as far as it is used, at least eight values, so files of older versions read and write the same. Network sync keeps carrying macros 1 to 8, because the shared state is limited to 280 values and the schema of older versions stays the same.
3. **List controls.** Blend mode, loop mode, direction and the opacity, speed and trigger of the selected clip are control targets. They count as deep targets: OSC, MIDI and the API reach them, network sync does not.
4. **Structure over the API.** `POST` and `DELETE` for layers and columns and `PUT` and `DELETE` for the effects of the master, a group and a clip go through the same command queue as every other write. MCP has the same five actions.
5. **MCP package.** The program writes a small package for Claude Desktop (a manifest and a Node.js script that forwards to `/api/v1/mcp`) and copies the setup text for Codex and other apps. The package and the texts contain the token, the same as the token file.
6. **Zeroconf.** An own small responder on UDP 5353 announces `_osc._udp` while the switch is on (off by default). It announces itself three times after it starts, answers questions for the service and says goodbye when it stops; no system service is needed.
7. **OSC feedback.** Clip changes, play positions and every control change are sent inside schema 1 of the OSC output, each behind its own switch, with a limit of 96 messages per tick.
8. **Output tools.** Several masks per slice, a picture source per slice, input rotation, edge blend with luminance and gamma per colour, a guide image and an LED grid, Spout per output and the alpha channel for NDI. The editor of the outputs has its own undo of 64 steps.
9. **Media.** GIF files and numbered image sequences play as clips; a cell can hold a sound next to its video.

## Alternatives considered

- **Raise the network sync limit.** Every computer of a show would need the new version at the same time, and the packets would grow; macros 9 to 64 are rarely needed on a second computer.
- **A system Zeroconf service (Bonjour, Avahi).** It would add an install step on Windows; the own responder needs nothing.
- **Write every macro always.** Every saved composition would change, and the frozen files of the compatibility tests would no longer match.

## Consequences

- Shows with more than 8 layers, 16 columns or 4 groups do not open fully in versions before 0.127.0.
- Macros 9 to 64 are not shared between computers.
- In a shared session a full comparison of a filled sixteen deck show takes 60 to 75 ms instead of under 50 ms; the limit of the collaboration selftest was raised from 50 to 100 ms for twice the data per deck (KI-73).
- Not built: capture card SDKs, track titles from DJ players over StageLinq, virtual screens, separate source and mixer node graphs, Spout and NDI picture nodes, 16 bit NDI, recording of outputs and crossfader buses, HAP sound, lasso selection of slices, dragging slices between outputs, undo for the pixel map, a codec list in the API, favourite folders in the browser.
- NDI alpha needs an output window with an alpha channel.
- The translations of the new texts were checked for format only, not read by native speakers.
