# ADR 0156: Plugin API 1.4, graphics card passes described by the plugin and drawn by the program

- **Status:** Accepted (0.121.0). Built and checked on Linux with Mesa llvmpipe (software OpenGL). Not run on a graphics card or on Windows. The fallback after a failed compile and after the time limit was read from the code and not run.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0136](0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md) (variant A, the design this builds), [ADR 0105](0105-plugin-api-1-3-video-effects.md), [ADR 0123](0123-release-regression-gates-evidence-list-frozen-plugin-headers-and-windows-smoke-run.md), [PLUGINS.md](../PLUGINS.md), [KI-45](../KNOWN_ISSUES.md)

## Context

API 1.3 runs plugin video effects on the processor, with a read back, a hand over and an upload, and a delay of two or more frames. ADR 0136 designed a graphics card path (variant A: the plugin describes passes, the program draws them) and recommended not to build it until a plugin needs it. The task now asks for an opt-in graphics card path with a documented contract, without breaking ABI 1.0 to 1.3, without exposing graphics objects of the program, and with a fallback to the processor.

## Decision

1. **API 1.4, additive only.** `NYREXVJ_PLUGIN_API_MINOR` is 4. New are the capability `effect.gpu.passes`, the constants `NYREXVJ_PLUGIN_MAX_GPU_PASSES` (4), `NYREXVJ_PLUGIN_MAX_GPU_SOURCE` (16384) and `NVJ_GPU_PASS_FEEDBACK`, the structs `NvjGpuPass` and `NvjGpuEffect`, and the function `describe_gpu_effect(source_index, out)` at the end of `NvjPlugin`. No field moved, no size of an older struct changed except `NvjPlugin`, which grows at the end. The 1.4 header is frozen in `tests/plugins/abi/v1_4` with its hash and layout test; the layout test checks it against 1.3 and against the current header.
2. **Variant A of ADR 0136.** The plugin gives text and numbers only: per pass the shader text, an output scale and flags. The program reads the description once per effect source while the plugin loads (`readPluginTable`, on the loading thread), checks it (1 to 4 passes, printable ASCII, at most 16384 bytes, a function `pass(`, no `#version` or `#extension`, scale 0.125 to 1, no unknown flag) and keeps it in `PluginSourceDesc::gpuPasses`. A description that breaks a rule is dropped with a note (`gpuNote`) and the effect runs on the processor.
3. **Drawn by the program.** `Engine::stepPluginGpu` compiles each pass with a fixed header (`#version 330 core`, the uniforms `uInput`, `uPrevious`, `uFeedback`, `uParam`, `uTime`, `uDelta`, `uResolution`, `uAudio`, `uKick`, `uBeat`) and a footer that clamps the result and keeps it premultiplied, draws the passes into render targets it owns, copies the last one into a feedback target when a pass asks for it, and hands the texture of the last pass to the existing plugin effect shader. The mix, the blend mode and the alpha rule of the effect slot stay the same as for every effect. No plugin code runs on the render thread and no graphics object, context or pointer crosses the boundary.
4. **Ownership and lifetime.** The textures (one per pass, one for feedback, 8 bit RGBA) belong to the plugin effect of the slot in the engine, follow the picture size and are deleted with the slot (240 frames unused, effect changed, host stopped) and on fallback. They are counted in the existing ledger of plugin graphics objects, so the release check of the self test covers them.
5. **Fallback.** `process_frame` stays required for every video effect source. The graphics card path is left for the life of the slot when a pass does not compile, when a texture cannot be made, or when the passes take more than 6 ms of graphics card time three frames in a row. The time is measured with two timestamp queries per frame (a time elapsed query cannot be nested inside the frame profiler), read a frame later without waiting. On a software renderer the time is shown and the limit is not applied.
6. **Isolation boundary.** A plugin in a process of its own runs on the processor: `has_capability("effect.gpu.passes")` is 0 there, the worker does not read the description, and the program notes the reason on the source. The worker protocol stays 3.
7. **Offline render.** The graphics card path also runs in the offline render, because it is a shader like the built-in effects. The processor path still passes the picture through offline.
8. **Shipped plugins.** The manifests of the example plugins and of the Link bridge adapter say 1.4, because they are built with the current header and the tests expect the shipped examples to name the current API. A new example `plugins/example-gpu-effect` (Colour Split) has one pass with feedback and the same effect in `process_frame`. `example-effect` sets no description and runs on the processor as before.
9. **Page.** Settings, Plugins shows under the effect "Runs on the graphics card" with the time, "Can run on the graphics card" or the reason it does not.

## Alternatives considered

- **Variant B (the plugin draws on the render thread) and C (a shared context):** rejected in ADR 0136 for the same reasons.
- **Send the description through the worker protocol.** Not done in this version: it needs protocol 4 and a second set of tests. The text crosses safely either way; this is a scope decision, not a safety one.
- **Stop a slow shader before it hangs.** Not possible from OpenGL. The limit acts after the fact, as ADR 0136 warned.
- **Expose the plugin's typed parameters as their own uniforms.** Not done: the four sliders are what automation reaches, and the plugin can map them in the shader.

## Consequences

- Plugins of 1.0 to 1.3 load and behave as before (plugin tests with the frozen headers, the version matrix of a 1.4 host).
- A 1.4 effect with passes runs without delay in the program and with the old delay in a process of its own.
- The risk named in ADR 0136 stays: a shader that takes seconds freezes the output once before the limit sees it.

## Checked

- `nvj_plugin_tests`: 113,354 checks, 0 failed, among them the description rules, the capability answers in and out of a process, the example GPU effect in the program (one pass, feedback, `effect.gpu.passes` in Uses) and in a process of its own (no passes, the note), and the layout of the frozen 1.4 header.
- `NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-gpu-effect` on llvmpipe at 1920 x 1080: passed; the picture changed in the first frame, 12 frames on the card path, 25.5 ms for the pass on the software renderer, 2 textures created and deleted. With `--plugin-isolated`: passed on the processor, 2 frames of delay. `nyrexvj-example-effect`: passed as before, 2 frames.
- `scripts/check_release.py`: ok with the new frozen header.

## Not checked

A real graphics card, Windows, a pass that fails to compile in the running program, the time limit firing, a plugin from outside the repository, the page on a screen.
