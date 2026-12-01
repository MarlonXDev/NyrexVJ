# ADR 0089: Live stability matrix per decoder, resolution and frame rate, a 4K composition size, a schedule drift value, and a frame rate regression record for the feedback effects

- **Status:** Accepted for a 3840 x 2160 composition size, a drift value in the soak report, a soak that keeps the chosen size, new manual tests per decoder, per resolution and frame rate and for draw calls, an automated 4K smoke run, one page of build and test commands, and a recorded frame rate regression for the feedback effects. Trails and Hue Feedback are **not changed**: that needs the approval of the maintainer. GPU instancing is **not built**: the measurement does not support it on the software renderer and no real graphics card was available.
- **Date:** 2026-12-01
- **Owners:** Maintainers (pending assignment)
- **Related:** [TESTING.md](../TESTING.md), [PERFORMANCE.md](../PERFORMANCE.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-33), [COMPATIBILITY.md](../COMPATIBILITY.md), [ADR 0027](0027-live-stability-and-hardware-test-matrix.md), [ADR 0060](0060-gpu-feedback-lab-budget-pool-freeze-reset-and-feedback-effects.md), [ADR 0065](0065-procedural-geometry-graph-for-3d-scenes.md), [ADR 0076](0076-gpu-zero-copy-audit-and-transfer-counters.md)
- **Issue:** [#211](https://github.com/MarlonXDev/NyrexVJ/issues/211)

## Context
- State at main `33bba0e` (0.94.0), as an inventory. The prompt names 0.78.0 as its base; the code was read again.
  - **VORHANDEN:** the test matrix (`tests/hardware/matrix.json`, 72 areas, the generated tables in TESTING.md and COMPATIBILITY.md, `scripts/check_test_matrix.py`), the results file, the soak (`--soak SECONDS[,FPS]` with 30, 60, 90, 120 and 144 frames per second, `--soak-media`), the run report with system, driver, resolution, `workMs` and `intervalMs` percentiles, missed and estimated dropped frames and growth verdicts, the gate (`scripts/release_gate.py`), the outside measurement (`scripts/measure_live.py`), manual tests for hardware decoding (`M-FF-1`, `M-FF-2`), a three hour soak (`M-SOAK-1`) and VRChat in parallel (`M-VRC-1`).
  - **TEILWEISE:** build and test commands (README and CONTRIBUTING name the configure, build and ctest steps, no page lists the self tests and the soak gate for both systems); the frame rate dependence of the feedback effects (ADR 0060 documents it and asks the maintainer, the self test checked Time Echo at 30, 60 and 120 and the 8 bit residue of Trails at 60 frames per second only).
  - **FEHLEND:** a 4K composition size (`kResolutions` ended at 2560 x 1440, so `--resolution` could not select 3840 x 2160); a value for how far a run ended behind the schedule of its frame rate; manual tests per decoder (NVDEC, D3D11VA, VA-API) and per resolution and frame rate; a measurement of what one more draw call costs for a geometry graph.
  - **NICHT VERIFIZIERT:** every real hardware run (decoders, 4K and 144 frames per second on a graphics card, Spout, NDI, audio, MIDI, VRChat, mapping, reconnect), VRAM and p95 and p99 on a real card.
- The prompt asks to update the hardware matrix, give reproducible build and test commands for Windows and Linux, run soaks at 1080p and 4K with 60 and 144 frames per second, use real decoders, Spout, NDI, audio, MIDI, VRChat in parallel, mapping and reconnect, check the frame rate independent feedback from 0.66 as a targeted regression and correct it only after approval, check GPU instancing as a separate measurable step, report with driver, hardware, p95, p99, VRAM, drops and drift, separate the software renderer clearly, and invent no results.

### Function matrix (before and after)

| Function | Before (0.94.0) | After (0.95.0) | Code |
| --- | --- | --- | --- |
| Composition sizes | VORHANDEN up to 2560 x 1440 | VORHANDEN up to 3840 x 2160 (index 4, last entry) | `kResolutions` in `src/core/composition.hpp` |
| `--soak` with `--resolution` | TEILWEISE: the size was set at the start and reset to the size of the look at the first look change; the report still named the chosen size | VORHANDEN: the chosen size is set again after every look, the report has `resolutionAtEnd` and the width and height of every sample | `src/app/soak.cpp` |
| Schedule drift | FEHLEND | VORHANDEN: `scheduleDriftSeconds`, `scheduleDriftSecondsPerHour` and `driftSeconds` in every sample | `soakScheduleDrift`, `soakDriftPerHour` in `src/core/soak_plan.cpp` |
| 4K smoke run | FEHLEND | VORHANDEN: a step of the continuous build and `A-SOAK-6` | `.github/workflows/build.yml`, `tests/hardware/matrix.json` |
| Manual tests per decoder | one test for any decoder | `M-FF-3` (NVDEC), `M-FF-4` (D3D11VA), `M-FF-5` (VA-API), all open | `tests/hardware/matrix.json` |
| Manual soak per resolution and frame rate | the three hour run only | `M-SOAK-2` to `M-SOAK-5` (1080p and 4K at 60 and 144 frames per second), all open | `tests/hardware/matrix.json` |
| Frame rate regression of the feedback effects | TEILWEISE | VORHANDEN: Time Echo at 30, 60, 120 and 144, Accumulate at 30, 60 and 144, Trails and Hue Feedback recorded as dependent on the frame rate (`A-FBK-7`); `M-FBK-2` on a real card is open | `src/app/shader_selftest.cpp` |
| Trails and Hue Feedback independent of the frame rate | not so | **not changed**, waiting for the maintainer (open question 1) | `src/render/effect_library.cpp`, `src/render/effects_extra.cpp` |
| Draw call cost of geometry graph instances | not measured | measured on the software renderer (`A-GEO-4`); `M-GEO-2` on a real card is open | `src/app/scene_selftest.cpp` |
| GPU instancing for geometry graphs | not built | **not built**, decision after `M-GEO-2` (open question 3) | none |
| Build and test commands | TEILWEISE | VORHANDEN as one page for Linux and Windows | `docs/TESTING.md` |

## Decision
1. **3840 x 2160 is the last entry of the list of composition sizes.** The index of every older size stays, a project stores the width and height and finds the size again with `resolutionIndexFor`, so an old project keeps its size. A project saved with 3840 x 2160 opens in an older program with the default size (1920 x 1080), because that program does not know the size. The default does not change. The targets grow by a factor of 4 against 1080p. The ResoPort import finds the size in the same list, so a Resolume composition of 3840 x 2160 now keeps its size and is no longer imported as 1920 x 1080 with the note that the size was not matched; a test of the importer that used 3840 x 2160 as the example of an unknown size uses 5120 x 2880 now.
2. **The soak keeps the size it was started with.** `applyComposition` takes the size of the look, so a soak run that was started with `--resolution 4` went back to 1920 x 1080 at the first look change while the report still named 3840 x 2160. The soak now sets the size again after every look and writes the real size at the end and in every sample. A test of the continuous build checks both.
3. **The drift is defined as the wall time minus the frames times the period.** Positive means the run ended behind the schedule of its frame rate. The value per hour is the drift divided by the wall time times 3600. The arithmetic is in the core and unit tested; nothing in the program judges it. The proposed limit for a real graphics card (below 0.5 seconds per hour) is a criterion of the manual tests and needs the maintainer.
4. **The matrix gets the tests that a person with the hardware has to run, and nothing is marked as run.** `M-FF-3` to `M-FF-5`, `M-SOAK-2` to `M-SOAK-5`, `M-FBK-2` and `M-GEO-2` have steps, what to measure and a proposed pass criterion. The software runs of this change are recorded as `automated`, with the renderer named.
5. **The feedback effects get a recorded regression, not a change.** `--shader-selftest` measures after one second of black from a grey of 204: Time Echo and Accumulate must stay near 102 at every rate; Trails and Hue Feedback must be recorded as falling with the frame rate (more than 20 levels between 30 and 60 and between 60 and 144). The second check is a record of today's behaviour: when the maintainer decides to change those two effects, the check has to be changed with them.
6. **Instancing is a measurement first.** The scene self test renders 1 and 1000 instances of a cube of 12 triangles and reports the cost of one more draw call. Without a number from a real card no instancing code is written.
7. **One page of commands.** TESTING.md lists the configure, build, ctest, shader check and self test commands for Linux and Windows, taken from `.github/workflows/build.yml`, and the checks of the repository.

## Alternatives considered
- **Make Trails and Hue Feedback independent of the frame rate now.** The prompt says to correct only after approval, the look of every show with these effects changes, and ADR 0060 keeps the question open. Not done.
- **Add 4K as a default or as a limit of the quality controller.** It would change how every new project starts and needs a graphics card to judge. Not done.
- **Report the drift as a percentage of the frame count.** Seconds are what a person at an event feels, and the value per hour compares runs of different lengths. A percentage can be computed from the report.
- **Fix the soak by storing the size in every look of the soak.** The looks are shared with the factory presets. Setting the size after the look touches one place.
- **Write instancing without a number.** It adds a second draw path and a limit for the instance buffer to every geometry graph for a gain that was not shown. Not done.
- **Count the software runs as hardware.** Rejected: the matrix says that a result is hardware only when it ran on real hardware.

## Measured
All values come from one shared Linux container with two processor cores, software OpenGL (Mesa llvmpipe 4.5), a virtual screen and no graphics card. Frame times are processor times of the whole program on a software renderer; they say nothing about a graphics card, a driver or a projector.

| What | Result |
| --- | --- |
| `nvj_soak_tests` | 874 checks, 0 failed: the drift arithmetic (ahead, behind, bad input, one hour at 30, 60, 90, 120 and 144 frames per second) and the list of sizes with 3840 x 2160 |
| `nvj_resoport_tests` | 174 checks, 0 failed: a composition of 3840 x 2160 is matched to the new size, 5120 x 2880 still falls back to the default |
| Render targets at idle (`--bench-memory`) | 40 500 KiB at 1920 x 1080, 162 000 KiB at 3840 x 2160 (exactly 4 times) |
| Soak 45 s at 60 frames per second, 1080p (after the fix) | 150 frames, 3.29 frames a second, 43.08 s behind the schedule, no OpenGL error; the calm windows 153 to 188 ms median per frame; start estimate of graphics memory 45.5 MiB |
| Soak 45 s at 60 frames per second, 4K (after the fix) | 37 frames, 0.78 frames a second, 46.79 s behind the schedule, no OpenGL error; the calm windows 650 to 781 ms median per frame (about 4.3 times 1080p); start estimate 164.1 MiB; every sample says 3840 x 2160 |
| Soak before the fix | the three sizes 960 x 540, 1920 x 1080 and 3840 x 2160 all gave about 160 to 180 ms per frame and the same estimate of 45.5 MiB, because the size was back at 1920 x 1080 |
| Time Echo, grey 204 to black, value after one second | 105 at 30, 103 at 60, 101 at 120 and 104 at 144 frames per second (102 expected, tolerance 10 to 12) |
| Accumulate, value after one second | 103 at 30, 100 at 60 and 101 at 144 frames per second (102 expected, tolerance 12) |
| Trails, value after one second | 131 at 30, 85 at 60 and 33 at 144 frames per second (33 is the 8 bit residue of the fade) |
| Hue Feedback, value after one second | 149 at 30, 85 at 60 and 27 at 144 frames per second |
| `--shader-selftest` | 280 checks passed, exit 0 |
| Geometry graph, 1 and 1000 instances of a cube | 0.49 ms and 6.62 ms per frame, 1000 drawn, so 6.14 microseconds for one more draw call; 1000 instances of the sphere take 172 ms (the raster time of the triangles dominates there) |
| `--scene-selftest tests/data/models` | passed, exit 0 |

## Not tested
- Every real hardware run: NVDEC, D3D11VA and VA-API, Spout, NDI, audio, MIDI, VRChat in parallel, mapping, reconnect, the soaks at 1080p and 4K with 60 and 144 frames per second, VRAM, p95 and p99 on a graphics card, the drift on a card that holds its rate.
- Windows at run time (the commands for Windows were copied from the workflow, not run on Windows).
- Whether a 4K composition fits the graphics memory of a given card with four feedback layers, linear light composition and a recording at the same time.
- The cost of a draw call on a real driver: 6 microseconds is the cost on the software renderer and mixes the work of the driver with the rasteriser.

## Consequences
- Positive: a 4K composition can be chosen, a soak run says how far behind its schedule it ended and that it ran at the size that was asked for, the matrix names every run a person with the hardware has to do, one page gives the commands, and the frame rate dependence of two feedback effects is a recorded fact that stops being forgotten.
- Negative: a project saved at 3840 x 2160 opens in an older program at 1920 x 1080; a 4K composition needs four times the targets (158 MiB at idle, more with feedback) and a weak card or a full memory is not protected beyond the existing budget; the matrix has more open manual tests.
- Neutral: no library was added, the settings and the projects of older versions load as before, the release files and the updater do not change.

## Open questions
1. **Trails and Hue Feedback.** Should they fade by a time constant like Time Echo and Accumulate (the look of every show with them changes, at 60 frames per second a little, at 144 a lot), or stay as they are and get an "exact" variant next to them?
2. **4K.** Should 3840 x 2160 stay a choice without any warning, or should the Resolution list say what it costs? Should the quality controller or the memory budget know it?
3. **Instancing.** `M-GEO-2` decides: if 1000 instances of a small mesh take more than a quarter of the frame time at the rate of the show on a real card, instancing is the next step. Is that the right limit?
4. **The drift limit.** Is 0.5 seconds per hour the right limit for a real graphics card, and should the gate judge it for runs on hardware?
5. **Soak lengths and rates for the release.** Which of `M-SOAK-2` to `M-SOAK-5` belong to the release checklist, and for how long (the proposal is 30 minutes each)?
