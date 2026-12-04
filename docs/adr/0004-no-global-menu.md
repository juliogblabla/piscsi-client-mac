---
status: deferred
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0004: No global menu (system extension) for now

## Context and problem

The project's goal includes a menu at the right of the menu bar, usable from
any application. An application can't do that: each process has its own
menu list, swapped by the Process Manager, and the app's code doesn't run
while it's in the background. (A negative `InsertMenu` position doesn't
help either: -1 makes the menu a hidden submenu.)

## Considered options

- A system extension (INIT) that loads into the system heap and patches traps (`MenuSelect`, `DrawMenuBar`, `MenuKey`), as clock and menu bar utilities did
- A desk accessory, or an alias in the Apple Menu Items folder
- An ordinary application first

## Decision

Chosen for now: **an ordinary application**. The global menu was explicitly
set aside ("let us NOT explore the global menu for now").

## Consequences

- The INIT approach is fragile (undocumented behavior, conflicts with
  other extensions) and a separate project.
- Retro68's `Samples/SystemExtension` is a starting point if this is
  revisited; the Apple menu options are the supported middle ground.
