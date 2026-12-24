# Releasing NyrexVJ

This page is the release checklist: what has to be true before a version is called a release, how that is checked, what a machine can check and what only a person on real hardware can. The limits below are **proposals**. The maintainer decides the real ones, and `tests/hardware/gates.json` is the one place they are written down.

Nothing on this page has been measured on a real graphics card yet. Where a number is named, it is a limit to be checked, not a result.

## What counts as evidence

Every report a run writes says which kind of machine produced it. The program reads the renderer string of OpenGL and puts one of three classes into the report (`conditions.graphics.validationClass`):

| Class | Meaning | Counts as |
| --- | --- | --- |
| `software-gl` | The vendor or renderer string contains llvmpipe, softpipe, swrast, lavapipe, software rasterizer, basic render, swiftshader or gdi generic | Automated evidence. Never hardware. |
| `virtual-gpu` | The string contains virgl, vmware, svga3d, virtualbox, vboxvideo, parallels, qxl or microsoft hyper-v | Automated evidence. Never hardware. |
| `gpu-reported` | Anything else. The program saw a renderer that is not a known software or virtual one | Possible hardware evidence. A person still has to say what machine it was, and that goes into `tests/hardware/results.json`. |

The class is a guess from a string. A software or virtual renderer whose name is not in those lists would be called `gpu-reported`; that is why a hardware result also needs a named tester, the driver and the machine, and why `scripts/check_test_matrix.py` refuses a hardware result whose system or driver names a software renderer or a virtual machine.

The continuous build only ever produces `software-gl` runs. Its summary says so at the top of every run.

## The gates

`scripts/release_gate.py` reads the report of a run (`--bench-out file.json` of `--soak`) and judges it against `tests/hardware/gates.json`. It has three profiles:

| Profile | Where it runs | Minimum length | Judges |
| --- | --- | --- | --- |
| `smoke` | Every change in the continuous build, software OpenGL | 5 s | Crash freedom, a finished report, no OpenGL error, no failed clip, a frame that is not stuck. No growth, no frame time limits. |
| `soak` | The manual workflow `soak`, any renderer | 600 s | The same, plus growth of memory, graphics estimate, threads and handles. A stall check on frame times, but no performance limits. |
| `hardware-release` | A real graphics card, by hand | 1800 s | The same, plus the frame time limits below. Refused when the run is not `gpu-reported`. |

### What each gate means

| Gate | Meaning | Limit |
| --- | --- | --- |
| G-FORMAT | The report names the system, build, graphics driver, resolution, clips, effects and duration | all present, clips not empty |
| G-EXIT | The program ended with exit code 0. A crash gives another code. | 0 |
| G-FINISHED | The report is the final one. A run that was cut off or crashed leaves `finished` false. | true |
| G-CLASS | The class of the renderer. `hardware-release` needs `gpu-reported`. | profile |
| G-DURATION | The run was long enough for the profile | see table above |
| G-FRAMES | At least one frame was drawn | 1 |
| G-GLERROR | No OpenGL error was seen | 0 |
| G-FAULTS | No clip that was supposed to play failed (media runs) | 0 |
| G-GROWTH | Memory of the process, the estimate of graphics memory, threads and handles did not grow above their limits between the first and the last third of the run, after the first quarter | proposals below |
| G-STALL, G-SPREAD, G-PROGRESS | Software and virtual runs: the longest gap between two frames, P99 against the median, frames per second | 10 s, 20 times, 0.5 fps. These only catch a hang. |
| G-FRAMETIME | Real graphics card: the percentiles of the work time of a frame against the frame period | see below |
| G-PICTURE | The picture watch of the soak run saw no unexplained black picture, no frozen picture and no watchdog alarm, took at least one sample and left no phase open at the end. A report without picture watch data, with the watch switched off, or with faults injected into the run does not pass where the profile requires the gate. In `smoke` and `soak` the numbers are shown and not judged. | 0 alarms, 1 sample; the longest phases, the recovery time and the cost of the watch have no limit (`null`) |

