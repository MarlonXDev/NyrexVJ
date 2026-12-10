# ADR 0167: Variable composition size, timeline tracks and the remaining Resolume gaps

- **Status:** Accepted (0.126.0). Unit tests, the selftests transport, mix, routing, output, api, netsync, collab, djshow, colour and a GPU compile of every node, and the interface test on Linux with a software renderer. Not run on Windows, on a graphics card or with real NDI cameras, a second LTC input, a lighting desk or MIDI controller lights.
- **Date:** 2026-12-10
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0166](0166-resolume-manual-gaps-vst3-hosting-clip-mixing-and-official-plugins.md), [API.md](../API.md), [EFFECT_CATALOG.md](../EFFECT_CATALOG.md), [RESOPORT_AUTOMATION.md](../RESOPORT_AUTOMATION.md)

## Context

The maintainer asked for everything that the comparison with Resolume still listed as small, medium, large or partly present, for more languages, a bigger node editor, a Clip Creator that looks like a 3D program and a timeline like a small video editor, all in one version. The variable size of the composition was left out of 0.125.0 because it touches the file format. Old compositions, settings and timelines must load and behave as before.

## Decision

1. **Fixed arrays, a shown size.** `kLayerCount` is 8 and `kColumnCount` 16; a composition has `layerCount` and `columnCount` (4 and 8 at first). Every array stays fixed, so no pointer or index changes meaning; the grid, the REST routes and the column autopilot use the shown size. Saving drops layers and columns past the shown size only when they are empty, and writes the size only when it is not 4 by 8, so a small show is written as before. Inserting, moving and removing layers or columns permutes every deck, the sound strips and effect buses, knob scopes and the layer numbers in animation targets.
2. **Four groups.** `kGroupCount`, the sound groups and the group effect buses are 4. The bus numbers move, so audio plugins are saved by the name of their strip (`master`, `group/1`, `layer/3`); an old file with a number is read with the old order.
3. **Large objects live on the heap.** A composition is about 1.1 MB now. The app object, loaded compositions and decks that were on the stack are allocated, and loading resets layers in place.
4. **16 bit composition** uses the existing half float render target for the layer, composition, bus, group, deck and fade pictures; the output picture stays 8 bit, so Spout, NDI, recording and readback are unchanged.
5. **Timeline tracks** are part of the timeline file (`tracks`, written only when there are any). A clip block plays its clip as a guest in a free column outside the shown grid (`guestOf` -7) and an effect block uses a free slot marked `loose`; neither is saved nor recorded in the undo history, and both go away at the end of the block. Blocks on one track never overlap.
6. **Track titles** are a fourth DJ trigger kind that matches a part of the title without regard to case. Titles come from a text file polled once per second or from OSC `/nyrexvj/dj/title`. Reading titles from Denon devices over StageLinq is not built, because it could not be tried with a device.
7. **Nodes** are only added to the catalogue; a selftest compiles each one alone into a shader on the GPU.
8. **Languages** are added as extra tables with an Extended script. Scripts that need right-to-left text or shaping (Arabic, Hebrew, Indic scripts, Thai) are not added, because the interface cannot draw them correctly.

## Alternatives considered

- **Dynamic vectors for layers and columns.** Every caller, the network formats and the netsync packets would change; fixed arrays keep them as they are.
- **Timeline clips in real cells.** They would fill the grid and be saved; a guest outside the shown grid does neither.
- **A transient effect pass outside the slots.** It would need changes to the route planning and the feedback buffers of every chain.

## Consequences

- Shows with more than 4 layers or 8 columns, or with groups 3 and 4, do not open fully in versions before 0.126.0.
- Network sync between computers still carries 4 layers and 8 columns.
- Capture cards are not supported; there is no SDK and no card to test with.
- Not tried: Windows, a graphics card, NDI PTZ, a second LTC input, ArtPoll with a desk, controller lights, the six new languages read by native speakers.
