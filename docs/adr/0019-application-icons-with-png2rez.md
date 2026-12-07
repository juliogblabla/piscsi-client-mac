---
status: accepted
date: 2026-12-05
---

# ADR-0019: Application icons from PNG files, converted by png2rez

## Context and problem

The application had no icon: the Finder showed the generic application
icon. A classic Mac application icon is a family of resources: `ICN#`
(32×32, black and white, with the mask), `icl4` and `icl8` (16 and 256
colors), and the same at 16×16 for small views (`ics#`, `ics4`, `ics8`).
For the Finder to use them, the application also needs a signature
(creator code), a signature resource, an `FREF` and a `BNDL`.

The icons were drawn in a modern image editor (GIMP), by hand for each
size and depth, and saved as PNG files. They must end up in those
resource formats, with the Mac's 16- and 256-color palettes.

## Considered options

- **png2rez as a git submodule, converting the PNGs during the build**
  ([png2rez](https://github.com/juliogblabla/png2rez), by the same author:
  a command-line tool and a CMake module for Retro68 projects)
- Draw the icons in ResEdit on the emulated Mac and keep the resources as
  hex data in `app.r` (or a binary `.rsrc` file)
- Convert the PNGs once, by hand, and check in the generated hex data

## Decision

Chosen: **png2rez as a git submodule** (`third_party/png2rez`), pinned to
commit 67f0fa9, like nanopb and PiSCSI ([ADR-0016](0016-nanopb-as-git-submodule.md),
[ADR-0017](0017-piscsi-proto-from-submodule.md)).

- The PNGs are checked in under `icons/` (`app-<size>px-<depth>bit.png`).
  The PNGs are the source; generated resource data is never checked in
  (as for the protobuf code, [ADR-0018](0018-generate-protobuf-code-in-the-build.md)).
- `CMakeLists.txt` includes png2rez's CMake module and calls
  `png2rez_convert` once per PNG, with one resource type each, because
  every depth was drawn by hand. The module first builds png2rez itself
  for the development machine (as a separate CMake project), then writes
  `app-<TYPE>.bin` files into the build directory, where Rez runs.
- `app.r` includes them with `data 'icl8' (128) { $$read("app-icl8.bin") };`
  (Retro68's Rez has no `read` statement; see png2rez's ADR-0009). The Rez
  step is made to depend on the converted files, so changing a PNG
  rebuilds the application, and the files exist before Rez runs (Rez
  crashes on a missing `$$read` file).
- The creator code is **`PiSC`** (`add_application(... CREATOR "PiSC")`),
  with a `'PiSC'` signature resource, `FREF` 128 (type `APPL`) and `BNDL`
  128, as in [ssheven](https://github.com/cy384/ssheven), another Retro68
  application whose icon shows in the Finder. Mixed case: Apple reserved
  all-lowercase creator codes.

Retro68 writes the file's Finder flags as 0 (no "has bundle" flag). The
author checked that ssheven's icon, made the same way, shows correctly in
the Finder, so no extra step sets the flag.

## Consequences

- Good: the icons are edited as ordinary PNGs, reviewable as images in
  GitHub; one build command makes everything.
- Good: png2rez's version is pinned by the submodule.
- Bad: the build needs Boost and a C++17 compiler for png2rez (Retro68
  already needs both), and the first build of a build directory also
  compiles png2rez (a few seconds).
- Bad: png2rez has its own submodule (stb), so clone with `--recursive`
  (or `git submodule update --init --recursive`).
- png2rez is GPL-3.0-or-later. It is only a build tool: the generated
  resources are not covered by its license (see its README), so the
  application stays BSD-3-Clause.
- With one PNG per depth, only the 1-bit PNGs decide the mask. All six
  were checked to agree on 2026-12-05; keep them in step when editing.
- The About box draws the same icon family ([ADR-0014](0014-version-and-about-box.md)).
- The creator code is now fixed: changing it later would make the Finder
  treat the application as a different one.
