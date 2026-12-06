---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0002: Build with Retro68 and CMake

## Context and problem

The app is a classic 68K Mac application, developed on a modern Mac.

## Considered options

- Retro68 (GCC for 68K, Rez, Universal Interfaces 3.4) with CMake
- Period tools (THINK C, CodeWarrior, MPW) on an emulated Mac

## Decision

Chosen: **Retro68 with its CMake `add_application`**. It was already set up,
it's maintained, and a build is one command producing a MacBinary file, a
disk image for emulators and the application.

## Consequences

- The Open Transport static libraries reference symbols Retro68 lacks:
  build with `-ffunction-sections` and link with `-Wl,-gc-sections` (as
  Retro68's LaunchAPPLServer does).
- Retro68's Rez rule only depends on `app.r`: CMakeLists.txt adds the
  dependency on `constants.r`.
- Some functions declared in the headers have no library in Retro68 (see
  [ADR-0008](0008-own-string-helpers.md)).
- The CMake target's name becomes the Mac file and volume name, so the
  target is called `PiSCSI`.

Added on 2026-12-06: our own C files (not nanopb or its generated code)
are compiled with `-Wall -Wextra`, and the build must have no warnings.
Toolbox callbacks have fixed parameter lists, so a parameter a handler
doesn't use is marked with a `(void)` cast.
