# Architecture Decision Records

Each file records one decision: its context, the options considered, what
was chosen and why, and the consequences. The format is a trimmed-down
[MADR](https://adr.github.io/madr) (see
[ADR-0001](0001-record-decisions-as-adrs.md)).

To add one, copy [template.md](template.md) to the next number. Don't
rewrite an accepted decision: write a new ADR that supersedes it, and
change the old one's status to "superseded by ADR-NNNN".

ADRs 0002–0015 were written after the fact, from the development
conversation. From ADR-0001 on, decisions are recorded as they are made.

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-record-decisions-as-adrs.md) | Record decisions as ADRs | accepted |
| [0002](0002-build-with-retro68-and-cmake.md) | Build with Retro68 and CMake | accepted |
| [0003](0003-target-system-7.md) | Target System 7, not Mac OS 8 | accepted |
| [0004](0004-no-global-menu.md) | No global menu (system extension) for now | deferred |
| [0005](0005-asynchronous-open-transport.md) | Asynchronous Open Transport driven by the progress dialog | accepted |
| [0006](0006-protobuf-with-nanopb.md) | Protobuf with nanopb | accepted |
| [0007](0007-text-files-as-data-store.md) | Text files as the data store | accepted; creator superseded by [0020](0020-preferences-files-creator-and-icon.md) |
| [0008](0008-own-string-helpers.md) | Own small string helpers | accepted |
| [0009](0009-error-messages.md) | Error messages: own table, sentence first | accepted |
| [0010](0010-simple-error-alert.md) | Simple fixed-size error alert | accepted |
| [0011](0011-shared-constants-file.md) | Shared constants for Rez and C | accepted |
| [0012](0012-user-interface-conventions.md) | User interface conventions | accepted |
| [0013](0013-insert-image-dialog.md) | Insert Image dialog and Force Eject | accepted |
| [0014](0014-version-and-about-box.md) | Version resource and About box | accepted |
| [0015](0015-naming.md) | Naming | accepted |
| [0016](0016-nanopb-as-git-submodule.md) | nanopb as a git submodule | accepted |
| [0017](0017-piscsi-proto-from-submodule.md) | PiSCSI's .proto from a git submodule | accepted |
| [0018](0018-generate-protobuf-code-in-the-build.md) | Generate the protobuf code during the build | accepted |
| [0019](0019-application-icons-with-png2rez.md) | Application icons from PNG files, converted by png2rez | accepted |
| [0020](0020-preferences-files-creator-and-icon.md) | Preferences files with PiSCSI's creator and their own icon | accepted |
| [0021](0021-reload-before-insert-when-scsi-volumes-change.md) | Reload before Insert Image when the SCSI volumes changed | superseded by 0023 |
| [0022](0022-control-strip-module-prototype.md) | Control Strip module, first prototype: Reload through an Apple event | accepted |
| [0023](0023-check-the-device-at-insert-and-control-strip-menu.md) | Check the device when inserting; the Control Strip menu | accepted |
| [0024](0024-disk-image-module-for-retro68.md) | One disk image with several files, made by a CMake module meant for Retro68 | accepted |
| [0025](0025-disk-copy-image.md) | The disk image as a Disk Copy 4.2 file, with its MacBinary copy | accepted |
| [0026](0026-readme-as-simpletext-document.md) | A read-me on the disk image, made from a text file by a CMake module meant for Retro68 | accepted |
| [0027](0027-finder-desktop-file-on-disk-images.md) | A Finder Desktop file on the disk images, written by Rez | accepted |
