# ADR 0144: Switching between program versions, a release for every finished version, and an interface that follows the display scale by default

- **Status:** Accepted (0.115.0). Not tried against a real GitHub download of an older version and not tried on a real Windows screen with a display scale above 100 percent.
- **Date:** 2026-12-05
- **Owners:** Maintainers (pending assignment)
- **Related:** [RELEASE.md](../RELEASE.md), [COMPATIBILITY.md](../COMPATIBILITY.md), [INTERFACES.md](../INTERFACES.md)

## Context

Three requests came together: go back to an older version of the program when a new one has a bug (and forward again later), let the interface follow the scale that Windows sets for the screen (a person with 200 percent saw a very small program), and bring back the manual interface size that 0.114.0 had locked at 100 percent.

Before this change the updater only knew the newest build. GitHub had one release, `nightly`, that the CI replaced on every green build of `main`, so an older version could not be downloaded from anywhere stable.

## Decision

1. **Every finished version gets a release `v<version>`** with the Windows and Linux files, `SHA256SUMS.txt` and the changelog of that version, marked as a pre-release so that `nightly` stays the latest release. `scripts/archive_versions.py` creates the missing ones from the files of the CI build of the commit that introduced the version. The workflow `archive-versions` runs it after every green `build` on `main` and by hand (`workflow_dispatch`, with `dry_run`). The version that is the current `main` is skipped unless `--include-current` is given, so a version is archived once the next one is on `main`. A version whose CI files no longer exist gets no release and does not appear in the list.
2. **Settings, Updates, Versions** lists the newest build and every `v<version>` release, newest first, and installs the chosen one with the existing updater path (download, SHA-256 check against `SHA256SUMS.txt`, replace the program file, Restart now). The list is loaded only when the person presses Load version list.
3. **Going back protects the person.** The settings file is copied to `settings.before-<version>.json` in the data folder first; if the copy fails nothing is switched. Going back switches the automatic update checks off, otherwise the older version would update itself to the newest one at the next start. The warning says that an older version reads files of a newer one only as far as it knows them ([COMPATIBILITY.md](../COMPATIBILITY.md)).
4. **The interface follows the display scale by default.** Match the display scale is on from the start (stored only when it is off) and the scale is `display scale x interface size`, with the display scale between 0.75 and 4.0, the interface size between 0.7 and 2.5 and the product at most 4.0. The first window is made as much larger as the display scale of the main screen says, as far as the screen has room. A window size that was changed stays.
5. **The manual interface size is back** (slider, View menu entries, `Ctrl+=`, `Ctrl+-`, `Ctrl+0`). This reverses the lock at 100 percent of 0.114.0.

## Alternatives considered

- **Keep the scale locked at 100 percent.** Rejected: a screen at 200 percent made the whole program small, and the lock took away the only way to correct it.
- **Follow the display scale and drop the manual size.** Rejected: the display scale is a property of the screen, not of the distance to it, and a person at a large screen wants to go beyond it.
- **Keep older versions as files in the repository or in the data folder of the program.** Rejected: binaries do not belong in the repository, and a copy in the data folder would double the program for people who never go back.
- **Switch to an older version without a backup of the settings.** Rejected: a newer version may have written settings that an older version drops on its next save.

## Consequences

- About 85 pre-releases appear on the releases page after the first run of the workflow. Three versions (0.46.0, 0.50.0, 0.93.0) have no CI build and no release.
- GitHub refuses a release `--target <commit>` for a commit that changes a workflow file and has no branch or tag, because the workflow token has no `workflows` right. In the first run this failed for the versions 0.105.0 to 0.114.0 (commits pushed straight to `main`). The script now tries the commit as target, then creates the tag through the refs API, then creates a commit with the same files on top of the commit and tags that one, and reports every refusal. A first test showed that the tag and a branch on the commit itself are refused as well; the archive commit is not yet confirmed against GitHub.
- The archive script was tested with mocks and a dry run against the REST API. The download of the CI files happens only inside the GitHub workflow, because the sandbox that wrote it cannot download them.
- The size of a program window and the display scale were tested under X11 with a simulated display scale. A real Windows screen with 150 or 200 percent is not tried.
