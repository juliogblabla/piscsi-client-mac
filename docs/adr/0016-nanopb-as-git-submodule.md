---
status: accepted
date: 2026-12-04
---

# ADR-0016: nanopb as a git submodule

## Context and problem

nanopb ([ADR-0006](0006-protobuf-with-nanopb.md)) was a trimmed copy of its
0.4.9.3 release in `third_party/nanopb` (runtime, generator and license,
without tests, docs and examples). Nothing in the repository showed where
the files came from or that they were unmodified.

## Considered options

- Keep the trimmed copy (vendoring)
- A git submodule pinned to the release tag
- `git subtree`
- CMake `FetchContent`, downloading nanopb when the build is configured

## Decision

Chosen: **a git submodule** at `third_party/nanopb`, pinned to the tag
`nanopb-0.4.9.3` (commit 93550bb). The repository records the exact
upstream commit, the files are visibly untouched upstream code, and an
upgrade is a checkout of a newer tag. The path is unchanged, so the build
and the code generation didn't change.

Before switching, the old copy was compared with the tag: its 31 nanopb
files were identical (the only other file, `nanopb_pb2.py`, is made by the
generator when it runs and is ignored by nanopb's own `.gitignore`).

`git subtree` keeps the files in the repository but is harder to use;
`FetchContent` needs the network for every fresh build folder.

## Consequences

- Good: clear origin and version; easy upgrades; no copied code in the
  repository.
- Bad: clone with `git clone --recursive` (or run
  `git submodule update --init` after a plain clone), or the build fails
  with missing nanopb files.
- Bad: GitHub's "Download ZIP" doesn't include submodules; a ZIP download
  needs nanopb 0.4.9.3 added to `third_party/nanopb` by hand.
- To upgrade: `git -C third_party/nanopb checkout <new tag>`, build (the
  protocol code is regenerated, see ADR-0018), run `tests/run.sh`, commit
  the submodule, and update this ADR (or supersede it).
