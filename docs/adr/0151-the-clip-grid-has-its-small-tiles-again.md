# ADR 0151: The clip grid has its small tiles again

- **Status:** Accepted (0.119.3). Checked on Linux with software rendering against the release build of 0.116.0; not seen on Windows with a real screen after the update.
- **Date:** 2026-12-07
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0148](0148-recommended-interface-size-clip-grid-filling-its-window-and-a-version-list-with-large-rows.md), [ADR 0150](0150-text-starts-at-13-points-again-and-the-recommended-size-starts-at-1080-points.md)

## Context

ADR 0148 made the clip grid fill the width of its window, with the tile size taken from the room that is left and a name bar below the picture. On a 1920 by 1080 screen this gave tiles of about 215 by 120 points with a layer row of about 118 points, so that only three and a half layers were visible and the panels below the grid got less room. A screenshot of 0.119.2 at an interface size of 100 percent, now with the text at 13 points as before, showed that this is what the maintainer finds too large; the grid of 0.116.0 and before was smaller and better.

## Decision

1. **The tile is 108 by 61 points times the interface size.** The width of the window no longer changes it. The name sits on a bar of the height of the text times 1.25 at the lower edge of the picture. The column buttons have the normal button height, and the composition row is as tall as a layer row. This replaces point 3 of ADR 0148.
2. **The layer strip is 144 points wide at the start** (0.119.0 had made it 176). A width saved in the window layout stays.
3. **The default window layout gives the clip grid 49 percent of the height**, as before 0.119.0.
4. **What stays from ADR 0148:** the sizes follow the interface size, the pictures are cropped to fit instead of stretched, the layer strip text is drawn at the size of the rest of the interface, the version list and the larger Settings window.
5. **Tests.** The interface test checks the size of the tiles at 100, 125, 150 and 200 percent and that the name bar sits on the lower part of the picture. The check that the grid fills the width is removed.

## Alternatives considered

- **Keeping the tiles that fill the width and making the picture lower.** Rejected: the grid would still change its size with the window, and the maintainer asked for the look of the earlier versions.
- **A setting for the tile size.** Rejected for now: the maintainer asked for no more work on the interface; a setting can be added when someone asks for larger tiles.

## Consequences

- The grid of 8 columns takes 8 by 111 points and leaves the rest of the width of a wide window empty, as it did before 0.119.0.
- A window layout that was reset with 0.119.0 to 0.119.2 keeps the 56 percent until View, Reset window layout is used.
