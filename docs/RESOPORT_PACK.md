# ResoPort and archives: a safe unpacking unit, and why there is no .pack support

This page says what exists for archive files in ResoPort, what does not, and what a reader of the other ResoPort pages should not conclude from it. It belongs to [ADR 0108](adr/0108-resoport-safe-archive-unpacking-without-a-pack-format.md), [RESOPORT.md](RESOPORT.md) and the known issue KI-48 in [KNOWN_ISSUES.md](KNOWN_ISSUES.md). It was written on 2026-12-03 for the main branch after 0.105.0 and extended on 2026-12-04 for 0.111.0 by [ADR 0135](adr/0135-resoport-notice-and-listing-for-pack-avc2-and-archives-without-import.md): the notice, the listing and the sections on media and Windows are new.

**In one sentence.** NyrexVJ has a unit (`src/core/resoport_pack.*`) that unpacks a plain `.zip`, `.tar` or `.tar.xz` archive into a protected staging folder, and **since 0.121.0 the import uses it** for an archive with that name and exactly one `.avc` ([ADR 0163](adr/0163-resoport-imports-plain-archives-through-the-staging-folder.md)), but **no `.pack` or `.avc2` format is read, because no description of one and no real file exists**. Since 0.111.0 the import dialog, the file drop and the command line **say so** when they are given such a file, and a **listing** shows what the file holds without importing anything.

## What exists and what does not

| Part | State | Note |
| --- | --- | --- |
| Unpacking a `.zip`, `.tar` or `.tar.xz` into a staging folder with limits | Built, tested on made-up archives | `nvj::resoport_pack::unpack` |
| Listing a zip before unpacking (entry count, unpacked size, rejected entries) | Built for zip only | `nvj::resoport_pack::inspect`; tar is checked while it is unpacked |
| Refusing `.pack` and `.avc2` | Built | message: "Not supported: the format of this file type is not documented and was never checked against a real file" |
| A notice for `.pack`, `.avc2` and archives in the import dialog, on the file drop and for a file name on the command line | Built at 0.111.0 | file name, container from the first bytes only, why nothing is imported, what to do; nothing is read as a composition and nothing is changed |
| A listing of the container and the entries of such a file, without importing (`--resoport-inspect FILE` and the button in the notice) | Built at 0.111.0 | zip from its directory without unpacking, tar and tar.xz through the staging folder that is removed again; the same limits as the unpacking |
| Recognising a container by its first bytes (zip, tar, xz, XML, gzip, bzip2, 7z, rar, zstd, SQLite, empty) | Built at 0.111.0 | `sniffSignature`; only the zip, tar and xz containers can be listed |
| Importing from an archive (dialog, file drop, command line) | Built at 0.121.0 | `unpackForImport`: only a file named `.zip`, `.tar`, `.tar.xz` or `.txz` whose first bytes fit, with exactly one `.avc`; staging parent `resoport-import-staging` in the data folder; the `.avc` goes through the normal check, the archive root is the first media folder, the import copies the media into the library, and the staging folder goes with the check result. Tested on made-up archives (`nvj_resoport_pack_tests`, and an import through the window in the interface test, section `resoport-notice`) |
| Reading a Resolume `.pack` | **Not built, not verifiable** | see below |
| The word "complete" for any pack import | **Not allowed** | there is no pack import |

## What is known about `.pack`

Nothing that could be built on.
- The repository has no `.pack` and no `.avc2` file. The four third-party clones on the build computer have none either (their `.pack` hits are Python `struct.pack` and Git).
- The documentation pages of Resolume that were read for the audit of 2026-12-03 (Media Manager, Wire, the composition and directory pages) describe **Collect Media** and **Consolidate** as a folder with copies of the media and a copy of the composition next to them. None of them mentions `.pack` or `.avc2`. That reading was done by the audit, and this change did not repeat it.
- The prompt asks for reading `.pack` "only from verified examples and a specification". Neither exists, so nothing about the inside of a pack is assumed here: not that it is a zip, not where the `.avc` lies, not how media paths are written.
- NyrexVJ has its own `.nyxpack` format (show packages). It has nothing to do with this.

A `.pack` or `.avc2` file is refused **by its extension, whatever it contains**. A file that really is a zip and was renamed to `.pack` is refused too. This is on purpose: the extension list is the place where "supported" would be declared, and it stays empty until a real example, with a licence that allows keeping it as test data, has been looked at (manual test `M-RPK-1`).

## What a person sees at 0.111.0

