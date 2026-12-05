# ADR 0145: Switching main windows off and on, and typing numbers into the sliders

- **Status:** Accepted (0.116.0). Tried under X11 with a simulated display only; not tried on a real Windows screen.
- **Date:** 2026-12-05
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0055](0055-resolume-look-for-every-colour-and-no-window-close-buttons.md), [ADR 0057](0057-resolume-look-for-section-bands-tabs-effect-rows-and-grid.md), [ADR 0144](0144-version-switch-archived-releases-and-an-interface-that-follows-the-display-scale.md), [INTERFACES.md](../INTERFACES.md)

## Context

Two requests: let people switch windows off and on to organise their workspace, and let them type exact numbers, because many fields could only be set with the slider. The ten main windows have no close button on purpose ([ADR 0055](0055-resolume-look-for-every-colour-and-no-window-close-buttons.md)): a slip in the middle of a show must not remove the clip grid. In the Resolume look the number next to a slider is drawn text that cannot be clicked; typing worked only with `Ctrl` and a click on the bar, which nobody finds.

## Decision

1. **View, Windows** lists the ten main windows (Deck, Output, Preview, Clip, Master, Layer, Audio, Browser, Trigger, Status) with a check mark each, and Show all windows. There is still no close button. A window that is switched off is not submitted to Dear ImGui, so nothing else changes: the engine, the shortcuts and the other windows run as before, and the neighbours of the empty place use it.
2. **The choice belongs to the layout.** It is written by an ImGui settings handler, `[NyrexWindows][Hidden]` with `windows=<keys>`, into `layout_v9.ini` and into every workspace file, and only when at least one window is off. A workspace saved before this change has no section and shows every window. Reset window layout and `--reset-layout` show every window.
3. **Numbers can be typed.** In the sliders of the Resolume look a double-click on the number or on the bar opens a text field (`Enter` confirms, `Esc` cancels); `Ctrl`-click on the bar still works. Hovering the number shows Double-click to type a number. For the fields that are dragged, `ConfigDragClickToInputText` is on, so a click without movement types a number. The M, A and V faders of the layer strip have Enter a value... in their right-click menu (a small field with the value), because a double-click on them already resets.
4. **What is not covered.** Widgets that are not sliders, drag fields or the layer faders (for example points on curves and keys on the timeline) are not changed by this decision.

## Alternatives considered

- **Close buttons on the main windows.** Rejected for the reason in [ADR 0055](0055-resolume-look-for-every-colour-and-no-window-close-buttons.md); a menu check mark is a deliberate act.
- **Store the hidden windows in `settings.json`.** Rejected: a workspace is a layout, and a layout that hides the Browser should carry that with it. It would also have rebuilt every file that includes the settings header for no gain.
- **Single click on the number types.** Rejected: a single click is how people start a drag and the number is next to the stepper buttons; a double-click is deliberate.

## Consequences

- A person who switches the Deck off has no clip grid until View, Windows, Deck is checked again. The manual says so.
- The dock node of a hidden window is kept by Dear ImGui, so a window comes back into its own tab group (checked by the interface test).
