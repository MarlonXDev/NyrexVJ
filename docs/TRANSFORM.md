# Transform and Slice Transform

Every part of the picture can be moved, scaled and turned: a clip, a layer, a group and the master. The same transform is also an effect that can be put anywhere in an effect chain, and a second effect, Slice Transform, places the picture into a slice of an output. The decision and the alternatives are in [ADR 0079](adr/0079-transform-and-slice-transform.md).

Nothing is changed for a composition that does not use it. All values start at their neutral setting, no extra pass is drawn and the picture is the one of 0.84.0.

## What there is

| Part | Where | Order |
| --- | --- | --- |
| Clip transform | Clip window, Clip transform. One per cell, so a clip in cell 3 keeps its own | first |
| Layer transform | Layer window, Transform (below the effects, but it acts before them) | after the clip transform, before the effects of the layer |
| Group transform | Master window, Groups, the group, Transform | before the effects of the group |
| Master transform | Master window, Transform (below the effects, but it acts before them) | after the layers are mixed, before the master effects |
| Transform effect | any effect slot, Transform | where the slot is |
| Slice Transform effect | any effect slot, Slice Transform | where the slot is |
| Gizmo | Preview window, the box next to the label | edits the clip transform or the layer transform of the selected layer |

## The values

| Value | Range | Neutral |
| --- | --- | --- |
| Position X, Y | -200 to 200 percent of the picture, positive Y moves up | 0 |
| Scale X, Y | 0.05 to 8 (Link scale keeps them equal) | 1 |
| Rotation | -360 to 360 degrees, counter-clockwise | 0 |
| Anchor X, Y | 0 to 1 across the picture, the point the picture turns and scales around | 0.5 |
| Fit mode | Fit, Fill, Stretch, Original size (clip transform and Slice Transform only) | Fit |

Values outside the range are clamped. A scale of 0 or below is clamped to 0.05, so a picture is never mirrored or lost by a typo. A right-click on a slider resets it, Reset transform resets all values of the section.

An anchor alone does not move the picture. It only changes the point that rotation and scale work around, and the point where Position X and Y are measured from stays the middle of the picture area.

## Fit, Fill, Stretch and Original size

The fit mode of a clip transform decides how a picture file, a video, a Spout, NDI or capture input fits into the output before any other value is applied.

- **Fit** keeps the whole picture and leaves bars (this is how it always worked).
- **Fill** covers the whole output and crops what does not fit.
- **Stretch** ignores the aspect ratio.
- **Original size** shows the pixels one to one, so a small picture is small.

Shader clips, generators and 3D scenes are drawn at the size of the output, so the four modes look the same for them. The mode does not cost an extra pass, it changes how the clip is drawn.

## Slice Transform

A slice is a part of the picture that an output shows. Slice Transform puts the whole picture of its place in the chain into the rectangle of one slice. Choose the slice in the effect: it is listed as Output 1 / Slice 2. Fit mode works as above, with the slice as the area. The mask of the slice cuts the result. Everything outside the slice and the mask is transparent, so the next slice transform in the chain or the layers above still work.

The effect remembers the slice by a stable number, not by its place in the list. The numbers are stored with the outputs. They stay when a slice is moved, resized, renamed, masked or reordered, and a slice that is removed does not give its number to the next one. Files from earlier versions get numbers when they are loaded. If the slice of an effect is removed, the effect shows a warning and lets the picture pass unchanged. The link is kept in the preset, so the effect works again when a slice with the same number is back (for example by loading the same output setup).

The change of a slice is used in the next frame: moving the slice rectangle in the output window or editing its mask moves the picture with it, without touching the effect.

Several slices: put one Slice Transform on each layer, each with its own slice, to feed several surfaces with different layers. Two Slice Transform effects in one chain run one after the other and the second works on the result of the first.

The mask is applied once in the effect and once again in the output window. A soft edge (feather) therefore looks a little tighter than the mask alone.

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

## What is not there

- No control ids and no audio reaction for the transform values. The effect parameters of other effects can react to sound, these cannot. This is open (see the ADR).
- No gizmo for groups, the master or slices. Use the sliders.
- The picture is sampled with a plain bilinear filter. A strong reduction (a scale far below 0.5) can look a little rough because no smaller copies of the picture are made.
- The Unreal and other plugins do not see the values.

## Testing

Automatic: `nvj_transform_tests` (the mapping and its inverse, clamping, the four fit modes, the anchor, JSON and preset round trips with damaged values, slice numbers for new, copied, removed and old files, the effects in the library) and `NyrexVJ --transform-selftest` on the real engine (pixel checks for position, scale, rotation and the anchor, alpha over a layer below, the order clip, layer, effect, group and master, the four fit modes on a picture file, slice transforms with the fit modes, a moved slice, rows counted from the top, a mask that changes, a missing number, the same number on another output, two layers in two slices, two slices in one chain, save and reload, the preview, release of mask pictures and a change of the resolution). `--transform-selftest 60` adds the frame times. **Not tested:** a graphics card, a transparent offline render with transforms, a video clip (only a picture file was tested), 3D scene layers, the gizmo with a real mouse and a projector with a real slice setup. The manual test M-TS-1 in [TESTING.md](TESTING.md) is open.
