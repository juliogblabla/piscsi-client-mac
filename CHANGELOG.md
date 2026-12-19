# Changelog

All notable changes to this project are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
the `vers` resources in `version.r`, except 1.0a: a release of the disk
image only, whose application and module still say 1.0.

## [Unreleased]

## [1.0a] - 2026-12

### Fixed

- The files on `PiSCSI Client.img` show their own icons when Disk Copy
  mounts the image, which it does read-only. The disk images now carry
  the Finder's invisible Desktop file, built from the application's
  icons. (`PiSCSI.dsk` and `PiSCSI Strip.dsk`, one file each, still show
  generic icons there.)

## [1.0] - 2026-12

### Added

- Control Strip module "PiSCSI Strip": PiSCSI's icon in the Control
  Strip. Its menu lists the removable devices (choose one; the choice is
  kept across restarts), that device's images (choose one to insert it)
  and Reload. The application does the work, and is started if needed;
  then the application that was in front is in front again.
- The application handles Apple events: the four required ones (so it
  quits properly at shutdown) and the module's Reload and Insert.
- Insert Image…: a Force Eject button at the bottom left, enabled when
  the drive has a disc; it asks first, with a warning.
- The build also makes `PiSCSI Client.dsk`, one disk image with the
  application, the Control Strip module and the read-me, and the same as
  a Disk Copy 4.2 image, `PiSCSI Client.img` (and `PiSCSI Client.img.bin`, in
  MacBinary, with Disk Copy's type and creator).
- A read-me on the disk images, "README for PiSCSI", which opens in
  SimpleText: what the application and the module are, how to install
  them and get started.
- The Control Strip module shows its version in the Finder's Get Info
  window, the same as the application's.

### Changed

- Insert reloads first and checks the drive. If it still has a disc, a
  warning explains how to eject it in the Finder, and offers Force Eject
  (then the image is inserted). The dialog always shows the image list.

### Removed

- The comparison of mounted SCSI volumes before Insert Image (0.95):
  Insert now always checks the drive.

## [0.95] - 2026-12

### Added

- Application icon (a red panda), in black and white, 16 and 256 colors,
  at both sizes; the application's creator code is now `PiSC`.
- Icon for the files in the Preferences folder.
- Insert Image… reloads first when the volumes mounted on SCSI devices
  changed since the last Reload (for example after ejecting a CD in the
  Finder), and the first time after launch, so the dialog shows the
  drives as they are.

### Changed

- About box: png2rez added to the open-source projects in the credits.
- About box: shows the application icon in its top left corner.
- The files in the Preferences folder have PiSCSI's creator code instead
  of SimpleText's (existing files are updated when next written):
  double-clicking one opens PiSCSI; open them in SimpleText with
  File > Open.

### Fixed

- Preferences: the "Password (optional)" label was cut to "Password";
  the label column is wider.

## [0.9] - 2026-12

First version.

### Added

- File > Reload (⌘R): gets the removable devices and the image files from
  the PiSCSI server into "PiSCSI Devices" and "PiSCSI Images" in the
  Preferences folder, with a progress dialog (Stop, Esc, ⌘.).
- File > Insert Image… (⌘I): device pop-up menu, list of the images of the
  device's type, Insert; for a drive with a medium, a message and Force
  Eject. Reloads afterwards.
- File > Preferences… (⌘,): host name or IP address, port (default 6868 or
  custom), optional password.
- About box with version, copyright, project page and credits.
- Asynchronous Open Transport networking; PiSCSI protocol with nanopb.
