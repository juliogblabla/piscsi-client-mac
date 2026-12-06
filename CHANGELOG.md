# Changelog

All notable changes to this project are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
the `vers` resources in `app.r`.

## [Unreleased]

### Added

- Control Strip module "PiSCSI Strip" (prototype): PiSCSI's icon in the
  Control Strip, with a menu whose Reload item asks the application to
  reload (starting it if needed).
- The application handles Apple events: the four required ones (so it
  quits properly at shutdown) and the module's Reload.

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
