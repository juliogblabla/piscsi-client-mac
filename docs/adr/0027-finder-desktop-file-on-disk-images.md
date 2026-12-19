---
status: accepted
date: 2026-12-19
---

# ADR-0027: A Finder Desktop file on the disk images, written by Rez

## Context and problem

When Disk Copy mounted `PiSCSI Client.img`
([ADR-0025](0025-disk-copy-image.md)), the Finder showed PiSCSI and
PiSCSI Strip with generic icons. The same files copied to a hard disk
showed their own icons. The files' Finder information on the image was
right: type, creator, and "has bundle" set on the application.

The Finder doesn't take a file's icon from the application each time. It
keeps a desktop database on each volume, and copies an application's
bundle (`'BNDL'`, `'FREF'`s, icon families) into it the first time it
sees the application. Disk Copy mounts the image read-only, so the Finder
can't create a database there or add to it, and neither `hformat` nor
Rez's `--cc` makes one. The author confirmed it in QEMU: the same image
converted to a read/write image in Disk Copy showed the icons.

## Considered options

- **Put a Desktop file on the images at build time, written by Rez**
- Leave it, and say in the read-me that the icons appear once the files
  are copied to a hard disk
- Make the image once in an emulator, mounted read/write so the Finder
  writes the database, and distribute that copy
- Write a "Desktop DB" (the Desktop Manager's B-tree format)

## Decision

Chosen: **a Desktop file written by Rez**, `desktop.r`, put on
`PiSCSI Client.dsk` and `PiSCSI Client.img` by a new `DESKTOP` argument
of `add_disk_image` (cmake/DiskImage.cmake).

- On a small volume, System 7's Finder keeps the old-format database: an
  invisible resource file named "Desktop" in the root folder, type
  `FNDR`, creator `ERIK`. The one System 7.5.3 wrote on our 800 KB
  image held:
  - `'STR ' 0`: "Finder 1.0";
  - `'APPL' 0`: one entry per application: creator code, folder ID (2,
    the root folder), Pascal-string name, padded to an even length;
  - a resource whose type is the creator code, ID 0: six bytes, the
    last two the `'BNDL'`'s ID in this file;
  - the application's `'BNDL'`, `'FREF'`s and icon families, byte for
    byte, under new random IDs (the `'BNDL'` rewritten to match).
- `desktop.r` writes the same resources. The bundle is in a new file,
  `bundle.r`, included by both `app.r` and `desktop.r`, so the
  application and the Desktop file can't differ. `desktop.r` keeps the
  application's IDs (128-130) and sets the attributes the Finder used
  (preload for all; purgeable too, except `'STR '` and `'APPL'`).
- CMakeLists.txt gives Rez the application's file name (`-DAPP_NAME`,
  from `APP_TARGET`). `add_disk_image` copies the file to `:Desktop`
  with `hcopy -m` and makes it invisible with `hattrib +i`. It stops the
  build if the volume is over 2 MB, where the Finder would use a
  Desktop DB instead.
- The single-file images Rez writes (`PiSCSI.dsk`, `PiSCSI Strip.dsk`)
  are left as they are: Rez writes them itself, and the Strip's icon
  comes from the application's bundle, which isn't on its disk.

Why not the others:

- **The read-me note** leaves the disk looking broken when it is first
  opened, which is the first thing a user sees.
- **An image made in an emulator** can't be rebuilt from the sources,
  and has to be made again for every release.
- **Desktop DB** is a B-tree file with no published layout that we
  found, and isn't needed at these sizes.

## Evidence consulted

All on the author's QEMU Quadra 800 with System 7.5.3 and Disk Copy.

- The Finder's own Desktop file, from `PiSCSI Client.img` converted to
  read/write in Disk Copy and mounted, then read on the development
  machine with hfsutils (the read/write image's data fork is a raw HFS
  volume) and a Python resource-fork reader. Its catalog entry: type
  `FNDR`, creator `ERIK`, Finder flags 0x4000 (invisible), 7,592 bytes
  of resources, no data fork. The Finder had also set "has been inited"
  on the three files. The creator resource held `7723 1199 42C9`; 0x42C9
  is 17097, the `'BNDL'`'s ID. The first four bytes weren't found in the
  application or anywhere else on the volume.
- Images made with hfsutils, each holding the three files and a Desktop
  file, mounted read-only by Disk Copy (tested by the author on
  2026-12-14):
  - A: the Finder's file as it was: icons shown.
  - B: a Rez copy with the IDs changed to 128-130 but the six bytes as
    the Finder wrote them: generic icons.
  - C: the Rez copy with the `'BNDL'` back at 17097: icons shown.
  - D: IDs 128-130, last two bytes 0x0080: icons shown.
  - E: as D, with the first four bytes zero: icons shown.
  E is what `desktop.r` writes. The build's `Desktop.bin` was compared
  with it resource by resource, and the copy on the images with
  `Desktop.bin`.
- The image released as 1.0a (`PiSCSI Client.img.bin`, made by the
  build), mounted read-only by Disk Copy in QEMU: PiSCSI and PiSCSI
  Strip showed their own icons (tested by the author on 2026-12-19).
- `copyin.c` in Retro68's hfsutils: `hcopy -m` takes the Finder flags
  from the MacBinary header but clears "has been inited", "on desk" and
  the reserved bit; the invisible bit is set afterwards by `hattrib +i`.
- The 2 MB limit for the old Desktop file is from memory of Apple's
  documentation and wasn't tested; only 800 KB volumes were.

## Consequences

- Good: the files on `PiSCSI Client.img` show their icons when Disk Copy
  mounts it read-only, and the Desktop file is rebuilt from the same
  icons as the application.
- Good: `DESKTOP` is a general option of the module meant for Retro68
  ([ADR-0024](0024-disk-image-module-for-retro68.md)); making the file
  is the caller's part.
- Bad: what the first four bytes of the creator resource mean, and
  whether other Finder versions read the file the same way, is unknown.
  Only System 7.5.3's Finder was tested.
- Bad: when a disk is mounted read/write, the Finder rewrites the file
  in its own way; that is expected, but not something the build
  controls.
- Bad: `desktop.r` assumes the application is in the root folder (folder
  ID 2), as `add_disk_image` puts it.