Growth limits (the same ones the soak run uses): process memory 64 MiB or 10 percent of the starting value, whichever is larger; graphics memory estimate 16 MiB or 5 percent; threads 2; handles 16. They are judged only for runs of at least 60 seconds and only on the median of the first and the last third of the samples after the first 25 percent of the run. The estimate counts what the program allocates itself; the driver can use more. `scripts/measure_live.py` is the outside check, and `--live` lets the gate judge its report as well.

Frame time limits for `hardware-release` (proposals, with the frame period of the target frame rate, 16.7 ms at 60 fps):

| Measure | Limit |
| --- | --- |
| P95 of the work time | at most one period |
| P99 of the work time | at most 1.5 periods |
| Longest work time | at most 100 ms |
| Frames over one period | at most 2 percent |
| Missed frames (a gap of more than 1.5 periods between two frame starts) | at most 0.5 percent of the frames |
| Achieved frame rate | at least 97 percent of the target |

A value that is missing counts as a failure, not as a pass.

The percentiles of `workMs` and `intervalMs` in a soak report cover every frame of the run. They come from a logarithmic histogram with a fixed size, so the 50th, 95th and 99th percentile are within 0.5 percent of the exact value (`relativeError` and `method` say so in the report), while count, minimum, maximum and average are exact. Older programs took the percentiles from the last 400,000 frames only, which is about 46 minutes at 144 frames per second: the report of a longer run from such a program describes the end of the run, not all of it.

### Running a gate

```
NyrexVJ --fresh --no-update-check --no-welcome --soak 1800 --soak-media FOLDER --bench-out soak.json
python3 scripts/release_gate.py soak.json --profile hardware-release --exit-code 0
```

Use the real exit code of the program for `--exit-code`. `--live device.json` adds the report of `scripts/measure_live.py` (give it `--system`, `--driver`, `--build`, `--resolution`, `--clips` and `--effects` so it names its conditions too). `--json file` writes the verdicts, `--summary file` appends a Markdown table. The output, the JSON (`limits`) and the summary carry the line "Limits: Proposed limits. The maintainer decides the real ones. Nothing here has been measured on a real graphics card." from `gates.json`, so a verdict is never read as a decided limit.

### Comparing with an earlier run

`--baseline FILE` takes the report of an earlier run and shows how this run differs from it: the work time P50, P95, P99 and longest, the achieved frame rate, the share of frames over one period, the share of missed frames, the longest gap between two frames and the numbers of the picture watch (alarms, longest black and frozen phase, longest recovery, cost of the watch), each with the difference and the words better, worse or same. The two runs are compared only if the baseline was finished and both have the same renderer class, graphics card name (the renderer string the driver reports), resolution, target frame rate, scenario, clips and effects. Otherwise the gate `B-COMPARE` says "not comparable" and names what differs: two different cards are never compared, because that is the usual way to compare the wrong things. `--any-renderer` lifts only the card name rule, for a comparison between cards that someone wants on purpose. A different driver, operating system, processor or build does not stop the comparison; it is listed as "not checked for comparability".

`--baseline-dir FOLDER` takes the newest report in the folder that is comparable with this run (the highest build version wins, then the later file name) and compares with it. When no report in the folder matches, the gate `B-COMPARE` is skipped and says "not run"; a folder that does not exist is an error. When both options are given, `--baseline` is used and the folder is ignored.

The differences are shown, not judged. A difference becomes a failing gate only when the maintainer writes a number for it under `regression` in `tests/hardware/gates.json` (`workP50IncreaseFraction`, `workP95IncreaseFraction`, `workP99IncreaseFraction`, `achievedFpsDecreaseFraction`, `overBudgetFractionIncrease`, `missedFractionIncrease`). Every value is `null`, and only a profile that judges frame times (`hardware-release`) applies them, so nothing is blocked today. A missing value counts as a failure once a limit is set.

No baseline run is stored in the repository. A baseline of v0.102.0 cannot be rebuilt: no version was ever tagged (the only tag and release is `nightly`, which is replaced on every push), and the soak reports of older runs would be software OpenGL at 2 to 5 frames per second, which compares noise. See KI-61. Store a baseline only from a real run on a real graphics card, with its `conditions` block, next to the release it describes. The folder `tests/hardware/baselines` is the place `--baseline-dir` is meant for. `scripts/check_release.py` refuses a report in it that is not finished, is not class `gpu-reported` or names no card, so a software run cannot become a baseline by accident. The folder does not exist today: no real baseline was ever recorded, and every baseline comparison is `not run`.

