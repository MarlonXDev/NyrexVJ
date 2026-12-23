# ADR 0172: Scene light, smooth edges, glow, fog, spotlights, shadows, light beams, pictures on objects and 3D text

- **Status:** Accepted (0.137.0). Unit tests, the scene self test and the interface test on Linux with software OpenGL. Not run on a graphics card, on Windows, on macOS or next to VRChat.
- **Date:** 2026-12-23
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0005](0005-pbr-shading.md), [ADR 0064](0064-shared-3d-scene-hierarchy-model-reuse-and-shared-worlds-across-layers.md), [ADR 0129](0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md), [ADR 0142](0142-transparent-3d-surfaces-stable-order-weighted-blending-depth-range-and-draw-order-evidence.md), [ADR 0170](0170-3d-material-shaders-glass-refraction-and-the-picture-behind-a-layer.md), [SCENE3D.md](../SCENE3D.md), [PERFORMANCE.md](../PERFORMANCE.md), KI-74, KI-75

## Context

A 3D scene was drawn straight into the 8 bit picture of its layer: hard edges, light cut off at white inside the shader, no shadows, no fog, at most four directional or point lights, an invisible sky, no way to show the show inside a 3D stage and no text. Everything had to come without changing one pixel of an existing scene, without compute shaders (OpenGL 3.3) and with a cost that can be limited, because the program runs next to VRChat on the same graphics card.

## Decision

1. **Two paths.** A scene that uses nothing new keeps the old path: the old shaders, straight into the layer picture, byte for byte the same. The old shader texts stay as they are, the new parts sit in blocks that the preprocessor leaves out. A scene that uses something new is drawn into a target of its own, a stage, and put into the layer picture afterwards.
2. **Smooth edges are multisampling with a plain resolve.** Without glow or beams the stage has the format of the layer picture and the samples are averaged by a blit. The layers are mixed in display values with premultiplied alpha, so averaging these values is the right thing. Mask materials use alpha to coverage. Weighted transparency gets multisampled float targets of its own and is resolved per sample. The copy for glass is a resolve blit.
3. **Glow and beams need the scene light.** Then the stage holds 16 bit float values after the exposure and before the tone curve. The last pass applies the tone curve to every sample and averages afterwards, which keeps edges next to bright light smooth. Things that are meant in display values (plain background, fog color, classic shading, glass, own shaders, LED walls) are turned back with the inverse of the tone curve, so they come out in their own colors. A second small target marks how much of a pixel may glow, so a white LED wall at brightness 1 does not.
4. **Glow is a chain of halved pictures.** Up to 7 levels, a 13 tap filter down, a 9 tap filter up, threshold with a soft knee, added before the tone curve. On a transparent background it also adds alpha, so the halo is premultiplied.
5. **Fog in the shader, in sizes of the scene.** Start, density and height are measured in the radius of the scene, so the same values fit a small and a large scene. The height fog has a closed formula along the line of sight. The background is fogged too; with a transparent background only the objects are.
6. **Shadows for one directional light and two spotlights.** One array texture per scene with a comparison sampler, a weighted 3x3 or 5x5 filter, 512 to 4096 texels a side. Softness is a width in the map, so a soft shadow is drawn with a smaller map and is cheaper than a hard one. Glass, see-through and wireframe objects cast none. A material shader that moves vertices casts the shadow of the unmoved mesh.
7. **Light beams are marched in half resolution.** At most four spotlights. The part of the ray inside the cone is computed, so the steps are spent only there; a start offset per pixel plus a blur and an upsampling that look at the depth hide the steps. A beam reads the shadow map of its light.
8. **A cost ladder that comes before the layer resolution.** 3D effects: Automatic, Full quality, Reduced, Off. Automatic uses the same controller as the layer resolution with five steps (fewer samples, smaller shadow maps, a smaller filter, fewer beam steps, no beams at the end). While 3D effects can still go down the layer resolution is left alone. An offline render always uses full quality. One stage with its depth stays under 320 MiB, otherwise the samples go down.
9. **Shared worlds follow the owner.** The owner decides samples, light target, fog, sky, lights, shadows and beams. A member draws into the same stage with the depth of the owner and receives the shadows, but its own objects do not cast any.
10. **Pictures on objects are made before the scene is drawn.** Up to four sources per scene: the layers below, or any clip that is not a 3D scene and not a list of clips. The engine draws each into a picture of its own with mip levels, at most 1920 x 1080, once per frame and shared between scenes. Because a scene clip can never be a source, and a routed layer only when it lies below, no scene ever shows itself.
11. **The picture keeps its shape on every surface.** On flat surfaces the shader measures the width and height of the surface from the derivatives of position and texture coordinates, so a stretched cube needs no setting. Round shapes have a fixed value.
12. **3D text is real geometry from the font outlines.** The glyph checks of the text clips are reused. An own ear clipping with bridges to the holes fills the letters, the walls get normals by the angle of the corner, the bevel goes outwards and is limited by the free space, so thin letters and small holes do not break. Text with live values is built again on a worker only when the shown text changes; the old mesh stays until the new one is there.
13. **The document stays compatible.** The new keys are optional. The version is raised to 7 only for what an older program would draw wrongly: spotlights, more than four lights, pictures and text.
14. **New scenes start with the new look.** Smooth edges 4x, glow, a shadow of the first light and a black fog that lets far things fade into the black background. The visible sky and colored fog stay off, because a layer over other layers needs a black or transparent background.

## Alternatives considered

- **Smoothing in the last pass (FXAA or similar).** Cheap, but it blurs textures and text and cannot smooth thin lines that fall between pixels.
- **Always drawing into a float target.** One path less, but it would change old pictures by rounding and cost memory and time for every scene.
- **Resolving the scene light before the tone curve.** One pass cheaper, but edges against very bright objects stay hard.
- **Screen space light shafts for the beams.** They break when the light leaves the picture.
- **Drawing a second view of the show for LED walls.** The picture of the layers below exists already.
- **Text as a flat texture on a plane.** It exists as a text clip on a plane now; edges, depth and shadows need geometry.
- **A library for triangulation.** No new dependency for a few hundred lines.

## Consequences

- An old scene costs what it did. A scene with 4x smooth edges at 1920 x 1080 needs about 63 MiB more, with glow or beams about 103 MiB; the numbers are in PERFORMANCE.md.
- Point lights cast no shadows, and only three lights can cast one at the same time.
- Glass and own material shaders receive fog but no shadows.
- The built-in scene Club Stage Mesh shows all of it: LED walls with the layers below and four spotlights with beams.
- Depth effects on a layer with a 3D scene use the real depth of the scene instead of the estimated one, as long as the layer is not moved, scaled or turned.
- Real frame times on a graphics card are not known. The steps of the cost ladder were chosen by reading, not by measuring.
