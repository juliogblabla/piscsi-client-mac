---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0005: Asynchronous Open Transport driven by the progress dialog

## Context and problem

With synchronous calls, Stop only worked between steps: a slow name
lookup or connect froze the app.

## Considered options

- Synchronous calls
- Asynchronous calls with a notifier, advanced by a state machine from the progress dialog's ModalDialog filter
- Thread Manager threads

## Decision

Chosen: **async Open Transport with a notifier and a state machine**. The
notifier only records completions (it runs at deferred task time); the
filter procedure runs one step per event; connection events and data are
polled with `OTLook`/`OTRcv` on a non-blocking endpoint. Stop closes the
providers, which cancels what's in progress; an open can't be cancelled,
so Stop waits for it ("Stopping…").

## Consequences

- Good: the UI never freezes; Stop works at any moment.
- Bad: more code than synchronous calls; steps must never block.