A file is given to NyrexVJ in one of three ways, and all three end in the same notice in the ResoPort window:
- **The path is typed or pasted into the ResoPort window** and **Check file** is pressed.
- **The file is dropped on the window.** A name that ends in `.pack`, `.avc2`, `.zip`, `.tar`, `.tar.xz` or `.txz` opens the ResoPort window and checks the file. Before 0.111.0 such a file was passed to the media import, which said "1 files skipped (images, videos, 3D models up to 256 MiB and shader files up to 256 KiB only)".
- **The file name is given on the command line**, for example by dragging it onto the program: `NyrexVJ show.pack`. A name that ends in one of the six endings above opens the ResoPort window with the notice. Any other name without a leading `-` is ignored as before; a `.avc` on the command line is **not** opened (it never was).

The check reads at most the first 512 bytes of the file (its name decides first, then its first bytes). The notice appears when
- the name ends in `.pack` or `.avc2`, **whatever the file holds**, or
- the first bytes say zip, tar, xz, gzip, bzip2, 7z, rar or zstd, **whatever the name is** (a `.avc` file that is really a zip gets the notice instead of a parse error), or
- the name ends in one of the six archive endings.

Everything else, including a `.avc` file, goes the old way. A path that does not exist says "The file does not exist" as before.

The notice shows the file name, the container **as the first bytes say it** (`zip`, `tar`, `xz`, `xml`, `gzip`, `bzip2`, `7z`, `rar`, `zstd`, `sqlite`, `empty`, or "not recognised"), and then one of two reasons:
- for `.pack` and `.avc2`: they are not supported because the format is not documented and has never been checked against a real file, so NyrexVJ does not guess what is inside;
- for archives: archives are not imported; NyrexVJ can check a plain archive, but the import does not read one yet.

It then says what to do (open the composition in Resolume and save it as an `.avc` file, or unpack the archive with another program, and import the `.avc` file), that nothing was imported or changed, and, for `.pack` and `.avc2`, how to ask for support (list the contents and send the list). The container line is a reading of the first bytes, not a statement about the format: a file called `.pack` that starts like a zip is **not** declared "a zip pack". The eleven texts of the notice are in all seven translation tables; only the English text was seen on a screen.

## The listing: what is inside, without an import

The button **List the contents (nothing is imported)** in the notice and the start option `NyrexVJ --resoport-inspect FILE` run the same function (`investigate`). It never imports, never opens the file as a composition and never uses the extension to refuse (so a `.pack` can be looked at without renaming it).
- **Zip:** the entries are read from the central directory with the same scan as the unpacking (all name, link, size, ratio and structure rules and limits, 20,000 entries, 1 GiB, 512 MiB, ratio 200 to 1). Nothing is written.
- **Tar, tar.xz:** the tar format has no directory, so the file is unpacked into the staging folder with the same rules and limits, the entries and their sizes are read from that folder, and the folder is removed before the function returns (on success, on a refusal and on a cancel). This can write up to the size limit (1 GiB) for a moment. For a **refused** tar the entry list stays empty and only the refused entries are named.
- **Other containers (gzip, bzip2, 7z, rar, zstd) and everything else:** recognised by their first bytes, not listed. The text says "Listing: not possible".
- The output has the file name, the size, the first 16 bytes in hex, the container, the first XML element name when the file is XML, why the import does not take the file, whether the listing is complete or was refused and why, the entry count, the unpacked size, the compression ratio, the `.avc` files (not counting `__MACOSX` and `._` files), up to 32 refused entries with their reason keys, and the entries with their sizes (the dialog and the command line print up to 400 and 100,000).
- **File names are shown as text only:** control characters, direction overrides and look-alikes of `/` and `:` are replaced by `?` and a name is cut at 120 characters, so a hostile name cannot add a line of its own or change the colour of a terminal.
- The list holds names and sizes **only**, no media and no file content. It may still reveal folder names (a client, a venue); the person reads it before sending it to anyone. NyrexVJ sends nothing by itself.

**Exit codes of `--resoport-inspect`:** 0 the entries were listed, 1 the file cannot be read, 2 the file was read but not listed (not an archive, a container that cannot be listed, a refusal or a cancel). The program starts no window for it and needs no graphics card. The staging folder is `resoport-staging` in the data folder; leftovers older than an hour are removed first.

```
$ NyrexVJ --resoport-inspect archive_sample.zip --no-update-check
NyrexVJ file inspection. Nothing was imported and nothing was changed.
File: archive_sample.zip
Size: 18373 bytes
First bytes (hex): 50 4B 03 04 14 00 00 00 08 00 00 00 21 5C ED 32
Container, from the first bytes only: zip
Import: archives are not imported. Unpack the archive with another program and import the .avc file inside it.
Listing: complete. The entries were read from the directory of the zip archive; nothing was unpacked.
Entries: 4, unpacked size: 67931 bytes, size of the archive: 18373 bytes, ratio 3.7 to 1
Composition files (.avc): 0
Entries:
  pkg/bin/a.dll  66287 bytes
  ...
```

## Media references and licence limits

