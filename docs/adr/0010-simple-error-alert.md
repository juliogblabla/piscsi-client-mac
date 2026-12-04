---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0010: Simple fixed-size error alert

## Context and problem

Some messages (a server error plus details) can be longer than the 255
characters `ParamText` takes, and longer than a small alert shows.

## Considered options

- A fixed-size stop alert with `^0`, cutting text at 255 characters
- An alert fitted to its text: the text split across `^0`–`^3`, measured with TextEdit, and the ALRT/DITL heights changed in memory before showing it

## Decision

Chosen: **the simple alert**. The fitted alert was implemented and then
reverted: it was complex, and the second alert in a session didn't
appear (probably from using the resource handles after `StopAlert`).

## Consequences

- Long texts are cut. Messages are still built in larger C buffers, and
  the Insert dialog's eject message, which contains an image name, uses
  `SetLongItemText` (the static text item's handle has no 255 limit).
