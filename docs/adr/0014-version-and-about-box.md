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

Added on 2026-12-05: the About box shows the application icon in its top
left corner, drawn from the icon family with `PlotIconID` (System 7's
Icon Utilities), so it is in color or black and white to suit the screen,
like the Finder. Drawing it needs a user item, and `Alert()` never gives
the program the dialog, so the About box changed from an `ALRT` shown
with `Alert()` to a `DLOG` run with `ModalDialog()`, set up to behave like
an alert (OK is the default button; Return, Enter, Esc and Cmd-. close
it). The dialog needs an empty `'dctb'` (dialog color table) with its
ID: only then does `GetNewDialog` give it a color graphics port, without
which `PlotIconID` always draws the 1-bit icon (found in QEMU testing).
The box was widened to 460 pixels so the project URL fits beside the
icon. The alternative, an "Icon" item inside the alert, draws only the
1-bit `ICON` resource (or a `'cicn'`, which png2rez doesn't make).

## Consequences

- Releasing a version means editing the two `vers` resources and
  CHANGELOG.md.

Changed on 2026-12-06 (version 1.0): the two `vers` resources moved from
app.r to version.r, which app.r and strip.r both include, so the Control
Strip module shows the same version in Get Info as the application.
They are still written in one place.
