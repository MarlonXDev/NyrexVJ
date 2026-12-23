# ADR 0174: The Windows program runs in the build, and crash reports name the place

- **Status:** Accepted (0.137.0). The crash report was tested on Linux; the Windows part and the new job are read against the documentation until the first run of the build with them.
- **Date:** 2026-12-23
- **Owners:** NyrexFur (MarlonXDev)
- **Related:** [ADR 0101](0101-smoke-run-and-whole-run-percentiles.md), [ADR 0123](0123-release-regression-gates-evidence-list-baseline-and-frozen-plugin-headers.md), [RELEASE.md](../RELEASE.md), [LIVE_RELIABILITY.md](../LIVE_RELIABILITY.md)

## Context

Most people run NyrexVJ on Windows, but no test ever started `NyrexVJ.exe`: a hosted Windows runner has no graphics card and gives no OpenGL 3.3 context (KI-4). And when the program crashes on somebody's computer, `crash-report.txt` said that it crashed, not where, so a report could not lead to the cause.

## Decision

1. **Mesa llvmpipe next to the program, only in a job of its own.** The job `windows-run` takes the finished `NyrexVJ.exe`, puts `opengl32.dll` and `libgallium_wgl.dll` of one version of [mesa-dist-win](https://github.com/pal1000/mesa-dist-win) (MIT licence) beside it after checking the SHA-256 of the archive, and runs the smoke run and `scripts/run_selftests.py`. The files of Mesa are never part of a release, and the job has no right to write.
2. **Informational for now.** `continue-on-error`, and `publish` does not wait for it. It can become required after some green runs.
3. **`nvj_windows_audio_tests` opens the sound of a program on the runner.** It lists devices, listens to its own sound, to everything else and to a program that does not run, changes quickly and stops, each step with a limit. A runner without an output device cannot compare the sound itself, then only the way there and back is checked.
4. **The crash report has a list of places.** `frame: NyrexVJ.exe+0x1a2b3c`, one line per call, up to 48, and on Windows `access:` with the address of a wrong read or write. The summary is written first and the automatic restart is started before the places are collected, so a damaged stack costs neither. No memory is allocated.
5. **The names are kept outside the program.** The linker map of the Windows build and the symbol list of the Linux build are artifacts of the build (`NyrexVJ-symbols-windows`, `NyrexVJ-symbols-linux`). `scripts/crash_places.py report symbols` writes the function names into a report.

## Alternatives considered

- **Minidumps.** They contain memory of the program, and with it names, addresses and stream keys. A person would have to send tens of megabytes. The list of places is a few lines and holds nothing private.
- **Debug information in the release.** It would make the download several times larger for a file that is needed when something goes wrong.
- **A runner with a graphics card.** It costs money and has to be looked after. It would show more than software OpenGL; the manual gates stay for that.

## Consequences

- The build takes one more job of up to 110 minutes in three parts. It does not delay a release.
- Artifacts are kept for 90 days, so the names of an older version are gone after that. Building the same commit again gives the same map only with the same compiler.
- Software OpenGL says nothing about a real driver, Spout, a projector or VRChat next to the program.
