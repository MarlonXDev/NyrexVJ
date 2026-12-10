# ADR 0166: Gaps from the Resolume manual, VST3 hosting, clip mixing and official plugins

- **Status:** Accepted (0.125.0). Unit tests and the interface test on Linux with a software renderer; the VST3 host with the SDK samples ADelay and AGain and 30 mda effects on Linux. Not run on Windows, on a graphics card, with a VST3 bundle built for Windows or on a real sound device.
- **Date:** 2026-12-10
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0165](0165-effect-animation-masks-depth-effects-layer-sound-effects-and-ffgl-and-clap-hosting.md), [EFFECT_PLUGIN_FORMATS.md](../EFFECT_PLUGIN_FORMATS.md), [EFFECT_CATALOG.md](../EFFECT_CATALOG.md), [API.md](../API.md), [PLUGINS.md](../PLUGINS.md)

## Context

The maintainer asked for the official plugins in the program and on the website, for the items ADR 0165 left open, and for everything the Resolume manual describes that NyrexVJ did not have yet, in as few versions as possible. The variable size of the composition (more layers, columns, groups and decks) touches the file format and comes in its own version; everything else is in 0.125.0. Old compositions and settings must load and behave as before.

## Decision

1. **Blend modes are appended.** Color Burn, Difference I, Cut, Luma Key, Luma Key I, Luma is Alpha, Displace, 50 Mask and RGB get the numbers 14 to 22, so no saved number moves. The mask mode stays one past the last blend mode and is generated from the count. Effect slots keep the first 16 modes; a higher number in an effect file is read as Normal. ResoPort matches the nine by the names the Resolume manual gives and lists them as approximate.
2. **Clip mixing lives in the transport of the clip.** A clip can override the blend mode, the transition and its time, and can mute its sound or hide its picture. Unset values are -1 and are not written, so an older file is unchanged. Random transition is a flag of the layer.
3. **Pick up and Relative pick up** keep, per layer and column, the clock and the time a clip was left. **Random jumps** is a fifth loop mode with its own clock. The **beat loop** replaces the shown clock of a layer with start plus the clock modulo the loop length and can catch up afterwards.
4. **Perspective rotation** (Rotation X and Y) is a 3x3 homography in the transform; with both at 0 the matrix is the identity and the output is as before.
5. **VST3 next to CLAP.** The `pluginterfaces` headers of the VST3 SDK 3.8 (MIT) are vendored in `third_party/vst3`. NyrexVJ has its own small host: it loads a bundle from the folder `vst3`, implements IHostApplication, IComponentHandler, parameter changes and a memory stream, and saves component and controller state as one blob. It uses the same switch and the same rules as CLAP (instances made outside the sound thread, swapped atomically, destroyed later). The plugin editor window is not shown.
6. **TIFF has its own decoder** instead of a library: baseline TIFF with strips and tiles, 1, 4, 8 and 16 bit, uncompressed, PackBits, LZW and Deflate. It refuses sizes and offsets outside the file and was fuzzed with 10,000 mutated files under ASAN.
7. **MCP and REST can build compositions.** set_cell, clear_cell, set_effect, clear_effect and set_blend_mode, and the matching PUT and DELETE routes. DELETE is now allowed by the router; the token, origin and rate checks are the same as for PUT.
8. **Official plugins** are listed from an index in the NyrexVJ-Plugins repository. Install downloads the file for this system, checks size and SHA-256 and puts it into the plugins folder switched off; nothing is contacted until the user asks for the list.

## Alternatives considered

- **Renumbering the blend modes alphabetically.** Every saved composition would change meaning.
- **The full VST3 SDK.** It brings a large build and the hosting helpers; the interfaces alone are enough for effects without an editor.
- **libtiff.** A further dependency for every platform; the needed subset is small.

## Consequences

- A faulty VST3 plugin can freeze or crash the program, as with CLAP; it stays off by default.
- Not done: a clip that plays on another layer, clips that persist across decks, Is Key and Black BG per output slice, Bezier handles in the warp, recording a group or bus, a depth blend mode.
- Not tried: Windows, a graphics card, a real sound device, a VST3 bundle built for Windows, the eyedropper and the metronome outside the test machine.
