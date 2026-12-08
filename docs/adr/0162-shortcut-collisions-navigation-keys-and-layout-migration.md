# ADR 0162: Shortcut collisions, navigation keys and layout migration

- **Status:** Accepted (0.121.0). Tested with unit tests and on a virtual screen with software OpenGL; not on a real high DPI or ultrawide screen.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0100](0100-calmer-default-layout-status-window-and-grid-without-tab-strip.md), the manual sections Keyboard navigation, Your own shortcuts and Workspaces

## Context

The task asks for better scaling, layout persistence, high DPI and ultrawide work, keyboard navigation, shortcut conflict resolution and accessibility, without a visual redesign. For this version the scope was cut to three parts: shortcut conflicts, keyboard navigation and the migration of existing layouts. Sizes, the look and the scaling stay as they are.

The code check found that the shortcut table already refuses a key that another action uses, resolves such keys when a file is loaded, and keeps `Space`, `Enter`, `Tab` and the arrow keys for the navigation while its focus ring is visible. Three gaps were left:

1. The manual window reads `Ctrl+F` directly, and nothing stopped a user from giving `Ctrl+F` to an action of the main window, so both ran.
2. With keyboard navigation on, Dear ImGui 1.93 uses `Page Up`, `Page Down`, `Home` and `End` to scroll the focused window (`NavUpdatePageUpPageDown`). `Page Down` and `Page Up` are also the default keys for Next deck and Previous deck, so one press scrolled and switched the deck.
3. An update that starts a new layout file (`layout_v6.ini` to `layout_v9.ini` so far) left the old file unread, so a user's arrangement was gone. A workspace saved before 0.104.0 has the five small windows that became the Status window, and the Status window floated when it was loaded.

## Decision

1. `Ctrl+F` is reserved for the main window's actions, with the reason "Ctrl+F searches in the manual". Editor actions can still use it. A shortcuts file that gives it to a main window action is read with that action's default and a note, through the existing load path.
2. `Page Up`, `Page Down`, `Home` and `End` without `Ctrl` or `Alt` count as navigation keys, like `Space` and the arrows, while keyboard navigation is on and its ring is visible. The rule moved from the app into `shortcuts::usedByKeyboardNavigation` in the core, where it is tested.
3. `workspace::migrateLayout` gives a layout without a Status window, but with one of the windows `stripMaster`, `stripAudio`, `stripNetwork`, `stripMidi` or `stripOsc`, a Status window section with the position, size and dock place of the first of them (in that order). It writes the section in the style of the source (only the ID, or title and ID). A layout that has a Status window is returned unchanged. It is applied when a workspace is loaded; the file on disk is not changed.
4. At start, when `layout_v9.ini` does not exist and an older layout file does (`layout_v8.ini`, then `layout_v7.ini`, then `layout_v6.ini`), the newest one is migrated and saved as the workspace **Before the update**, unless a workspace of that name exists. The new default arrangement still shows, as each layout change promised, and a message names the workspace. The old file is not changed or removed. `--reset-layout` and `--reset-interface` skip this.

## Alternatives considered

- **Load the old layout file directly as the new one.** Rejected: every change of the layout file was made to show a new default once, and an old arrangement can miss windows that exist now.
- **Reserve `Page Up` and `Page Down` completely.** Rejected: they are the deck keys by default and work as before whenever the focus ring is not visible.

## Consequences

- With keyboard navigation on and the ring visible, `Page Up` and `Page Down` scroll instead of switching the deck; a click or `Esc` hides the ring and they switch decks again.
- A user who had `Ctrl+F` on a main window action gets the default back and a note once.
- Scaling, high DPI, ultrawide work and screen reader metadata were not changed in this version.
