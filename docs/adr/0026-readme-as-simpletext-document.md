---
status: accepted
date: 2026-12-06
---

# ADR-0026: A read-me on the disk image, made from a text file by a CMake module meant for Retro68

## Context and problem

The disk image ([ADR-0024](0024-disk-image-module-for-retro68.md),
[ADR-0025](0025-disk-copy-image.md)) holds the application and the
Control Strip module, with nothing to say what they are or how to
install the module. A classic Mac disk usually has a read-me that opens
in SimpleText.

The text should be a plain file in the repository, easy to edit and to
review in git. On the Mac it must be a SimpleText document: type
`'TEXT'`, creator `'ttxt'`, lines ending in CR. A file in git has LF
endings (CR LF after a checkout on Windows, depending on git's
settings), and on the development machine no type and creator.

Like `add_disk_image`, the way it is done should be useful to other
Retro68 projects and contributed to Retro68 later.

## Considered options

How the text becomes a Mac file:

- **A CMake function, `add_simpletext_file`, that converts the line
  endings and has Rez write MacBinary, used next to `add_disk_image`**
- `add_disk_image` taking `.txt` files in FILES and converting them
  itself
- A new Rez option, a text variant of `--data` that converts line
  endings (a change to Retro68)
- A small C tool that writes the MacBinary file itself
- hfsutils' `hcopy -t` straight onto the volume, then `hattrib` for the
  creator
- The text as a `'TEXT'` resource compiled by Rez, or a file checked in
  already in Mac form (CR endings, or MacBinary)

Which characters are allowed:

- **ASCII only; the build stops at any other byte**
- UTF-8 converted to MacRoman

## Decision

Chosen: **`add_simpletext_file`, in a new module,
`cmake/SimpleTextFile.cmake`, and ASCII only**. The name says what the
result is: a SimpleText document (`TEXT`/`ttxt`), not any text file.

- `add_simpletext_file(<target> INPUT <file>.txt OUTPUT <name>.bin)`.
  At build time the same file, run as a script (`cmake -P`), reads the
  text, stops if a byte is not ASCII (or is 0), turns CR LF and then LF
  into CR, checks the length (at most 32,767 characters), and has Rez
  write `<name>.bin`: MacBinary from the extension, the converted text
  as data fork (`--data`), `-t TEXT -c ttxt`, from an empty source file,
  as DiskImage.cmake does for the `.img.bin`. The Mac name is the
  output's name without `.bin` (checked at configure time to be at most
  31 characters).
- The text is `docs/README for PiSCSI.txt`; the document is "README for
  PiSCSI", added to the FILES of both images (`PiSCSI Client.dsk` and
  `.img`), which now come from one list in CMakeLists.txt.
- The text has one paragraph per line: SimpleText wraps long lines to
  its window, and every line break in the file is a hard break there.
- The author chose the name `add_simpletext_file` (first presented as
  `add_text_file`).

Why not the others:

- **`.txt` in `add_disk_image`'s FILES** is one line shorter for the
  caller, but the conversion would be an unwritten rule of the disk image
  function, there would be no MacBinary file to use apart from the image,
  and another creator would need another option. It can be added later
  on top of `add_simpletext_file`.
- **A Rez option** is the cleanest home in the long run (the function
  would then just call it), but this project can't use it until Retro68
  changes. It can be proposed when the module is contributed.
- **A C tool** would write the MacBinary header that Rez already writes.
- **`hcopy -t`** turns each LF into a CR, so a CR LF file would get two
  line breaks per line; it sets the creator to `UNIX`, so `hattrib` would
  be needed after it; and it would put a special case inside
  `add_disk_image`, which only copies MacBinary files.
- **A `'TEXT'` resource** is not a document: SimpleText opens the data
  fork. **A checked-in Mac file** (CR endings or MacBinary) is hard to
  edit and to diff, and git or an editor may change its line endings.
- **UTF-8 to MacRoman**: CMake can't convert it simply; hfsutils'
  conversion (`cs_macroman`) reads Latin-1, not UTF-8. ASCII matches
  this project's rule for source files (CLAUDE.md), and the read-me
  doesn't need more. A conversion fits best in Rez, later.

## Evidence consulted

Retro68, at commit a4a389c, in `~/Retro68`:

- `Rez/Rez.cc`, line 54 (`--data`: "copy data fork from another file")
  and lines 105-111: the data fork is taken from the other file as it
  is, so the line endings must be converted before.
- `ResourceFiles/ResourceFile.cc`, line 176: `.bin` outputs are
  MacBinary (also used in ADR-0025).
- `hfsutils/copyin.c`, lines 56-57: `hcopy -t` gives type `TEXT` and
  creator `UNIX`; lines 241-245: each `\n` becomes `\r`, one byte for
  one, so a CR LF becomes CR CR; then `cs_macroman` converts from
  Latin-1.
- `TextEdit.h` (Universal Interfaces, in the Retro68 build): `teLength`
  in the TextEdit record is a `short`, so TextEdit, which SimpleText
  uses, holds at most 32,767 characters.

Tests on the development machine:

- `README for PiSCSI.bin` read back: Mac name "README for PiSCSI", type
  `TEXT`, creator `ttxt`, data fork 1,883 bytes, equal to the text file
  with each LF replaced by CR, no LF left; an empty resource fork (286
  bytes).
- `hls -l` on `PiSCSI Client.dsk`, and on the volume inside `PiSCSI
  Client.img`: `README for PiSCSI`, `TEXT/ttxt`, next to the application
  and the module.
- The script alone: a file with `a CR LF b LF c` gives `a CR b CR c`;
  a UTF-8 accented letter stops the build, naming the byte's offset; 32,768
  characters stop the build; the temporary files are removed.
- In QEMU, on the image decoded from `PiSCSI Client.img.bin`, the
  read-me opened in SimpleText (tested by the author on 2026-12-06).

## Consequences

- Good: the read-me is a plain text file in the repository, edited and
  reviewed like any other, and arrives on the Mac as a SimpleText
  document with no step by hand.
- Good: like DiskImage.cmake, the module has nothing specific to PiSCSI
  and can move to Retro68 unchanged.
- Bad: ASCII only: no curly quotes, dashes or accents in the read-me.
- Bad: SimpleText shows it in its default font, with no styles (that
  would need a `'styl'` resource).
- Bad: one paragraph per line makes long lines in the source file.
