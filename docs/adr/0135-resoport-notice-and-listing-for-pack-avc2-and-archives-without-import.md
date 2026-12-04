# ADR 0135: ResoPort: a notice and a listing for .pack, .avc2 and archives, and still no import of them

- **Status:** Accepted for the notice, the listing and the tests on Linux. **Not accepted and not built:** any import of a Resolume `.pack` or `.avc2` file, and any import from a plain archive, because no description and no real file of a pack exists. Windows at run time, a real display and every other language than English and German are **not checked**.
- **Date:** 2026-12-04
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0108](0108-resoport-safe-archive-unpacking-without-a-pack-format.md), [RESOPORT_PACK.md](../RESOPORT_PACK.md), [RESOPORT.md](../RESOPORT.md), KI-48 in [KNOWN_ISSUES.md](../KNOWN_ISSUES.md), manual tests `M-RPK-1` to `M-RPK-6`

## Context
State at main `42cf08d` (0.110.0), block 7, prompt 06. The request is to support `.pack` and `.avc2` safely: analyse the format from real examples first, activate it only if the layout is proven, and otherwise say clearly what is missing.

- **VORHANDEN:** the safe unpacking unit of ADR 0108 (`src/core/resoport_pack.*`, rules for paths, Windows names, links, size, entry count and ratio, staging folder with a lifetime, cancel, 65,506 checks before this change), refusing `.pack` and `.avc2` by name.
- **FEHLEND:** a real `.pack` or `.avc2` file. None is in the repository, none could be obtained for this change, and the one description that was searched for in ADR 0108 does not exist. Nothing about the inside of such a file is known, so a reader would be a guess written as support.
- **FEHLEND, and found while reading the code:** nothing called the unit. A person who typed a `.pack` into the import dialog got "This file cannot be read as a Resolume composition"; the same file dropped on the window went to the media import and ended in "1 files skipped"; a file name on the command line was ignored, like every argument without `--` (ADR 0108 said the command line reads `.avc` files, and that was wrong: it never read any file). Nobody was told that the format is not supported, and nobody could look inside a file without renaming it.
- **TEILWEISE:** the unit knew four containers (zip, tar, xz, XML) and could list only a zip, without sizes per entry, and not a `.pack`.

## Decision
1. **No import of `.pack` or `.avc2` is activated.** The refusal by name stays in `unpack` and `inspect`. The extension list that declares support stays empty until `M-RPK-1` (a real example with a licence that allows keeping it as test data) has been done.
2. **A visible, honest notice** in all three ways a file can arrive: the path typed into the dialog, a file dropped on the window, a file name on the command line. It shows the file name, the container **as the first bytes say it**, why nothing is imported ("not supported because the format is not documented" for `.pack` and `.avc2`, "archives are not imported" for archives), what to do, and that nothing was changed. It is shown for a `.pack` or `.avc2` by name whatever the content is, and for any file whose first bytes are an archive whatever the name is (a `.avc` that is really a zip). A `.avc` file takes the old way unchanged.
3. **A listing without an import** (`investigate`, `formatInvestigation`, `inspectCommand`): the container, the entry list with sizes, the `.avc` files and the refused entries, through the same safe unit with the same limits. A zip is read from its directory and nothing is written; a tar and a tar.xz are unpacked into the staging folder (the format has no directory), read, and the folder is removed before the function returns. The extension gate is bypassed only inside the unit (`byContent`), so `unpack` and `inspect` still refuse `.pack` and `.avc2` and the import cannot reach a pack through the listing. It is reachable by the button in the notice and by `NyrexVJ --resoport-inspect FILE` (exit 0 listed, 2 refused or not listable, 1 unreadable).
4. **The container comes from the first bytes only** (`sniffSignature`, at most 512 bytes): zip, tar, xz, XML, gzip, bzip2, 7z, rar, zstd, SQLite, empty, unknown. The name never decides what a file is; it decides only whether the notice is shown for a file that no signature explains.
5. **File names in the output are text.** Control characters, direction overrides and look-alikes of `/` and `:` are replaced and a name is cut at 120 characters, so a hostile entry name cannot add a line or change a terminal.
6. **Windows:** the new tests build non-ASCII names from UTF-8 with `pathOfUtf8` and use no POSIX-only call; the Windows-only behaviour (device names and long paths on a real file system, junctions, `NyrexVJ.exe` as a GUI program that prints nothing to a console, a command line in the ANSI code page) is written as manual tests `M-RPK-4` to `M-RPK-6`. The two command-line tests are registered only when the build is not for Windows (`if(NOT WIN32)`), because the release program is a GUI program there.
7. **The documentation says what media references and licence limits mean** ([RESOPORT_PACK.md](../RESOPORT_PACK.md)): a listing shows names and sizes only; the media in a pack may be licensed content of someone else that NyrexVJ must not copy out of a pack on its own, and a list of names may reveal a client or a venue.
8. **KI-48 is rewritten from evidence:** what was run, what was not, and what the person sees.

