# Transform and Slice Transform

Every part of the picture can be moved, scaled and turned: a clip, a layer, a group and the master. The same transform is also an effect that can be put anywhere in an effect chain, and a second effect, Slice Transform, places the picture into a slice of an output. The decision and the alternatives are in [ADR 0079](adr/0079-transform-and-slice-transform.md).

Nothing is changed for a composition that does not use it. All values start at their neutral setting, no extra pass is drawn and the picture is the one of 0.84.0.

## What there is

| Part | Where | Order |
| --- | --- | --- |
| Clip transform | Clip window, Clip transform. One per cell, so a clip in cell 3 keeps its own | first |
| Layer transform | Layer window, Transform (below the effects, but it acts before them) | after the clip transform and the clip effects, before the effects of the layer |
| Group transform | Master window, Groups, the group, Transform | before the effects of the group |
| Master transform | Master window, Transform (below the effects, but it acts before them) | after the layers are mixed, before the master effects |
| Transform effect | any effect slot, Transform | where the slot is |
| Slice Transform effect | any effect slot, Slice Transform | where the slot is |
| Smooth Transform effect | any effect slot, Smooth Transform | where the slot is |
| Gizmo | Preview window, the box next to the label | edits the clip transform or the layer transform of the selected layer |

## The values

| Value | Range | Neutral |
| --- | --- | --- |
| Position X, Y | -200 to 200 percent of the picture, positive Y moves up | 0 |
| Scale X, Y | 0.05 to 8 (with Link scale both change by the same factor, so their ratio stays) | 1 |
| Rotation | -360 to 360 degrees, counter-clockwise | 0 |
| Rotation X, Y | -360 to 360 degrees, tilts the picture in perspective | 0 |
| Anchor X, Y | 0 to 1 across the picture, the point the picture turns and scales around | 0.5 |
| Fit mode | Fit, Fill, Stretch, Original size (clip transform and Slice Transform only) | Fit |

Values outside the range are clamped. A scale of 0 or below is clamped to 0.05, so a picture is never mirrored or lost by a typo. A right-click on a slider resets it, Reset transform resets all values of the section.

An anchor alone does not move the picture. It only changes the point that rotation and scale work around, and the point where Position X and Y are measured from stays the middle of the picture area.

## Moving the values live

Position, scale and rotation of the playing clip, of each layer, of each group and of the master are controls. MIDI, OSC, DMX, the web interface, dashboard knobs, rules, the timeline and the Animations window reach them like every other control.

| Control id | What |
| --- | --- |
| `layer/N/transform/PART` | the layer |
| `layer/N/clip-transform/PART` | the clip that plays on the layer |
| `group/G/transform/PART` | the group |
| `master/transform/PART` | the master |
| `selected/transform/PART`, `selected-clip/transform/PART` | the selected layer and the selected clip |

`PART` is `x`, `y`, `scale`, `scale-x`, `scale-y`, `rotation`, `rotation-x` or `rotation-y`.

A control runs from 0 to 1 and its middle is the neutral value:

| Part | 0 | 0.5 | 1 |
| --- | --- | --- | --- |
| Position | -100 percent | 0 | 100 percent |
| Scale | 1/8 | 1 | 8 (equal steps are equal factors) |
| Rotation | -180 degrees | 0 | 180 degrees |

**Scale** is the size of both sides together, the square root of Scale X times Scale Y. It changes both by the same factor, so a stretched picture keeps its shape. A MIDI knob has no exact middle, so the value 64 counts as the middle for these controls.

**One rule for the hand set value and the animated value.** There is one value per control. The slider, the gizmo, MIDI, OSC, DMX, the dashboard, the timeline and the Animations window all write this one value, and the last one that writes wins. The slider shows what is written. A value outside of the range of a control (for example a position of 150 percent set with the slider) stays until something writes another value to the control. Two things only change the picture and never the value: the **audio reaction** of an effect slot adds to it, and an **animation** of an effect slot takes its place while it runs.

`layer/N/scale` from earlier versions is a control of its own (the zoom of the layer) and works as before, also in old mappings.

