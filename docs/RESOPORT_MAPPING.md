# ResoPort mapping: transform and clip transport

This page lists every field of a Resolume composition (`.avc`) that ResoPort reads for the transform of a composition, layer group, layer or clip and for the transport of a clip, what it becomes in NyrexVJ and how sure that is. The table is the program: it is printed from `src/core/resoport_mapping.cpp`, and `nvj_resoport_fields_tests` fails when a row here differs from a row in the code, when a row names a field that does not stand in the real file it cites, or when a row that claims "no field in the files" is contradicted by the files.

It belongs to [ADR 0107](adr/0107-resoport-transform-and-transport-mapping-and-a-complete-undo.md) and extends [RESOPORT.md](RESOPORT.md). Effects other than the transform and the automation of values are not part of this page.

**What this page does not claim.** Everything here was read from two real files: one saved by Arena 7.22.4 and one made by a script that names 7.29.0 in its header (see `tests/data/resoport/README.md`). Neither file comes with a picture of what Resolume showed, so no value in them can be compared with a rendered result. That is why nothing about the transform is "exact".

## How to read the table
- **Scope.** Where the field occurs: the composition, a layer group, a layer or a clip. The transform of a composition, group and layer is applied to all 16 decks, because in the file these belong to the composition and not to a deck. The transform of a clip is applied to the cell the clip is placed in.
- **XML name and path.** The `name` attribute of the element and where the element sits. `[X]` after a tag names the `type` or `name` it must have.
- **Evidence.** `7.22.4:40` is line 40 of `arena-7.22.4-groups-transform-text.avc`, where the element stands. The test opens the file, takes that line and checks that it holds the tag of the path and the XML name. `none` means that neither real file has a field for it in the place where it would be.
- **Accuracy.** `exact`: the value means the same in NyrexVJ and that was verified. `approximate`: the unit is known but what it is measured against is not, so the value is only taken over when you ask for it (below). `not supported`: the meaning is not verified, nothing is taken over, and the value is listed in the report.

