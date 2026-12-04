---
status: accepted
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0006: Protobuf with nanopb

## Context and problem

PiSCSI's remote interface is Protobuf messages over TCP. The Mac side needs
to encode `PbCommand` and decode `PbResult` on a 68K with little memory.

## Considered options

- Hand-written encoder/decoder (about 200–300 lines)
- nanopb (C code generated from the .proto)
- protobuf-c
- Google's C++ Protobuf

## Decision

Chosen: **nanopb 0.4.9.3**. The hand-written option was the assistant's
first recommendation (no tools, shows the wire format); the author chose
nanopb, the "real" Protobuf workflow, which follows the `.proto` and scales
as more of the API is used. protobuf-c needs protoc plus a plugin,
allocates while decoding and is bigger; Google's library needs modern C++
and threads.

## Consequences

- About 22 KB of code and 4 KB of tables in an app of about 100 KB.
- Strings, lists and maps are callbacks (no maximum sizes in the
  .options file), so lists are processed one item at a time. `no_unions`
  lets callbacks be set inside the result's oneof; `enum_to_string` gives
  type names.
- Python (protobuf, grpcio-tools) is needed only to regenerate the code
  and to run the host tests; the generated files are checked in.
  (Changed by [ADR-0018](0018-generate-protocol-code-in-the-build.md): the
  code is now generated during the build, which needs Python.)
