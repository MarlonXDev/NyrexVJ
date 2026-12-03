# ResoPort and archives: a safe unpacking unit, and why there is no .pack support

This page says what exists for archive files in ResoPort, what does not, and what a reader of the other ResoPort pages should not conclude from it. It belongs to [ADR 0108](adr/0108-resoport-safe-archive-unpacking-without-a-pack-format.md), [RESOPORT.md](RESOPORT.md) and the known issue KI-48 in [KNOWN_ISSUES.md](KNOWN_ISSUES.md). It was written on 2026-12-03 for the main branch after 0.105.0.

**In one sentence.** NyrexVJ has a unit (`src/core/resoport_pack.*`) that unpacks a plain `.zip`, `.tar` or `.tar.xz` archive into a protected staging folder, but it is **not connected to the import dialog**, and **no `.pack` or `.avc2` format is read, because no description of one and no real file exists**.

## What exists and what does not

| Part | State | Note |
| --- | --- | --- |
| Unpacking a `.zip`, `.tar` or `.tar.xz` into a staging folder with limits | Built, tested on made-up archives | `nvj::resoport_pack::unpack` |
| Listing a zip before unpacking (entry count, unpacked size, rejected entries) | Built for zip only | `nvj::resoport_pack::inspect`; tar is checked while it is unpacked |
| Refusing `.pack` and `.avc2` | Built | message: "Not supported: the format of this file type is not documented and was never checked against a real file" |
| The import dialog, the file drop and the command line | **Not connected** | they still read `.avc` files only; the interface to attach is in the ADR |
| Reading a Resolume `.pack` | **Not built, not verifiable** | see below |
| The word "complete" for any pack import | **Not allowed** | there is no pack import |

## What is known about `.pack`

Nothing that could be built on.
- The repository has no `.pack` and no `.avc2` file. The four third-party clones on the build computer have none either (their `.pack` hits are Python `struct.pack` and Git).
- The documentation pages of Resolume that were read for the audit of 2026-12-03 (Media Manager, Wire, the composition and directory pages) describe **Collect Media** and **Consolidate** as a folder with copies of the media and a copy of the composition next to them. None of them mentions `.pack` or `.avc2`. That reading was done by the audit, and this change did not repeat it.
- The prompt asks for reading `.pack` "only from verified examples and a specification". Neither exists, so nothing about the inside of a pack is assumed here: not that it is a zip, not where the `.avc` lies, not how media paths are written.
- NyrexVJ has its own `.nyxpack` format (show packages). It has nothing to do with this.

A `.pack` or `.avc2` file is refused **by its extension, whatever it contains**. A file that really is a zip and was renamed to `.pack` is refused too. This is on purpose: the extension list is the place where "supported" would be declared, and it stays empty until a real example, with a licence that allows keeping it as test data, has been looked at (manual test `M-RPK-1`).

## What is accepted

| File name ends with | Verdict | What happens |
| --- | --- | --- |
| `.zip`, `.tar`, `.tar.xz`, `.txz` | archive | the content decides the container: zip by its first bytes, tar by a valid header, xz by its magic number; the extension only lets the file in |
| `.avc` | composition | not an archive: "This is a composition file, not an archive"; the existing reader handles it |
| `.pack`, `.avc2` | unverified | refused with the message above, nothing is read |
| anything else | unknown | "Only .zip, .tar and .tar.xz archives can be unpacked" |

A plain XML file with an archive extension is recognised and refused ("The file is plain XML, not an archive"). The unit never claims that an archive is a Resolume pack. It reports a container (`zip`, `tar`, `tar.xz`), the number of entries, the unpacked size, the compression ratio and the `.avc` files it found (not counting `__MACOSX` and `._` files).

## What is refused, and why

An archive that breaks **any** of these rules is refused as a whole. Nothing is half taken over. The reason keys are what a test or a report can rely on.