A real pack, if it holds media, holds media that **somebody else made**: video, pictures and sound with their own licences, often not those of the person who saved the composition. This is what happens to them, and who has to look:
- **The notice and the listing copy no media.** The listing reads names and sizes. For tar it writes the content to the staging folder for a moment and removes it again; nothing from the archive reaches the media library, the presets or the project.
- **The import copies only what it finds next to a composition.** After an `.avc` file is imported, ResoPort copies the media files that its finder resolved (next to the `.avc`, at the recorded path or in the extra folder) into the NyrexVJ media library, once for equal content, and **not** the ones outside those folders unless the person ticks the option; links are never used; types NyrexVJ cannot play and files over the library limit are skipped and leave a placeholder ([RESOPORT.md](RESOPORT.md), Media). That is a copy of a file into the NyrexVJ data folder, nothing more.
- **NyrexVJ does not check rights.** It reads no licence, no author and no origin of a file, in an `.avc` or in an archive, and it cannot tell whether the person may copy, show or pass on a medium. Media that came in a pack stay under the licence of their makers: the person who imports them has to have the right to use them, and the person who shows them in public has to have the right to show them. Copying a medium into the library does not change that, and neither does a report that lists its name.
- **No media from a pack may be committed as test data.** A real example for `M-RPK-1` is added to `tests/data` only trimmed to the container and the `.avc`, with the media replaced by neutral stand-ins, and only with a licence for the rest that allows keeping it. The maintainers decide that; the licence terms of Resolume's own pack format (if it has any) were **not read** for this page.
- **Media references stay references.** A path in an `.avc` that points into a pack is a text; NyrexVJ never follows it outside the allowed folders and never fetches anything from an address in a file.
- **What was not checked:** where a real pack writes its media paths (absolute, relative, with which separators), whether it holds media at all, and what Resolume's own import does with them.

## Windows: what only a Windows run can show

Nothing here ran on Windows. The tests of the unit and of the listing are written so that they hold on both systems (no POSIX call, no symbolic link required, file names built from UTF-8, no timing), and they ran on Linux. What stays open and what the manual tests are:
- **Name rules.** The rules for device names, trailing dots and spaces, forbidden characters and 259 characters are applied on every system, so Linux shows what Windows would refuse. Whether a zip made by Explorer or 7-Zip on Windows (accented and Japanese names, a path of 250 characters, a junction, a file named `CON.txt`) lists and refuses the same way is `M-RPK-2` (unpacking) and `M-RPK-5` (listing).
- **Names given by the operating system.** The command line and the file drop give a name in the code page of the system or in UTF-8; the notice and the listing show what arrives. Whether an accented or Japanese path arrives intact from Explorer (drag onto the program, drop on the window) is `M-RPK-4`, and what `--resoport-inspect` prints and where it goes in a console is `M-RPK-6`.
- **Long paths and junctions.** A path over 259 characters in the data folder, and a junction in an archive, are refused by the rules; the behaviour of the operating system on a name that Windows cannot hold was not seen.
- **Open files.** The tests close a file before they replace it; the listing opens the archive for reading only and closes it before it returns.
- **The notice on screen** was seen in English on software OpenGL only; the other six languages, a scaled interface and a real display are the last step of `M-RPK-4`.

## What is accepted

| File name ends with | Verdict | What happens |
| --- | --- | --- |
| `.zip`, `.tar`, `.tar.xz`, `.txz` | archive | the content decides the container: zip by its first bytes, tar by a valid header, xz by its magic number; the extension only lets the file in |
| `.avc` | composition | not an archive: "This is a composition file, not an archive"; the existing reader handles it |
| `.pack`, `.avc2` | unverified | refused with the message above, nothing is read |
| anything else | unknown | "Only .zip, .tar and .tar.xz archives can be unpacked" |

A plain XML file with an archive extension is recognised and refused ("The file is plain XML, not an archive"). The unit never claims that an archive is a Resolume pack. It reports a container (`zip`, `tar`, `tar.xz`), the number of entries, the unpacked size, the compression ratio and the `.avc` files it found (not counting `__MACOSX` and `._` files).

`unpack` and `inspect` keep refusing `.pack` and `.avc2` by their name, whatever the content: the listing is a separate function (`investigate`) that cannot hand a staging folder to anybody, because it removes it before it returns.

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

`unpack` makes `<parent>/pack-<16 hex digits>/` with a marker file `.nyrexvj-pack-staging` and the files in `files/`. The caller gives the parent: the listing uses `resoport-staging` and, since 0.121.0, the import uses `resoport-import-staging` in the data folder, so the clean-up of one never touches a folder of the other.
- On **success** the result holds the folder through a shared pointer. The folder is removed when the last copy of the result is gone, so the dialog keeps the result until the import is finished or replaced.
- On **any failure or cancel** the folder is removed before the function returns, and the result holds no folder.
- `cleanupStaging(parent, age)` removes folders left by a crash: only names of exactly the form above, only real folders (never a symbolic link), only with the marker file, and only older than `age`. Use an age of an hour or more at start-up; age 0 removes every one and is for a moment when no import can be running.
- The original archive is only read.

