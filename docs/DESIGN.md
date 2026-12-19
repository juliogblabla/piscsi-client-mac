# PiSCSI Client for Macintosh: design, decisions and development log

This document describes how the PiSCSI Client for Macintosh
(`piscsi-client-mac`) is built and why. It has four parts:

1. [Overview](#1-overview): what the app does and where it runs.
2. [Architecture](#2-architecture): the modules, the data flow, the
   protocol and the files.
3. [Decisions](#3-decisions): a summary of the choices made and the
   alternatives not taken; the details are in [adr/](adr/README.md).
4. [Development log](#4-development-log): how the app got to where it is,
   step by step.

The [tools](#5-tools) used, including the AI assistant, are listed at the
end.

Version described: 1.0 (December 2026).

---

## 1. Overview

PiSCSI Client for Macintosh is a classic Mac OS application that remote
controls a [PiSCSI](https://github.com/PiSCSI) server: a Raspberry Pi that
emulates SCSI devices (hard disks, CD-ROM drives, magneto-optical drives...)
for vintage computers. The Mac that runs the app is usually the computer the
PiSCSI is plugged into, so the app lets you change the disc in an emulated
CD-ROM drive from the Mac itself.

What it does:

- **File > Reload (⌘R):** asks the PiSCSI server for its removable devices
  and its image files, and writes them to two text files in the Preferences
  folder.
- **File > Insert Image… (⌘I):** shows a dialog to pick a removable device
  and an image of the same type. Insert reloads, checks that the drive is
  empty and asks PiSCSI to insert the image, then reloads. If the drive
  still has a medium, a warning asks you to eject it on the Mac, and
  offers **Force Eject**. The dialog's own Force Eject button (bottom
  left) shows the same warning.
- **The Control Strip module** ("PiSCSI Strip") has a menu with the
  devices, the selected device's images and Reload. It sends Apple events
  to the application, which does the work.
- **File > Preferences… (⌘,):** the server's host name or IP address, its
  port (default 6868, or a custom one) and an optional password.
- **About PiSCSI…:** the application icon, the version (from the `vers`
  resource), copyright, project page and credits.

It was also a learning project: the author used it to learn the classic Mac
OS programming environment with a modern cross-compiler. The comments in the
code are written to teach, and many decisions below favored "the classic
Toolbox way" over shortcuts.

**Requirements:** a 68K Mac with Open Transport TCP/IP installed (Open
Transport needs a 68030 or later). It was tested in QEMU.

---

## 2. Architecture

### 2.1 Source tree

| Path | What it is |
|---|---|
| `app.c` | Entry point: Toolbox setup, menus, the event loop, the About box and the Preferences dialog. |
| `prefs.c/.h` | Files in the Preferences folder: finding and creating them, reading and writing "PiSCSI Prefs", checking a port number. |
| `fetch.c/.h` | Talking to the server: an asynchronous Open Transport state machine run from a progress dialog. Runs a list of requests (Reload, or Insert/Eject followed by Reload). |
| `piscsi.c/.h` | The PiSCSI protocol without networking: building request frames and decoding results (with nanopb) into the text files. |
| `insert.c/.h` | The Insert Image dialog (device pop-up menu, image list, Force Eject), and `InsertImage`: reload, check the device, warn, insert. |
| `lists.c/.h` | Reading "PiSCSI Devices" and "PiSCSI Images" into records, and the device labels. Shared with the module, so no global variables. |
| `strip.c`, `strip.r` | The Control Strip module: a code resource of type `'sdev'` in its own file, "PiSCSI Strip"; its menu sends Apple events to the application. |
| `pstr.c/.h` | Small string helpers (Pascal and C strings), setting long dialog texts, the error alert. |
| `constants.r` | Resource IDs and dialog item numbers, shared by the Rez and C sources. |
| `app.r` | The application's resources: menus, dialogs, alerts, the pop-up control, `SIZE`, the signature resource; it includes `bundle.r`. |
| `bundle.r` | The Finder bundle: the icon families, `FREF`s and `BNDL`, included by `app.r` and `desktop.r`. |
| `desktop.r` | The Finder's invisible Desktop file for the disk images (type `FNDR`, creator `ERIK`), so their files show icons when mounted read-only (ADR-0027). |
| `version.r` | The `vers` resources (the version), included by `app.r` and `strip.r`. |
| `icons/` | The application and preferences icons as PNG files, one per size and depth, converted by png2rez during the build. |
| `proto/` | Our nanopb options for PiSCSI's `piscsi_interface.proto`. |
| `third_party/piscsi/` | PiSCSI, a git submodule pinned to commit 485298f, for its `proto/piscsi_interface.proto`. |
| `third_party/nanopb/` | nanopb 0.4.9.3 (zlib license), a git submodule pinned to the `nanopb-0.4.9.3` tag. |
| `third_party/png2rez/` | png2rez (GPL-3.0-or-later, a build tool only), a git submodule pinned to commit 67f0fa9: converts the icon PNGs into resources. |
| `CMakeLists.txt` | The build, with Retro68's `add_application`. It also generates the protobuf code with nanopb into `build/generated/`, and converts the icons with png2rez. |
| `cmake/DiskImage.cmake` | `add_disk_image`: a disk image with several Mac files (MacBinary), as a raw `.dsk` sized to fit as Rez does, or as a Disk Copy 4.2 image; made with Retro68's hfsutils. Can add a Finder Desktop file (`DESKTOP`, ADR-0027). Used for `PiSCSI Client.dsk` and `.img`; written to be contributed to Retro68 (ADR-0024, ADR-0025). |
| `cmake/SimpleTextFile.cmake` | `add_simpletext_file`: a text file from the source tree as a SimpleText document (`TEXT`/`ttxt`, CR line endings) in MacBinary, written by Rez. Used for the read-me; written to be contributed to Retro68 (ADR-0026). |
| `docs/README for PiSCSI.txt` | The read-me on the disk image (ASCII, one paragraph per line). |
| `tools/dsk2img/` | A small C program for the development machine: converts a raw floppy-sized `.dsk` into a Disk Copy 4.2 image. Built by DiskImage.cmake (ADR-0025). |
| `tests/` | Host tests of the protobuf code against Google's Protobuf library (`tests/run.sh`). See [TESTING.md](TESTING.md). |
| `docs/` | This document, the [decision records](adr/README.md) and the [test checklist](TESTING.md). |
| `CLAUDE.md` | Instructions for AI coding assistants working on this project. |

### 2.2 Modules and data flow

```
             ┌────────────────────────── app.c ───────────────────────────┐
             │ menus, event loop, About box, Preferences dialog           │
             └──┬─────────────────┬──────────────────────┬────────────────┘
       Reload   │   Insert Image  │           Preferences│
                ▼                 ▼                      ▼
          ┌──────────┐     ┌──────────┐            ┌──────────┐
          │ fetch.c  │◄────│ insert.c │            │ prefs.c  │
          │ OT state │     │ dialog   │            │ files in │
          │ machine, │     └────┬─────┘            │ Prefs    │
          │ progress │          │ reads            │ folder   │
          └──┬───┬───┘          ▼                  └──────────┘
   frames,   │   │      "PiSCSI Devices"                ▲
   results   ▼   │      "PiSCSI Images"                 │ hostname,
       ┌──────────┐     (written by fetch.c)            │ port, password
       │ piscsi.c │                                     │
       │ nanopb   │     fetch.c reads "PiSCSI Prefs" ───┘
       └──────────┘
```

- **Reload** runs two requests, `DEVICES_INFO` and
  `DEFAULT_IMAGE_FILES_INFO`. Each response is decoded straight into a text
  file, one line per item, without keeping the list in memory.
- **Insert Image** doesn't talk to the server to show its dialog: it reads
  the two files the last Reload wrote (lists.c). They may be out of date,
  so Insert reloads first and reads the device again; if it has a medium,
  the Force Eject warning comes up (ADR-0023). Then fetch.c runs `INSERT`
  (or `EJECT` and `INSERT`) and the two Reload requests in one progress
  dialog, so the files are up to date afterwards.
- **The Control Strip module** reads the same files on each click to
  build its menu, and sends the application a Reload or Insert Apple
  event (ADR-0022, ADR-0023).
- The text files are the app's only "model". That keeps the program simple,
  and the files can be opened in SimpleText to see what the app sees.
- They are also meant as the interface for a future global menu (a desk
  accessory, INIT or Control Strip module): this app does the networking
  and refreshes the files, and the small component only reads them to
  build its menu, fast and without networking code
  ([ADR-0007](adr/0007-text-files-as-data-store.md)).

### 2.3 The network layer (fetch.c)

- **A state machine run by the dialog's filter procedure.** Each step does a
  little work and returns. `ModalDialog` calls the filter for every event,
  including null events, so the filter advances the machine by one step each
  time. The UI never freezes, and Stop works at any moment.
- **Asynchronous Open Transport with a notifier.** Opening the resolver and
  the endpoint, looking up a name, binding and connecting are asynchronous.
  The notifier runs at deferred task time, so it only records the
  completion; the next step picks it up. Connection events and data are
  polled with `OTLook`/`OTRcv` on a non-blocking endpoint.
- **Stop** closes the providers with `OTCloseProvider`, which cancels what
  is in progress. An *open* can't be cancelled, so Stop waits for it
  ("Stopping…") and closes the new provider at once.
- **One connection per request,** because the PiSCSI server closes the
  connection after each command.
- **Host names and IP addresses:** `OTInetStringToHost` recognizes an IPv4
  address; anything else goes through `OTInetStringToAddress` (DNS).
- **Progress:** the bar is split between preparation and the requests;
  while receiving, it follows the bytes received.
- **Errors** end the run with an alert that says what failed, then the
  details ("Connection refused (error -3260)."). A partly written file is
  deleted.

### 2.4 The PiSCSI protocol (piscsi.c)

- TCP, port 6868 by default, one command per connection.
- Request: `"RASCSI"` (6 bytes), a 4-byte **little-endian** length, then a
  Protobuf `PbCommand`. Response: a 4-byte little-endian length, then a
  `PbResult`. The 68K is big-endian, so the length bytes are written and
  read one by one.
- Operations used: `DEVICES_INFO` (12), `DEFAULT_IMAGE_FILES_INFO` (14),
  `INSERT` (6), `EJECT` (7).
- `INSERT` sends one `PbDeviceDefinition` with `id`, `unit` and
  `params["file"]`; `EJECT` sends `id` and `unit`. The password, if set,
  goes in `PbCommand.params["token"]`.
- nanopb details: strings, repeated fields and maps are callbacks, so lists
  are processed one element at a time (each decoded device or image is
  written as a line at once). The `no_unions` option lets the result's
  `oneof` members have callbacks set before decoding; `enum_to_string`
  gives the device type names. Built with `PB_BUFFER_ONLY`.
- Server behavior that shaped the app (found by reading PiSCSI's source):
  - `INSERT` needs a removable device with no medium; otherwise it fails
    with an "eject first" error.
  - A remote `EJECT` is always forced: the server ignores the lock the Mac
    may have set (PREVENT MEDIUM REMOVAL) and frees the image file. Hence
    the warning next to Force Eject.
  - An `INSERT` for a device that can't take files gets no reply; the
    server just closes the connection. The app reports that case
    separately.

### 2.5 Files in the Preferences folder

All are text files (type `TEXT`, creator `PiSC`: the Finder shows
PiSCSI's preferences icon, and SimpleText opens them with File > Open;
ADR-0020), lines end with CR, fields are separated by one space, and the
free-form field (a name) is always last so it may contain spaces.

| File | Written by | Lines |
|---|---|---|
| PiSCSI Prefs | Preferences dialog | `Hostname <name>`, `Port <n>` (only if not the default), `Password <p>` (only if set) |
| PiSCSI Devices | Reload | `<id>:<lun> <type>[ <image>]`, removable devices only; no third field means no medium |
| PiSCSI Images | Reload | `<type> <size in bytes> <ro\|rw> <name>` |

The password is stored in plain text, as the PiSCSI protocol sends it in
plain text anyway.

### 2.6 User interface

- Menus from `MBAR`/`MENU` resources; ⌘-keys through `MenuKey`.
- File menu: Reload, Insert Image…, divider, Preferences…, divider, Quit.
- All dialogs are modal boxes without a title bar (`dBoxProc`), created
  invisible, filled, then shown, so nothing flickers.
- System 7 Dialog Manager conveniences: `SetDialogDefaultItem` (outline,
  Return/Enter), `SetDialogCancelItem` (Esc, ⌘.), `SetDialogTracksCursor`.
- Progress bar: a user item drawn in QuickDraw's standard `blueColor` on
  color screens, a gray pattern on black-and-white ones.
- Insert dialog: a standard pop-up menu control (`CNTL` with the pop-up
  CDEF) and a List Manager list in a user item. The list and the eject
  message share the same place; one is hidden.
- Errors: one stop alert with a `^0` text. Texts longer than 255 characters
  are cut.
- Resource IDs and item numbers live in `constants.r`, included by both
  `app.r` and the C files.

---

## 3. Decisions

Each decision has its own record in [adr/](adr/README.md) (Architecture
Decision Records, MADR format): its context, the options considered, what
was chosen and why, and the consequences. In short:

| ADR | Decision | Main alternatives not taken |
|---|---|---|
| [0001](adr/0001-record-decisions-as-adrs.md) | Record decisions as ADRs | One design document only |
| [0002](adr/0002-build-with-retro68-and-cmake.md) | Retro68 and CMake | Period tools on an emulated Mac |
| [0003](adr/0003-target-system-7.md) | Target System 7 | Mac OS 8 Appearance controls (progress bar, list box) |
| [0004](adr/0004-no-global-menu.md) | No global menu for now (deferred) | A system extension patching Menu Manager traps |
| [0005](adr/0005-asynchronous-open-transport.md) | Async Open Transport, state machine in the progress dialog | Synchronous calls, threads |
| [0006](adr/0006-protobuf-with-nanopb.md) | nanopb | Hand-written encoder, protobuf-c, Google's C++ library |
| [0007](adr/0007-text-files-as-data-store.md) | Text files as the data store | Lists in memory, a binary format |
| [0008](adr/0008-own-string-helpers.md) | Own string helpers | `PLStringFuncs` (not in Retro68) |
| [0009](adr/0009-error-messages.md) | Own error table, sentence first | Generated table from `MacErrors.h`, `STR#` |
| [0010](adr/0010-simple-error-alert.md) | Simple fixed-size alert | An alert fitted to its text (tried, reverted) |
| [0011](adr/0011-shared-constants-file.md) | `constants.r` shared by Rez and C | IDs kept in sync by hand |
| [0012](adr/0012-user-interface-conventions.md) | UI conventions (menus, shortcuts, colors) | ⌘F, custom colors, highlight color |
| [0013](adr/0013-insert-image-dialog.md) | Insert dialog with Force Eject | Two pop-ups, Appearance list box |
| [0014](adr/0014-version-and-about-box.md) | `vers` resources and About box | A version string in the code |
| [0015](adr/0015-naming.md) | PiSCSI / piscsi-client-mac | Keeping "testmenu" |
| [0016](adr/0016-nanopb-as-git-submodule.md) | nanopb as a git submodule, pinned to 0.4.9.3 | A trimmed copy, `git subtree`, CMake `FetchContent` |
| [0017](adr/0017-piscsi-proto-from-submodule.md) | PiSCSI (for its .proto) as a git submodule | A copy with a provenance README and update script; sparse checkout |
| [0018](adr/0018-generate-protobuf-code-in-the-build.md) | Generate the protobuf code during the build (custom command) | Checked-in code with a regenerate target; nanopb's CMake module |
| [0019](adr/0019-application-icons-with-png2rez.md) | Application icons from PNGs, converted by png2rez (submodule) during the build; creator `PiSC` | Icons drawn in ResEdit kept as hex; PNGs converted once and checked in |
| [0020](adr/0020-preferences-files-creator-and-icon.md) | Preferences files: type `TEXT`, creator `PiSC`, own icon via `FREF` | Type `'pref'` or a private type; keep `ttxt`; a custom icon in each file |
| [0021](adr/0021-reload-before-insert-when-scsi-volumes-change.md) | Reload before Insert Image when the SCSI volumes changed (driver reference numbers -33 to -40); superseded by 0023 | Background volume watch with a silent Reload; periodic server polling; always reload; trap patches |
| [0022](adr/0022-control-strip-module-prototype.md) | Control Strip module prototype: Reload through a custom Apple event | A request file polled by the app; launching the app with a document |
| [0023](adr/0023-check-the-device-at-insert-and-control-strip-menu.md) | Check the device when inserting (reload, then warn if it has a medium); the module's menu of devices and images | Watching the mounted volumes (ADR-0021); reloading whenever the menu opens |
| [0024](adr/0024-disk-image-module-for-retro68.md) | One disk image with both files, by `add_disk_image` (cmake/DiskImage.cmake, hfsutils), to be contributed to Retro68 | A custom command in CMakeLists.txt; a Rez option or a libhfs tool |
| [0025](adr/0025-disk-copy-image.md) | The disk image also as a Disk Copy 4.2 file (`dsk2img`, a C tool for the development machine) and its MacBinary copy (Rez), for Disk Copy on the Mac | Disk Copy 6 (NDIF); CMake or Python for the checksum; `hattrib` by hand; AppleSingle/AppleDouble |
| [0026](adr/0026-readme-as-simpletext-document.md) | A read-me on the disk image: `docs/README for PiSCSI.txt` made into a SimpleText document by `add_simpletext_file` (cmake/SimpleTextFile.cmake, Rez), ASCII only | `.txt` files in `add_disk_image`; a Rez option; a C tool; `hcopy -t`; UTF-8 to MacRoman |
| [0027](adr/0027-finder-desktop-file-on-disk-images.md) | A Finder Desktop file on the disk images (`desktop.r`, Rez; `DESKTOP` in `add_disk_image`), so the icons show when Disk Copy mounts them read-only; the bundle moved to `bundle.r` | A note in the read-me; an image made in an emulator; a Desktop DB |

---

## 4. Development log

The app grew in small steps, each built and tested in an emulator by the
author: version 0.9, then 0.95, then 1.0, in December 2026.

1. **Skeleton ("testmenu").** Apple menu with About ("Hello world!"), File
   menu with Preferences (modal, no title bar, Hostname and Port) and Quit.
   Built with Retro68 and CMake.
2. **Preferences file.** Save writes "testmenu Prefs" (text) in the
   Preferences folder; the dialog reads it when opened.
3. **Menus on the right?** Answered: not possible from an app; would need
   an INIT. Set aside (ADR-0004).
4. **Fetch over Open Transport.** An HTTP/1.1 GET of `/`, written to a
   file, with a progress dialog (status, bar, Stop). Link fix for the OT
   libraries. Early tests ran in Mini vMac (System 7.0.1, Mac SE), which
   can't run Open Transport; testing moved to QEMU with user-mode
   networking (`-nic user,model=dp8393x`; host at 10.0.2.2, DNS at
   10.0.2.3).
5. **Host names and IP addresses**, then **bug fixes** found in QEMU:
   -3155 (`kOTOutStateErr`: missing `OTBind`), -3158 (`kOTLookErr`: events
   not read with `OTLook`).
6. **Library questions** (error texts, Pascal strings, IPv4 parsing,
   progress bars, named colors): `ParseIPv4()` replaced by
   `OTInetStringToHost`; the bar switched to `blueColor` (ADR-0008, ADR-0009, ADR-0012).
7. **Resources cleanup:** `allEnabled` in menus; `constants.r` shared by
   Rez and C (the compiled resources stayed byte-for-byte identical).
8. **Shortcuts:** ⌘, and ⌘R; Fetch renamed Reload.
9. **Asynchronous Open Transport** so Stop works during any operation (ADR-0005).
10. **PiSCSI protocol.** Research of PiSCSI's source (by a research
    subagent); nanopb chosen; Reload now writes the devices and images
    files. Encoding and decoding checked against Google's Python Protobuf
    library in a host test harness.
11. **File formats** refined: spaces, name last, absent field = no medium
    (ADR-0007).
12. **Renaming** to PiSCSI / piscsi-client-mac (ADR-0015).
13. **Password** field and **port radio buttons** (ADR-0012).
14. **Insert Image** with device pop-up, filtered list, Force Eject, and
    reload afterwards (ADR-0013). PiSCSI's INSERT and EJECT behavior researched
    in its source first.
15. **Long texts:** the eject message was cut at 255 characters; fixed
    with `SetLongItemText`. An auto-sized alert was tried and reverted
    (ADR-0010).
16. **Menu order** changed to Reload, Insert Image, Preferences, Quit.
17. **Version 0.9:** `vers` resources and the new About box (ADR-0014).
18. **Moved to GitHub** (`piscsi-client-mac`): .gitignore, README, LICENSE
    (BSD-3-Clause), CHANGELOG, decision records, host tests in `tests/`,
    a manual test checklist, and CLAUDE.md.
19. **nanopb as a git submodule** pinned to 0.4.9.3, replacing the copy
    (which was checked to be identical to upstream) (ADR-0016).
20. **PiSCSI as a git submodule** for its `.proto`, pinned to the commit
    the copy came from (checked identical) (ADR-0017).
21. **Protobuf code generated during the build** by a CMake custom command;
    `generated/` and `generate_proto.sh` removed (ADR-0018).
22. **Application icon:** PNGs drawn per size and depth, converted into
    the icon family by png2rez (a git submodule) during the build;
    creator code `PiSC` with signature, `FREF` and `BNDL` resources
    (ADR-0019).
23. **Icon in the About box,** drawn with `PlotIconID` in a user item;
    the About box became a modal dialog instead of an alert (ADR-0014).
24. **Preferences files' icon:** the three files get creator `PiSC`
    (existing files are updated) and a second icon family through an
    `FREF` for `TEXT` (ADR-0020).
25. **Reload before Insert Image** when the volumes on SCSI devices
    changed since the last Reload (no eject notification exists in
    classic Mac OS); `DoFetch` reports success (ADR-0021).
26. **Version 0.95:** the icons, the About box icon, the preferences
    files' icon and creator, the reload before Insert Image, and the
    wider Preferences labels.
27. **Control Strip module prototype:** a flat code resource built with
    Retro68, a pop-up menu with Reload that sends a custom Apple event;
    the application handles Apple events (ADR-0022).
28. **Check the device when inserting:** Insert reloads, then shows a
    Force Eject warning if the drive has a medium; Force Eject moves to
    its own button in the dialog. The volume comparison of step 25 is
    removed. The Control Strip module lists the devices and images and
    sends an Insert event; the selected device is kept with
    `SBSavePreferences`; lists.c is shared by both (ADR-0023). The app
    brings itself to the front for the module's requests
    (`SetFrontProcess`), since `AEInteractWithUser` only notifies when
    the sender doesn't wait for a reply (ADR-0022).
29. **Stricter warnings:** our C files are compiled with `-Wall -Wextra`
    (ADR-0002); they built with none.
30. **One disk image for both:** `PiSCSI Client.dsk` holds the
    application and the Control Strip module. Rez only writes one file
    per image, so cmake/DiskImage.cmake (`add_disk_image`) makes it with
    Retro68's hfsutils, sized the way Rez sizes its images. It is meant
    to be contributed to Retro68 (ADR-0024). `PiSCSI Client.img` is
    the same as a Disk Copy 4.2 image, converted by tools/dsk2img, and
    `PiSCSI Client.img.bin` that image in MacBinary (written by Rez),
    which keeps Disk Copy's type and creator (ADR-0025).
31. **A read-me on the disk:** "README for PiSCSI", a SimpleText
    document made from `docs/README for PiSCSI.txt` by
    cmake/SimpleTextFile.cmake (`add_simpletext_file`): line endings
    converted to CR, then Rez writes MacBinary with type `TEXT` and
    creator `ttxt`. Also meant for Retro68 (ADR-0026).
32. **Version 1.0:** the Control Strip module with its menu of devices
    and images, the device check and Force Eject warning at Insert, and
    the disk images with the application, the module and the read-me.
33. **Icons on read-only disk images:** Disk Copy mounts the images
    read-only, so the Finder couldn't build its desktop database there
    and showed generic icons. The images now carry the old-format
    Desktop file the Finder uses on small volumes, written by Rez from
    `desktop.r`; its format was read from the file the Finder wrote,
    then tested in QEMU with five variants. The bundle moved to
    `bundle.r`, shared by `app.r` and `desktop.r` (ADR-0027).

---

## 5. Tools

| Tool | Version / details | Used for |
|---|---|---|
| Retro68 | GCC 16.1.0 for m68k-apple-macos, Rez, Universal Interfaces 3.4 | Compiling, linking and building resources |
| hfsutils | built with Retro68 (`hformat`, `hmount`, `hcopy`, `humount`) | Making `PiSCSI Client.dsk`, one disk image with the application, the module and the read-me |
| CMake | Retro68 toolchain file | The build |
| Open Transport libraries | `OpenTransport`, `OpenTransportApp`, `OpenTptInet` (68K) | Networking |
| nanopb | 0.4.9.3 | Protobuf encoding and decoding |
| png2rez | commit 67f0fa9 (built with the machine's C++ compiler and Boost) | Converting the icon PNGs into icon resources |
| GIMP | | Drawing the icons |
| Python 3 venv | `protobuf`, `grpcio-tools` | Running the nanopb generator; checking messages with Google's Protobuf library |
| QEMU | 68K Mac emulation, `-nic user,model=dp8393x` | Running and testing the app |
| Mini vMac | System 7.0.1 | First tests (no Open Transport) |
| Claude Code | Claude desktop app, Code tab | AI pair programmer (see below) |

### AI assistance

The code, the resources and this document were written with **Claude
Code**, Anthropic's coding agent, running in the Claude desktop app, with
the model **Claude Opus 5.5** (`claude-opus-5-5`). The author directed the
work, made the design decisions recorded above, and ran and tested every
step in the emulator.

How it was used:

- **Writing and editing** the C, Rez and CMake files, building with
  Retro68 after each change, and fixing compiler warnings.
- **Explaining** the Toolbox and answering "is there a standard way?"
  questions (several decisions above came from those).
- **Research subagents** that read PiSCSI's source on GitHub to find out
  the PiSCSI protocol and the exact server behavior (INSERT, EJECT).
- **Host-side tests:** the protobuf code compiled for the development Mac
  and checked against Google's Protobuf library. They started in a
  temporary folder and are now in `tests/`.
- **What it could not do:** run the app. All UI and network testing was
  done by the author in QEMU, and bugs found there (such as -3155, -3158,
  the missing second alert) were reported back and fixed.
