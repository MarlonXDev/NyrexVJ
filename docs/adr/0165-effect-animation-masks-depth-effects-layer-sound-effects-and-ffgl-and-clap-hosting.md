# ADR 0165: Effect animation, masks, depth effects, layer sound effects and FFGL and CLAP hosting

- **Status:** Accepted (0.123.0). Unit tests and the interface test on Linux with a software renderer. Not run on Windows, on a graphics card, with a real FFGL or CLAP plug-in, or on a real sound device.
- **Date:** 2026-12-09
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0086](0086-optional-local-ai-model-for-person-segmentation.md), [ADR 0120](0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md), [ADR 0136](0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md), [ADR 0137](0137-effect-settings-of-the-clip-sound-as-controls-undo-for-hand-changes-and-a-message-for-newer-data.md), [EFFECT_PLUGIN_FORMATS.md](../EFFECT_PLUGIN_FORMATS.md), [EFFECT_CATALOG.md](../EFFECT_CATALOG.md)

## Context

The maintainer asked for the open items of the Resolume comparison in one update: animation of effect values with envelopes and presets, Mask Blend, a mask for only the layer below, effects per layer of the clip sound, depth effects, FFGL and VST plug-ins. Old compositions must behave as before, and every new risky part has to be off by default.

## Decision

1. **Effect animation.** Each parameter of an effect slot has an optional `ParamAnimation` (`src/core/param_animation.*`): a source (Time, Beats, Clip position, Music band, Crossfader), a play mode (Loop, Back and forth, Once, Random), a range, Reverse and an envelope of up to 16 points with one of six curves per segment. It is evaluated in `runChain` after the music reaction and replaces the value for that frame only; the slider value is kept. It is saved as `animations` in the effect JSON only when active, so a file without animations is unchanged, and an older program ignores the key. Presets live in `animation_presets` with the limits of the effect presets.
2. **Masks.** Mask Blend is a new effect at the end of the list (indices of older effects stay) that reads an image of the masks folder on texture unit 6 and writes alpha. Mask only the layer below is a third layer mask mode saved as `"mask": "below"`; the engine renders the layer below, multiplies it with the brightness of the mask layer and composites the result with the opacity and blend mode of the layer below. An older program reads the unknown value as no mask.
3. **Depth.** Five depth effects are appended after Mask Blend. The depth comes from MiDaS v2.1 small (MIT), run by the own ONNX reader, which gained opset 10, depthwise convolution and Resize of opset 10. The model is downloaded only after consent and checked by size and SHA-256. It runs on its own thread at a set rate (1 to 30, default 5) on a 256 x 256 copy of the input of the first depth effect of a frame; the effects bind the latest result on texture unit 5 and let the picture through while there is none. Off by default (`depthMode` "off").
4. **Layer sound effects.** The effect buses grow from 3 to 7: groups 0 and 1, master 2, layers 3 to 6. The control ids of the layers come after all earlier ids, so no id moves. The chain of a layer runs after its strip and keeps running for the tail when the clip stops.
5. **FFGL.** FFGL 2 effects with one input are loaded from the folder `ffgl` when `ffglEnabled` is set (default off). The plug-in draws on the render thread in the program's context, which ADR 0136 rejected for the plug-in API: FFGL offers no other way, so it is a separate switch with a warning, and NyrexVJ resets the OpenGL state after every call. Instances are per owner and are released after idle frames. The first four mappable parameters are the slot sliders.
6. **CLAP instead of VST3.** CLAP audio effects (headers in `third_party/clap`, MIT) are loaded from the folder `clap` when `audioPluginsEnabled` is set (default off). One plug-in per layer, group and master runs after the built-in chain in the sound thread. Instances are created and activated outside the sound thread, swapped in with an atomic pointer and destroyed outside it two blocks later. Parameters go in as events; the state is saved in the composition as base64 with a size limit. VST3 was not started.

## Alternatives considered

- **VST3 first.** It reaches more plug-ins, but its interface is far larger; CLAP is a small C interface whose headers could be added under MIT.
- **FFGL in a separate process.** Not possible: an FFGL plug-in needs the OpenGL context of its host.
- **A bigger depth model.** Too slow on the processor; MiDaS small takes about 0.46 s per picture on the 2-core test machine.

## Consequences

- A faulty FFGL or CLAP plug-in can freeze or crash the program. Both are off by default and the manual says so.
- With depth effects on several layers there is only one depth picture, taken from the first of them.
- The effect chains of the clip sound need about 6.4 MB at 48 kHz instead of about 2.8 MB.
- Not tried: any real plug-in, Windows, a graphics card, a sound device, the depth effects in an offline render.
