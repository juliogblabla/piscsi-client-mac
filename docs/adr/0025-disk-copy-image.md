---
status: accepted
date: 2026-12-06
---

# ADR-0025: The disk image as a Disk Copy 4.2 file, with its MacBinary copy

## Context and problem

`PiSCSI Client.dsk` ([ADR-0024](0024-disk-image-module-for-retro68.md))
is a raw HFS volume, the layout of a floppy disk, with no partition map.
Emulators that take floppy images use it as it is, but the author's QEMU
Quadra 800 gets its files from a SCSI disk image with a partition map
("Shared"), and the Mac OS doesn't mount a bare HFS volume as a SCSI
disk. A way to bring the image to the Mac and open it there was needed:
Apple's Disk Copy opens disk image files, but not raw `.dsk` files.

Nothing in Retro68 writes Disk Copy images: its two pieces of code that
know them only read them, converting them to raw images.

## Considered options

The format:

- **Disk Copy 4.2: an 84-byte header, then the disk's data**
- Disk Copy 6 (NDIF): the data in chunks, possibly compressed, described
  by a `'bcem'` resource
- Opening the raw `.dsk` in Disk Copy as it is
- Making the `.dsk` a SCSI disk image (with a partition map and a
  driver), or attaching it as a floppy in QEMU

What writes it (the header has a checksum of every 16-bit word of the
image):

- **A small C program built for the development machine, `dsk2img`**
- CMake's own language
- A Python script, with the Python the build already needs for nanopb
- A new mode of Retro68's ConvertDiskImage

How the file gets Disk Copy's type and creator (`dImg`, `dCpy`):

- **A MacBinary copy, `<image>.bin`, written by Rez**
- Setting them by hand when copying (`hattrib`)
- `dsk2img` writing MacBinary itself
- AppleSingle or AppleDouble, which Rez can also write
- hfsutils' `hcopy -m` from an HFS volume to MacBinary

## Decision

Chosen: **a Disk Copy 4.2 image written by `dsk2img`, and its MacBinary
copy written by Rez**, as `FORMAT diskcopy42` of `add_disk_image`
(cmake/DiskImage.cmake). The build makes `PiSCSI Client.img` and
`PiSCSI Client.img.bin` next to `PiSCSI Client.dsk`.

- The module makes the raw HFS volume as for a `.dsk`, but only in a
  floppy size the format has: 800 KB, or 1440 KB if the files need more
  (otherwise the build stops with an error). `dsk2img` writes the header
  and the data; the raw volume is then deleted.
- Header: the volume name as the disk name; data size; tag size 0 (no
  sector tags); the data checksum; tag checksum 0; encoding 1 and format
  byte 0x22 for 800 KB (encoding 3, format 0x22 for 1440 KB); the
  signature 0x0100.
- `dsk2img` (`tools/dsk2img/dsk2img.c`, plain C99) is built with this
  computer's C compiler as a separate CMake project (ExternalProject),
  configured without Retro68's toolchain file, the way png2rez is
  ([ADR-0019](0019-application-icons-with-png2rez.md)).
- Rez writes the MacBinary copy: MacBinary because the output ends in
  `.bin`, the image as data fork (`--data`), type and creator `-t dImg
  -c dCpy`, from an empty source file (there are no resources). The Mac
  name is the output's name without `.bin`: "PiSCSI Client.img".
- The names `.img` and `dsk2img` are the author's choice (first written
  as `.image` and `dsk2dc42`).

Why not the others:

- **Disk Copy 6 (NDIF)** needs a resource fork with the chunk map and a
  chunked layout; Disk Copy 4.2 is a fixed header and the data as it
  is, simple to write and to check.
- **The raw `.dsk` in Disk Copy**: not known to work, and it would still
  have no type and creator.
- **A SCSI disk image** needs a partition map and a SCSI driver written
  into the image, much more than this; **QEMU's floppy** for the Quadra
  800 was not tried, and its support is unknown.
- **CMake's language**: measured at 1.8 s for 20,000 of the image's
  409,600 words, so about 37 s for each build that remakes the image.
