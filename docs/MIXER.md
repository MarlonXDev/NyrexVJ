# Crossfader, buses and groups

Each layer can be put on a bus, and layers can be put in groups. An independent crossfader mixes the two buses A and B. The decision and the alternatives are in [ADR 0078](adr/0078-ab-buses-groups-and-a-crossfader.md). The deck transition (one deck fades into the next) is a different thing and is unchanged: it stays in [MEDIA.md](MEDIA.md) and the deck settings.

Nothing is changed for a composition that does not use it. A layer is on the neutral bus and in no group by default, the old render path runs, no extra picture is allocated and no extra pass is drawn.

## What there is

| Part | Where | Values |
| --- | --- | --- |
| Bus of a layer | Layer window, Bus | Neutral (default), Bus A, Bus B |
| Group of a layer | Layer window, Group | No group (default), Group 1, Group 2 |
| Group | Master window, Groups | bus, opacity, blend mode, bypass and four effect slots of its own |
| Crossfader | Master window, Mixer, and the targets below | position 0 to 1 (default 0.5), curve, neutral layers under A and B |
| Monitor | Master window, Mixer, Monitor | small pictures of A, B and the mix |

A layer in a group has no bus of its own: the bus of the group applies and the Bus box of the layer is greyed out.

## How a frame is built

1. Every layer is rendered as before: clip, its own effect chain, its own feedback.
2. The layer is blended into the picture of its bus with its opacity and blend mode. A layer that is in a group is first blended into the picture of its group, in layer order.
3. When the layers of a group are done, the effect chain of the group runs on that picture, and the picture is blended into the bus of the group with the opacity and the blend mode of the group. A bypassed group, or a group with opacity 0, is skipped.
4. The mix is `A * gain A + B * gain B`, and the neutral picture lies over it (or under it, with the tick Neutral layers under A and B).
5. The master effect chain and the master level run on the mix, as before. Blackout works as before.

The picture of a bus is transparent where no layer drew. A layer on its own bus therefore looks the same as in the plain mix, including a layer with an opacity below 1.

The neutral bus is not touched by the crossfader. Use it for a logo or a lower third that must stay while the crossfader moves.

A blend mode acts inside the bus or the group of the layer. A layer with Multiply that is alone on a bus multiplies with an empty picture and adds nothing (the same as a Multiply layer at the bottom of the plain mix). Put such a layer in the same bus or group as the layers it should act on.

### The order of layers

Layers are drawn from 1 to 4. A group is drawn where its first layer is, and all its layers are drawn there together. With layers 1 and 3 in a group, the order is: layers 1 and 3 as the group, then layer 2. The buses A and B do not depend on the order across buses: the order only matters inside one bus.

## The crossfader

| Curve | Gain A | Gain B | Use |
| --- | --- | --- | --- |
| Linear (default) | 1 - x | x | the sum stays 1 |
| Constant power | cos(x pi/2) | sin(x pi/2) | no dip in the middle when A and B are different pictures |
| Both in the middle | min(1, 2 (1 - x)) | min(1, 2 x) | both are full in the middle, one fades out as the fader moves away |
| Hard cut | 1 below 0.5, else 0 | 0 below 0.5, else 1 | a switch at the middle |

The position and the curve are one setting of the composition and are the same in every deck. The groups belong to the deck: they are saved with the deck and come back when you switch to it.

### Targets for MIDI, OSC, the web interface, the timeline and the event graph

| Target | Kind | What it does |
| --- | --- | --- |
| `mixer/crossfader` | continuous | the position, 0 (A) to 1 (B) |
| `mixer/to-a` | trigger | position to 0 |
| `mixer/to-b` | trigger | position to 1 |

They are in the target list like every other target, so Settings, Control (learn and mapping), the OSC output, the API target list, the timeline and the event graph use them the same way. Position and curve move only through these targets or the Mixer section.

## The layer strip: faders M, A and V, steps, Auto Pilot and layer transitions

