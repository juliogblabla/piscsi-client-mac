# Notes for AI coding assistants

PiSCSI Client for Macintosh: a classic Mac OS (68K, System 7) application,
cross-compiled with Retro68. Read [docs/DESIGN.md](docs/DESIGN.md) for the
architecture and [docs/adr/](docs/adr/README.md) for the decisions behind it.

## Build and test

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$HOME/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
cmake --build build      # must finish with no warnings (-Wall -Wextra)
tests/run.sh             # host tests of piscsi.c
```

Both need the git submodules (`git submodule update --init --recursive`) and the
`.venv` Python environment (`python3 -m venv .venv`, then
`.venv/bin/pip install protobuf grpcio-tools`): the build generates the
protocol code with nanopb (ADR-0018).

You can't run the app: the author tests it in QEMU. Say what you couldn't
check, and add new cases to [docs/TESTING.md](docs/TESTING.md).

## Rules for this code

- **Target System 7** (no Appearance Manager, no Carbon accessors such as
  `GetControlPopupMenuHandle`): see ADR-0003. Check that a Toolbox function
  links in Retro68 before using it; some headers declare MPW-only functions
  (`PLStringFuncs.h`).
- **Resource IDs and dialog item numbers live in `constants.r`**, included
  by `app.r` and the C files. Item numbers are DITL positions: when you
  reorder items in `app.r`, update `constants.r`. Use plain `#define`s only.
- **Text in resources and C strings is MacRoman.** Write non-ASCII
  characters as escapes (`\0xC9` in Rez, `\xC9` in C for "…"); keep the
  source files ASCII.
- **Pascal strings:** cast `"\p..."` literals to `(ConstStr255Param)`; don't
  split a `\p` literal across concatenated strings. Use the helpers in
  `pstr.c`.
- **Error alerts** use `ShowErrorAlert` (one fixed-size alert; text cut at
  255 characters, by decision: ADR-0010). Keep it simple.
- **Networking** in fetch.c is an asynchronous state machine: a step must
  never block, and the notifier only records completions.
- **The text files in the Preferences folder are written in one step:**
  open, write all of it, close, with no event call in between
  (`WaitNextEvent`, `ModalDialog`, `EventAvail`, ...). Other readers, such
  as a future Control Strip module, rely on that to never see a
  half-written file (cooperative multitasking; ADR-0007). Don't split a
  file's writing across state machine steps.
- **nanopb is a git submodule** pinned to `nanopb-0.4.9.3` (ADR-0016).
  Never edit files in `third_party/nanopb`; to upgrade, check out a newer
  tag there, regenerate, build and test.
- **PiSCSI is a git submodule** (`third_party/piscsi`, ADR-0017), used only
  for `proto/piscsi_interface.proto`. Never edit it. To follow a protocol
  change, check out a newer PiSCSI commit there, build (the protocol code
  is regenerated), extend `tests/test_protocol.py`, and commit the
  submodule. Our nanopb options are in `proto/`. Generated code is never
  checked in.
- **png2rez is a git submodule** (`third_party/png2rez`, ADR-0019), a
  build tool that converts `icons/*.png` into the icon families. Never edit
  it. Change an icon by editing its PNG (exact size, 32x32 or 16x16; one
  PNG per depth, keep the masks in step); never check in generated icon
  data.
- **strip.c is a code resource** (the Control Strip module, ADR-0022,
  ADR-0023), linked with lists.c, prefs.c and pstr.c: none of them may
  have global or static variables (state in the handle from
  `sdevInitModule`, allocated with `NewHandleSys`),
  `RETRO68_RELOCATE()` first on every call, resources only at
  `sdevInitModule`, and never wait inside it (`AESend` with
  `kAENoReply`).
- **The read-me on the disk** is `docs/README for PiSCSI.txt`, made into
  a SimpleText document by cmake/SimpleTextFile.cmake (ADR-0026): ASCII
  only (the build stops otherwise), one paragraph per line, at most
  32,767 characters. Keep it in step with user-visible changes.
- Comments explain the classic Toolbox for a learner; keep that style.

## Keeping the documents current

- A new design decision, or a change to an old one, gets an ADR in
  `docs/adr/` (copy `template.md`; supersede rather than rewrite).
- User-visible changes go under "Unreleased" in CHANGELOG.md.
- Update docs/DESIGN.md when the architecture changes, and add a line to
  its development log for each significant step.