## Alternatives considered
- **Read a `.pack` as a zip with an `.avc` inside** when the first bytes say zip. Rejected again, as in ADR 0108: it would be a guess written as support, and a pack that is a zip today may add an index or encryption tomorrow.
- **Import from a plain archive** (the unit exists and is tested). Not built: the prompt asks only to keep `.pack` and `.avc2` from being activated, and connecting archives means a staging folder that lives through the dialog, a new report source and a new place where a hostile file reaches the importer. The interface in ADR 0108 is still the plan.
- **Show the notice only for names.** Rejected: a `.avc` that is really a zip gave a parse error that blames the composition.
- **List a tar without unpacking.** Not done, as in ADR 0108: a second header parser could read a name differently from the extractor. The staging folder is the dry run and is removed.
- **A listing button without limits** to show everything in a hostile archive. Rejected: it would be the unpacking path without its protections.

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Import of `.pack` and `.avc2` | **Not built, not verifiable** | | `M-RPK-1` |
| Refusal by name stays in the import path | Done | `prepare` | `testUnverifiedExtensions`, `testInvestigateOtherContainers` |
| Container from first bytes (12 kinds) | Done | `sniffSignature` | `testSignatures` |
| Notice in the dialog, on the file drop, on the command line | Built, run under a virtual display | `drawFormatNotice`, `queueDroppedFiles`, `main` | `testExamineFile` (the decision), `interface-uitest` section `resoport-notice` (dialog and drop), `nvj_resoport_inspect_cli` (the text) |
| Listing of zip, tar, tar.xz without an import | Done | `investigate` | `testInvestigateZip`, `testInvestigateTar` |
| Listing of hostile and damaged archives (traversal, absolute, Windows names, links, bombs, huge declared sizes, truncated, flipped, nested) | Done | `investigate` | `testInvestigateHostile`, `testInvestigateDamaged`, `testInvestigateNested`, `testInvestigateFuzz` (seed 20261204, 900 inputs) |
| Cancel and nothing left in staging | Done | `investigate` | `testInvestigateCancel`, every refusal test |
| Command line `--resoport-inspect` | Done on Linux | `inspectCommand`, `main` | `nvj_resoport_inspect_cli`, `nvj_resoport_inspect_cli_refused` |
| Windows at run time | **Not verified** | | `M-RPK-2`, `M-RPK-4` to `M-RPK-6` |
| Media references and licence limits | Documented | RESOPORT_PACK.md | |

## Open decisions
These are choices that were made cautiously and that a maintainer may change.
1. **The command line opens the ResoPort window for an archive or a `.pack` name only.** A `.avc` on the command line still does nothing (it never did). Opening it would change the start of the program for every user who passes a file and is left to a maintainer.
2. **The two command-line tests are Linux only.** On Windows the release program has no console, so what it prints cannot be read by a test. A console build or a log file would remove the gap.
3. **A tar and a tar.xz listing writes to disk for a moment** (up to the size limit). The alternative is a second parser. The limits are those of ADR 0108 and are not based on a real pack.
4. **The command line reads a Windows argument in the ANSI code page** before it is converted to UTF-8, so a name with characters outside that code page can be wrong. Not changed here; `M-RPK-6` looks at it.
5. **The notice appears for any file whose first bytes are an archive**, even when the name is `.avc`. A person who named a zip `.avc` gets the archive notice, not a parse error.

## Measured
Linux, two cores, software OpenGL under a virtual screen. `nvj_resoport_pack_tests` ran 71,429 checks, 0 failed, with a stack of 1 MB (before this change: 65,506). The same file with the unit built with AddressSanitizer and UndefinedBehaviorSanitizer (a private build, not part of the project) ran the same checks with no report. `nvj_resoport_inspect_cli` and `nvj_resoport_inspect_cli_refused` passed, and so did `nvj_resoport_tests` (651 checks), `nvj_convert_tests` (413), and the other ResoPort tests of the tree. The section `resoport-notice` of the interface test ran 7 checks, 0 failed, and its two screenshots were looked at. The program was started with a `.pack` as its only argument and showed the notice (screenshot looked at). `--resoport-inspect` was run by hand on a text file named `.pack`, a zip named `.avc2`, a missing file, a tar and a tar.xz with links; the staging folder was empty afterwards. **Not measured:** anything on Windows, a real display, a graphics card, any language but English in a window, the time of a listing of an archive of gigabytes, a real `.pack`.

## Found on the way
A first run of the program under the virtual screen aborted in `App::recoverInterfaceFiles` with "basic_string: construction from null is not valid". The cause was not in this change: objects that were built while `src/app/resoport_dialog.hpp` was being edited by two changes at once had a different layout of `App` than the others (`iniPath_` at 0xc01b0 in one object, 0xc01c0 in another), and ninja did not see them as stale because they were finished after the header's time. Setting the time of the header again and building the dependents fixed it. This can happen to anyone who builds while another change edits a header that `app.hpp` includes; a full rebuild of the objects of `src/app` is the check.

## Open questions
1. **A real `.pack` or `.avc2`.** Is there a file that may be committed, trimmed, as test data? Until then the format is unknown.
2. **Where the listing should be offered** besides the button and the command line (a menu entry, the report).
3. **Whether a plain archive with exactly one `.avc` should be imported**, now that the notice and the listing show what is inside.
