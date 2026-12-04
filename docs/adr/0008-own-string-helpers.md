---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0008: Own small string helpers

## Context and problem

Classic Mac code keeps building Pascal strings (Str255).

## Considered options

- `PLstrcat` and the rest of `PLStringFuncs.h`
- Own helpers (`PCatC`, `PCatP`, `PCatNum`, and C string versions)

## Decision

Chosen: **own helpers** in pstr.c. `PLStringFuncs.h` is in the headers but
its library shipped with MPW and isn't in Retro68, so using it fails at link
time. Toolbox functions are used where they exist (`CopyPascalStringToC`,
`NumToString`), and `OTInetStringToHost` replaced a hand-written IPv4
parser.

## Consequences

- A few dozen lines of helpers, as Apple's own sample code had.
