# ADR 0092: Opacity and blend mode per effect, done in the shader of the effect, and a catalog of the effects and sources that the test checks against the code

- **Status:** Accepted for an opacity (0 to 1, default 1) and a blend mode (the 14 modes of the layer blend, default Normal) on every effect slot that is not a transform effect, applied inside the effect shader without an extra pass, stored only when it differs from the default, a control target `fx/N/opacity`, and a catalog page `docs/EFFECT_CATALOG.md` that `nvj_effect_catalog_tests` compares with the effect and clip libraries. Open questions are at the end.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [EFFECT_CATALOG.md](../EFFECT_CATALOG.md), [PERFORMANCE.md](../PERFORMANCE.md), [SHADERS.md](../SHADERS.md), [TESTING.md](../TESTING.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), [ADR 0036](0036-text-particles-chains.md), [ADR 0090](0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md)
- **Issue:** [#217](https://github.com/MarlonXDev/NyrexVJ/issues/217)

## Context
- State at main `5f3107a` (0.95.0) with the branches of ADR 0090 (0.96.0) and ADR 0091 (0.97.0) below it, as an inventory. The prompt names 0.78.0 as its base and "79 effects, 54 clips"; the code was read again and counted.
  - **VORHANDEN:** 85 built-in effects (`src/render/effect_library.cpp`, `effects_extra.cpp`, the two transform effects) and 92 built-in source entries (43 generators, 7 3D mesh scenes, 9 particle sources, 20 live inputs, 13 route and feedback sources, `src/render/clip_library.cpp`). Per effect slot: bypass (`enabled`, control target `fx/N/enable`), up to four parameters with defaults, a reaction to an audio band as a parameter or as a gate (`reactMode`), copy and paste of one effect (ADR 0090), chains as `.nyxchain` files (ADR 0036), and ISF filters and node graphs as effects.
  - **TEILWEISE:** the README said "54 clips, 79 effects, 26 presets". Nothing checked the numbers, and they do not match the libraries (85 effects, 92 source entries). There was no page that lists the effects and sources with their parameters.
  - **FEHLEND (confirmed by reading `EffectSlot` in `src/core/composition.hpp` and the effect loop in `Engine::runChain`):** an opacity and a blend mode per effect. The only mix amount of an effect was the audio gate; a layer has opacity and a blend mode, an effect had neither, so an effect could not be laid over the picture before it with Add, Multiply or a part of its strength unless the layer was split into two.
  - **NICHT VERIFIZIERT:** the full list of effects of Resolume (only the effects and sources that its support pages, release notes and forum name could be read), what each named Resolume effect does exactly, a real graphics card (all measurements are on a software renderer), and the node graph effects with a blend (one test per kind of effect, not every graph).

### Function matrix (before and after)

| Function | Before | After |
| --- | --- | --- |
| Bypass of an effect | yes, also as a control | the same |
| Strength of an effect | only by an audio gate | opacity 0 to 1, also as a control `fx/N/opacity`, and together with the gate |
| How an effect lies over the picture | only replaces it | 14 modes: Normal, Add, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge, Linear Burn |
| Where it is done | - | in the shader of the effect, no extra pass and no extra picture |
| Old projects | - | open as before, every effect starts with opacity 1 and Normal |
| List of effects and sources | README with wrong counts | `docs/EFFECT_CATALOG.md`, checked by a test |

## Decision
1. **Opacity is the mix amount that already exists.** The shader of every effect ends with a mix between the input and the result (`uMix`), which the audio gate used. Opacity is multiplied into that amount on the CPU. An effect whose amount is at most 0.002 is not drawn, as before for a closed gate; a feedback effect still copies its input into its feedback picture.
2. **Blend is a function in the shader footer.** `nyrexFxBlend(base, effect, mode)` (in `src/render/shader_source.cpp`) is added to the footer of every standard effect and to the end of ISF filters and plan filters. The order is: the effect result is blended with the input by the mode, then mixed with the input by the amount. Normal (0) skips the call, so the picture of an unchanged effect is the same as before. The alpha of the result is not touched.
3. **No extra pass and no extra picture.** A blend needs the input and the result of the same pixel, and the effect shader already has both. A separate pass would have cost one full picture read, one write and one render target for every effect with a blend.
4. **Transform effects have neither.** Transform and Slice Transform move and cut the picture, so there is nothing to blend. The panel does not show the controls for them and the engine does not read the values.
5. **Feedback stores the mixed result.** For a feedback effect the picture kept for the next frame is the mixed output, as it already was with a gate, so with an opacity below 1 the next frame builds on the mixed picture.
6. **Storage.** `opacity` and `blend` (by name) are written in the effect entry of a project, a preset, a chain and the clipboard only when they differ from 1 and Normal, all through `src/core/effect_json.cpp`. Reading clamps opacity to 0..1 and reads an unknown blend name as Normal. A file written by this version and opened by an older one shows the effect at full strength.
7. **Control.** `fx/N/opacity` (continuous) comes after `fx/N/enable` for the master and for every layer and group slot. The ids of controls change position in the list, which changes the schema hash of the network sync: two computers with different versions follow only the clock, as with every version that adds a control (`negotiate` answers `ClockOnly`). Mappings are stored by id and are not affected.
8. **The catalog is a test.** `docs/EFFECT_CATALOG.md` holds two tables, one row per built-in effect and one per built-in source. `nvj_effect_catalog_tests` rebuilds them from the libraries and compares them row by row, and checks the limits (at most four parameters without gaps, unique names, defaults between 0 and 1, only the two transform effects with a transform kind) and the counts (85 effects, 92 sources). The function matrix against Resolume in the same page is written by hand and lists only what Resolume names publicly.
9. **Reference images.** `NyrexVJ --shader-selftest` writes `effect-blend-modes.png` into the folder named by `NYREXVJ_REFERENCE_DIR`: one test picture, one effect, all 14 modes and five opacities, rendered by the engine itself.
10. **No claim of parity.** The page says in its first lines that it compares functions. No shader, preset or file of Resolume is used.

## Alternatives considered
- **A separate blend pass per effect.** Rejected: a picture read and write and a render target for every blended effect, to do what one line in the existing shader does.
- **Opacity only through the audio gate.** Rejected: a gate needs a band and a reaction amount, a fixed strength needs neither.
- **A new effect "Mix" that wraps another effect.** Rejected: it would need its own slot, so a chain of four effects would drop to two.
- **Blend and opacity in the layer only.** Rejected: that is what exists, and it cannot lay one effect of a chain over the picture before it.
- **A generated catalog page.** Rejected for now: a generator would be a second source of truth. A test that compares the page with the code fails on every difference and the page stays a file that people can edit and review.
- **Putting the blend inside every effect body.** Rejected: 85 bodies and every user ISF filter and graph would have to change. The footer and the filter tail are the only places.

## Measured
Runs on the build server (Linux, 2 cores, Mesa llvmpipe, software OpenGL, no graphics card). The numbers show the size of the change on a processor renderer. The full table and the not measured items are in [EFFECT_CATALOG.md](../EFFECT_CATALOG.md#gpu-cost).

| Measurement | Result |
| --- | --- |
| All 85 effects, `--bench-shaders 40`, 1920 x 1080, old and new build | median ratio of the effect times 1.005, mean 0.992, sum 3,379 ms against 3,325 ms |
| Invert, 10 to 11 ms, Normal / Add / Multiply / Color Dodge / Soft Light | 11.8 / 13.3 / 14.2 / 15.5 / 17.3 ms; opacity 50 % at Normal 12.2 ms |
| `Bench Heavy Chain`, 300 frames, 960 x 540, graphics time average / p95 / p99, 0.97.0 | 163.5 / 185.7 / 202.3 ms and 158.9 / 173.5 / 193.1 ms (two runs) |
| The same, 0.98.0 with the defaults | 158.2 / 177.7 / 200.4 ms and 156.6 / 171.9 / 187.7 ms |
| The same, 0.98.0 with Soft Light at 50 % on all five effects | 160.4 / 179.9 / 191.3 ms and 163.9 / 182.2 / 200.5 ms |
| Estimated graphics memory of the heavy project | 18,892,128 bytes in all three cases |

Tests: `nvj_tests` 22,181 checks, `nvj_control_tests` 794, `nvj_edit_clipboard_tests` 67, `nvj_effect_catalog_tests` 1,856, `nvj_i18n_tests` 261,291, `nvj_netsync_show_tests` 750, `nvj_api_tests` 21,467, all without a failure, and `ctest` 101 of 101. `NyrexVJ --shader-selftest` 314 checks without a failure, 34 of them new (ten blend modes on a standard effect and on an ISF filter against their formulas, opacity at 100, 50, 25 and 0 %, opacity with a blend, the master, no leak into the next effect, defaults of a new effect and the reference sheet). The modes Overlay, Soft Light, Hard Light and Color Dodge appear on the reference sheet and in the cost table but are not compared with a formula on a pixel.

Not measured and not tested: a graphics card, Windows at run time, a node graph effect with a blend one by one, a long show, and the picture on the screen by a person.

## Open questions
These are decisions for the maintainers. None of them is built.
1. **Mask effect from an image.** Resolume names a Mask effect (luminance, a colour channel or alpha, invert). NyrexVJ has masks for output slices only. Is a mask effect for a chain wanted, and should it read the same image files as the clips?
2. **Depth effects.** Resolume names Depth Estimation, Depth Blur and Depth Field (7.28). A depth map from a flat picture needs a model, which is a dependency, a licence and a download. Is one acceptable, and which?
3. **Audio effects.** Resolume has audio effects with a dry and wet amount. NyrexVJ has a mixer with gain, mute and solo and no effect chain for audio. Is an audio chain in scope for a visual program?
4. **Saved presets of one effect.** Only chains and the clipboard exist. A preset list per effect (with a name and its parameters) would be a new library and a new file type.
5. **Effect favorites.** Resolume 7.7 added them. It was not checked whether NyrexVJ keeps favorites for effects.
6. **Text animator.** Text clips exist (ADR 0036). A comparison with the Text Animator of Resolume was not made.
7. **Wire.** NyrexVJ has its own node editor. Reading files of Wire is not built and the file format was not looked at.
8. **Small effects that Resolume names.** Vibrance, Slit Scanner and Smooth Transform are not in the library. Each is a small effect; each needs a decision whether it is wanted.
9. **Blend in linear light.** The modes work on the picture values as they are, as the layer blend does. Is a linear light option wanted for Add and Screen?