`--soak-media FOLDER` imports the files in FOLDER (images, videos and 3D models, at most what the media limits allow), launches a clip on a layer every second second and clears a layer every ninth, and counts a clip that fails while it is supposed to play. It replaces the look changes of an ordinary soak. At least two usable files are needed.

### The smoke run

`scripts/smoke_run.py` starts the program the way a person does and judges what comes back, so that a build that compiles but does not come up is caught. It needs only Python 3 and runs on Linux and Windows. Each stage runs in its own scratch data folder, with a hard time limit, and the whole process tree is killed when the limit is reached:

1. `--check-shaders`: exit code 0 and the log line "All shaders compiled". Exit code 1 means that a shader does not compile, 2 that all of them compile but a transition does not begin with the old picture or does not end with the new one. The Mac jobs only warn about 2, because the software renderer of Apple computes `asin`, `sin` and `cos` less exactly than a graphics card.
2. `--soak 10 --bench-out`: exit code 0, and the report judged by the `smoke` profile of the gate.
3. `--frames 30 --screenshot`: exit code 0, and the PNG is read back. A picture with a mean brightness below 2 of 255 and fewer than 0.1 percent lit pixels is black and fails, unless `--allow-black` is given.

Every stage also fails on a crash report in `recovery/crash-report.txt`, an exit by signal or exception, a missing `nyrexvj.log`, a time out, and the log lines "Could not create a window" and "Shader failures". With `--crash-control` the script adds a negative control: `--crash-test` has to end the program abnormally and leave a crash report, and the start after it has to work and draw.

```
python3 scripts/smoke_run.py --binary build/NyrexVJ --work smoke --out smoke/artifacts/smoke-report.json --crash-control
```

The result is `nyrexvj-smoke-report` (schema version 1): `status` (`passed`, `failed` or `no-context`), the exit code of each stage in `exit_codes`, `timed_out`, `crash_report`, `black_frame`, the renderer and its class, the gate results of the soak stage, the numbers of the screenshot, every stage with its problems, and the run time. The exit code of the script is 0 for passed, 1 for failed, 2 for a wrong call and 3 for `no-context`: no OpenGL 3.3 core context could be created, so nothing could be judged. The release program has no console on Windows, so the script reads `nyrexvj.log` from the data folder.

The class of the renderer comes from the soak report. A smoke run on a hosted runner is `software-gl` at best and never hardware evidence; on a real PC the same script gives `gpu-reported`, and the hardware result still needs a person and an entry in `tests/hardware/results.json`. The soak run reads no pixel of the output and the smoke run looks at one picture only, so a soak that turns black half way still passes the gates (see KI-44).

### The self tests on Windows

`scripts/run_selftests.py` runs the self tests that are built into the program one after the other, each with an empty data folder and a time limit, and goes on after a failure. At the end it prints a table, and for a failure the lines that say why, the crash report and the end of the output. The job `windows-run` uses it for `NyrexVJ.exe` in three parts (`basics`, `interface`, `picture`), with Mesa llvmpipe as software OpenGL beside the program. The script works on every system:

```
python3 scripts/run_selftests.py --binary build/NyrexVJ --part basics --work selftests
python3 scripts/run_selftests.py --binary build/NyrexVJ --only stress --only record
```

## What the continuous build proves and what it does not

