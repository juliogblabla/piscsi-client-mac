---
status: accepted
date: 2026-12-04
---

# ADR-0001: Record decisions as ADRs

## Context and problem

Design decisions were made in conversation and only collected afterwards in
docs/DESIGN.md. A lasting, per-decision record is easier to keep current and
to refer to, for people and for AI assistants.

## Considered options

- One design document with a decisions section
- Architecture Decision Records in MADR format, one file per decision
- Commit messages only

## Decision

Chosen: **ADRs in MADR format** in `docs/adr/`, numbered, one decision per
file. `docs/DESIGN.md` keeps the overview and architecture and links here.
New decisions get a new file; a changed decision gets a new ADR that
supersedes the old one (the old file stays, with its status updated).

## Consequences

- Good: each decision has its context, options and reasons in one place.
- Good: MADR is a widely used template ([adr.github.io/madr](https://adr.github.io/madr)).
- Bad: one more thing to keep up to date (CLAUDE.md asks AI sessions to do it).
