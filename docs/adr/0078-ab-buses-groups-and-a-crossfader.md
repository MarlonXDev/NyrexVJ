# ADR 0078: A/B buses, groups and an independent crossfader

- **Status:** Accepted for the bus of a layer (Neutral, A, B), the crossfader with four curves, two groups with their own effects, opacity, blend and bypass, the monitor and the control targets. **Not built:** groups inside groups, a crossfader per deck, a faster path for trivial groups.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [MIXER.md](../MIXER.md), [MEDIA.md](../MEDIA.md), [OUTPUTS.md](../OUTPUTS.md), [TESTING.md](../TESTING.md), [PERFORMANCE.md](../PERFORMANCE.md), [ADR 0077](0077-clip-and-layer-autopilot-and-transport.md) (state at the start of this work), [ADR 0076](0076-gpu-zero-copy-audit-and-transfer-counters.md) (the render passes that are counted), [ADR 0033](0033-live-workflow.md) (the control targets)
- **Issue:** [#188](https://github.com/MarlonXDev/NyrexVJ/issues/188)

## Context
- State at main `097da06` (0.82.0) plus the open pull request #187 (0.83.0), as an inventory:
  - **VORHANDEN:** four layers blended in a fixed order with opacity and one of 14 blend modes (premultiplied alpha, the modes from Subtract on through a shader with a spare picture); an effect chain per layer and for the master; solo and bypass; a deck transition that renders the outgoing deck with its own layers and master and the incoming deck, then blends them with a transition shader (`planDeckRoute`, `transitionPass`); routing sources (layer, layers below, master) with a capture per source ([ADR 0077](0077-clip-and-layer-autopilot-and-transport.md) and the routing work); the control targets with MIDI, OSC, the API, the timeline and the event graph; a presets and decks format with frozen compatibility files.
  - **TEILWEISE:** the layers-below source is a read-only picture of the layers under a layer, not a group. The Mixxx crossfader is a modulation source that only reads an outside program. The deck transition runs over time or on a beat and is not a fader that the performer moves.
  - **NICHT GEFUNDEN:** an A/B assignment of layers, a neutral bus, a crossfader that moves by hand and by a controller, a monitor for A, B and the mix, groups of layers with their own effect chain, opacity, blend and bypass.
  - **NICHT VERIFIZIERT:** the cost on a real graphics card; a transparent offline render with buses; 3D scene layers spread over several buses; a controller on the crossfader.
- The prompt asks to add only what is missing and not to build a second deck transition engine. The deck transition therefore stays as it is and the new mix is another stage inside one deck.

### Function matrix (before and after)

| Function | Before (0.83.0) | After (0.84.0) | Code |
| --- | --- | --- | --- |
| A/B assignment | none | per layer: Neutral, Bus A, Bus B | `Layer::bus`, `MixBus` |
| Neutral bus | none | not touched by the crossfader, over the mix or under it | `Crossfader::neutralBelow`, the mix shader |
| Crossfader | none | position 0 to 1, curves Linear, Constant power, Both in the middle, Hard cut | `Crossfader`, `crossfaderGains` |
| Control of the crossfader | none | `mixer/crossfader`, `mixer/to-a`, `mixer/to-b` | `src/control/control_targets.*` |
| Monitor | none | pictures of A, B and the mix | `Engine::mixPreviewTexture` |
| Groups | none | two groups of layers with bus, opacity, blend, bypass and four effect slots | `LayerGroup`, `Composition::groups` |
| Layer order | fixed | a group is drawn where its first layer is | `mixUnits` |
| Deck transition | deck against deck over time | unchanged; both decks use their buses and groups while it runs | `renderDeck` |
| Routing sources | layer, layers below, master | the same, with the mix and the buses | `routeCapture` in the bus path |
| Layers without bus and group | the plain path | the same plain path, same code, no extra picture | `renderDeck` |

## Decision
1. **One plain path stays.** `renderDeck` is split into `renderLayer` (clip, chain, preview, capture) and `compositeLayer` (opacity and blend into a target). The plain path calls them in the old order. The bus path runs only when a layer is on a bus or in a group (`mixIsActive`) and the targets could be allocated; otherwise the code is the plain path and nothing is allocated, no pass is drawn. The deck transition calls `renderDeck` for each deck as before, so it needs no second engine and uses buses and groups of both decks.
2. **Data.** `Layer::bus` (default Neutral) and `Layer::group` (0 for none, 1 or 2). `LayerGroup` (bus, opacity, blend, bypass, four `EffectSlot`) in `Composition::groups` and in `DeckData::groups`, because a group belongs to what a deck plays. `Crossfader` (position 0.5, curve Linear, neutral below false) is global in `Composition`: a fader that jumps when a deck is selected would be a surprise on stage. Wrong values are clamped (`clampedGroup`, `clampedCrossfader`).
3. **Buses are transparent pictures.** Neutral, A and B are cleared to transparent black. A layer is blended into the picture of its bus with the same function as in the plain path, so opacity, the 14 blend modes and alpha behave the same on a bus.
4. **The mix is one pass.** `mix = A * gainA + B * gainB`, then the neutral picture over it (`n + m (1 - n.a)`) or under it (`m + n (1 - m.a)`), clamped, and the opaque background added (`bg (1 - r.a)`, background alpha 0 for a transparent offline render). Premultiplied alpha is kept all along. The master chain and the final pass run on the result as before.
5. **Curves.** Linear `1 - x` and `x`; Constant power `cos` and `sin` of `x pi/2`; Both in the middle `min(1, 2 (1 - x))` and `min(1, 2 x)`; Hard cut `x < 0.5` selects A, else B. A position that is not a number counts as 0.5, a position outside 0 to 1 is clamped.
6. **Groups are drawn together.** The layers of a group are blended into a group picture in layer order, the effect chain of the group runs on it (its own feedback chain, `kChainsPerSet` grew by `kGroupCount`), and the picture is blended into the bus of the group with the opacity and blend of the group. A group takes the place of its first layer (`mixUnits`). A layer in a group has no bus of its own. A bypassed group or one with opacity 0 is skipped.
7. **Routing sources.** A layer source is captured after its chain and before its bus, also when the layer is hidden. The layers-below source is the current mix (with the crossfader) of everything drawn before the unit of the layer. The master source is the picture after the mix and the master chain.
8. **Monitor.** A, B and the mix are drawn into three small pictures (160 x 90) only while the Monitor is on and the mix is in use.
9. **Memory.** Bus A, bus B and, only with a group, two group pictures are allocated on first use and released after 300 frames without use (`IdleRelease`), together with the monitor pictures. A failed allocation logs once and the plain path runs. A change of the resolution frees them and they are allocated again on demand.
10. **Targets and files.** The three control targets are appended at the end of the target list, so no existing index moves; three older tests that assumed the feedback targets to be the last ones now check that they are followed by the mixer targets. Preset keys are written only when they differ from the default (`bus`, `group`, `groups`, `crossfader`, and `groups` in a deck slot), so the frozen compatibility files and older versions are not touched.

## Alternatives considered
- **A and B as two decks.** Resolume style, and the prompt says not to build a second deck transition engine. A bus inside one deck gives the same performance and keeps the deck for what it is.
- **Multiply the opacity of a layer with the crossfader gain.** It is wrong for blend modes (a layer that multiplies or adds does not fade by its opacity alone), for layers with feedback and for the group sources, so the buses are mixed as pictures.
- **Groups as a flag that only sums opacity.** A group needs its own effect chain; that needs its own picture.
- **Groups inside groups.** There are four layers and two groups; a deeper tree needs a recursive render and a way to show it. Not built.
- **A crossfader per deck.** The fader position would jump or have to be stored and restored on a deck switch. The curve and the position are one setting; the groups belong to the deck.
- **A faster path for a trivial group** (no effect, opacity 1, normal blend, all its layers normal): its layers could be blended straight into the bus and save two full screen passes. Normal blending is associative, so the result would be the same. It was not built to keep one rule for groups; the cost is below.

## Measured
All values come from a shared machine with two processor cores, software OpenGL (Mesa llvmpipe), 960 x 540. They show the number of full screen passes, not the time on a graphics card.
- `nvj_mixer_tests`: 141 checks, 0 failed.
- `NyrexVJ --mix-selftest 120`: 48 checks on the real engine, 0 failed. Frame times over 120 frames, mean and 95th percentile with four layers of a gradient clip at opacity 0.9: plain 20.9 and 23.4 ms, two layers on A and two on B 26.8 and 29.7 ms (+6.4 ms at the 95th percentile), two groups of two layers 33.4 and 37.9 ms (+14.5 ms), buses with the monitor open 28.8 and 32.6 ms (+2.9 ms over the buses). With no layer on a bus or in a group the mix pass count stays 0 and no target is allocated.
- `NyrexVJ --routing-selftest`: 51 checks, 0 failed, and `--transport-selftest`: 69 checks, 0 failed (the plain path and the routing sources behave as before).
- The interface test: 188 checks, 0 failed, among them the Master window with the Mixer and Groups sections and the monitor on, with and without buses.
- ctest: all 87 tests pass, among them the frozen compatibility files. With a stack of 1 MB (`ulimit -s 1024`, the Windows default) all of them pass; the new test and two older ones had to keep their large objects on the heap, see the consequences.

## Not tested
A real graphics card (the 95th percentile above is from a processor that draws every pixel), a transparent offline render with buses (the mix uses background alpha 0 there and no test ran it), 3D scene layers that share a world and sit on different buses, a controller with a fader on `mixer/crossfader`, the network sync with two computers (the layers carry their bus and group in the preset, the crossfader position goes through the control targets), and a long show with the buses on.

## Consequences
- No change of behaviour for existing presets, decks or shows: a layer is on the neutral bus and in no group, and then the render path and the output are those of 0.83.0.
- `Composition` is 6 KB larger (two groups per deck). Presets that do not use the buses are written as before.
- The control target list has three more entries at the end. `mixer/crossfader` is a continuous id, so the schema hash of the network sync changed: a master and a follower on different versions around this release only exchange the clock until both are updated ([INTERFACES.md](../INTERFACES.md)). The bus and the group of a layer and the groups are not sent by the network sync, only the crossfader position is.
- Every executable now links with 8 MB of stack on MSVC (see 0.83.0); the composition is over 100 KB and several copies of it on a 1 MB stack are not safe.

## Open questions
1. **Neutral over or under.** Neutral layers lie over the mix by default and can lie under it by a tick. A per layer choice would need a fourth bus.
2. **Groups inside groups.** Not built; with four layers a second level has no use today.
3. **Layers-below source with groups.** When a group starts below a layer and has a member above it, that member is in the picture of the source. Making it exact would need the group to be drawn in two steps.
4. **Blend inside the bus.** A blend mode acts on the picture of its bus or group. A blend against the whole mix would need a rule for A against B.
5. **A crossfader per deck.** Global today; the maintainer may want one per deck with a deck switch that moves it.
6. **Cost on a real card.** A group costs about two full screen passes more than the layers in it (the clear and the blend of the group picture). The faster path for a trivial group above would save them. Both numbers need a real graphics card.
