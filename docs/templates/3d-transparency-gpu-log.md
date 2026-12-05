# 3D transparency on a real graphics card

For the tests `M-TRANS-1` to `M-TRANS-4` in `tests/hardware/matrix.json`: translucent 3D scenes drawn with the sorted, the stable and the weighted blended order on a real graphics card, the depth buffer at Near and Far, the Stage simulator and the output window with a depth buffer, and the additive passes of several projectors. Copy this file, fill it in while you test, and keep it with the reports of the runs.

Every block starts with the result **not run**. Change it only when you really ran the test, and then to **passed** or **failed**. Write only what you saw. Leave a field empty rather than guessing it. A run on a virtual machine, on software OpenGL or on a card you did not name does not count as a hardware run, and `scripts/check_test_matrix.py` refuses it. The numbers from software OpenGL are in [SCENE3D.md](../SCENE3D.md) and [ADR 0142](../adr/0142-transparent-3d-surfaces-stable-order-weighted-blending-depth-range-and-draw-order-evidence.md); put the new numbers next to them and do not replace them.

## The machine

| Item | Value |
| --- | --- |
| Tester | |
| Date | |
| NyrexVJ version, build number and SHA-256 of the file | |
| Operating system and version | |
| Graphics card, driver version and the renderer string shown in Settings | |
| Is the log line `3D weighted blending is not available on this graphics card` present after a scene with the weighted key was shown (it means the 16 bit float render targets were refused) | |
| Display, resolution and refresh rate | |
| Projector or LED processor and its connection, if used | |
| Other programs running | |
| Scratch data folder (`NYREXVJ_DATA_DIR`) | |

## The files used

| Item | Value |
| --- | --- |
| Scene clips (names, and which of them have Transparent background on) | |
| Scene documents with the key `translucency` set to stable or weighted | |
| Camera path (the clip's own camera moves, the Move control, the Orbit control) | |
| Stage simulator file or venue setup | |

## The tests

### M-TRANS-1 The scene self test with the translucency group on a real card

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at | |
| Command as run | |
| Renderer string of the report | |
| Checks passed and failed, and the names of failed ones | |
| translucency.crossing: overlap pixels, list order difference sorted, stable, weighted | |
| translucency.weightedAgainstCpu: worst and mean | |
| translucency.weightedAgainstExact: worst and mean (an approximation, only measured) | |
| translucency.zFight: smallest gap in steps that still leaked a pixel, per camera distance | |
| translucency.maskOverDistance and haloOverDistance: share, soft pixels, darkest edge | |
| Did the weighted mode fall back to the stable order (log line, `used` in the check) | |

What I saw:

### M-TRANS-2 Crossing translucent planes and camera moves with the three orders

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at | |
| Scene and the order used (sorted, stable, weighted) | |
| Camera path and its length in seconds | |
| Did a plane flicker or change its order from one frame to the next when the camera stood still | |
| Did the order flip while the camera turned on the spot (stable must not) | |
| Does the weighted picture look the same with the objects in another order in the list | |
| Where the weighted mode looks wrong (a bright object far behind a dim one, colours that run) | |
| Graphics memory with the weighted targets on and after 180 idle frames | |

What I saw:

### M-TRANS-3 Near, Far, Mask and halo on a real card

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at | |
| Pairs of planes with a gap of 0.5, 2, 8 and 30 millimetres, seen from 0.4, 1 and 3 metres | |
| Did the far plane show through a near one (z-fighting), at which gap and distance | |
| Camera moved close to a surface and far away (Move control at its largest) | |
| A Mask material with cutoffs 0.25, 0.5 and 0.75 at five distances: soft edge, flicker | |
| A translucent texture with soft edges over a light and a dark background: dark ring or light halo | |
| An LED wall panel or a projection surface behind a translucent object | |

What I saw:

### M-TRANS-4 Stage simulator, output window and additive passes

| Item | Value |
| --- | --- |
| Result (passed, failed, not run) | not run |
| Started at | |
| Depth order of the Stage simulator (Depth buffer, Depth buffer fitted planes, Sorted drawing) and what each shows for overlapping projectors | |
| Three overlapping projectors, the list order of the outputs changed: does the lit area change | |
| Platforms (translucent) over an LED wall and a floor, camera moved around them | |
| Output window with 3D mapping on a driver that gives no depth buffer (`depthBits_` 0): what the surfaces do | |
| Additive particles (generators) over a 3D layer | |
| A real projector with two overlapping surfaces, the overlap seen by eye and by camera | |

What I saw:

## Summary

| Item | Value |
| --- | --- |
| Tests run and their result | |
| What differs from the software OpenGL numbers | |
| Limits you propose from the numbers | |