## The table
<!-- mapping:begin -->
| Id | Scope | XML name | XML path | Unit | NyrexVJ target | Accuracy | Evidence | Note |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `transform.position_x` | composition, layer group, layer, clip | `Position X` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | px | Transform::x = value / width of the Resolume composition | approximate | 7.22.4:40 | the unit is pixels, but the length it is measured against is not verified; taken over only when the option for approximate values is on and Position Y, rotation and anchor of the same transform are not set |
| `transform.position_y` | composition, layer group, layer, clip | `Position Y` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | px | Transform::y | not supported | 7.22.4:43 | the direction is not verified (NyrexVJ moves up for a positive value), and a wrong sign looks right in a short test |
| `transform.scale` | composition, layer group, layer, clip | `Scale` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | percent | Transform::scaleX and scaleY = value / 100 | approximate | 7.22.4:441 | 100 is the default; what the scale is measured against (autosize, fit) is not verified; values outside 5 to 800 are clamped; taken over only when the option for approximate values is on and Position Y, rotation and anchor of the same transform are not set |
| `transform.rotation_z` | composition, layer group, layer, clip | `Rotation Z` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | unverified | Transform::rotation | not supported | 7.22.4:67 | the unit and the direction of the turn are not verified |
| `transform.anchor_x` | composition, layer group, layer, clip | `Anchor X` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | px | Transform::anchorX | not supported | 7.22.4:46 | the anchor model is not verified; in the files the anchor often equals minus the position |
| `transform.anchor_y` | composition, layer group, layer, clip | `Anchor Y` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | px | Transform::anchorY | not supported | 7.22.4:49 | the anchor model is not verified; in the files the anchor often equals minus the position |
| `transform.anchor_z` | composition, layer group, layer, clip | `Anchor Z` | RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange | px | - | not supported | 7.22.4:52 | NyrexVJ draws in two dimensions, there is nothing to put it into |
| `transform.inserted` | composition, layer group, layer, clip | `dwType` | RenderPassChain/RenderPass[DryWetEffect]/RenderPass[TransformEffect] | - | an effect slot of type Transform | not supported | 7.22.4:59 | a transform that was inserted into the effect list is an effect, not the transform of the clip or layer; it is counted and listed and never added to the built-in one |
| `transform.fit` | clip | (none in the files) | - | - | Transform::fit | not supported | none | the transform in the files holds no fit setting |
| `transport.type` | clip | `TransportType` | Clip/Params/ParamChoice | choice | - | not supported | 7.22.4:395 | the values 0 and 1 occur and the choices are not stored (storeChoices=0), so what they mean is not known; the transport mode of NyrexVJ is a different thing |
| `transport.start_stop` | clip | `startStop` | Clip/Transport/Params/ParamRange[Position]/ValueRange | position axis | ClipPlayback::in and out in seconds | not supported | 7.22.4:592 | the axis is not in seconds, converting it needs the length of the medium, which the import does not read, and only one clip in the files has it |
| `transport.range` | clip | `minMax` | Clip/Transport/Params/ParamRange[Position]/ValueRange | position axis | - | not supported | 7.22.4:411 | the range of the position axis, it only says what start and stop are measured against |
| `transport.tempo_synced` | clip | `TempoSynced` | Clip/Transport/Params/ParamRange[Position]/PhaseSourceTransportTimeline/Params/Param | on or off | ClipPlayback::syncBeats | not supported | 7.22.4:407 | one clip in the files has it and the number of beats that goes with it is not verified |
| `transport.duration_scalable` | clip | `DurationIsScalable` | Clip/Transport/Params/ParamRange[Position]/PhaseSourceTransportTimeline/Params/Param | on or off | - | not supported | 7.22.4:406 | NyrexVJ has no setting that ties the duration to the in and out points |
| `transport.loop` | clip | (none in the files) | - | - | ClipPlayback::loop | not supported | none | the transport of a clip holds no loop mode; a PlayMode in the files belongs to the animation of a parameter |
| `transport.speed` | clip | (none in the files) | - | - | ClipPlayback::speed | not supported | none | the transport of a clip holds no speed; the only Speed in the files is a parameter of the composition |
| `transport.reverse` | clip | (none in the files) | - | - | a negative ClipPlayback::speed | not supported | none | the transport of a clip holds no direction; a Reverse in the files belongs to the animation of a parameter |
| `transport.quantize` | clip | (none in the files) | - | - | ClipTransport::quantize | not supported | none | the clip in the files holds no launch quantize setting |
| `transport.trigger` | clip | (none in the files) | - | - | ClipTransport::mode | not supported | none | the clip holds no trigger setting; a Trigger in the files belongs to the animation settings of a source |
| `clip.opacity` | clip | (none in the files) | - | - | - | not supported | none | the clip holds no opacity value, only the flags RScale, GScale, BScale and AScale of type BOOL, and NyrexVJ has no opacity per clip |
| `clip.blend` | clip | (none in the files) | - | - | - | not supported | none | the blend mixer of a clip holds only an id and no mode, and NyrexVJ has no blend mode per clip |
| `mixer.opacity` | layer group, layer | `Opacity` | VideoTrack/ChoosableMixer[Blend]/RenderPass/Params/ParamRange | 0 to 1 | Layer::opacity, LayerGroup::opacity | exact | 7.22.4:301 | read before this table existed and kept as it is |
| `mixer.blend` | layer group, layer | `Blend` | VideoTrack/ChoosableMixer/RenderPass@type | name | Layer::blend, LayerGroup::blend | approximate | 7.22.4:265 | Alpha and Add are the only two blend mixers in the real files and are exact; the 14 spellings NyrexVJ knows besides them (and the names Normal and Over) are taken over by their name only and are approximate, see the table of blend modes in RESOPORT_EVIDENCE.md; any other name is listed and uses Normal |
<!-- mapping:end -->

The two `mixer.*` rows are not new: the opacity and the blend mode of layers and layer groups were read before this table existed (ADR 0094). They are listed so the page shows everything that is read from the real files for placing and mixing a picture. Since 0.111.0 `mixer.blend` is `approximate`: of the 16 spellings that ResoPort accepts only Alpha and Add stand in a real file, and the table with the evidence for each is in [RESOPORT_EVIDENCE.md](RESOPORT_EVIDENCE.md). The import did not change.

