# ADR 0149: Interface sizes below the recommended size are raised once

- **Status:** Accepted (0.119.1); point 1 was changed by [ADR 0150](0150-text-starts-at-13-points-again-and-the-recommended-size-starts-at-1080-points.md). Checked on Linux with software rendering; not seen on Windows with a real screen after the update.
- **Date:** 2026-12-07
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0148](0148-recommended-interface-size-clip-grid-filling-its-window-and-a-version-list-with-large-rows.md)

## Context

ADR 0148 raised the interface size to the recommended size once for a settings file whose slider was exactly 1.00 and kept every other value as a choice. A settings file from Windows at a display scale of 100 percent, on a screen of 1080 points, had the slider at 0.80 since an earlier version. The first start of 0.119.0 left it there, the text stayed at 80 percent of the base size, and the clip grid, which fills its window, showed large cells with small text and a narrow layer strip. The log of that start reads `Display scale 1.00, interface size 0.80, together 0.80`.

## Decision

1. **A value below the recommended size is raised once.** The marker is `design` 4. At the first start with `design` below 4 the program reads the recommended size for the monitor of the window. A slider value below it is set to it, a value at or above it stays. The marker is saved in both cases, so a smaller size chosen afterwards stays.
2. **The same exceptions as before.** The interface tests and the shader editor test keep the size they set themselves (`keepInterfaceScale`). The recommended size is still 1.00 up to 860 points, so a screen of that height is not changed.
3. **A test in the recovery script.** Three cases start the program with 0.80 and `design` 3 (raised), 2.00 and `design` 3 (kept) and 0.80 and `design` 4 (kept).

## Alternatives considered

- **Raising only values of 0.90 and below.** Rejected: there is no reason in the value for a limit, and the recommended size already depends on the screen.
- **Resetting every value once.** Rejected: a user who chose a larger size on purpose would lose it.
- **A slider that is relative to the recommended size.** Rejected for now: it changes what every stored number means and needs a new key; the one-time raise solves the case that was seen.

## Consequences

- A user who had a size below the recommended one on purpose, for example 0.90 to fit more on a laptop, sees the interface larger once and can lower it again with the slider.
- On a screen of up to 860 points the recommended size is 1.00, so a stored value below 1.00 is raised to 1.00 and a value of 1.00 or more stays.
- The raise is calculated from the screen at the first start; a later move to another screen does not change the size.