- **Python**: the build already needs it for nanopb, but Retro68
  doesn't depend on Python, so a contribution would need rewriting. The
  author chose C, like Retro68's own tools.
- **ConvertDiskImage**: the natural place in Retro68, but it can't be
  used until Retro68 changes; `dsk2img` can move there when the module
  is contributed.
- **`hattrib` by hand**: works (it is how the image was first tested),
  but is a step to repeat on every copy.
- **MacBinary in `dsk2img`** would duplicate what Rez already does.
- **AppleSingle / AppleDouble** are less common than MacBinary for
  getting files onto a classic Mac (StuffIt Expander and hfsutils'
  `hcopy -m` read MacBinary).
- **`hcopy -m` from a volume** writes MacBinary only for a file that is
  already on an HFS volume with its type and creator.

## Evidence consulted

The Disk Copy 4.2 format:

- "Apple DiskCopy 4.2", DiscFerret wiki
  (https://www.discferret.com/wiki/Apple_DiskCopy_4.2), a copy of the
  68kMLA wiki's "DiskCopy 4.2 format specification", which names Mini
  vMac and CiderPress as its sources. It gives the header fields and
  offsets, the checksum (add each big-endian 16-bit word to a 32-bit
  sum, then rotate it right by one bit), the encoding and format byte
  values (0x22: "Disk formatted as Mac 800k"), that the first 12 bytes
  of tag data are skipped in the tag checksum, and that the files need
  type `dImg` and creator `dCpy` for Disk Copy to recognize them.
- The 68kMLA wiki's own page was not found at its old address, and the
  Apple II File Type Note for the format ($E0/$0005) could not be
  fetched; neither was used.
- Whether Disk Copy 6 opens 4.2 images was not in these sources; the
  test below answered it for the author's system.

Retro68, at commit a4a389c:

- `ConvertDiskImage/ConvertDiskImage.cc`: usage "ConvertDiskImage
  input.img output.dsk"; reads a Disk Copy 6 image (the `'bcem'`
  resource, line 69, and ADC-compressed chunks) into a raw image. It
  doesn't write Disk Copy images.
- `LaunchAPPL/Client/MiniVMac.cc`, lines 195-231: recognizes a Disk Copy
  4.2 System image (0x0100 at 0x52, data size + 0x54 = file size, the
  HFS signature at 0x54 + 1024) and strips the header. It confirms the
  header layout, and the same three checks pass on our images.
- `ResourceFiles/ResourceFile.cc`, line 176: `.bin` outputs are
  MacBinary; `Rez --help`: `--data` copies a data fork from another
  file, `-t` and `-c` set the type and creator.
- `third_party/png2rez/cmake/png2rez.cmake`: building a program for the
  development machine inside the Retro68 build with ExternalProject.

Tests:

- The `.img` read back with a separate Python script: name "PiSCSI",
  data 819,200 bytes, no tags, encoding 1, format 0x22, signature
  0x0100, and the stored checksum equal to one computed in Python; the
  data after the header is byte for byte the `.dsk`, with the HFS
  signature at offset 1024.
- In QEMU (the author's emulated Quadra 800), Disk Copy opened the `.img` only
  after its type and creator were set with `hattrib`.
- The `.img.bin` read back: Mac name "PiSCSI Client.img", type `dImg`,
  creator `dCpy`, data fork byte for byte the `.img`, a 286-byte empty
  resource fork. Decoded with `hcopy -m` onto a test volume, it became
  a `dImg/dCpy` file.
- In QEMU, `PiSCSI Client.img.bin` decoded onto the Mac opened in Disk
  Copy with no `hattrib` step (tested by the author on 2026-12-06).
- ExternalProject without an install prefix gives CMake's CMP0225
  warning; the module passes one, as png2rez does.

## Consequences

- Good: the `.img.bin` goes onto the Mac with its type and creator and
  opens in Disk Copy, with no extra step.
- Good: like the module, `dsk2img` is written to go into Retro68.
- Bad: only floppy sizes: files over about 1.4 MB can't go into a Disk
  Copy 4.2 image (the build stops with an error).
- Bad: a C compiler for the development machine is needed (already
  needed for png2rez).
