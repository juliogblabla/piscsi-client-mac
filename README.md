# piscsi-client-mac

Insert a CD in your PiSCSI emulated SCSI CD directly from your classic Mac!
Client application for [PiSCSI](https://github.com/PiSCSI/piscsi) (formerly
known as RaSCSI) on classic Apple Macintosh 68k computers.

The goal is a global menu that lists the available images and inserts one
with a single click, without using a browser. Today it is an ordinary application, **PiSCSI**, that
does the same from its File menu; the global menu is planned (see
[ADR-0004](docs/adr/0004-no-global-menu.md)).

## What it does (version 0.95)

- **Reload (⌘R):** gets the removable devices and the image files from the
  PiSCSI server.
- **Insert Image… (⌘I):** pick a removable device (such as the emulated
  CD-ROM drive) and an image of the same type, and insert it. If the drive
  already has a disc, eject it on the Mac first, or use **Force Eject**.
  Insert checks the drive first, so a disc ejected in the Finder needs no
  Reload.
- **Control Strip module "PiSCSI Strip":** insert an image from any
  application. Its menu lists the devices, the selected device's images,
  and Reload; copy it into the System Folder's "Control Strip Modules"
  folder.
- **Preferences… (⌘,):** the PiSCSI host name or IP address, the port
  (default 6868) and the password, if the server needs one.

## Screenshots

Taken in QEMU, running System 7.5.3.

**Insert Image:** choose a device and an image of its type.

![The Insert Image dialog, with device 4:0 SCCD and a list of CD images](docs/images/screenshot-insert-image.png)

**Force Eject:** when the drive already has a disc.

![The Insert Image dialog for a drive that contains a disc, with the Force Eject button](docs/images/screenshot-force-eject.png)

**Preferences:**

![The Preferences dialog, with the Hostname, Port and Password fields](docs/images/screenshot-preferences.png)

**About box:**

![The About box, with the PiSCSI icon, version 0.95, copyright, project page and credits](docs/images/screenshot-about.png)

## Requirements

- A 68K Mac (or emulator) with Open Transport TCP/IP installed. Open
  Transport needs a 68030 or later.
- A PiSCSI on the same network, with its remote interface enabled (TCP port
  6868 by default).

## Development and testing setup

The app was developed on a MacBook Pro running macOS 27, with the default
Apple macOS development tools installed, using QEMU's 68K Mac emulation
for quick iteration.

It was then tested on real hardware:

- an Apple Macintosh Quadra 610 (68LC040 at 25 MHz), running System 7.5.3
  with Open Transport selected as its network software (instead of
  MacTCP);
- a Raspberry Pi 4 running PiSCSI, connected to the Quadra by SCSI for
  storage and by Ethernet for networking (through an AAUI to RJ-45
  transceiver on the Quadra).

![The Macintosh Quadra 610 showing PiSCSI's Insert Image dialog, with the Raspberry Pi running PiSCSI next to it](docs/images/photo-macintosh-quadra-610.jpg)

*IT LIVES!*

## Building

You need [Retro68](https://github.com/autc04/Retro68) built for 68K (with
Apple's Universal Interfaces), CMake 3.14 or later, and a C++17 compiler
with Boost (which Retro68 needs too) to build png2rez.

nanopb, PiSCSI (for its protocol definition) and png2rez (for the icons)
are git submodules, so clone with `--recursive`:

```sh
git clone --recursive https://github.com/juliogblabla/piscsi-client-mac.git
```

(After a plain clone, run `git submodule update --init --recursive`. GitHub's
"Download ZIP" doesn't include submodules.)

The build generates the protocol code from PiSCSI's `.proto` with nanopb's
generator, a Python program. Create the project's Python environment once:

```sh
python3 -m venv .venv
.venv/bin/pip install protobuf grpcio-tools
```

Then build:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68-build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
cmake --build build
```

The results are in `build/`: `PiSCSI Client.dsk`, a disk image for
emulators with the application, the Control Strip module and a read-me
("README for PiSCSI", a SimpleText document made from
`docs/README for PiSCSI.txt`) on it,
and the same as `PiSCSI Client.img`, a Disk Copy 4.2 image, also as
MacBinary, `PiSCSI Client.img.bin`, which keeps the type and creator
Disk Copy needs (decode it on the Mac);
the application alone as `PiSCSI.dsk`, `PiSCSI.bin` (MacBinary) and
`PiSCSI.APPL`; and the module alone as `PiSCSI Strip.dsk` and
`PiSCSI Strip.bin`.

The protocol code is generated into `build/generated/`, and again
whenever the `.proto` or `proto/piscsi_interface.options` changes.

The application icon is drawn as PNG files in `icons/`, one per size
(32×32, 16×16) and depth (1, 4 and 8 bits). The build converts them into
icon resources with [png2rez](https://github.com/juliogblabla/png2rez),
which it first builds for your computer.

## Testing

`tests/run.sh` checks the protocol code against Google's Protobuf library on
the development machine. The user interface is tested by hand in an
emulator; see [docs/TESTING.md](docs/TESTING.md).

## Documentation

- [docs/DESIGN.md](docs/DESIGN.md): architecture and development log.
- [docs/adr/](docs/adr/README.md): the design decisions, one record each.
- [CHANGELOG.md](CHANGELOG.md): what changed in each version.

## Next steps

Planned improvements:

- A Statistics view to monitor the SCSI transfer speed.

## Credits

Built using the open-source projects [PiSCSI](https://github.com/PiSCSI/piscsi),
[Retro68](https://github.com/autc04/Retro68) and
[nanopb](https://jpa.kapsi.fi/nanopb/) (zlib license; a git submodule in
`third_party/nanopb`). The protocol definition comes from PiSCSI (a git
submodule in `third_party/piscsi`). The icon is converted by
[png2rez](https://github.com/juliogblabla/png2rez) (GPL-3.0-or-later, used
only as a build tool; a git submodule in `third_party/png2rez`).

Developed with the help of Claude Code (Anthropic); see
[docs/DESIGN.md](docs/DESIGN.md#ai-assistance).

## License

BSD 3-Clause; see [LICENSE](LICENSE).