## What happens to a value
1. **Which transform.** The transform of a clip, layer, group or composition is the render pass `TransformEffect` that sits directly in the `RenderPassChain` of its owner. Only the first such pass of an owner is read. A transform that was **inserted into the effect list** (a `DryWetEffect` wrapper around a `TransformEffect` with `dwType="Effect"`) is an effect: it is counted, listed with its number of passes and never added to the built-in one. Reading it as the transform would put a value on the wrong object.
2. **Neutral values.** A value equal to the default stored in the file is not listed. It is counted ("neutral" in the report).
3. **Animated values.** A value with anything other than a static phase source is animated. It is listed and not taken over, because animations are not imported.
4. **Numbers that are not numbers.** A `value` that does not parse is listed as invalid with its text cut to 40 characters and the default is kept. The same holds for a start and stop that do not parse.
5. **Owners that are not in the composition.** NyrexVJ has 4 layers, 2 layer groups and a grid of 8 columns. A layer, group or clip that is not in the imported composition has its values listed and marked "left out with its owner". They are counted separately from values that were not taken over.
6. **Not supported rows.** Listed with their value and the reason of the table. Nothing is written into the composition.
7. **Limits.** At most 16,384 owners with values and 8,192 listed values per report; the total is counted and the report says how many are listed.

## The option for approximate values
The import dialog has the option **Also take over values that are only approximate (position, scale, text clips)** (off by default; it is not remembered). On this page it decides about the two `approximate` rows and nothing else. Since 0.121.0 it also turns text generators into text clips, see [RESOPORT_AUTOMATION.md](RESOPORT_AUTOMATION.md).

With the option off, no transform value of the file is written into the composition. With it on:
- **Position X** becomes `x = value / width of the Resolume composition`, limited to plus or minus 200 percent of the picture, the most NyrexVJ allows.
- **Scale** becomes `scale = value / 100` on both axes, limited to 0.05 to 8. A scale of zero or below is not taken over.
- **Blocked.** The values of one transform are taken over only when its Position Y, rotation and anchors are all at their default. A transform with a position and an anchor, or a rotation, would not look the same in NyrexVJ even with a correct Position X, because the meaning of those three is not verified. The report says so for every value it holds back.
- Every taken value is written to the report with the number that was put in, and a clamped value says that it was clamped.

Both real files contain no transform for which the option takes anything over: in the 7.22.4 file every owner with a Position X or a Scale also has a Position Y, an anchor or a rotation, and the 7.29.0 file has no values. The apply path is tested with files made for the test (labelled as such in the test), not with real files.

## What the real files contain
- **7.22.4:** 17 transform passes. 13 are built in, 4 are inserted into an effect list. 11 of the built-in passes have values; 2 have none. 54 values are listed, 7 more equal their default. Clips carry the `TransportType` choice (8 clips; 1 has a value other than 0), the position axis with its `minMax` (8 clips) and `startStop` (1 clip differs from the full range), and `TempoSynced` and `DurationIsScalable` (1 clip each).
- **7.29.0:** 14 transform passes, all built in, none with a value. No clip transport values.
- **Seen and not mapped.** Under a clip's transport the files also hold `Max Distance`, `Beats_d` and `DurationSource`, and at the composition `Speed`. They are not read as typed values and appear in the list of paths that were not read. The names `Reverse`, `Trigger` and `PlayMode` do occur in the 7.22.4 file, but in the animation of a parameter of a source or an effect, not in the transport of a clip, so they are not claimed as clip fields.
- **No field for** loop, speed, reverse, quantize, trigger and fit of a clip, nor for the opacity or the blend mode of a clip. The report names them in the section "No field in the files" so they are visibly not forgotten.

## What would make a row exact
A composition saved by Resolume with a known transform on a known composition size, together with a screenshot or an exported frame of what Resolume showed. With a few of those the direction of Position Y, the turn of the rotation, the anchor model and the length the position and scale are measured against can be read from facts. Until then the rows stay as they are. The manual test `M-RP-8` in `tests/hardware/matrix.json` describes how to produce them.

## Changing the table
A row is added or changed in `src/core/resoport_mapping.cpp` only with a line in one of the two real files as evidence, then this page is regenerated from the code (the test prints the expected rows when they differ). A field that is in no real file is not added: it gets a row with the evidence `none`, which keeps it out of the reader. Accuracy `exact` or `approximate` needs the evidence of a real file and, for `exact`, a comparison with a picture from Resolume.