## The transform effects

The Transform effect has a slider for each of the eight parts above, in this order: Position X, Position Y, Scale, Rotation, Scale X, Scale Y, Rotation X, Rotation Y. They are the parameters 1 to 8 of the slot, so `layer/N/fx/S/param/P` (and the ids of the group and master slots) moves them. In Smooth Transform the first parameter is Glide and the parts follow as 2 to 9. Reaction, animation, opacity and blend work as in every other effect: with less than full opacity the moved picture is mixed with the picture before the effect.

Until 0.136.0 the four parameters of the Transform effect did nothing, and neither did opacity, blend, reaction and animation. A slot from such a file keeps its look: these fields are ignored when the slot does not carry the mark `"live": true`, which newer versions write.

## Fit, Fill, Stretch and Original size

The fit mode of a clip transform decides how a picture file, a video, a Spout, NDI or capture input fits into the output before any other value is applied.

- **Fit** keeps the whole picture and leaves bars (this is how it always worked).
- **Fill** covers the whole output and crops what does not fit.
- **Stretch** ignores the aspect ratio.
- **Original size** shows the pixels one to one, so a small picture is small.

Shader clips, generators and 3D scenes are drawn at the size of the output, so the four modes look the same for them. The mode does not cost an extra pass, it changes how the clip is drawn.

## Slice Transform

A slice is a part of the picture that an output shows. Slice Transform puts the whole picture of its place in the chain into the rectangle of one slice. Choose the slice in the effect: it is listed as Output 1 / Slice 2. All 16 slices of an output can be chosen. Fit mode works as above, with the slice as the area. The mask of the slice cuts the result. Everything outside the slice and the mask is transparent, so the next slice transform in the chain or the layers above still work.

The effect remembers the slice by a stable number, not by its place in the list. The numbers are stored with the outputs. They stay when a slice is moved, resized, renamed, masked or reordered, and a slice that is removed does not give its number to the next one. Files from earlier versions get numbers when they are loaded. If the slice of an effect is removed, the effect shows a warning and lets the picture pass unchanged. The link is kept in the preset, so the effect works again when a slice with the same number is back (for example by loading the same output setup).

The change of a slice is used in the next frame: moving the slice rectangle in the output window or editing its mask moves the picture with it, without touching the effect.

Several slices: put one Slice Transform on each layer, each with its own slice, to feed several surfaces with different layers. Two Slice Transform effects in one chain run one after the other and the second works on the result of the first.

A mask is drawn on the output, the effect works in the picture. `maskOverInput` (`src/core/slice_mask.*`) therefore carries the mask back through the corners, the warp, the mirror switches and the turned picture area, so it lies on the same part of the picture as on the screen. It is made again only when the slice, its mask or the picture size changes.

The mask is applied once in the effect and once again in the output window. A soft edge (feather) therefore looks a little tighter than the mask alone.

## Smooth Transform

Smooth Transform is the Transform effect with a delay: it takes the same values (position, scale, rotation, anchor) but the picture glides to them instead of jumping. The decision is in [ADR 0119](adr/0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md).

- **Glide** is the first slider of the effect, the values follow below it. It is a half life: the time the picture needs to cover half of the remaining way to the values. The slider runs from 0 to 1 and the half life is 4 seconds times the square of it, so 0 follows at once, 0.25 is 0.25 seconds, 0.5 is 1 second and 1 is 4 seconds.
- **Frame rate.** Every frame the picture moves by `1 - 2^(-seconds / half life)` of the remaining way, with the seconds of that frame (the same frame time that the feedback effects use). After one half life it is half way at 30, 60 or 144 frames per second. Position X, Y and the three rotations move in a straight line, scale X and Y in the logarithm, so a scale grows and shrinks by equal ratios and never passes through zero. Anchor and fit mode follow at once.
- **Where the values come from.** The values of the effect, set by hand, by a control, by its animation or its audio reaction. Nothing is smoothed for the transform of a clip, layer, group or master.
- **State.** One state per effect slot of a layer, a group or the master, kept by the engine and not saved. It starts at the values the first time the effect draws, so the first picture is never a glide from nowhere. It starts again at the values after Reset feedback and after the effect was bypassed or the slot was not drawn for more than 12 frames.
- **Pause and freeze.** While the show is paused the frame time is 0 and the picture holds, except with Glide 0. Freeze feedback does not stop it, because it holds no picture.
- **Resolution.** A change of the output resolution keeps the state: the glide goes on with the new size.
- **Neutral values** draw no pass, as with Transform: the effect costs nothing when the values are at neutral and the state has settled there.
- **Old versions.** A file with Smooth Transform opened in an older version shows "Unknown effect" and an empty slot (KI-6).

