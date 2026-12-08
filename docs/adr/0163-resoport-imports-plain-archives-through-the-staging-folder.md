# ADR 0163: ResoPort imports plain archives through the staging folder

- **Status:** Accepted (0.121.0). Tested with made-up archives on Linux and with an import through the window on a virtual screen. Not run on Windows, on an archive that Resolume wrote, or on a real `.pack`.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0108](0108-resoport-safe-archive-unpacking-without-a-pack-format.md), [ADR 0135](0135-resoport-notice-and-listing-for-pack-avc2-and-archives-without-import.md), [RESOPORT_PACK.md](../RESOPORT_PACK.md), [KI-48](../KNOWN_ISSUES.md)

## Context

ADR 0108 built a unit that unpacks a zip, tar or tar.xz into a protected staging folder with limits for paths, links, sizes, entry count, compression ratio and free space, and with clean-up. ADR 0135 put a notice and a listing in front of it. The import itself still read `.avc` files only. The task asks to connect ordinary archives to a protected staging import path when an actual `.avc` and media are found, to keep the limits, rollback and clean-up, and to leave `.pack` and `.avc2` unsupported until real specimens confirm a structure.

## Decision

1. **Which files.** Only a file whose name ends in `.zip`, `.tar`, `.tar.xz` or `.txz` and whose first bytes say zip, tar or xz (`importableArchive`). A `.pack` or `.avc2` is never unpacked for import, also when it is a zip. An archive of another kind (7z, rar, gzip alone, bzip2, zstd) and an archive with another name, for example a zip named `.avc`, keep the notice of ADR 0135.
2. **Unpacking.** `unpackForImport` calls `unpack` with `requireComposition`, so an archive with no `.avc` or with several is refused as a whole. All limits of ADR 0108 stay. The composition path is checked once more to be a regular file inside the staging root.
3. **Staging.** The import uses its own parent, `resoport-import-staging` in the data folder, so the clean-up of the listing (`resoport-staging`) never removes a folder an import is using. Before a new check, folders older than an hour are removed (left by a crash).
4. **Normal flow.** The `.avc` from the staging folder is loaded like any other file, the staging root is the first folder the media search looks in (so media in the archive count as inside, not as external), and the ResoPort preview, report, ambiguities and modes work unchanged. The report names the archive and the composition inside it.
5. **Rollback and clean-up.** The import copies the media into the library through the existing staged copy with its rollback, so the composition never points into the staging folder. The staging folder belongs to the check result: it is removed when another file is checked, when the check fails, is cancelled or refused, and when the program closes.

## Alternatives considered

- **Keep the unpacked archive as the media folder.** Rejected: the folder is temporary and the copy into the library already exists, with deduplication and rollback.
- **Accept any file whose first bytes are an archive.** Rejected: a `.pack` that happens to be a zip is exactly the guess ADR 0108 forbids, and a zip named `.avc` is more likely a mistake than a show.

## Consequences

- A show sent as a zip with its `.avc` and media can be imported in one step.
- `.pack` and `.avc2` stay unsupported. A real specimen is still the only way to change that (`M-RPK-1`).
- Windows names, very large archives and archives written by Resolume's own tools were not tried.
