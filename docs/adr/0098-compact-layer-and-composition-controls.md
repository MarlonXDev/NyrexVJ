# ADR 0098: Compact layer and composition controls: a layer strip with M, A and V faders, previous and next clip, Auto Pilot and a transition per layer

- **Status:** Accepted for the model, the control targets, the strip and the layer transition, with software OpenGL checks. **Not claimed:** the strip on a real display and graphics card, the cost of the layer transition on real hardware, a real MIDI controller, OSC or web client on the new targets, and a deck switch while a layer transition runs.
- **Date:** 2026-12-02
- **Owners:** Maintainers (pending assignment)
- **Related:** [MIXER.md](../MIXER.md), [manual](../manual/manual.en.md#layer-row), [TESTING.md](../TESTING.md), [ADR 0077](0077-clip-and-layer-autopilot-and-transport.md), [ADR 0078](0078-ab-buses-groups-and-a-crossfader.md)

## Context
State at main `c75ba16` (0.102.1), read in `src/core/composition.hpp`, `src/core/clip_transport.*`, `src/control/control_targets.cpp`, `src/render/engine.cpp` and `src/app/ui_deck.cpp`:

- **VORHANDEN:** per layer the opacity, blend mode, bypass, solo, the stop of a clip (`clearLayer`), the crossfader bus (Neutral, A, B) and the crossfader with its targets, the Layer autopilot with Hold, Next, Previous and Random as a follow action, the sound level per layer (`sound/layer/N/level`) and for the master, the blackout switch, the deck transition (type, length or beats) and the control registry that MIDI learn, OSC, the REST API, the timeline and the event graph share. The deck window showed a tile per layer with a picture, the name and a few small buttons inside the grid area.
- **TEILWEISE:** the settings existed, but spread over the tile, the Layer window and the mixer, with no place that shows layer and composition controls together. The follow action code could pick a next or previous cell, but only for a clip that ended.
- **FEHLEND:** a layer fader that moves picture and sound together, a composition fader for the same, previous and next clip as a button and a target, a transition between two clips of one layer, a stop of every clip as one target, a narrow strip that can be made smaller, scaled and saved, and tests for all of this.
- **NICHT VERIFIZIERT:** the look and the cost on a real display and graphics card.

The request: a compact block of controls for every layer (X, B, S, M, A, V, blend, A/B bus with neutral, a transition with a length, previous and next clip, Auto Pilot with next, previous and random) and a composition block (M, A, V, global bypass and stop, the crossfader, the global transition), as a narrow strip of about 130 to 150 pixels left of the clip grid, vertical faders for M, A and V, collapsible and scalable, with context menus, tooltips and a status, with no picture of the clip, reachable by MIDI learn, OSC, REST and automation, saved with the show and the workspace, with tests, manual, language files and changelog.

## Decision
1. **M is one fader for picture and sound.** `Layer::mix` (0 to 1, default 1) multiplies the opacity of the layer where the opacity is used, and adds `20 * log10(M)` dB to the clip sound of the layer (silent at 0, within the limits of the sound strip). `Master::mix` does the same for the whole composition. A and V are the sound level and the opacity that already existed, so no setting was duplicated and old files keep their values.
2. **Previous and next clip reuse the follow action code.** `stepClipTarget` picks the next or previous filled cell of the row, wraps at the ends, and takes the first or last cell when no clip plays. `Engine::stepClip` starts it through the normal trigger, so the launch quantizer and the trigger mode apply. A row whose only filled cell is the playing one stays where it is.
3. **Auto Pilot in the strip is the existing layer autopilot.** The menu and the targets set `Layer::autopilot.kind` (Hold, Next, Previous, Random). Time, repeats and seed stay in the Clip window.
4. **A transition per layer, off by default.** `Layer::transitionType` and `Layer::transitionSeconds` (0 to 10 s). When the clip of a layer changes and the length is above 0, the engine blends the last picture of the layer into the new one with the pass of the deck transition (`transitionPass`), after the layer's effect chain and before opacity and blend. The step logic is a pure function (`stepLayerFade`, `src/core/layer_fade.*`). It needs two pictures per layer in a transition, created at the first change and released after 300 frames without a fade (`Engine::layerFadeBytes()`). A layer with length 0 allocates nothing and runs no extra pass. A clip that starts on an empty layer does not fade in, and stopping a layer ends the fade at once. The deck transition keeps its own settings.
5. **Control targets.** `layer/N/mix`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random`, `layer/N/transition-time`, `master/mix` and `master/stop` join the registry. The faders and the length are continuous, the buses and the Auto Pilot kinds are toggles (off returns to Neutral or Hold only when that bus or kind was set), previous, next and stop are triggers. Everything that reads the registry sees them without code of its own.
6. **The strip.** `src/app/ui_layer_strip.cpp` draws one block per layer in the row of that layer and one composition block above them. Default width 144 pixels (100 to 240), size 0.8 to 1.25, narrow width 58. A layer block has the tag L1 to L4 (it selects the layer), the blend combo, X, B, S, the bus button, previous and next, and three vertical faders M, A and V with double-click reset. The composition block (tag Comp) has the crossfader slider with A, center and B, X for all clips, B for bypass all, T for the deck transition and the faders M, A and V. Right click opens a menu with the same actions, the transition, MIDI learn for every target and a reset. Tooltips name every control and the tag tooltip lists blend mode, bus, Auto Pilot and transition. The strip shows no picture of the clip.
7. **What is saved where.** The layer values (mix, transition, bus, Auto Pilot) and the master mix are part of the composition: they go to presets, decks and shows and are written only when they differ from the default (`mix`, `transition`, `transitionSeconds`, master `mix`), so a file from before loads with M at 1 and no transition. The strip itself (width, size, narrow, composition block) is a workspace setting in the layout file under `[NyrexLayerStrip][Strip]`; a layout without it loads with the default strip, a value out of range is clamped.

## Alternatives considered
- **Separate M faders for picture and sound.** Rejected: A and V already are the separate faders; M is the one that moves both.
- **Put a fade per layer into the clip start instead of a transition.** Rejected: it would fade from nothing, not from the last clip, and could not reuse the transition types.
- **Draw the strip as a part of the grid tile.** Rejected: the tile has no room at 144 pixels with three faders, and the grid would lose width in every layout.
- **Store the strip with the show.** Not done: it is a property of the screen and the person, not of the show.

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Layer X, B, S | Done (existed, now in the strip) | `ui_layer_strip.cpp` | `testTargets`, interface UI test |
| Layer M, A, V faders | Done (M is new) | `composition.hpp`, `engine.cpp`, `clip_audio_mixer`, `ui_layer_strip.cpp` | `testMixAndBus`, `testAudioMix` |
| Blend mode per layer | Done (existed, combo in the strip) | `ui_layer_strip.cpp` | by existing blend tests; the combo itself is not clicked by a test |
| A/B crossfader assignment with neutral | Done | `Layer::bus`, `ui_layer_strip.cpp` | `testMixAndBus`, `testTargets` |
| Transition effect and length per layer | Done, off by default | `layer_fade.*`, `Engine::applyLayerFade` | `testLayerFade`, the layer transition cases of `--mix-selftest` |
| Previous and next clip | Done | `clip_transport.*`, `Engine::stepClip` | `testStepTarget`, `testAutopilotAndSteps` |
| Auto Pilot next, previous, random | Done (existing autopilot, new menu and targets) | `ui_layer_strip.cpp`, `control_targets.cpp` | `testAutopilotAndSteps`, `testTargets` |
| Composition M, A, V | Done | `Master::mix`, `audioMix.master`, `master.level` | `testMixAndBus`, `testAudioMix` |
| Composition bypass all and stop all clips | Done | `engine.blackout`, `master/stop` | `testTargets` |
| Composition crossfader and transition settings | Done (existed, now in the block) | `ui_layer_strip.cpp` | by existing crossfader tests; the block is drawn in the interface UI test |
| Strip 130 to 150 px, vertical faders, collapsible, scalable | Done (144 px, 100 to 240, narrow 58, scale 0.8 to 1.25) | `layer_strip.*`, `ui_layer_strip.cpp` | `testLayerStrip`, interface UI test |
| Context menus, tooltips, status | Done | `ui_layer_strip.cpp` | no automated check reads the menu text |
| No clip preview in the strip | Done | `ui_layer_strip.cpp` | by inspection |
| MIDI learn, OSC, REST, automation | Done through the registry | `control_targets.cpp`, `ui_layer_strip.cpp` | `testTargets` (list, ranges, effect on state); no real controller or client |
| Saved with the show and the workspace | Done | `preset.cpp`, `layer_strip.cpp` | `testPreset`, interface UI test (layout round trip, layout without the section) |
| Old files keep working | Done | `preset.cpp` | `testPreset` |
| Resource bound | Two pictures per layer in a fade, released after 300 idle frames | `engine.cpp` | `--mix-selftest` (`layerFadeBytes`) |
| Languages, manual, changelog | Done | `i18n_*.cpp`, `manual.*.md`, `MIXER.md`, `CHANGELOG*.md` | `scripts/check_i18n.py`, `build_manual_site.py` |

## Measured
Linux, two cores, software OpenGL. `nvj_layer_controls_tests` and the layer transition cases of `--mix-selftest` pass; the numbers are in the release notes of 0.103.0 and in the pull request. The memory of a layer transition is two pictures of the composition size per layer that runs one (at 1920 x 1080 with 8 bits per channel that is about 8.3 MB per picture and 16.6 MB per layer); it is zero when no layer has a length above 0. **Not measured:** the time of the transition pass on a real graphics card and the effect on the frame time with four layers in a fade.

## Open questions
1. **Wrap or stop.** Previous and next wrap at the end of the row. Should a setting stop at the ends?
2. **One picture instead of two.** The fade keeps the last picture and the picture it fades from. A single picture would save memory and give up a second change during a fade that continues from the picture on screen.
3. **A fade on the first clip and on stop.** Both are immediate. Is a fade in or out wanted, and would it use the same length?
4. **M on 3D layers and on layers in a world.** M multiplies the opacity of the layer; how a scene layer should react is not specified.
5. **Strip per workspace or per show.** The strip is a workspace setting; a show that wants its own strip would need a place in the show.
6. **Composition M and the master gain.** M adds to the master gain in dB; a user may expect it to be the master gain itself.
7. **Real hardware.** `M-LS-1` asks for the strip on a real display at several scales, a MIDI controller learning the new targets and the cost of four layers in a fade on a real graphics card.
