---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0009: Error messages: own table, sentence first

## Context and problem

Errors from Open Transport, the File Manager and the server must be shown
to the user.

## Considered options

- A system function that turns a code into text (none exists on classic Mac OS; `GetMacOSStatusErrorString` is Mac OS X only)
- A table generated at build time from `MacErrors.h`
- `STR#` resources
- A short table of the expected errors in the code

## Decision

Chosen: **a short table in fetch.c**; other errors show their code. Each
alert says what failed and what to do, then the details ("Connection
refused (error -3260)."). The generated table was offered and declined for
now.

## Consequences

- Unexpected errors show only a number.
