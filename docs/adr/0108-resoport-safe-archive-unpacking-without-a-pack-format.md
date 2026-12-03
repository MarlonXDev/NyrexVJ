# ADR 0108: ResoPort: safe unpacking of plain archives into a staging folder, and no .pack format

- **Status:** Accepted for the unpacking unit and its rules, with tests on made-up archives (zip, tar and, by hand-made stored data, tar.xz) on Linux. **Not accepted and not built:** any reading of a Resolume `.pack` or `.avc2` file, because no description and no real file exists; connecting the unit to the dialog, the file drop and the command line; Windows at run time.
- **Date:** 2026-12-03
- **Owners:** Maintainers (pending assignment)
- **Related:** [RESOPORT.md](../RESOPORT.md), [RESOPORT_PACK.md](../RESOPORT_PACK.md), [ADR 0093](0093-resoport-inventory-report-backup-and-safe-media.md), [ADR 0094](0094-resoport-layer-groups-and-the-first-real-files.md), [ADR 0099](0099-resoport-transactional-import-and-complete-migration-model.md), KI-37 and KI-48 in [KNOWN_ISSUES.md](../KNOWN_ISSUES.md)

## Context
State at main `663d22e` (0.105.0). The request (prompt 09) is to read `.pack` containers "only from verified examples and a specification", with safe unpacking, protection against path traversal, media references, placeholders and version detection, without duplicating the deck choice, the modes, the transaction or the path resolution that exist.

- **VORHANDEN:** the `.avc` reader and importer (ADR 0099); `nvj::archive::extractZip`, `extractTar` and `extractTarXz` in `src/core/archive.cpp` (own inflate, CRC check, path check `safeRelativePath`, default limits of 1 GiB, 512 MiB and 20,000 entries), used so far only for the FFmpeg download; the media finder, placeholders and content merge of ResoPort, which already run on any folder.
- **TEILWEISE:** the archive unit is safe against the cases of its own tests (`../` paths, an absolute path, a Windows drive, a zip symlink, a tar link to a path), but for a foreign archive it is too lax: it takes the same name twice and overwrites silently, it **creates** tar symlinks, it does not know Windows device names or names that end in a dot, it has no limit on the ratio between the packed and the unpacked size, it checks the zip directory against the file size only, and a failure leaves the files that were written. It has no listing without writing.
- **FEHLEND:** a `.pack` or `.avc2` file of any kind; a way to hand an archive to the importer; a staging folder with a lifetime; a clean-up after a crash.
- **NICHT VERIFIZIERT:** what a `.pack` is. The repository has none, the third-party clones have none, and the documentation pages named in the audit of 2026-12-03 describe Collect Media and Consolidate as folders. The "verified examples and specification" the prompt asks for do not exist.

The prompt's rule that only verified examples may be read cannot be met. Building a reader anyway would mean guessing the container, the place of the `.avc`, the spelling of the media paths and the meaning of `.avc2`, and presenting the guess as support.

