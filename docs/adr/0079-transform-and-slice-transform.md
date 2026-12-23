# ADR 0079: Transform per scope, Transform as an effect and Slice Transform

- **Status:** Accepted for a transform (position, scale, rotation, anchor, fit mode) on a clip cell, a layer, a group and the master, the monitor gizmo for the clip and the layer, Transform and Slice Transform as effects, and stable numbers for output slices. **Not built:** control ids and audio reaction for the values, a gizmo for groups, the master and slices, smaller copies of the picture (mipmaps) for strong reductions.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [TRANSFORM.md](../TRANSFORM.md), [OUTPUTS.md](../OUTPUTS.md), [MIXER.md](../MIXER.md), [MEDIA.md](../MEDIA.md), [TESTING.md](../TESTING.md), [PERFORMANCE.md](../PERFORMANCE.md), [ADR 0078](0078-ab-buses-groups-and-a-crossfader.md) (state at the start of this work)
- **Issue:** [#190](https://github.com/MarlonXDev/NyrexVJ/issues/190)

## Context
- State at main `097da06` (0.82.0) plus the open pull requests #187 (0.83.0) and #189 (0.84.0), as an inventory:
  - **VORHANDEN:** the output windows warp a slice of the picture (corners, a grid warp, edge blending, a mask, a colour per slice); every output has a primary slice and extra slices, each with a rectangle of the picture it shows. A layer has a zoom (`Layer::scale`, 0.25 to 4) with a control target and a modulation target. Media, Spout, NDI and capture clips are always fitted into the output with bars (Fit). Effects have four normalized parameters.
  - **TEILWEISE:** a slice is found by its place in the list of its output. Nothing stores which slice an effect or a preset means, and nothing changes when a slice is removed.
  - **NICHT GEFUNDEN:** a position, a rotation and an anchor for a clip, a layer, a group or the master; the fit modes Fill, Stretch and Original size; a monitor gizmo; Transform as an effect; a way to put a picture into a slice; stable slice numbers.
  - **NICHT VERIFIZIERT:** the cost on a real graphics card; a transparent offline render with transforms; a video clip with the fit modes; the gizmo with a real mouse; a real projector setup with slices.
- The prompt asks to add only what is missing and not to build a second output engine. The warp, the blend and the mask of the output windows are therefore left alone, and Slice Transform works on the picture before the output.

### Function matrix (before and after)

| Function | Before (0.84.0) | After (0.85.0) | Code |
| --- | --- | --- | --- |
| Clip transform | none, Fit only | per cell: position, scale, rotation, anchor, fit mode | `Layer::clipTransform`, `drawLayerSource` |
| Layer transform | zoom only | position, scale, rotation, anchor | `Layer::transform` |
| Group and master transform | none | same values | `LayerGroup::transform`, `Master::transform` |
| Transform as an effect | none | effect slot "Transform", anywhere in a chain | `EffectDef::transformKind`, `runChain` |
| Slice Transform | none | effect slot "Slice Transform", picture placed into a slice with a fit mode and the mask | `Engine::applySliceTransform` |
| Slice numbers | place in the list | stable numbers, stored with the outputs | `OutputSlice::id`, `OutputSpec::nextSliceId` |
| Live update of a slice | n/a | the effect looks the slice up every frame | `Engine::setSlices`, `App::syncSlices` |
| Gizmo | none | move, scale, turn, anchor in the Preview window | `App::drawTransformGizmo` |
| Neutral values | n/a | no pass, no allocation, same picture as before | `transformIsIdentity` |

## Decision
1. **One transform type.** `Transform {x, y, scaleX, scaleY, rotation, anchorX, anchorY, fit}` in `core/transform.*` with the mapping from the picture to the output and back as plain functions that the tests and the gizmo use. Position is a share of the area (y up), the anchor is a point in the source picture. The mapping is `p = origin + R S (uv - anchor) size`, where `origin` is the middle of the area plus the offset of the anchor plus the position, so an anchor alone never moves the picture. Values are clamped on use and on load, a scale is never below 0.05.
2. **One pass.** A transform that is not neutral draws one full screen pass with a small shader that samples the source through the inverse mapping, with a one pixel soft edge, premultiplied output and an optional mask. The generic effect footer forces alpha to 1 for opaque pixels, so transparency needs this pass of its own and the transform effects are special cased in `runChain` instead of being a normal GLSL effect. The two ping-pong targets of the chain are used as before.
3. **Order.** Clip transform, layer transform, effect chain of the layer. Group transform, effect chain of the group. Master transform, master effect chain. A Transform effect acts where its slot is. This follows the order a person would expect when moving a picture and then colouring it, and a feedback effect after a transform sees the moved picture.
4. **Fit modes are a way of drawing.** For media, Spout, NDI and capture clips the fit mode changes the size of the quad that is drawn (`fitVector`), so Fill, Stretch and Original size cost nothing extra. Fit gives the same numbers as before, so existing shows look the same.
5. **Slice numbers.** `OutputSlice::id`, `OutputSpec::sliceId` for the primary slice (1) and a counter `nextSliceId`. New and copied slices take the counter, removing a slice never reuses a number, loading an older file assigns numbers, and a number that is zero or twice is replaced. The numbers are written with the outputs and are not part of the mapping, so editing a mapping never changes them.
6. **Slice Transform.** The effect stores the output number and the slice number. Each frame the engine looks them up in a list that the app hands over (`setSlices`, only when the outputs changed). The picture is fitted into the rectangle of the slice (`OutputMapping::slice`, rows from the top) with the fit mode of the effect and cut by the mask of the slice (`buildMaskImage`, one small texture per slice, released after 300 unused frames). A slice that is not found lets the picture pass and draws nothing. The effect does not know the warp of the output, which stays the job of the output window.
7. **Files.** Values are written only when they are not neutral, so presets, decks and shows without transforms get no new keys. Damaged values are clamped or ignored, a Slice Transform keeps its numbers when the slice is missing.
8. **Gizmo.** One frame, four handles, the anchor and a rotation handle, drawn on the picture in the Preview window with the layer transform included for the clip, edits the clip transform or the layer transform. It uses the same functions as the renderer, so the frame is where the picture is.

## Alternatives considered
- **Use the four normalized parameters of an effect.** Seven values and a fit mode do not fit, and a scale of 0.05 to 8 needs a curve. The effect slot has its own `Transform` instead.
- **One pass for clip and layer transform.** It would save a pass, but the clip transform crops what leaves the picture before the layer transform acts, so the result would differ when the clip is enlarged. They stay two passes.
- **Transform in the blend of the layer** (a vertex transform of the quad that is blended). It saves a pass but the effect chain of the layer would then see an untransformed picture, a Transform effect could not sit between two effects, and a transform inside a group or on the master would need a quad as well. Not done.
- **A slice found by its place in the list or by its name.** Both change when the list is edited. A number that never changes is what the effect needs.
- **Slice Transform with the warp of the output.** It would need the corners and the grid of the output in the render, which means a second output engine. Not done.
- **A transform for the whole `Layer::scale`.** The old zoom has a control target and a modulation target in presets and in controllers, so it stays, and the new scale is a second one. Merging them would break files.

## Measured
All values come from a shared machine with two processor cores, software OpenGL (Mesa llvmpipe), 960 x 540, 60 frames, four layers of a gradient clip at opacity 0.9. They show the number of full screen passes, not the time on a graphics card, and they vary by a few milliseconds from run to run.
- `nvj_transform_tests`: 134 checks, 0 failed, also with a stack of 1 MB.
- `NyrexVJ --transform-selftest 60`: 102 checks on the real engine, 0 failed. Frame times, mean and 95th percentile (99th in brackets): plain 19.8 and 20.9 ms (21.8); a layer transform on all four layers 30.1 and 33.9 ms (36.0), which is 4 passes and about 3.2 ms for each; a clip transform and a layer transform on all four layers 40.8 and 45.9 ms (48.1), 8 passes and about 3.1 ms for each; plus a master transform 45.0 and 49.0 ms (57.6); a Slice Transform on all four layers 32.4 and 40.4 ms (44.1); the same with a mask on one of them 30.9 and 33.7 ms (35.8). The last two differ by the noise of the machine, the mask is not free but it is one cached texture. Neutral values: 0 passes per frame.
- The interface test: 190 checks, 0 failed, among them the Layer, Clip and Master windows with the Transform sections, the Preview window with the gizmo, and a Slice Transform effect that points to a missing slice.
- ctest: all 88 tests pass, among them the frozen compatibility files. With a stack of 1 MB (`ulimit -s 1024`, the Windows default) all of them pass.

## Not tested
A real graphics card (the numbers above are from a processor that draws every pixel), a transparent offline render with transforms, a video clip (the fit modes were tested with a picture file), 3D scene layers, the gizmo with a real mouse and touch, and a projector setup with real slices, masks and edge blending. The manual test M-TS-1 in [TESTING.md](TESTING.md) is open.

## Consequences
- No change of behaviour for existing presets, decks, shows or outputs: all values are neutral, then no pass runs and the picture is that of 0.84.0.
- `Composition` grew by about 37 KB to 146 KB (a transform for 8 cells of each layer, the layers, the groups, the master and each effect slot, most of it in the 16 deck copies). Two places that built a whole `Composition` on the stack (loading a preset and applying a shared project) now allocate it on the heap, because a default stack of 1 MB is no longer enough for that. The output settings write the slice counter and the slice numbers only when they differ from the plain order 1, 2, 3, so files with untouched numbering stay identical; older programs ignore the keys.
- A new effect type with its own code path in `runChain` (`transformKind`). Code that lists effects shows Transform and Slice Transform with four parameters that do nothing, so lists of effects with parameters (a controller page, OSC) see them as effects without a reaction. This is why the values have no control ids yet. **Since 0.137.0** the values are the parameters of these effects and have control ids, and opacity, blend, animation and reaction of the slot work, see [TRANSFORM.md](../TRANSFORM.md).
- The Unreal plugin and the network sync do not know the values.

## Open questions
1. **Control and sound.** Should the position, scale and rotation be control targets and modulation targets? It needs ids for each scope (clip, layer, group, master) and a decision about which scope a controller page means.
2. **The old zoom.** `Layer::scale` and the new scale do the same for a layer. The maintainer may want to merge them in a later file version.
3. **Reduction.** A scale far below 0.5 aliases. Mipmaps for every layer picture cost memory and a pass; a smaller copy only on demand would be cheaper.
4. **Gizmo.** Groups, the master and slices have no gizmo. A gizmo in the output window for slices would match how a projector is set up.
5. **The mask twice.** The mask is applied in the effect and again in the output window, so a feather is tighter than set. Drawing the effect without the mask of a slice that has one would lose the cut for later effects.
6. **The warp.** Slice Transform fits the picture into the rectangle of the slice, and the output then warps it. If the picture should follow the corners of the output as well, the warp has to move into the render.
7. **Real hardware.** The cost of a pass and the gizmo on a real card and with touch.