| Job | Runs | Proves | Does not prove |
| --- | --- | --- | --- |
| windows | Build, `ctest` (unit tests, including the file format tests), the consistency checks, and an informational smoke run of `NyrexVJ.exe` (`continue-on-error`) | The program compiles and the unit tests pass on Windows (run 47180027269: 105 of 105 tests, 391 s) | The program running on Windows. The one smoke run on record ended with `no-context` after 0.3 s, so no stage of `NyrexVJ.exe` was judged |
| windows-run | The smoke run, the interface test and most self tests with the finished `NyrexVJ.exe` and Mesa llvmpipe, informational (`continue-on-error`) | The program starts, draws, records, runs its interface and ends on Windows, as far as the table of the run says passed | A real graphics card and its driver, Spout, projectors, VRChat, sound (a hosted runner has no output device) |
| linux | Build, `ctest`, the self tests, the smoke run (shaders, a 10 s soak through the `smoke` gate, a screenshot that must not be black, a crash and the start after it), a 6 s soak and a 20 s media soak through the `smoke` gate, restart test | The program runs on Linux with Mesa llvmpipe on a virtual display, starts, draws, changes clips, ends without a crash or an OpenGL error, and starts again after a crash | A real graphics card, a driver, a projector, audio devices, MIDI, NDI or Spout, VRChat |
| linux scene variants | The 3D loader and renderer with and without Meshopt and Draco | The loader builds in both configurations | Real graphics cards |
| soak (manual only) | `workflow_dispatch` with a length in seconds, up to 7200 | A long software run with changing media: crash freedom and growth | The same as above, and no video (the workflow builds without FFmpeg) |

The `windows` job is the only evidence for Windows, and today it is evidence for the build only. The first run that executed its smoke steps (GitHub Actions run 47180027269, main `eaf957d`, 2026-12-03) showed three things:

- The program built and `ctest` passed, 105 of 105 tests in 391 s.
- The smoke run of `NyrexVJ.exe` ended with the status `no-context` after 0.3 s: the first stage, `--check-shaders`, exited with code 1 and the script found no OpenGL 3.3 core context, so the other stages were skipped and nothing about the program was judged. The step showed exit code 1 although the script's own code for `no-context` is 3, and both smoke steps are `continue-on-error`, so the API lists them as `success`. The status of the Windows smoke run is therefore read from `smoke-report.json` and never from the step: the step "Read the status of the Windows smoke run from its report" prints it and writes a warning annotation, and the release notes list it.
- 4 of the 32 tests of `scripts/test_smoke_run.py` failed on Windows. The stand-in program wrote its log with Windows line endings, which left a carriage return in the text read back, and its crash exit code did not fit the integer that `os._exit` takes, so it ended with code 1 instead of an exception code. Both are repaired in the script and in the stand-in, and the same log with Windows line endings and the size of the exit code are now tested on Linux. The repair was **not run on Windows**.

The smoke steps stay informational until a run shows an OpenGL context and passed stages. Mesa llvmpipe as `opengl32.dll` is one way to get a context; it was not set up, because nobody has run it there, and a pinned source and its licence have to be checked first (the choice is open, see ADR 0123). Anything that depends on Windows at run time (Spout, the Windows system information in the report, the driver, hot plugging) is manual.

### Time limits and tags

Every job has a time limit (`timeout-minutes`), so that a hang ends in a red job and not after the six hours that GitHub allows: `windows` 75, `linux` 120, `linux scene variants` 30, `macos` 180 and `publish` 15 minutes. These are proposals, about twice the longest successful job among the 35 most recent push runs read with the GitHub API (windows 37.1, linux 61.0, scene variants 13.4 minutes; `publish` took at most 0.4 minutes and gets a generous 15). The median of the Linux job was 42 minutes, so a slow runner can take much longer than usual without a hang. The limit of the `linux` job has to grow when the self tests grow. A job that hits its limit fails, and a failed `linux` job means no release. The software renderer of Apple compiles a transition in up to 18 seconds, so the shader check of an Intel Mac took between 19 and more than 30 minutes with the same shaders; its step has 75 minutes.

A tag has stricter rules than a push to main. The build fails without the FFmpeg libraries (a push to main still builds without them, without video), `publish` waits for the scene variants and refuses a release when one failed, and `check_release.py --release` runs. A push to main publishes the nightly build when the `windows` job passed, also when the Linux job or a scene variant failed; the release notes then say so in the table of the evidence list. Neither a version release nor the nightly build waits for the macOS jobs: the release appears with the files for Windows and Linux and a sentence in its notes, and the job `publish-macos` adds `NyrexVJ-macos.zip` and the new `SHA256SUMS.txt` and takes the sentence out when both Macs are through (`scripts/add_macos_files.sh`, only for a release whose tag is on the same commit). When GitHub has no free Mac, the jobs end as cancelled after 15 minutes. Run the cancelled or failed jobs again later (`gh run rerun --failed`), and the files follow then. Until they are there, the program on a Mac offers no update. Nothing retries a job: a red job that turns green when it is run again is a flake, and its first log is kept in the issue before the run is repeated.

