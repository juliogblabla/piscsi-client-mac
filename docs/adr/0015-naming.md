---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0015: Naming

## Context and problem

The project started as "testmenu".

## Considered options

- Keep testmenu
- PiSCSI for what the user sees, piscsi-client-mac for technical names

## Decision

Chosen: **PiSCSI** for the app, the CMake target, the disk image volume and
the files ("PiSCSI Prefs/Devices/Images"); **piscsi-client-mac** for the
CMake project and the repository; `app.c`/`app.r` for the main sources.

## Consequences

- The target itself is named PiSCSI (rather than copying the built app
  under another name), because Retro68 uses the target name for the Mac
  file and volume.