## The gizmo

The box next to the label in the Preview window switches the gizmo off, to the clip transform or to the layer transform of the selected layer. In the picture:

- Drag inside the frame to move.
- Drag a corner to scale, the layer keeps its proportions.
- Drag the round handle above the frame to turn. Shift snaps to steps of 15 degrees.
- Drag the green circle to move the anchor. The picture stays where it is.
- Double-click inside the frame to reset the transform.

With the clip transform, the frame includes the layer transform, so you see where the clip really is.

## What it costs

A transform that is not neutral is one full screen pass. A layer with a clip transform and a layer transform runs two. Neutral values draw nothing, and an effect with neutral values is skipped. The numbers measured are in [ADR 0079](adr/0079-transform-and-slice-transform.md) and in `--transform-selftest 60`.

## Files

- Presets and decks write the values only when they are not neutral, so files of compositions without transforms are unchanged. Older files load as before.
- The outputs write `sliceId` for the first slice, a `nextSliceId` counter and an `id` for every other slice, but only when the numbers differ from the plain order (first slice 1, the others 2, 3, and so on). Files without changed numbering stay as they were; a missing number is filled in when the file is loaded.
- A Slice Transform effect is written with its output number and slice number.
- A Smooth Transform effect is written like a Transform effect: the parameters (Glide is the first) and the transform values when they differ from neutral. The smoothing state is not written.
- All three transform effects write `"live": true`. A slot without it comes from 0.136.0 or older, see above.

## What is not there

- No controls for the anchor and the fit mode. They are set by hand.
- No audio reaction for the transform of a clip, layer, group or master itself. Use the Animations window, or put a Transform effect into the slot and use its reaction.
- No gizmo for groups, the master or slices. Use the sliders.
- The picture is sampled with a plain bilinear filter. A strong reduction (a scale far below 0.5) can look a little rough because no smaller copies of the picture are made.
- The Unreal and other plugins do not see the values.
- The network sync between two computers does not carry the controls of layer, clip, group and master transforms. It carries the first four controls of a transform effect in the slots 1 to 4, as for every effect.
- Smooth Transform has no glide time per value (position, scale and rotation share one) and no glide for clip, layer, group or master transforms.

## Testing

Automatic: `nvj_transform_tests` (the mapping and its inverse, clamping, the four fit modes, the anchor, JSON and preset round trips with damaged values, slice numbers for new, copied, removed and old files, the effects in the library, the range and the middle of every control, a scale that keeps the ratio, old effect slots that keep their look), `nvj_control_tests` (the control ids, the middle of a MIDI knob, the controls of shader clips) and `NyrexVJ --transform-selftest` on the real engine (pixel checks for position, scale, rotation and the anchor, alpha over a layer below, the order clip, layer, effect, group and master, the four fit modes on a picture file, slice transforms with the fit modes, a moved slice, rows counted from the top, a mask that changes, a missing number, the same number on another output, two layers in two slices, two slices in one chain, save and reload, the preview, release of mask pictures, a change of the resolution, the controls, opacity, animation and reaction of the Transform effect, and the controls of layer, clip, group and master). `--transform-selftest 60` adds the frame times. **Not tested:** a graphics card, a transparent offline render with transforms, a video clip (only a picture file was tested), 3D scene layers, the gizmo with a real mouse, a real MIDI controller on the controls and a projector with a real slice setup. The manual tests M-TS-1 and M-TS-2 in [TESTING.md](TESTING.md) are open.