### The evidence list

`scripts/release_evidence.py` answers "what was run, what passed, what failed and what was not run" for the build in one list. It reads `tests/hardware/results.json`, `tests/hardware/matrix.json` and the list `hardwareGates` of `tests/hardware/gates.json` (`M-RQ-1` to `M-RQ-4`, `M-LIVE-1` to `M-LIVE-9`, `M-SOAK-1`, `M-VRC-1`, `M-DISP-1`), the results of the jobs, the smoke reports and the gate results of the soak runs. For each hardware gate it says:

| Status | Meaning |
| --- | --- |
| `passed` | A hardware result with a named tester and evidence is recorded, and no failed result is dated on or after the newest pass. The line shows date, build, tester, card and platform, the evidence, and "(not this build)" when the result was recorded for another version |
| `failed` | The newest hardware result failed (a pass and a failure on the same day count as failed). An earlier pass is mentioned, never used to hide it |
| `not run` | No hardware result is recorded. This is the state of every gate today |

A result counts only when it passes the rules of `scripts/check_test_matrix.py`: the test is a manual test, the card is not `software`, the environment, system and driver name no software renderer or virtual machine, the tester is named, the conditions are complete, and the evidence is a link (http or https) or a path of a file that exists in the repository (a list of them is fine, free text is refused). A result that breaks a rule is listed as a problem, does not count, and makes the script exit with 1. An automated result never moves a hardware gate, however many there are.

The program runs are listed next to it with the status read from their reports: `passed`, `failed`, `no-context` (no OpenGL context on the runner, "this is not a pass"), `incomplete`, `unreadable` or `not run` when there is no report. The banner names the renderer class of the automated runs and says that they are not a validation on a real graphics card; the class of a Windows run without a context is unknown and does not change it.

The continuous build runs it in three places. Both jobs run `test_release_evidence.py` and `release_evidence.py --check` (the gate list names only manual tests of the matrix, every result follows the rules) in the Python block before the build. The Windows job runs it with `--brief --annotate` for the smoke report. The `publish` job runs it with the job results and the downloaded reports, appends the table to the step summary and to the release notes of the nightly build and of a version release (there folded under "Test evidence of this build"), and keeps `release-evidence.json` and `release-evidence.md` as the artifact `release-evidence`. If the script fails, a nightly gets a note that the report could not be created and a tag is not published. `--fail-on-failed` makes a failed hardware gate fail the script; the workflow does not use it (ADR 0123, open decision).

### Frozen plugin API headers

`tests/plugins/abi/v1_0`, `v1_1` and `v1_2` hold the plugin header as each API minor version was released, and plugins built with them run in the tests. `tests/plugins/abi/FROZEN.sha256` lists their SHA-256 sums (computed over the file with Windows line endings turned into Unix ones, so a checkout with `autocrlf` gives the same sum; `sha256sum -c` gives the same result on Linux). `scripts/check_release.py` fails when a frozen header changed, when a folder `vMAJOR_MINOR` has no line, when a line has no file, when a header declares another API than its folder says, when a frozen header has no layout test (`tests/plugins/abi_layout_vMAJOR_MINOR.c`), when the current header `plugins/include/nyrexvj_plugin.h` differs from the frozen header of its own version, and when the current header is older than a frozen one.

The 1.3 header is not frozen. 1.3 is the current header and no version was tagged with it, so a change to it is not caught yet. Freeze it with the tag that releases it (step 7 of the checklist).

## The checklist

Work through this from top to bottom. Record the answers in the release issue or the pull request, with the file or the link that shows it.

### 1. The change