## Decision
1. **No `.pack` or `.avc2` support.** Both extensions are refused by their name, whatever the content, with a message that says the format is not documented and was never checked against a real file. The refusal is the only place that mentions them, and it is in the unit, so the later hook-in cannot forget it. Support is added only after a real example with a licence that allows keeping it as test data has been read (`M-RPK-1`).
2. **Build only the part that can be proven: a safe unpacking of plain archives.** `src/core/resoport_pack.{hpp,cpp}`, namespace `nvj::resoport_pack`, new files, no change in `archive.cpp`, `resoport.cpp`, `resoport_import.cpp` or `ui_resoport.cpp`. Accepted are `.zip`, `.tar`, `.tar.xz` and `.txz` by name and then by content (first bytes, tar header checksum, xz magic number). The unit never says that an archive is a Resolume pack.
3. **Reuse `archive.cpp` for the work, add the rules around it.** The inflate code, the CRC check and the file writing stay in one place. This unit adds: (a) for zip, its own read of the central directory before anything is written; (b) for tar, a name hook (`Options::map` of the archive unit) that applies the rules to every name after long names and pax paths are resolved; (c) a check of the folder that was written; (d) the staging folder and its clean-up.
4. **All or nothing.** One entry that breaks a rule refuses the archive. The findings list up to 32 entries with a reason key, so a report can show what was wrong.
5. **The rules** (full table in [RESOPORT_PACK.md](../RESOPORT_PACK.md)): paths that leave the folder, absolute paths, drive letters, backslashes, Windows device names, trailing dots and spaces, forbidden and control characters, invisible and look-alike Unicode, invalid UTF-8, depth and length; duplicates by exact name, by case-folded name and as file against folder; zip links, reparse points and special files; tar links (a tar symlink is created by the archive unit and found in the written folder, which is then removed); entry count, entry size and total size; compression ratio (per entry and in total, above a floor); encryption, Zip64, split archives and unknown methods; a local header that differs from the directory, data outside the file or overlapping, a size that is not the real size, an end of file with two end records.
6. **The Windows rules apply on every system.** A pack must not behave differently on the machine that made it and the machine that reads it, and the Linux test run can check what Windows would break.
7. **Check what was written.** After the unpack the staging folder is walked without following links: no symlink, no other file type, exactly the files that were announced, exactly the unpacked size of the scan. A mismatch refuses the archive. This catches a name that the scan and the extractor read differently.
8. **Error classes, not sentences.** `ErrorKind` has nineteen classes and `None` (cancelled, unreadable, unverified format, not an archive, unsupported, damaged, unsafe path, link, special file, duplicate, too many entries, too large, compression ratio, no space, staging failed, extract failed, no composition, several compositions, internal) with a key for logs and reports and an English text. The dialog will put its own `tr()` texts on them; this change adds no UI text and so no translation.
9. **The staging folder has an owner.** `Staging` creates `<parent>/pack-<16 hex>/` with a marker file and the files in `files/`. A successful `Result` holds it through a `shared_ptr`; the last copy removes it. A failure or cancel removes it before the function returns. `cleanupStaging(parent, age)` removes folders left by a crash, only those with the exact name, the marker, no link and an old enough marker.
10. **Free space is checked before the first byte** (declared size plus 64 MiB for zip; the full size limit for tar.xz, whose real size is not known).
11. **Cancel and progress** through an atomic flag and a progress function, stages `Scanning`, `Unpacking`, `Verifying`. Everything runs on the caller's thread, which must not be the render thread.
12. **Limits are fields of `Limits`.** Defaults are those of `archive.cpp` (1 GiB, 512 MiB, 20,000) plus values chosen here: depth 16, path 240 bytes, one part 200 bytes, ratio 200 to 1 above 16 MiB, 32 findings, 64 MiB margin. The ratio and the total are **not based on a real pack**.
13. **Nothing is connected.** The import dialog, the file drop and the command line still read `.avc` only. The interface below is how the hook-in is to be made by the change that owns `ui_resoport.cpp`.

## Interface for the hook-in
To be done in `ui_resoport.cpp` (check thread), `app.cpp` (file drop) and the start of the program by whoever owns them; nothing below exists yet.
1. **Decide by name.** `classifyExtension(path)`: `Composition` goes the existing way; `Archive` goes to step 2; `Unverified` shows the text of `describe(ErrorKind::UnverifiedFormat)` and stops; `Unknown` keeps today's behaviour.
2. **Unpack in the check thread** (the one that already runs `loadDocument`), never on the render thread: `Result r = unpack(path, dataDir / "resoport-staging", options)` with `options.cancel` set to the cancel flag the dialog already has, `options.progress` mapped to the dialog's stage display (`Scanning` and `Unpacking` as the new stage "Unpacking", `Verifying` as part of it), and `options.limits` left at the defaults. Optionally call `inspect` first to show the entry count, the unpacked size and the rejected entries as part of the "check without changes" step.
3. **On `!r.ok`** show the text for `r.error`, the first findings (`entry`, `reason`) and stop. Nothing is left on the disk.
4. **On `r.ok`** pick the composition: exactly one in `r.compositions` is used, none and several are an error the user can read (`NoComposition`, `SeveralCompositions`; `Options::requireComposition` gives the same as an error from `unpack`). The file is `r.root() / compositionRelative` (build the path from the UTF-8 string with `pathFromUtf8`).
5. **Run the existing code unchanged on it:** `loadDocument(avcUtf8)`, then `MediaFinder(avcUtf8, {r.root() as utf8, extra folders...})`. The staging root as an extra folder makes media anywhere in the archive count as inside the allowed folders even when the `.avc` lies in a subfolder.
6. **Keep the `Result` alive** in the dialog state until the import has finished or the dialog has a new check; when the last copy goes, the folder goes. The importer copies media out of the staging folder into the library by its normal path (`stageMedia`); nothing in the importer needs to know that the folder is temporary.
7. **The report** should name the archive as the source (path, SHA-256) and add `container`, the entry count, the unpacked size and the ratio. This needs a field in `ReportContext` (append only). Until then the report shows the unpacked `.avc` path, which disappears with the staging folder and is not a good source.
8. **At start-up** call `cleanupStaging(dataDir / "resoport-staging", std::chrono::hours(1))`.
9. **Label it.** Everything shown for an archive says that only plain archives are read and that Resolume's own pack format is not.

