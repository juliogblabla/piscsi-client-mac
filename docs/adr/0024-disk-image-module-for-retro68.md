---
status: accepted
date: 2026-12-06
---

# ADR-0024: One disk image with several files, made by a CMake module meant for Retro68

## Context and problem

The build makes the application and the Control Strip module
([ADR-0022](0022-control-strip-module-prototype.md)) as separate files,
each on its own disk image: Retro68's Rez writes a `.dsk` when given
`--cc name.dsk`, and that image holds only the one file Rez made
(Retro68's `ResourceFiles/ResourceFile.cc`). For emulators and releases,
one image with both is handier.

Nothing in Retro68 puts several files on one image: not Rez, not
`add_application`, not the samples. LaunchAPPL builds such an image for
Mini vMac, but in its own C++ code. Retro68 does build hfsutils, whose
commands use libhfs, the library Rez itself uses for its images.

The way it is done should be useful to other Retro68 projects: the plan
is to contribute it to Retro68, and then remove it from this project.

## Considered options

Where the code lives:

- **A self-contained CMake module, `cmake/DiskImage.cmake`, with an
  `add_disk_image` function that runs hfsutils**
- A custom command written straight into CMakeLists.txt (the first
  version)
- A new option for Rez, or a small C++ tool using libhfs, inside Retro68

How big the image is:

- **Computed at build time, as Rez computes it**
- Always 800 KB (the first version)

## Decision

Chosen: **the CMake module**, written as Retro68 code would be, so it can
be contributed as it is.

- `add_disk_image(<target> OUTPUT <name>.dsk VOLUME <name> FILES
  <MacBinary files>... [DEPENDS <targets>...])`. Nothing in it is
  specific to PiSCSI; it finds hfsutils through `RETRO68_ROOT`, as the
  toolchain file finds Rez.
- The image is made at build time by the same file run as a script
  (`cmake -P`), since only then are the files' sizes known. It is sized
  as Rez sizes its images: the files plus 20 KB, rounded up to a multiple
  of 800 KB (plus 1 KB per file for HFS's rounding of each fork). Then
  `hformat`, `hmount`, `hcopy -m` for each file, `humount`. hmount's
  state file goes in the image's directory, not the user's home folder.
- CMakeLists.txt calls it once, for `PiSCSI Client.dsk` (volume
  "PiSCSI") with `PiSCSI.bin` and `PiSCSI Strip.bin`. The two separate
  images are still made.
- It needs CMake 3.14 (`file(SIZE)`): the project's minimum is raised to
  3.14.

Why not the others:

- **A custom command in CMakeLists.txt** worked, but mixed a general
  tool into this project's build and couldn't be reused or contributed
  without being cut out first.
- **A Rez option or a C++ tool in Retro68** would be the most natural
  home, but needs a change to Retro68 before this project can use it.
  The module can be used today, and the C++ route stays open upstream.
- **A fixed 800 KB** fails as soon as the files grow past about 780 KB;
  sizing like Rez costs a few lines and matches what Retro68 users
  already get from Rez.

## Evidence consulted

Retro68, at commit a4a389c (2026-11-10), in `~/Retro68`:

- `cmake/add_application.cmake`, lines 93-101: the application's `.dsk`
  comes from Rez's `--cc "${name}.dsk"`; the CMake module doesn't write
  it.
- `ResourceFiles/ResourceFile.cc`, lines 176-181: Rez picks the output
  format from the extension (`.bin` MacBinary, `.dsk` disk image, `.as`
  AppleSingle). Lines 541-567: the disk image writer sizes the image
  (contents + 20 KB, rounded up to a multiple of 800 KB), then
  `hfs_format`, `hfs_create` of the one file, writes both forks,
  `hfs_umount`. The volume and file are both named after the `.dsk`.
- `Samples/SystemExtension/CMakeLists.txt` (lines 55-66) and
  `Samples/SharedLibrary/CMakeLists.txt` (lines 60-65): the same
  one-file `--cc` pattern; no sample puts two files on an image.
- `LaunchAPPL/Client/MiniVMac.cc`, lines 318-413: builds an image with
  the System and the application for Mini vMac, with libhfs calls in
  its own code (`hfs_format`, `hfs_create`); not usable from a build.
- `build-toolchain.bash`, lines 321-323: hfsutils is built with the
  toolchain (`--enable-devlibs`), into `toolchain/bin` (hformat, hmount,
  hcopy, hattrib, humount and others).

Tests and measurements on the development machine:

- The module's image, listed with `hls -l`: `PiSCSI` (APPL/PiSC) and
  `PiSCSI Strip` (sdev/PiSC), with their resource forks.
- A no-change build leaves the image alone; a change to the application
  or the module remakes it, after them.
- hmount writes its state to `$HOME/.hcwd`; a `.hcwd` from the user's own
  use of hfsutils was found in the home folder, so the module points
  `HOME` at the build directory instead of touching it.
- CMake documentation: `file(SIZE)` was added in CMake 3.14.

## Consequences

- Good: one image with everything; the main CMakeLists.txt only calls a
  function.
- Good: the module can move to Retro68 unchanged (next to
  `add_application.cmake`); this project would then drop
  `cmake/DiskImage.cmake` and its `include`, and call `add_disk_image`
  from the toolchain.
- Bad: it runs `dd` and reads `/dev/zero`, so it works on macOS and
  Linux but not on Windows without a Unix-like shell. Retro68's
  maintainers may prefer to do it in C++ with libhfs (in Rez or a new
  tool) when it is contributed.
- Bad: images over 800 KB (files larger than about 780 KB in all) have
  not been tried yet.
- The module also writes Disk Copy images: see
  [ADR-0025](0025-disk-copy-image.md). A read-me made by a sibling
  module goes on the image too: see
  [ADR-0026](0026-readme-as-simpletext-document.md).
