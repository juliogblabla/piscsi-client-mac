---
status: accepted
date: 2026-12-04
---

# ADR-0017: PiSCSI's .proto from a git submodule

## Context and problem

The protocol definition, `piscsi_interface.proto`, belongs to PiSCSI. It
was a copy in `proto/`, recorded only as "PiSCSI commit 485298f" in
DESIGN.md. (Checked when switching: the copy was identical to
`proto/piscsi_interface.proto` at that commit, and PiSCSI's `develop`
branch hadn't changed it since.)

## Considered options

- Keep the copy, with its origin recorded in a README and a script that
  downloads the file at a given commit and shows the differences
- A git submodule of the whole PiSCSI repository
- A submodule with sparse checkout (only `proto/`)

## Decision

Chosen: **a git submodule** of https://github.com/PiSCSI/piscsi at
`third_party/piscsi`, pinned to commit
485298ffe5ae8bc8ccf9ae6718c87b76ea52d168 (2026-08-31). The repository
records exactly which PiSCSI protocol the app was built for, the same way
as nanopb ([ADR-0016](0016-nanopb-as-git-submodule.md)).

- `generate_proto.sh` and `tests/run.sh` read
  `third_party/piscsi/proto/piscsi_interface.proto`. (Since
  [ADR-0018](0018-generate-protocol-code-in-the-build.md) the build does,
  instead of `generate_proto.sh`.)
- Our nanopb options stay in `proto/piscsi_interface.options` (passed to
  the generator with `-f`).
- The generated C code is still checked in, so building the app doesn't
  need the submodule; only regenerating and the host tests do. (No longer
  true since [ADR-0018](0018-generate-protocol-code-in-the-build.md): the
  build needs the submodule.)

Sparse checkout was not used: its settings aren't stored in the
repository, so every clone would still get all of PiSCSI.

## Consequences

- Good: the protocol version is pinned and visible; checking for protocol
  changes is `git -C third_party/piscsi fetch` and a diff of
  `proto/piscsi_interface.proto` against `origin/develop`.
- Bad: a recursive clone downloads all of PiSCSI (about 50 MB of history)
  for one 17 KB file.
- Bad: as with nanopb, GitHub's "Download ZIP" leaves the submodule empty.
- To follow a new PiSCSI protocol: check out a newer commit in
  `third_party/piscsi`, build (the code is regenerated), run
  `tests/run.sh` (adding tests for what changed), and commit the
  submodule.
