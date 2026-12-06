---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0013: Insert Image dialog and Force Eject

## Context and problem

Inserting an image needs a removable device with no medium and an image
the device can use. PiSCSI's server (read in its source) accepts INSERT
only for a device with no medium, and a remote EJECT is always forced: it
ignores the Mac's lock and frees the image file.

## Considered options

- A device pop-up and a list of images of the same type
- Two pop-up menus
- The Appearance list box (see ADR-0003)

## Decision

Chosen: **a device pop-up and a list**, filtered by exact type match (an
SCCD drive shows only SCCD images). If the drive has a medium, a message
asks to eject it by dragging it to the Trash (the safe way: the Mac
unmounts it first), and the button becomes **Force Eject**, with a warning.
Added: Cancel, double-click to insert, arrow keys, the button dimmed until
an image is chosen. After the request, Reload runs in the same progress
dialog.

Changed on 2026-12-06 ([ADR-0023](0023-check-the-device-at-insert-and-control-strip-menu.md)):
the list is always shown; Force Eject is its own button at the bottom
left, enabled when the drive has a medium, and asks first with a warning.
Insert reloads first and shows the same warning if the drive has a medium.

## Consequences

- The dialog reads the files from the last Reload, not the server.