| Rule | Error class | Reason key | Checked |
| --- | --- | --- | --- |
| A path leaves the folder (`..`, a leading `/`, a drive letter or `:`, a backslash, `.` parts, empty parts) | unsafe path | `traversal`, `dot-part`, `absolute`, `drive-or-stream`, `backslash`, `empty-part` | zip before anything is written, tar while it is read |
| A Windows device name in any part of the path (`CON`, `PRN`, `AUX`, `NUL`, `COM0` to `COM9`, `LPT0` to `LPT9`, `CONIN$`, `CONOUT$`, `CLOCK$`, with or without an extension or trailing spaces, also with the superscript digits) | unsafe path | `device-name` | on every system, so a pack behaves the same on Linux and Windows |
| A part ends with a dot or a space, or has a character that Windows forbids (`< > " \| ? *`), a control character, or is longer than 200 bytes; a path longer than 240 bytes or deeper than 16 parts; a path that would be too long for the staging folder (259 characters on Windows) | unsafe path | `trailing-dot-or-space`, `forbidden-char`, `control-char`, `too-long`, `too-deep` | zip and tar |
| A name that is not valid UTF-8, or that holds invisible characters (zero width, soft hyphen, byte order mark, direction overrides, line separators, tag characters) or look-alikes of `/`, `\`, `:` and the dot | unsafe path | `bad-utf8`, `hidden-unicode`, `separator-lookalike` | zip and tar |
| The same name twice, the same name in other case (ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic are folded), or a name that is a file and a folder | duplicate | `duplicate`, `case-variant`, `file-and-folder` | zip and tar |
| A symbolic link, a hard link, a Windows reparse point (zip) | link | `symlink`, `reparse-point` | zip before unpacking; tar after it, from the folder that was written |
| A device, pipe or socket entry in a zip | special file | `special-file` | zip, and tar from the written folder |
| More entries than allowed, an entry or the sum larger than allowed | too many entries, too large | `entry-size`, `total-size` | zip from the directory, tar from the headers |
| A zip entry or a whole archive that expands much more than its size (default more than 200 times, and only above 16 MiB) | compression ratio | `entry-ratio`, `total-ratio` | zip before unpacking, tar.xz **after** unpacking |
| Encryption, Zip64, split archives, methods other than stored and deflate | unsupported | `encrypted`, `method`, `split` | zip |
| A zip whose local header does not match the directory (name, method), whose data lies outside the file or overlaps another entry, whose declared size is not the real size, whose checksum is wrong, whose end of file is ambiguous (a second end record inside the comment), or whose entry count does not match the directory | damaged | `local-header`, `local-header-differs`, `data-outside`, `overlap`, `stored-size`, `type-mismatch`, `folder-with-data` | zip |
| Too little free space for the declared size plus 64 MiB | no space | | before the first byte is written (tar.xz needs the full size limit free, because its real size is not known) |

A leading `./` in a tar name is removed. A tar entry with a name that ends in `/` is a folder and is not written.

The zip and tar readers of `archive.cpp` do the actual unpacking, so the inflate code, the CRC check and the first path check exist once. This unit adds the rules above around them and **checks the folder that was written** (no link, no other file type, exactly the files of the list, exactly the sizes of the scan) before it hands the folder over.

## Limits

| Limit | Default | Where it comes from |
| --- | --- | --- |
| Unpacked total | 1 GiB | the default of `archive.cpp`; **not** based on a real pack, which may be larger |
| One entry | 512 MiB | the default of `archive.cpp` (the library takes media up to 256 MiB; larger ones are skipped later) |
| Entries | 20,000 | the default of `archive.cpp` |
| Depth, path, one part | 16, 240 bytes, 200 bytes | chosen to stay far from the Windows path limit |
| Compression ratio | 200 to 1, only above 16 MiB | **chosen without real data.** The test archive of zeros that has to pass has 159 to 1 (a longer run of zeros than that needs a denser deflate encoding than the test can write). Video is about 1 to 1 and XML is usually well below 100 to 1, but that is general knowledge, not a measurement of a pack. It has to be checked with real packs |
| Findings listed | 32 | so that a hostile archive cannot fill a report |
| Free space margin | 64 MiB | on top of the unpacked size |

Every limit is a field of `Limits`; nothing is read from the settings yet.

## The staging folder

`unpack` makes `<parent>/pack-<16 hex digits>/` with a marker file `.nyrexvj-pack-staging` and the files in `files/`. The caller gives the parent (the plan is `resoport-staging` in the data folder).
- On **success** the result holds the folder through a shared pointer. The folder is removed when the last copy of the result is gone, so the dialog keeps the result until the import is finished or replaced.
- On **any failure or cancel** the folder is removed before the function returns, and the result holds no folder.
- `cleanupStaging(parent, age)` removes folders left by a crash: only names of exactly the form above, only real folders (never a symbolic link), only with the marker file, and only older than `age`. Use an age of an hour or more at start-up; age 0 removes every one and is for a moment when no import can be running.
- The original archive is only read.

## What a caller gets

`Result` has `ok`, `cancelled`, an error class (`ErrorKind`, with `errorKey` and an English text from `describe`), a message, the findings (entry, reason key; up to 32), the container, the files (relative, `/`), the `.avc` files, the entry count, the archive size, the unpacked size, the ratio and the staging pointer. The texts are English and meant for the log and for tests; the dialog has to put its own `tr()` texts on the error classes when it is connected.

Cancelling works through an atomic flag and through the progress function (stage `Scanning`, `Unpacking` or `Verifying`; returning false cancels). A cancel during the unpack is seen after at most one chunk of 256 KiB.

## What is not verified

- **Windows.** Nothing ran on Windows. The Windows rules (device names, trailing dots, 259 characters) are applied on every system and tested on Linux. Archives made on Windows with Explorer or 7-Zip, with accented names, junctions and long paths, have not been tried (`M-RPK-2`).
- **Non-ASCII names on Windows.** The unpacking code of `archive.cpp` builds a path from a UTF-8 string with the narrow conversion. The program has no UTF-8 code page manifest, so on Windows the staging file of a name with accents may get a different spelling than the name in the archive. The check of the written folder compares both sides after the same conversion, so a mismatch would not be noticed. This is not tested.
- **Only Linux ran.** The unit has no graphics code and no thread of its own, so no graphics card is involved.
- **tar.xz.** The positive path ran on archives built by hand in the test (stored LZMA2 chunks), not on archives made by an `xz` tool. A real compression ratio check for xz is not possible before the unpack, and the test has no archive that compresses by more than 1 to 1, so the high-ratio case of tar.xz was only tested through a tightened limit.
- **Unknown tar entries.** `archive.cpp` skips tar entries of types it does not know (sparse files, devices, pipes) without a message. Such an entry is not created, so it is safe, but a file stored that way would be missing from the staging folder.
- **Names.** Case folding covers ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic. Unicode normalisation (an accent written as two characters against one) is not applied, so two names that differ only that way are two files, as they are on Windows and Linux.
- **An archive that changes while it is unpacked** is not locked. The checks of the written folder catch a different list of files or sizes, but not every change.
- **Zip names in an old code page** (no UTF-8 flag, bytes above 127) are refused as `bad-utf8`. Zips written by current tools are not affected, older tools may be.
- **Media inside.** The unit does not read media. It only guarantees a folder; what the finder and the import do with it is tested in `nvj_resoport_tests` for a folder, and in `nvj_resoport_pack_tests` for one made-up archive with the same layout as Collect Media.

## Corrections to other pages

Things found while reading that are wrong or incomplete in pages this change does not own and did not edit:
- [RESOPORT.md](RESOPORT.md) says the backup is saved first and then the media are copied. The code copies first and saves the backup after. (The ResoPort rollback change owns this fix.)
- [RESOPORT.md](RESOPORT.md) says a picture size that NyrexVJ does not offer takes the nearest size. The code takes the default (1080p). (Same owner.)
- KI-37 lists `M-RP-1` to `M-RP-6`; the matrix also has `M-RP-7`.
- [RESOPORT.md](RESOPORT.md) lists `.pack` as "not built, no format proof and no licence check". That is still true. What is new is that a unit for plain archives exists; it does not change that line.
