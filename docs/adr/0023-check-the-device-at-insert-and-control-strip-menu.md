---
status: accepted
date: 2026-12-06
---

# ADR-0023: Check the device when inserting; the Control Strip menu

## Context and problem

The device and image files in the Preferences folder
([ADR-0007](0007-text-files-as-data-store.md)) can be out of date: when
the Finder ejects a CD from PiSCSI's drive, PiSCSI removes the medium, but
the files still list it. [ADR-0021](0021-reload-before-insert-when-scsi-volumes-change.md)
compared the mounted SCSI volumes before Insert Image and reloaded when
they changed. Doing the same in the Control Strip module
([ADR-0022](0022-control-strip-module-prototype.md)) needed a remembered
volume list in the module, rules for when to update it (an insert mounts a
CD a few seconds later; a requested Reload may fail), and special menus for
"out of date" and "eject first". Too much for what it gives.

## Considered options

- **Trust the files to show the choices; check the device only when the
  user inserts: reload, then look at the device again**
- Watch the mounted volumes, in the application and in the module
  (ADR-0021, extended)
- Reload every time the dialog or the menu opens

## Decision

Chosen: **check at insert time**, in the application, for the dialog and
the module alike.

- The Insert dialog and the module's menu always show the images of the
  device's type, even when the files say the device has a medium.
- **Insert** (`InsertImage` in insert.c): reload, read "PiSCSI Devices"
  again, and look at the device. Empty: insert, then reload (as before).
  It has a medium: the **Force Eject warning**, with Cancel as the default
  button. It says to click Cancel and drag the disk's icon to the Trash,
  and why Force Eject is not recommended (the Mac isn't told; it may still
  show the disk and ask for it, and unsaved changes on a writable disk are
  lost). Force Eject there runs EJECT, INSERT and Reload in one progress
  dialog.
- The Insert dialog has a **Force Eject** button at the bottom left, away
  from Cancel and Insert on the right. It is enabled when the files say
  the device has a medium, and shows the same warning first.
- **The module's menu**: the removable devices (a bullet marks the one the
  images go into), a separator, that device's images, a separator,
  Reload. Device labels are the dialog's: "3:0 SCCD", plus " – image" when
  it has one. Choosing an image sends an Insert Apple event (`'Insr'`,
  with the SCSI ID, LUN and image name as parameters) to the application,
  which runs `InsertImage`. The module has no Force Eject.
- The module reads the two files on every click (lists.c, shared with the
  application and free of global variables) and keeps no copy.
- The selected device is saved with `SBSavePreferences`: a resource in
  the Control Strip's own preferences file, shared by all modules, so
  there is no file of our own. Its state handle and the saved selection
  are in the system heap (`NewHandleSys`), because the current heap may be
  the front application's.
- volumes.c and the volume comparison are removed; ADR-0021 is
  superseded.

## Consequences

- Good: much less code and no rules about when data is stale. The
  device's state is checked against the server right when it matters.
- Good: after a Finder eject, Insert just works: the check sees the
  drive empty. The warning only appears when the disk is really still in
  the drive.
- Bad: every Insert reloads first, so the progress dialog appears twice
  (about a second each).
- Bad: the dialog and the menu may show a medium that was ejected since
  the last Reload (the label, and the dialog's Force Eject button); the
  Insert itself is not affected.
- Bad: the module's image list is only as fresh as the last Reload; images
  added on the Pi need a Reload (in the menu).
- The application comes to the front for Insert, as for Reload, then
  gives the front back.
