# ADR 0150: The text starts at 13 points again, and the recommended interface size starts at 1080 points

- **Status:** Accepted (0.119.2). Checked on Linux with software rendering against the release builds of 0.89.0, 0.103.0, 0.116.0 and 0.118.0; not seen on Windows with a real screen after the update.
- **Date:** 2026-12-07
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0148](0148-recommended-interface-size-clip-grid-filling-its-window-and-a-version-list-with-large-rows.md), [ADR 0149](0149-interface-sizes-below-the-recommended-size-are-raised-once.md), [ADR 0147](0147-eight-more-interface-languages-fonts-per-script-and-the-website-in-sixteen-languages.md)

## Context

Screenshots of the release builds at an interface size of 100 percent show the same text size in 0.89.0, 0.103.0 and 0.116.0 and a text that is about 50 percent larger in 0.118.0 and later. The cause is in the order of the first frame. Dear ImGui 1.92 and later take the starting size of the text from `style.FontSizeBase`, and when that is not set, from the size the first font was added with. Until 0.117.0 the sans font was added in the first frame, after the built-in font had set the size to 13. Since 0.118.0 `applyPendingFonts` adds it before the first frame, it was added with the size 0, and the starting size became the default of the library, 20.

ADR 0148 and 0149 were written and checked against this larger text. The recommended size of 125 percent for a screen of 1080 points was meant to turn 13 points into about 16; it turned 20 into 25. A stored size of 0.80, which had been chosen with `Ctrl+-` to make the too large text smaller, then left the text small next to a clip grid that fills its window, and the one-time raise of 0.119.1 made the text 25 points high.

## Decision

1. **The sans font is added with the size 13.** The text starts at 13 points at an interface size of 100 percent, as in 0.89.0 to 0.117.0. The interface test checks `style.FontSizeBase`.
2. **The recommended size is compared with 1080 points, not 860.** The height of the monitor divided by the display scale, divided by 1080 and kept between 1.00 and 2.00 in steps of 0.05: a screen of 1080 points or less gets 1.00, 1200 points 1.10, 1440 points 1.35, 1620 points 1.50, 2160 points 2.00. This changes point 1 of ADR 0148.
3. **A size saved by 0.119.0 or 0.119.1 is set to the recommended size once.** The marker is `design` 5. At the first start with `design` 3 or 4 the slider is set to the recommended size, because those values were chosen for the larger text. With `design` below 3 a value below the recommended size is raised as in ADR 0149 and any other value stays. A value chosen after the change stays. The interface tests and the shader editor test keep the size they set themselves (`keepInterfaceScale`). This changes point 1 of ADR 0149.
4. **Tests.** `nvj_ui_scale_tests` has the new values of the recommended size. The recovery script starts the program with 0.80 and `design` 2 (raised), 2.00 and `design` 2 (kept), 2.40 and `design` 4 (set to the recommended size) and 0.80 and `design` 5 (kept).

## Alternatives considered

- **Keeping 20 points and scaling the interface sizes down.** Rejected: every layout of the versions before 0.118.0, and the screenshots the maintainer compares with, were made at 13.
- **Converting a stored size by 13 divided by 20.** Rejected: the sizes stored by 0.119.x were chosen for text that was too large, and the result of the conversion would still not be the size of the versions before.
- **Setting `style.FontSizeBase` instead of the size of the font.** Possible, but the font would still carry the size 0 and a second place would decide the size; the size of the font is read first by the library.

## Consequences

- A screen of 1920 by 1080 points at 100 percent in Windows shows the text and the controls as in 0.116.0 and before.
- A user who had set a larger size on purpose with 0.119.0 or 0.119.1 sees it set back to the recommended size once and can raise it again with the slider.
- The clip grid still fills the width of its window, so its cells are larger than in 0.116.0 and before and fewer layers fit under the deck bar on a low window.