## What a caller gets

`Result` has `ok`, `cancelled`, an error class (`ErrorKind`, with `errorKey` and an English text from `describe`), a message, the findings (entry, reason key; up to 32), the container, the files (relative, `/`), the `.avc` files, the entry count, the archive size, the unpacked size, the ratio and the staging pointer. The texts are English and meant for the log and for tests; the dialog has to put its own `tr()` texts on the error classes when it is connected.

Cancelling works through an atomic flag and through the progress function (stage `Scanning`, `Unpacking` or `Verifying`; returning false cancels). A cancel during the unpack is seen after at most one chunk of 256 KiB.

## What is not verified

- **Windows.** Nothing ran on Windows. The Windows rules (device names, trailing dots, 259 characters) are applied on every system and tested on Linux. Archives made on Windows with Explorer or 7-Zip, with accented names, junctions and long paths, have not been tried (`M-RPK-2` for the unpacking, `M-RPK-5` for the listing).
- **Non-ASCII names on Windows.** The unpacking code of `archive.cpp` builds a path from a UTF-8 string with the narrow conversion. The program has no UTF-8 code page manifest, so on Windows the staging file of a name with accents may get a different spelling than the name in the archive. The check of the written folder compares both sides after the same conversion, so a mismatch would not be noticed. This is not tested.
- **Only Linux ran.** The unit has no graphics code and no thread of its own, so no graphics card is involved.
- **tar.xz.** The positive path ran on archives built by hand in the test (stored LZMA2 chunks), not on archives made by an `xz` tool. A real compression ratio check for xz is not possible before the unpack, and the test has no archive that compresses by more than 1 to 1, so the high-ratio case of tar.xz was only tested through a tightened limit.
- **Unknown tar entries.** `archive.cpp` skips tar entries of types it does not know (sparse files, devices, pipes) without a message. Such an entry is not created, so it is safe, but a file stored that way would be missing from the staging folder.
- **Names.** Case folding covers ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic. Unicode normalisation (an accent written as two characters against one) is not applied, so two names that differ only that way are two files, as they are on Windows and Linux.
- **An archive that changes while it is unpacked** is not locked. The checks of the written folder catch a different list of files or sizes, but not every change.
- **Zip names in an old code page** (no UTF-8 flag, bytes above 127) are refused as `bad-utf8`. Zips written by current tools are not affected, older tools may be.
- **Media inside.** The unit does not read media. It only guarantees a folder; what the finder and the import do with it is tested in `nvj_resoport_tests` for a folder, and in `nvj_resoport_pack_tests` for one made-up archive with the same layout as Collect Media.
- **Nested archives.** An archive inside an archive is never opened: the inner file is written as an ordinary file (a test builds 40 zips inside each other and gets one file), and a `.avc` inside the inner archive is not found. A pack that nests archives would need that read on purpose, with a recursion limit.
- **The notice on the screen and the dialog button** were run through the interface test on software OpenGL (`NYREXVJ_UITEST_SECTION=resoport-notice`), not on a real display, not in the other six languages and not on Windows.
- **The command line start with a file name** was run on Linux with software OpenGL and a screenshot of the first frames; the Windows behaviour of a dragged file with a non-ASCII path is `M-RPK-4`.
- **Not in the CI.** The interface test section and the run of the program with a file name need a window system; the CI runs the unit test everywhere and, on Linux only, the tests `nvj_resoport_inspect_cli` and `nvj_resoport_inspect_cli_refused`, which start the program with `--resoport-inspect` on two archives of the test data without a window. On Windows the release program is a window program, whose output has to be redirected to be seen, so that run is `M-RPK-6`.

## Corrections to other pages

Things found while reading that are wrong or incomplete in pages this change does not own and did not edit:
- [RESOPORT.md](RESOPORT.md) says the backup is saved first and then the media are copied. The code copies first and saves the backup after. (The ResoPort rollback change owns this fix.)
- [RESOPORT.md](RESOPORT.md) says a picture size that NyrexVJ does not offer takes the nearest size. The code takes the default (1080p). (Same owner.)
- KI-37 lists `M-RP-1` to `M-RP-6`; the matrix also has `M-RP-7`.
- ADR 0108 says the command line "still reads `.avc` files only". It reads **none**: a name without a leading `-` was ignored. From 0.111.0 a name that ends in `.pack`, `.avc2` or an archive ending opens the notice; a `.avc` on the command line is still ignored.
- [RESOPORT.md](RESOPORT.md) lists `.pack` as "not built, no format proof and no licence check". That is still true. What is new is that a unit for plain archives exists; it does not change that line.
