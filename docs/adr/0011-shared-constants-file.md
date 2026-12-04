---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0011: Shared constants for Rez and C

## Context and problem

Resource IDs and dialog item numbers were repeated in the .r and .c files.

## Considered options

- Keep them in sync by hand
- One `constants.r` with plain `#define`s, included by both

## Decision

Chosen: **`constants.r`**. Rez and C share only the preprocessor, so it
uses `#define`s (no enums).

## Consequences

- Dialog item numbers are still positions in the DITL: reordering items
  means updating `constants.r` (each item in app.r has a comment naming its
  constant).
