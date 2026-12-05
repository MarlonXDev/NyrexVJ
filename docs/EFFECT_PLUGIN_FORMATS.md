# FFGL, VST3 and CLAP: licence, performance and API limits

This page is a reading of public sources, written on 2026-12-04, about three plug-in formats that a VJ program is asked about. **Nothing of it is built.** NyrexVJ does not load FFGL, VST3 or CLAP plug-ins, there is no code for them in the repository, and nothing on this page was run against a real plug-in. It is not legal advice: the licence statements below repeat what the cited pages say on the day they were read, and a maintainer has to read the licence texts before anything is added to the program. The earlier decision record is [ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md); the effect interface that exists is the plug-in API in [PLUGINS.md](PLUGINS.md) and the shader routes in [SHADERS.md](SHADERS.md).

What a user can do today without any of the three formats: ISF filters, user shader files and node graphs run on the graphics card as layer effects; the plug-in API 1.3 category `effect.video` runs an effect on the processor with a measured delay of two frames; the clip sound has its own three audio effects ([ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md)).

## What was read

| Source | Read on | What it was used for |
|---|---|---|
| [github.com/resolume/ffgl](https://github.com/resolume/ffgl) (repository page) | 2026-12-04 | licence name, versions, platforms |
| [Resolume forum, "FFGL 2 SDK"](https://www.resolume.com/forum/viewtopic.php?p=75980) | 2026-12-04 | the change to OpenGL 4 |
| [Resolume manual, Effects](https://resolume.com/support/en/7.7/effects) and the version 6 page | 2026-12-04 | what Resolume says about FFGL and VST plug-ins |
| [VST 3 licence page of the Steinberg developer portal](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License) | 2026-12-04 | licence of the VST 3 SDK, trademark |
| [README of CLAP](https://docs.rs/crate/clap-wrapper/0.1.0/source/external/clap/README.md) (a copy that the Rust crate `clap-wrapper` 0.1.0 carries) | 2026-12-04 | form of the interface, stable ABI, extensions |
| ["CLAP API two years later"](https://librearts.org/2024/11/clap-api-two-years-later/), dated 2024-11-01, by a third party | 2026-12-04 | licence as stated there, who supports CLAP |
| [github.com/free-audio](https://github.com/free-audio) (organisation page) | 2026-12-04 | the page gives no licence for the CLAP repository |

A page that does not say something is listed as "not stated". That is not the same as "not true".

## The three formats

| | FFGL | VST3 | CLAP |
|---|---|---|---|
| What it is | Video effects and sources that draw with OpenGL inside a host. Resolume calls them "FFGL plugins" and says they are for video effects. | Audio effects and instruments. Resolume says VST is supported "for audio effects". | Audio effects and instruments, an open interface. |
| Form of the interface | The repository is a fork by Resolume of the FFGL SDK. It names Effect and Source plug-ins (examples AddSubtract and Gradients). It does not mention a Mixer type. Not stated: the exact C or C++ shape of the interface. | Not read here beyond the licence page. | C headers (`clap/clap.h`, `clap/all.h`), two core objects `clap_host` and `clap_plugin`, most features as extensions that are C interfaces, "a stable ABI": a plug-in built against CLAP 1.x loads in any CLAP 1.y host. |
| Licence, as the page says | "BSD-3-Clause license" (repository page). The page does not show the licence text or name the copyright holder. | "Since version 3.8, VST 3 is licensed under MIT license." No fees, no membership, no signed documents, perpetual. "Licensing under GPLv3 and the Steinberg proprietary license is no longer available." Earlier SDK versions are not covered by that sentence. | The README copy does not state a licence and links to a LICENSE file. A third party article of 2024-11-01 calls CLAP "a new MIT-licensed API". The organisation page states no licence. [ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md) records that the repository itself states MIT; that was not read again for this page. |
| Name and logo | Not stated. | Using the VST trademark or logo is optional under the MIT licence; if used, the Steinberg usage guidelines apply, and not following the logo guidelines does not affect the MIT rights but "may result in trademark violations". | Not stated. |
| Versions and platforms | "FFGL 2.2" is called the most recent released version of the SDK. The fork loads in Resolume 7.0.3 and up, master in 7.3.1 and up; Resolume 7.0.0 to 7.0.2 are no longer supported. Windows: 64-bit `.dll`, built with Visual Studio. macOS: `.bundle`; since Resolume 7.11.0 there is native ARM support and "native ARM processes cannot load x86_64 based plugins", so Apple silicon needs universal builds. Linux: not stated. | Not stated here. | Not stated here. The article names hosts that support CLAP (Bitwig, Reaper, FL Studio since 21.3 beta 2 and others) and plug-in makers; no video host is named. |
| Interface limits that a source states | One thread in the Resolume forum calls the move of FFGL 2 to OpenGL 4 "a major breaking change". Parameter display names need Resolume 7.4.0 and up, dynamic option elements 7.4.1 and up. Not stated on the pages read: limits for the number of parameters, for texture formats and for threads, and the rules for the OpenGL context and its state. | Not read here. | The README says "each method must have a clear thread specification" and does not list the thread rules of the audio thread. The article says that many extensions are still drafts and that some drafts were removed. |

## What it would mean for NyrexVJ (reasoning, not measured)

- **FFGL is a video format, so it belongs to `effect.video`** and never to the audio chain ([ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md)). It draws with OpenGL, which collides with the rules of the plug-in system: plug-in code never runs on the render thread, no graphics context is shared with a plug-in, and a plug-in that fails is stopped for the session. [ADR 0136](adr/0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md) rejected a plug-in that draws on the render thread and a plug-in with a shared context of its own, for those reasons. The pages read do not describe how an FFGL plug-in gets its OpenGL context, so it is open whether a host could avoid drawing on the render thread. That is a decision, not a detail.
- **A plug-in that draws on the graphics card cannot be stopped from outside** once a draw call is running, and the program has no isolation of the card for a plug-in process ([ADR 0136](adr/0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md), "What could go wrong"). A shader that does not end freezes the output of every layer.
- **Performance that exists as a number:** the processor route for a video effect (`effect.video`) reads the picture back and gives the result back two frames later at 1920 x 1080, measured on a software renderer with the example plug-ins ([ADR 0136](adr/0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md)); that is the cost of any plug-in that works on pixels in memory, and no number from a graphics card exists. For FFGL, VST3 and CLAP **there is no measurement at all**, because no plug-in of the three formats was ever loaded.
- **VST3 and CLAP are audio formats.** A host needs module loading on Linux and Windows, scanning, state saving, a window for each plug-in and a plan for a plug-in that crashes in the sound thread ([ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md)). CLAP is the smaller interface; VST3 reaches more plug-ins.
- **Dependencies.** Each format would add an SDK or its headers to the repository or the build, and an entry in [THIRD_PARTY_LICENSES.md](../THIRD_PARTY_LICENSES.md); [AGENTS.md](../AGENTS.md) asks for a look at licence, package size, compatibility and maintenance before that.

## What stays open

None of these was decided or started.

1. Whether NyrexVJ hosts FFGL plug-ins at all, given the rules above. What exists today instead is an ISF file, a user shader or a node graph, which run on the graphics card without a plug-in.
2. Whether NyrexVJ hosts VST3 or CLAP plug-ins for the clip sound (stage 2 of [ADR 0120](adr/0120-audio-effects-in-the-clip-sound-and-the-open-decisions-on-plugin-hosting.md)), which format first, and who reads the licence texts and the rules for the trademark.
3. A measurement with a real plug-in of each format on a real card: frame time, delay, and what happens when the plug-in crashes. Nothing on this page replaces it.
4. Linux for FFGL: not stated by the pages read, which describe only Windows and macOS builds.
