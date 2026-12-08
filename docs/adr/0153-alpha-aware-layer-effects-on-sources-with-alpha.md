# ADR 0153: Alpha aware layer effects on sources with alpha

- **Status:** Accepted (0.121.0). Checked on Linux with software OpenGL (Mesa llvmpipe) with the scene self test. Not checked on a graphics card, at 4K or on Windows.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0129](0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md), [ADR 0119](0119-vibrance-channel-mask-slit-scan-and-smooth-transform.md), [KI-67](../KNOWN_ISSUES.md), [SCENE3D.md](../SCENE3D.md)

## Context

Layer pictures are premultiplied (ADR 0129). The footer of every effect shader wrote alpha 1 where the source pixel was opaque and otherwise the larger of the source alpha and the brightest channel of the result. On a 3D layer with a transparent background 48 of 92 effects therefore painted colour and alpha into the empty area (Invert turns the empty black into white, a tunnel or a sphere draws its black or fog everywhere), and warps that moved the object left opaque black where the object had been. Most effect bodies sample the picture with `texture()`, so the right alpha was often already there, but the footer ignored it. The pictures of old projects must not change.

## Decision

1. **Three alpha kinds per effect** (`EffectDef::alphaKind`). *Legacy* is the old footer. *Body* takes the alpha that the effect body returns and limits the colour to it (`rgb = min(rgb, a)`), which is exact for effects that resample the premultiplied picture (warps, mirrors, blurs, tunnels, tiles, feedback). *Colour* gives the body an unpremultiplied copy of the picture (one extra pass into `alphaScratch_`) and multiplies the result by the alpha the body returns, so a colour change at a soft edge has no dark or bright fringe. Effects that write their own alpha (the keyers, Channel Mask, Slit Scan, Person Cutout) keep their footer.
2. **Only on sources with alpha.** The new kinds are used only in the chain of a layer whose source has alpha: a 3D scene drawn with a transparent background or a video whose decoder reports alpha (`Engine::layerSourceHasAlpha`), and in the layer preview of such a layer. Every other chain, the group chains and the master chain use the legacy footer unchanged (`uAlphaMode` 0 runs the same expressions as before).
3. **Bodies return their alpha.** 30 effect bodies that returned `1.0` as alpha now compute it from the same samples they already take (for example `vec4 s4 = texture(...)`; `vec4(s4.rgb * fog, s4.a * fog)`); their colour expressions are unchanged. A miss of a ray in Sphere Map, Cube Spin and Perspective Plane returns `vec4(0.0)`, which is the same colour as before. Time Echo, Motion Smear and Feedback Transform take the alpha of their history (`fbFetchA`) with the same decay as the colour; a new feedback buffer of an alpha aware chain starts transparent instead of opaque black.
4. **Body:** 45 effects (Mirror, Kaleidoscope, Pixelate, Blur, Zoom Pulse, Rotate, Wave Warp, Swirl, Tile, Slice Shift, Ripple, Polar Coordinates, Flow Displace, Camera Shake, Spectrum Warp, Mirror Fold, Perspective Plane, Tunnel Map, Radial Blur, VHS, Shockwave, Infinite Zoom, Color Echo, Pixel Smear, Prism, Sphere Map, Cube Spin, Floor Reflect, Crystal Tunnel, Frame Tunnel, Crystal Facets, Glass Orb, Wormhole, Carousel, Parallax Stack, Kaleido Neon, Mandala Fold, Chrome Liquid, Image Terrain, Shatter, Frosted Glass, Prism Glass, Time Echo, Motion Smear, Feedback Transform). **Colour:** 7 (Invert, Duotone, Film Grain, Posterize, Hue Cycle, Solarize, Dither). Everything else is legacy, on purpose for the effects that throw light into the empty area (Glow, Light Rays, Anamorphic Streak, Star Burst, Oscilloscope, Line Art, Hyperspace) and for Neon Edge, Edge Detect, Trails, Hue Feedback and Accumulate.
5. **Effect blend modes** (`uFxBlend`) are limited to the alpha again after the blend in the alpha aware modes.

## Alternatives considered

- **A second pass that runs every effect on the alpha channel.** Rejected: twice the cost, and effects that change colours would change the alpha too.
- **Change the footer for every chain.** Rejected: a scaled down video or a video with alpha in an old project would look different.
- **Clear every feedback buffer to transparent.** Rejected: Slit Scan returns the history with its alpha, so an opaque layer would start with transparent stripes.

## Consequences

- Measured with `NyrexVJ --scene-selftest tests/data/models` (group `alpha engine`, 184 checks, 0 failed): of 92 effects 40 keep the transparent area, 17 fill it (the seven light effects above, Radial Blur, Shockwave, Infinite Zoom, Color Echo, Prism, Glass Orb, Shatter, Time Echo, Feedback Transform and Slit Scan; for the spatial ones of these the filled pixels are the moved or repeated object with its own alpha, not a background), 13 lower the alpha of pixels where the object was (the three keyers on purpose, the others because they move the object away: Pixelate, Blur, Rotate, Ripple, Camera Shake, Sphere Map, Crystal Facets, Chrome Liquid, Frosted Glass, Prism Glass). No alpha aware effect leaves colour where its alpha is 0. The 33 spatial effects that add no picture of their own give, on the transparent layer, the same premultiplied colour as on the same scene over black within 0.16 of 255 on average. The opaque picture of every one of the 92 effects on an opaque video is bit for bit the same as before (a hash per effect in `alphaEngine.effectAudit.values`).
- Effects that draw their own lines, light or background (Chrome Liquid, Kaleido Neon, Image Terrain, Crystal Facets, Shatter and others) keep that drawing on the object on a transparent layer instead of on the whole frame.
- A Colour effect on a layer with alpha costs one extra full screen pass.
- Not changed: subtract-type layer blend modes still write alpha 1 (ADR 0071), the live outputs still show a transparent scene over black, ISF and node effects and plugin effects use the legacy footer.
