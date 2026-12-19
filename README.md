# piscsi-client-mac

Insert a CD in your PiSCSI emulated SCSI CD directly from your classic Mac!
Client application for [PiSCSI](https://github.com/PiSCSI/piscsi) (formerly
known as RaSCSI) on classic Apple Macintosh 68k computers.

It comes as two pieces: the application, **PiSCSI**, and a Control Strip
module, **PiSCSI Strip**. With the module, inserting an image is a single
click away in any application, without a web browser.

## What it does (version 1.0a)

- **Reload (⌘R):** gets the removable devices and the image files from the
  PiSCSI server.
- **Insert Image… (⌘I):** pick a removable device (such as the emulated
  CD-ROM drive) and an image of the same type, and insert it. If the
  drive still has a disc, a warning explains how to eject it in the
  Finder; **Force Eject** is there for when that isn't possible.
- **Control Strip module "PiSCSI Strip":** insert an image from any
  application, with a single click. Its menu lists the devices, the
  selected device's images, and Reload.
- **Preferences… (⌘,):** the PiSCSI host name or IP address, the port
  (default 6868) and the password, if the server needs one.

## Installing

Check the [Requirements](#requirements) first. Then:

1. Download `PiSCSI Client.img.bin` from the
   [latest release](https://github.com/juliogblabla/piscsi-client-mac/releases/latest).
   It is a Disk Copy image in MacBinary form.
2. Copy the file to your Mac and decode it with StuffIt Expander, which
   gives `PiSCSI Client.img`. (For an emulator, you can instead copy it
   onto a disk image from a modern computer with hfsutils' `hcopy -m`,
   which decodes it on the way.)
3. Mount the disk image: drop `PiSCSI Client.img` on Disk Copy's icon.
   The "PiSCSI" disk appears on the desktop, with the application, the
   module and "README for PiSCSI", a SimpleText document with these
   steps.
4. Copy **PiSCSI**, the application, to any folder on the hard disk (the
   module needs it too). Copy **PiSCSI Strip**, the Control Strip module,
   into the "Control Strip Modules" folder in the System Folder.

   ![The "PiSCSI" disk mounted by Disk Copy, with arrows from PiSCSI to the Macintosh HD window and from PiSCSI Strip to the Control Strip Modules folder in the System Folder](docs/images/screenshot-installing.png)

5. Restart: the Control Strip reads its modules only at startup.

Then open PiSCSI, enter your PiSCSI's address in Preferences, and choose
Reload.

## Screenshots

Taken in QEMU, running System 7.5.3.

**Control Strip module:** the devices (a bullet marks the selected
one), its images, and Reload, from any application.

![The Control Strip with PiSCSI's icon and its menu: device 4:0 SCCD, four CD images and Reload](docs/images/screenshot-control-strip.png)

**Insert Image:** choose a device and an image of its type.

![The Insert Image dialog, with device 4:0 SCCD, a list of CD images, the Force Eject button dimmed at the bottom left, and Cancel and Insert at the bottom right](docs/images/screenshot-insert-image.png)

**Force Eject warning:** when the drive still has a disc, Insert explains
how to eject it in the Finder, and why Force Eject is not recommended.

![The warning that drive 4:0 SCCD contains an image, with Force Eject at the left and Cancel as the default button](docs/images/screenshot-force-eject.png)

**Preferences:**

![The Preferences dialog, with the Hostname, Port and Password fields](docs/images/screenshot-preferences.png)

**About box:**

![The About box, with the PiSCSI icon, version 1.0, copyright, project page and credits](docs/images/screenshot-about.png)

## Requirements

- A 68K Mac (or emulator) with Open Transport TCP/IP installed. Open
  Transport needs a 68030 or later.
- A PiSCSI on the same network, with its remote interface enabled (TCP port
  6868 by default).
- For the module: the Control Strip. System 7.5.3 installs it on
  PowerBooks; on other Macs, choose it in the Installer's Custom Install.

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
Apple's Universal Interfaces), CMake 3.14 or later, and a C and C++17
compiler with Boost for your computer (which Retro68 needs too): the
build makes two small tools with it, png2rez and dsk2img. The disk images
are made with hfsutils, which Retro68 builds along with its toolchain.

nanopb, PiSCSI (for its protobuf definition) and png2rez (for the icons)
are git submodules, so clone with `--recursive`:

```sh
git clone --recursive https://github.com/juliogblabla/piscsi-client-mac.git
```

(After a plain clone, run `git submodule update --init --recursive`. GitHub's
"Download ZIP" doesn't include submodules.)

The build generates the protobuf code from PiSCSI's `.proto` with nanopb's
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

The results are in `build/`:

- `PiSCSI Client.img.bin`: the disk image to bring to the Mac (see
  Installing). It is `PiSCSI Client.img`, a Disk Copy 4.2 image, in
  MacBinary, which keeps the type and creator Disk Copy needs.
- `PiSCSI Client.dsk`: the same disk as a raw HFS image, for emulators.
- The application alone: `PiSCSI.dsk`, `PiSCSI.bin` (MacBinary) and
  `PiSCSI.APPL`.
- The module alone: `PiSCSI Strip.dsk` and `PiSCSI Strip.bin`.

The protobuf code is generated into `build/generated/`, and again
whenever the `.proto` or `proto/piscsi_interface.options` changes.

The icons (the application's, the module's and the preferences files')
are drawn as PNG files in `icons/`, one per size (32×32, 16×16) and depth
(1, 4 and 8 bits). The build converts them into
icon resources with [png2rez](https://github.com/juliogblabla/png2rez),
which it first builds for your computer.

## Testing

`tests/run.sh` checks the protobuf code against Google's Protobuf library on
the development machine. The user interface is tested by hand in QEMU's
emulation of a Quadra 800; see [docs/TESTING.md](docs/TESTING.md), which
also explains
[how to set up the emulator](docs/TESTING.md#set-up-the-qemu-emulator).

## Documentation

- [docs/DESIGN.md](docs/DESIGN.md): architecture and development log.
- [docs/adr/](docs/adr/README.md): the design decisions, one record each.
- [CHANGELOG.md](CHANGELOG.md): what changed in each version.

## Next steps

Planned improvements:

- A Statistics view to monitor the SCSI transfer speed.
- Contribute the build's disk image tools to Retro68, so other projects
  can use them: `cmake/DiskImage.cmake`, `cmake/SimpleTextFile.cmake` and
  `tools/dsk2img` ([ADR-0024](docs/adr/0024-disk-image-module-for-retro68.md)).

## Credits

Built using the open-source projects [PiSCSI](https://github.com/PiSCSI/piscsi),
[Retro68](https://github.com/autc04/Retro68) and
[nanopb](https://jpa.kapsi.fi/nanopb/) (zlib license; a git submodule in
`third_party/nanopb`). The protobuf definition comes from PiSCSI (a git
submodule in `third_party/piscsi`). The icon is converted by
[png2rez](https://github.com/juliogblabla/png2rez) (GPL-3.0-or-later, used
only as a build tool; a git submodule in `third_party/png2rez`). The disk
images are made with [hfsutils](https://www.mars.org/home/rob/proj/hfs/)
(GPL-2.0-or-later, a build tool that comes with Retro68).

Developed with the help of Claude Code (Anthropic); see
[docs/DESIGN.md](docs/DESIGN.md#ai-assistance).

## License

BSD 3-Clause; see [LICENSE](LICENSE).
