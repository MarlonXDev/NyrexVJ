# ADR 0170: 3D material shaders, glass refraction and the picture behind a layer

- **Status:** Accepted (0.135.0). Unit tests, the scene self test and the interface test on Linux with software OpenGL. Not run on a graphics card, on Windows or on macOS.
- **Date:** 2026-12-17
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0005](0005-pbr-shading.md), [ADR 0129](0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md), [ADR 0142](0142-transparent-3d-surfaces-stable-order-weighted-blending-depth-range-and-draw-order-evidence.md), [SCENE3D.md](../SCENE3D.md), [SHADERS.md](../SHADERS.md), KI-67, KI-74

## Context

3D objects had one shading model, the PBR material of ADR 0005 with music on six of its values. A glass prism that bends and splits the video below it, and materials of one's own in GLSL, were asked for as one block: a material API, the picture behind an object as an input, custom GLSL for meshes, refraction with dispersion, transparency and draw order, editor, presets and glTF overrides, audio and beat modulation, and safety. The scene renderer draws into its own surface, and the composition mixes that surface over the layers below afterwards, so a 3D object could not see what is behind its layer.

## Decision

1. **Three material types per object.** Standard (the old path, unchanged bytes), Glass and Custom. Glass is a material shader that ships with the program; Custom loads one from the shaders folder. Both go through the same code: one format, one compiler, one fallback.
2. **The picture behind a layer is the composition so far.** Before a layer is rendered the engine hands its scene the texture the composition already has under it: the accumulation, the bus, the inside of a group, or the linear accumulation (converted back in the shader). No copy is made for this. A second picture, the opaque parts of the scene itself, is copied once per frame with a blit, and only when the scene has a material that reads the background.
3. **Screen space, one bend.** The glass shifts the screen coordinates by the refracted direction, three times with different strengths for dispersion, blurs for Frost, mixes the tint and adds the sky by Fresnel. It does not trace the world, so other layers of a shared world, other glass and the back side are not seen (KI-74). This is cheap, works on GL 3.3 and gives the look that was asked for over a video.
4. **A text format, not a node graph.** `// nyrexvj-material 1`, header lines for name, background, blend and up to eight params, sections `//@vertex` and `//@fragment` with fixed function names. NyrexVJ owns every uniform, texture and output; the words that would let a shader declare its own are refused before compiling. `#line` keeps the line numbers of the file, and driver messages are rewritten to them.
5. **The show never stops on a shader.** A failed compile keeps the last working program of that name, or the standard material; failed texts are remembered by hash and not compiled again; at most 16 programs are kept. Results that are not numbers are drawn magenta and colours are clamped.
6. **Draw order.** Opaque and Mask parts, then the snapshot, then glass and custom far to near with depth write (except `blend: alpha`), then the blended pass of ADR 0142. The snapshot must come after all opaque parts, so glass sees them, and before any blended part, which would otherwise appear twice.
7. **Overrides on the node.** A model shares its materials between copies, so an override is stored on the object, inherited through the scene graph to the instance, and replaces shading, shader and values at draw time, for all slots or one.
8. **Document version 6 only when used.** The new keys are optional; a document is written as version 6 only when an object uses a non-standard type or a new audio target, so older programs can still open every other scene. Packs carry shader files under `assets/shaders/`.
9. **Modulation.** Six new audio targets (refraction, dispersion, edge reflection, tint strength, shader values A and B) and two layer controls that multiply refraction and dispersion of every glass in the scene and can be moved by MIDI, OSC, DMX, the timeline and presets. They are left out of the network show sync, whose control limit would otherwise be exceeded.

## Alternatives considered

- **Ray tracing or a second scene pass for what is behind.** Needs compute or many passes and still would not see the layers below, which are a 2D picture.
- **Copying the picture below for every layer.** The texture already exists and does not change while the layer is drawn; reading it is enough.
- **Letting shaders declare uniforms and samplers.** It would make the input surface open-ended and the fallback harder to keep safe.
- **A material node graph.** More work for the same result in this release; the node editor can be connected later.

## Consequences

- A layer with glass costs one extra blit per frame and one texture of the surface size (8.3 MB at 1920 x 1080), only while such a material is visible.
- Glass looks right on a full-size layer with blend mode Normal; groups, buses, moved layers and shared worlds have the limits in KI-74.
- Effects on the glass layer act on the glass picture, which already holds the layers below.
