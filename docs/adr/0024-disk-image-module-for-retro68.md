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

- **A self-contained CMake module, `cmake/DiskImage.cmake`, with an
  `add_disk_image` function that runs hfsutils**
- A custom command written straight into CMakeLists.txt (the first
  version)
- A new option for Rez, or a small C++ tool using libhfs, inside Retro68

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
