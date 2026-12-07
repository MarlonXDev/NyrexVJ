# ADR 0148: A recommended interface size per screen, a clip grid that fills its window and a version list with large rows

- **Status:** Accepted (0.119.0); point 2 was changed by [ADR 0149](0149-interface-sizes-below-the-recommended-size-are-raised-once.md), and points 1 and 2 by [ADR 0150](0150-text-starts-at-13-points-again-and-the-recommended-size-starts-at-1080-points.md), point 3 by [ADR 0151](0151-the-clip-grid-has-its-small-tiles-again.md). Checked on Linux with software rendering at 100, 125, 150 and 200 percent; not seen on a real 1440p or 4K screen, on Windows or on macOS.
- **Date:** 2026-12-06
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0145](0145-switching-main-windows-off-and-on-and-typing-numbers-into-sliders.md), [ADR 0147](0147-eight-more-interface-languages-fonts-per-script-and-the-website-in-sixteen-languages.md)

## Context

On a 1920 by 1080 screen with the operating system at 100 percent, NyrexVJ started with a 13 point font, a clip grid of eight cells of 108 by 61 pixels that left a third of the window empty, a layer strip of fixed pixel sizes and a Settings window of 880 by 580 pixels. The interface was small, the clip grid did not look like the grids of other VJ programs, the layer strip broke above 100 percent (its font was scaled twice and its rows had a fixed height), and the list of older versions, which one reads before going back, was a drop-down with one line of small text.

## Decision

1. **A recommended size from the screen.** `uiscale::recommended(height, displayScale)` divides the height of the monitor by the display scale, compares it with 860 points and returns the quotient between 1.00 and 2.00 in steps of 0.05. The monitor is the one the window is on. It is the starting value of the Interface size slider, not a second factor: the slider stays the one number that the user sees and changes, the display scale is still followed on top, and the limit of 4.00 for both together stays.
2. **Where it applies.** A new install, a settings file from before 0.119.0 whose slider is still at 1.00 (once, marked by `design` 3), Reset in Settings, View, Normal interface size, and `--reset-interface`. A value that is not 1.00 is a choice and stays. The first window is scaled by the display scale and the recommended size and then fitted to the screen. The interface tests and the shader editor test keep the size they set themselves (`keepInterfaceScale`).
3. **A clip grid that fills its window.** The width of a cell is the room of the window divided by eight, between 92 and 320 points times the interface size. The picture is cropped to the shape of the cell instead of being stretched, the name sits on a bar below the picture, the header buttons are as high as 1.2 lines, and the rows are as high as the room allows, but never lower than a picture of 2.4 to 1 plus the name bar. When the rows do not fit, the table scrolls. The default layout gives the grid 56 percent of the height.
4. **A layer strip that scales.** `layerStripWidth` and `layoutLayerStrip` take a unit factor; the gaps, paddings, fader sizes and the minimum row height follow `ui::scale()`. The strip font is `FontSizeBase` times the strip size: `PushFont` takes the unscaled size, and the old code handed it the already scaled size.
5. **The version list as a list.** The drop-down became a child window with up to six rows of 1.5 lines in a font 10 percent larger than the interface, the notes box is taller, and the switch button is two lines high. The Settings window opens at 1000 by 680 points times the interface size.
6. **Probes for the tests.** `DeckGridProbe` records the cell size, the end of the last cell and the font and row height of the strip, so that the interface tests can fail when a cell is too narrow, the grid leaves the window empty or a row is lower than its text, at 100, 125, 150 and 200 percent.

## Alternatives considered

- **A second, hidden factor for the recommended size.** Rejected: the slider would show 100 percent while the interface is at 125, and the shortcut `Ctrl+0` would mean something different from what it shows.
- **A fixed new default of 1.25.** Rejected: it is too large for a 1366 by 768 laptop and too small for a 1440p screen.
- **Keeping the cells at a fixed size and centring the grid.** Rejected: the empty space was the complaint.
- **Cells at 16:9 with the rows scrolling.** Rejected for the start layout: only two layers would be visible; the crop to 2.4 to 1 shows four, and larger windows show a taller picture.

## Consequences

- A user who had 1.00 on purpose sees the interface 25 percent larger once after the update and can turn it back with the slider.
- The recommended size ignores the distance to the screen and the pixel density; the slider remains the answer for that.
- The sizes for 1440 and 2160 points are calculated, not tried on such screens.