1. The work has an issue and its own branch, and a pull request that says what was tested and what was not.
2. `python3 scripts/check_release.py` passes: the version in `CMakeLists.txt` is the newest entry of `CHANGELOG.md` and `CHANGELOG.de.md`, both READMEs name it, every line of both changelogs starts with a kind (New, Change, Fix, Removed, Note; Neu, Änderung, Fix, Entfernt, Hinweis), the lines of a version come in that order, and each line has the same kind in the same place in the other language, every decision file has its row in `docs/DECISIONS.md`, every command line option of `src/main.cpp` is named in a document, every script a workflow names exists, the release documents exist.
3. `python3 scripts/check_i18n.py`, `python3 scripts/check_test_matrix.py`, `python3 scripts/build_manual_site.py --check`, `python3 scripts/test_release_gate.py`, `python3 scripts/test_check_release.py`, `python3 scripts/test_check_test_matrix.py`, `python3 scripts/ki_matrix.py --check`, `python3 scripts/test_ki_matrix.py`, `python3 scripts/test_release_evidence.py`, `python3 scripts/release_evidence.py --check`, `python3 scripts/test_workflows.py` (needs PyYAML), `python3 scripts/test_smoke_run.py` and `python3 scripts/test_measure_live.py` pass.

### 2. The continuous build

4. The `windows`, `linux`, the four `linux-selftests` parts and both `linux scene variant` jobs are green on the commit that will be tagged. A unit test that fails gets a second try in the same job (`ctest --repeat until-pass:2`), because some of them measure time on a shared machine; the log shows both tries. (`publish` is skipped on a pull request, and it refuses a tag when the Linux job, a part of the self tests or a scene variant failed. Look at the macOS jobs yourself: they do not hold up a release.)
5. The summary of the `linux` job shows the smoke run and the two smoke gates passing and says "Software OpenGL only". The artifacts `smoke-linux`, `soak-software-gl` and `selftest-reports-linux-1` to `selftest-reports-linux-4` hold the reports, logs and the screenshot. The artifact `smoke-windows` is informational: read its `status` (the summary of the `windows` job and the release notes print it) and write it into the release issue, but do not treat it as a pass until a run shows an OpenGL context. Read the evidence list in the release notes or in the artifact `release-evidence`: every hardware gate that says `not run` is not run, whatever the rest says.
6. For a release, run the workflow `soak` once with 1800 seconds or more and keep the artifact. It judges growth on software OpenGL; it does not replace step 8.

### 3. File formats

7. Presets, settings, venues, cues, timelines and controller profiles still load: `nvj_compat_tests` passes. If a format changed on purpose, write the fixtures of the new version (`nvj_compat_tests --write-fixtures tests/data/compat`, then change `kNewest` in `tests/test_compat.cpp` and keep the older files), name the change under "Changed" in the changelog and say in the pull request what an older program does with the new file. See [COMPATIBILITY.md](COMPATIBILITY.md). If this release raises the plugin API minor version (`NYREXVJ_PLUGIN_API_MINOR` in `plugins/include/nyrexvj_plugin.h`), freeze the header with it: copy it to `tests/plugins/abi/vMAJOR_MINOR/`, add its line to `tests/plugins/abi/FROZEN.sha256` (`sha256sum`), add `tests/plugins/abi_layout_vMAJOR_MINOR.c` with its entry in `CMakeLists.txt`, and build a plugin with the frozen header like `nyrexvj-compat12`. From then on the header is never edited; `scripts/check_release.py` fails when it is.

### 4. Real hardware

8. On a PC with a real graphics card, run test `M-RQ-1` (the soak with changing media and the `hardware-release` gate) and record it in `tests/hardware/results.json` with the `conditions` block (system, driver, resolution, clips, effects, duration), the tester, and the evidence as a link or the path of a file in the repository (free text is refused). The evidence list names the gate `passed` only then. Use `docs/templates/measurement-report.json` for the numbers and `docs/templates/test-log.md` for the log.
9. Repeat the compatibility pass `M-RQ-2` for every combination the release notes call supported (graphics card vendor and operating system). A combination without a recorded pass is "untested" in [COMPATIBILITY.md](COMPATIBILITY.md); do not call it supported.
10. Run the manual tests of the areas the release changed. The table in [TESTING.md](TESTING.md) lists which are open.
11. For a show release: run `M-VRC-1` (next to VRChat), `M-DISP-1` (displays and projectors) and `M-SOAK-1` (three hours). They are the tests that decide whether the program survives an evening. The live gates `M-LIVE-1` to `M-LIVE-9` add the smoke run on a real Windows PC, the two hour and the eight hour soak, the RTX 4080 runs at 1920 x 1080 with 144 frames per second and at 3840 x 2160 with 60 frames per second next to VRChat and OBS, and the display, driver reset, audio and network faults. Use [templates/live-hardware-protocol.md](templates/live-hardware-protocol.md). Every one of them is open until a person has run it; a block that was not run says "not run".

