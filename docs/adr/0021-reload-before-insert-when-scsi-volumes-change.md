---
status: superseded by ADR-0023
date: 2026-12-05
---

# ADR-0021: Reload before Insert Image when the SCSI volumes changed

## Context and problem

When the Finder ejects a CD from PiSCSI's emulated CD-ROM drive, the
CD-ROM driver sends the SCSI eject command and PiSCSI removes the medium.
But "PiSCSI Devices" still lists the old image for that drive, so the
Insert Image dialog shows the drive as full (with the Force Eject
message) until the user chooses Reload.

Classic Mac OS has no way to tell an application that a volume was
ejected or unmounted (researched on 2026-12-05):

- The File Manager has no unmount notification; Inside Macintosh: Files
  only describes the calls that do it (`Eject`, `UnmountVol`).
- The Event Manager's disk event (`diskEvt`) is sent when a disk is
  inserted, never when one is ejected.
- The Finder sends no Apple event to other applications when it ejects.
- A system extension patching `_Eject` / `_UnmountVol` would be a true
  hook, but is fragile ([ADR-0004](0004-no-global-menu.md)).

## Considered options

- **When Insert Image is chosen, compare the mounted SCSI volumes with
  those of the last successful Reload; reload first if they differ**
- Watch the volumes in the background (null events) and reload silently,
  without the progress dialog (needs a second way to drive fetch.c's
  state machine)
- Ask the server periodically in the background
- Reload every time Insert Image is chosen
- A system extension patching the eject traps

## Decision

Chosen: **compare the SCSI volumes when Insert Image is chosen.**

- `ListScsiVolumes` (volumes.c) lists the mounted volumes with
  `PBHGetVInfo` (indexed), keeping those that are **online** (drive
  number not 0) and **on a SCSI device**. For each it keeps the volume
  reference number, drive number, driver reference number, creation date
  and name (`vRefNum` alone can be reused for another volume).
- File > Insert Image… compares that list with the one remembered at the
  last successful Reload. If it differs, or if there is none yet (the
  first time after launch), it reloads first, with the usual progress
  dialog, and shows the Insert dialog only if the Reload completed. A
  failed Reload shows its alert; a stopped one just ends.
- File > Reload remembers the list too, when it completes. `DoFetch` now
  returns whether it completed.
- Insert and Force Eject already reload afterwards; they don't remember
  the list, because the Mac mounts a newly inserted CD a few seconds
  later. The next Insert Image sees that volume and reloads once more.

**How a volume is recognized as being on a SCSI device.** `PBHGetVInfo`
returns the reference number of the volume's driver (`ioVDRefNum`). On a
68K Mac it is fixed by the driver's slot in the Device Manager's unit
table, `refNum = ~(unit number)`, and a range of unit numbers is
reserved for SCSI drivers:

- Apple's [Technical Note DV 23, "Driver Education"](https://developer.apple.com/library/archive/technotes/dv/dv_23.html)
  lists unit numbers 32 through 39, reference numbers -33 through -40, as
  "SCSI devices", with the formula above.
- [Inside Macintosh: Devices, chapter 4 "SCSI Manager 4.3", section "Writing a SCSI Device Driver"](https://developer.apple.com/library/archive/documentation/mac/Devices/Devices-154.html)
  says unit table entries 32 through 38 are reserved for the drivers of
  SCSI IDs 0 through 6 on the virtual SCSI bus (the Mac's built-in bus):
  the driver of SCSI ID n is at unit 32 + n, reference number -33 - n.

So a volume whose `ioVDRefNum` is between -40 and -33 is on a SCSI device
(a CD-ROM drive or a hard disk, PiSCSI's included). Floppy disks (the
`.Sony` driver, -5), file server volumes and RAM disks fall outside the
range, so mounting or ejecting them causes no Reload. A volume left
mounted but offline by Eject Disk (⌘E) has drive number 0 and drops out
of the list, which counts as a change.

## Consequences

- Good: after a Finder eject, Insert Image shows the drive as empty, with
  no background work and no system patch; when nothing changed, the
  dialog opens at once, with no network request.
- Good: stale files from an earlier session are never trusted: the first
  Insert Image after launch reloads.
- Bad: changes that don't mount or unmount a volume on the Mac aren't
  seen: images added on the Pi, or changes made in PiSCSI's web
  interface or with `scsictl` that the Mac doesn't notice. Reload (⌘R)
  is still needed for those.
- Bad: the files in the Preferences folder are only refreshed when the
  app is used; a future Control Strip module would see them as fresh as
  the last Reload. A background trigger can be added later.
- An extra Reload (about a second) after an insert, or after mounting or
  unmounting a SCSI hard disk volume.
- Assumes the CD-ROM driver follows the SCSI unit number convention.
  Apple's drivers for devices on the built-in bus do (Inside Macintosh
  says drivers on the virtual bus should, for compatibility); drivers for
  devices on other buses use other unit numbers, and their volumes are
  not seen. If PiSCSI's CD-ROM volumes turned out not to be seen, the
  fallback is to compare all volumes, without the SCSI filter.
- Assumes PiSCSI has processed the eject by the time the volume is gone:
  the driver sends the SCSI eject command synchronously, during the
  Finder's eject (to be confirmed in testing).