## Alternatives considered
- **Read a `.pack` as a zip with an `.avc` inside.** Rejected: it is a guess, written as support.
- **Reject nothing and count on `archive.cpp`.** Rejected: it creates tar symlinks, overwrites duplicates and knows no Windows names.
- **Change `archive.cpp` to hold the new rules.** Better in the long run (the portable show packages in `show_package.cpp` need the same hardening) and the audit suggests it; not done here because the file is shared and outside this change. The rules live in one function (`checkEntryName`) that can be moved.
- **Write my own unpack code for zip.** Rejected: a second inflate implementation would be a second thing to trust.
- **Unpack into the media library directly.** Rejected: a refused archive would leave files, and the importer's transaction would have to know about it.
- **List a tar before unpacking it.** Not done: it needs a second header parser that could read a name differently from the extractor. The written folder is the dry run, and it is removed on a refusal.

## Function matrix

| Requirement | Status | Where | Tested by |
| --- | --- | --- | --- |
| Refuse `.pack` and `.avc2` as not documented | Done | `classifyExtension`, `prepare` | `testUnverifiedExtensions`, `testExtensionsAndFold` |
| Read a `.pack` | **Not built, not verifiable** | | |
| Unpack zip, tar, tar.xz into a staging folder | Done on made-up archives | `unpack` | `testNormalZip`, `testDeflateFixture` (deflate, real tool), `testTarArchives`, `testXz` (hand-made xz) |
| Path traversal, absolute paths, drive letters, backslashes | Done | `checkEntryName` | `testNames`, `testHostileZips`, `testTarArchives`, name property fuzz |
| Windows device names, trailing dot or space, forbidden characters | Done | `checkEntryName` | `testNames`, `testHostileZips`, `testTarArchives` |
| Invisible and look-alike Unicode, invalid UTF-8 | Done | `checkEntryName` | `testNames`, `testHostileZips` |
| Duplicate names (exact, case, file against folder) | Done | `NameRegistry` | `testHostileZips`, `testTarArchives`, name-built fuzz |
| Zip symlinks, reparse points, special files | Done | `scanZip` | `testHostileZips` |
| Tar symlinks and hard links | Done (created, found in the written folder, removed) | `walkStaging`, extractor error | `testTarArchives`, `archive_sample.tar` and `archive_sample.tar.xz` from the test data |
| Size, entry and depth limits | Done | `scanZip`, extractor | `testLimits`, `testTarArchives` |
| Compression ratio | Done for zip before unpacking, for tar.xz after; the default is a guess | `scanZip`, `runUnpack` | `testLimits` (a real deflate run of zeros at 159 to 1 passes at the default and is refused at 100), `testXz` |
| Overlapping entries, lying sizes, bad checksum, local header against directory, ambiguous end | Done | `scanZip`, extractor | `testZipStructure` |
| Cancel | Done (flag and progress, every stage) | `keepGoing` | `testCancel`, `testTarArchives` |
| Free space | Done | `runUnpack` | `testLimits` |
| Staging lifetime and clean-up | Done | `Staging`, `cleanupStaging` | `testStaging`, every refusal test checks that nothing is left |
| Error classes | Done | `ErrorKind` | `testKeys`, all refusal tests |
| Fuzz with a fixed seed | Done (seed 20261203: 2,500 mutated zips, 1,200 mutated tars, 2,000 zips built from tricky names, 40,000 names) | | `testFuzz`, `testNamePropertyFuzz` |
| The existing finder and merge on an unpacked folder | Done on one made-up archive | `loadDocument`, `MediaFinder`, `dedupeByContent` | `testFinderOnStaging` |
| Connected to dialog, file drop, command line | **Not built** | | |
| Report fields for the container | **Not built** | | |
| Windows at run time, non-ASCII names on Windows | **Not verified** | | `M-RPK-2` |
| A real `.pack` | **Not verified** | | `M-RPK-1` |

## Measured
Linux, two cores. `nvj_resoport_pack_tests` ran 65,506 checks, 0 failed, in about 3 seconds with `ulimit -s 1024`. The same file without the finder test, built with AddressSanitizer and UndefinedBehaviorSanitizer, ran 65,496 checks with no report. **Not measured:** the time of a scan and an unpack of an archive of gigabytes, on any disk; the memory of the scan of 20,000 entries; anything on Windows.

## Open questions
1. **A real `.pack`.** Is there a file, and may it be committed (trimmed) as test data? Everything about `.pack` waits on this.
2. **Where the rules should live.** Moving `checkEntryName`, the duplicate check and the link refusal into `archive.cpp` would harden `show_package.cpp` and the FFmpeg download as well. Is the owner of that file willing to take it?
3. **The ratio and the total.** 200 to 1 and 1 GiB are guesses. A real pack with several gigabytes of video would be refused by the total. Should the total follow the free space?
4. **Windows names.** `archive.cpp` builds paths from UTF-8 with the narrow conversion. Should the unit unpack through wide paths, or should the program use a UTF-8 code page manifest?
5. **Where the report names the archive.** An append-only field in `ReportContext` is needed.
6. **Tar entries of unknown types** (sparse files) are skipped by the archive unit without a message. Should they be refused?
