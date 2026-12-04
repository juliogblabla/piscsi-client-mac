---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0003: Target System 7, not Mac OS 8

## Context and problem

Mac OS 8's Appearance Manager provides standard controls that System 7
lacks (progress bar, list box). Using them would simplify the code but
drop System 7.

## Considered options

- System 7 with Open Transport; draw or assemble controls by hand
- Require Mac OS 8 and use Appearance controls
- Use Appearance controls when present, fall back otherwise

## Decision

Chosen: **System 7**. The progress bar is a user item drawn by the app, and
the image list is a List Manager list in a user item.

## Consequences

- Good: runs on more Macs; teaches the original Toolbox.
- Bad: about 120 lines of List Manager plumbing in insert.c (drawing,
  clicks, arrow keys) that the Appearance list box control would handle.
  This was reconsidered when that plumbing looked excessive, and System 7
  was kept.