### 5. Known problems

12. Walk through [KNOWN_ISSUES.md](KNOWN_ISSUES.md). For each entry, try the reproduction steps if the release touched that area, update the entry, and set `Checked at version:` to the version being released. `python3 scripts/check_release.py --release` fails until that line matches. Add every problem found on the way with its steps. [KI_MATRIX.md](KI_MATRIX.md) shows every entry with its status, tests, hardware and evidence; `python3 scripts/ki_matrix.py --blockers` lists what the proposed release rules would block, and `python3 scripts/check_release.py --ki-blockers fail` turns that list into a failing check (the default only prints it).

### 6. Tag and publish

13. The maintainer pushes the tag `vX.Y.Z`. The build refuses a tag that does not match the version in `CMakeLists.txt` and runs `check_release.py --release`.
14. After `publish` ran, download the files from the release page and check them against `SHA256SUMS.txt`. Start the downloaded program on a clean machine with `--fresh` once.

### 7. Sign-off

Copy this table into the release issue. Every row needs a name or a link; "n/a" needs a reason.

| Item | Done by | Evidence |
| --- | --- | --- |
| Checks of step 1 | | |
| Jobs of step 2 green | | |
| Fixtures of step 3 | | |
| `hardware-release` gate on a real card (graphics card and driver named) | | |
| Compatibility pass per supported combination | | |
| Manual tests of the changed areas | | |
| Live gates `M-LIVE-1` to `M-LIVE-9` (run, or "not run" with a reason) | | |
| Known issues walked through | | |
| Tag, release files and checksums | | |

## Rollback

There is no automatic rollback of the data folder, but the program can go back to an earlier version. Settings, Updates, Versions lists the newest build and every finished version and installs the one that is chosen, after it copied `settings.json` to `settings.before-<version>.json`. Going back switches the automatic update checks off. The list reads the releases `v<version>` of the repository. The workflow `archive-versions` creates a missing one from the files of the continuous build of that version (`scripts/archive_versions.py`, the files and `SHA256SUMS.txt` stay on the release page) and runs after every green build of `main`; by hand it runs with `gh workflow run archive-versions.yml`, with `dry_run` first and with `only` to limit it to some versions. The release needs the tag `v<version>`, and GitHub does not let the workflow token create a tag on a commit that changes a workflow file and was pushed straight to `main`, only on the head of `main`. So the `publish` job of `build` moves the tag `v<version>` to every green commit of the version on `main` (as long as the release does not exist) and, when Linux and the scene variants passed and the tag is on that commit, creates the release `NyrexVJ v<version>` on it as a normal release marked Latest, with the files of the build, the section of the changelog, a Full Changelog link to the version before and the evidence list. The notes come from `scripts/archive_versions.py --notes <version>`. A release that is already there is not replaced on `main`; later commits of the same version reach only the nightly build. If the release could not be created, the archive workflow creates it on that tag. The archive workflow also turns every version release that is still a prerelease or has another title into a normal release named `NyrexVJ v<version>`, without changing which release is Latest, and creates its own releases the same way. The nightly build stays a prerelease, because the update check of the nightly channel reads it, and it stays at the top of the release list because GitHub orders the list by the date of the tag and its tag is always on the newest commit. A version whose tag is missing, for example one from before this step, needs `git tag v<version> <commit>` and `git push origin v<version>` from a person (push more than three tags at once and no build starts). A version whose build no longer exists has no release and does not appear in the list.

Files in the user data folder are not replaced by an update. Presets, settings, venues, cues, timelines and controller profiles written by a newer version load in an older one only as far as that older version knows them, see [COMPATIBILITY.md](COMPATIBILITY.md). Keep a copy of the data folder before a release that changed a format, and say so in the release notes.

## What this page does not do

It does not decide that a release is good. A green gate says that the limits held in one run on one machine. A person signs the release.
