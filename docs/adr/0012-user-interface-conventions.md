---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0012: User interface conventions

## Context and problem

Choices about menus, shortcuts, dialogs and colors.

## Considered options

- Classic conventions where they exist; modern ones (⌘,) where classic Mac OS had none

## Decision

Chosen:
- File menu: Reload ⌘R, Insert Image… ⌘I, divider, Preferences… ⌘,,
  divider, Quit ⌘Q. ⌘R as in the classic browsers' Reload (the item was
  first Fetch ⌘F, but ⌘F meant Find in classic apps). ⌘, became the
  standard on Mac OS X; classic Mac OS had none.
- Stop/Cancel: Esc and ⌘. through `SetDialogCancelItem`.
- `MENU` resources use `allEnabled`: dividers are always dimmed anyway.
- Modal dialogs without title bars (`dBoxProc`), created invisible, filled,
  then shown.
- Progress bar: QuickDraw's standard `blueColor` with a black frame (a gray
  pattern without color). Not taken: a custom RGB, the user's highlight
  color, Appearance theme colors.
- Preferences: port as radio buttons "Default (6868)" / "Custom:"; the
  default port and an empty password aren't written to the file.

## Consequences

- Consistent with System 7 apps; ⌘, is a modern touch.