The strip left of the clip grid ([manual](manual/manual.en.md#layer-row)) does not add a second mixer: it puts the existing settings of a layer in one place and adds three things.

- **M, the layer fader.** `Layer::mix` (0 to 1, default 1) multiplies the opacity of the layer in the same place where the opacity of the layer is used for drawing (`computeEffectiveFor`), so a layer with M at 0 is not drawn at all, like opacity 0. For the sound of the layer it moves the strip gain of the clip audio mixer by `20 * log10(M)` dB (M at 0 is silent, at 1 nothing changes, the result stays between the limits of the strip). `Master::mix` does the same for the master level and the master gain. The A and V faders are the existing strip gain (`sound/layer/N/level`) and the existing opacity (`layer/N/opacity`); no setting was duplicated.
- **Previous and next clip.** `stepClipTarget` (`src/core/clip_transport.*`) uses the follow action code: an empty layer goes to the first (next) or the last (previous) filled cell, a playing layer to the next or previous filled cell in its row. Empty cells are skipped and the row wraps around: next from the last filled cell goes to the first one. A layer whose only filled cell is the playing one stays on it. The step starts the clip like a click, so the launch quantizer and the trigger mode apply.
- **Auto Pilot** in the menu sets `Layer::autopilot.kind` (Hold, Next, Previous, Random). It is the existing layer autopilot, with its time, repeats and seed.
- **Transition per layer.** `Layer::transitionType` and `Layer::transitionSeconds` (0 to 10 s, 0 is off and is the default). When the clip of a layer changes and the length is above 0, the engine blends the last picture of the layer (`fadeLast_`, captured at the end of the layer chain) into the new one with `Engine::mixPictures`, the same code as the deck transition, so a layer or a single cell can use every built-in, shipped, own or video transition ([SHADERS.md](SHADERS.md#your-own-transitions-v0650)). Transparent parts of both pictures stay transparent. The step logic is a pure function (`stepLayerFade` in `src/core/layer_fade.*`). Cost: two pictures of the size of the composition per layer that has a length above 0, allocated when the first change needs them and released 300 frames after the last fade (`Engine::layerFadeBytes()`). A layer with length 0 allocates nothing and runs no extra pass. The transition is part of the layer, not of the deck transition.

Further targets, kinds and ids (all in the target list like the crossfader ones):

| Target | Kind | What it does |
| --- | --- | --- |
| `layer/N/mix` | continuous | the M fader of a layer |
| `layer/N/bus-a`, `layer/N/bus-b` | toggle | the crossfader bus of the layer (on sets it, off sets Neutral when it was this bus) |
| `layer/N/previous`, `layer/N/next` | trigger | step to the previous or next clip |
| `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random` | toggle | the kind of the layer Auto Pilot (off sets Hold) |
| `layer/N/transition-time` | continuous | the length of the layer transition, 0 to 10 s over the range of the target |
| `master/mix` | continuous | the M fader of the composition |
| `master/stop` | trigger | stops the clip of every layer |

## Looks

A look (Window, Live, Looks) holds the values of all layers, all groups and the master at one moment: opacity and speed, colours, transforms and the values, switches and opacities of the effects. It holds no clips, no cells and no effect chains. `src/core/looks.*` captures and plans, `src/core/look_list.hpp` holds the list in the composition (at most 64), `src/core/look_json.*` writes it into the show.

- **Going there.** `planLook` compares the look with the show and lists what differs; `LookPlayer` moves the values in the time of the look, in seconds or beats, evenly or with a soft start and end. Switches and lists (bypass, blend mode, on and off) change in the middle, angles and hues take the shorter way.
- **What still fits.** Layers are found by their number, also after they were moved. Effects are found by their name in the same chain, also in another slot. Everything else is left out and named in the window.
- **The hand wins.** A value that changes from outside while the look runs is left alone from then on. A deck change ends the run and writes the final values into the deck that was left.
- **Parts.** Every look can leave out opacity, colours, positions, effects, groups, the master and single layers.
- **Blend.** Two looks can be picked for a fader; `planLookBlend` moves the values between them.
- **Undo.** A look that is called up by hand, MIDI, OSC or the keyboard is one step in Undo, whatever its time is. The timeline, cues and the event automation make no step, like every other automatic change.

| Target | Kind | What it does |
| --- | --- | --- |
| `look/1` to `look/64` | trigger | go to a look, by its place in the list |
| `look/next`, `look/previous` | trigger | go to the look after or before the last one |
| `look/blend` | continuous | the fader between the two looks of the blend |

In collaboration every person keeps their own looks; they are not part of the shared project.

The strip itself (collapsed, width, size, composition row) is a workspace setting stored in the layout file under `[NyrexLayerStrip][Strip]` (`Collapsed`, `Width`, `Scale`, `Composition`); the values of the layers (mix, transition, bus, Auto Pilot) are part of the composition.

## Routing sources

The sources of [OUTPUTS.md](OUTPUTS.md) work with buses and groups:

- A layer source is the picture of the layer after its own effects, before its bus. It also works for a layer that is hidden (opacity 0) or alone on a faded out bus.
- The layers-below source is the mix of everything drawn before the layer, with the gains of the crossfader. When a group starts below the layer and has a member above it, that member is part of the picture (the group is drawn together).
- The master source is the picture after the mix and the master effects.

## Cost and memory

The extra pictures (bus A, bus B and, only with a group, two group pictures) are allocated the first time a bus or a group is used and released 300 frames after the last use. The monitor adds three small pictures only while it is open.

Measured on Linux with software OpenGL (Mesa llvmpipe, 960 x 540, four layers with a gradient clip, 120 frames, 95th percentile of the frame time): plain 23.4 ms, two layers on A and two on B 29.7 ms (+6.4 ms), two groups of two layers 37.9 ms (+14.5 ms), with the monitor open 32.6 ms (+2.9 ms over the buses). These numbers are from a processor that draws every pixel, so they show the number of full screen passes, not the time on a graphics card. No graphics card was measured.

## Limits and what is not there

- Two groups, one level. A group cannot contain a group.
- No A/B assignment for decks. The deck transition and the crossfader are separate on purpose.
- A layer can be in one group only.
- The crossfader is global, not per deck.
- The network sync sends the crossfader position, because it is a control target, but not the bus of a layer, the group of a layer or the groups. A follower has to load the same show to have the same buses. A master and a follower on different versions around 0.84.0 only exchange the clock, because the list of control targets changed ([INTERFACES.md](INTERFACES.md)).
- The layers-below source is not exact when a group straddles the layer (see above).
- Transparent output (offline render with alpha) uses the same mix with a transparent background. It was not run in a test.

## Files

`src/core/mixer.*` (gains, names, units, limits), `src/render/engine.*` (the bus path, the mix pass, the monitor), `src/control/control_targets.*`, the Layer and Master panels in `src/app/ui_panels.cpp`, the preset keys in `src/core/preset.cpp`.

Preset keys, written only when they differ from the default: on a layer `mix`, `transition` and `transitionSeconds` (the type is only read when the length is above 0), on the master `mix`, on a layer `bus` (`a` or `b`) and `group` (1 or 2); in the document `groups` (two entries with `bus`, `opacity`, `blend`, `bypass`, `fx`) and `crossfader` (`position`, `curve`, `neutralBelow`); in a deck slot `groups`. A file without these keys loads as before, and a wrong value falls back to the default.

## What was tested

Automatic: `nvj_mixer_tests` (the gains of every curve, the names, the units of groups, the limits, the preset round trip, damaged and wrong typed values, decks and groups, and the control targets) and `NyrexVJ --mix-selftest` on the real engine (pixel checks for bus A and B alone and mixed along the whole travel, every curve, the neutral bus over and under, half transparent layers, add and subtract on a bus, a group with effects, opacity, blend and bypass, groups on A and B, the routing sources, the monitor, master level, blackout, the legacy deck transition with buses and groups, the release of the targets and a change of the resolution). `--mix-selftest 120` adds the frame times above. **Not tested:** a graphics card, a transparent offline render, 3D scene layers split over several buses, a real controller on the crossfader and the network sync with two computers.

The layer strip is covered by `nvj_layer_controls_tests` (the new targets and their state, the M fader on opacity and on the bus, Auto Pilot and the step target, the sound gain with M, the preset round trip with old files, the fade logic and the strip settings and layout), by the layer transition cases of `--mix-selftest` (a layer without a transition switches at once and holds no memory, halfway through a change both clips are visible, the two pictures exist while it runs, the new clip stands alone afterwards, a second change during a change, turning the transition off, the release of the pictures after 300 idle frames, another transition type, and an opaque layer above a fading layer stays on top) and by the checks of `--interface-uitest` (width, narrow strip, saving and loading in the layout, a layout without the section). **Not tested:** the strip on a real display and graphics card (the look and the cost of the transition pass were only seen with software OpenGL), a real MIDI controller learning the new targets, the new targets through a real OSC or web client, and a deck switch while a layer transition runs. The manual test M-LS-1 in [TESTING.md](TESTING.md) is open. The manual test M-MX-1 in [TESTING.md](TESTING.md) is open.
