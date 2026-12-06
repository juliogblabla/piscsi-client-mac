---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0014: Version resource and About box

## Context and problem

The version should be written in one place and visible in the Finder and
the app.

## Considered options

- A version string in the code
- `vers` resources, read by the About box

## Decision

Chosen: **`vers` 1** (the app's version, shown by Get Info and the About
box) and **`vers` 2** (the package version). The About box shows the name,
version and date, copyright, project page (https), and credits to PiSCSI,
Retro68 and nanopb (and png2rez since the icons, ADR-0019). No email
address.

## Consequences

- Releasing a version means editing the two `vers` resources and
  CHANGELOG.md.
