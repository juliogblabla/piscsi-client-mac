# Testing

## Automated: the protobuf code

```sh
tests/run.sh
```

It compiles `piscsi.c` and nanopb for the development machine, generates
Python code from PiSCSI's `piscsi_interface.proto` (in the
`third_party/piscsi` submodule), and checks with Google's
Protobuf library that:

- requests (DEVICES_INFO, DEFAULT_IMAGE_FILES_INFO, INSERT, EJECT, with and
  without a password) decode to the intended `PbCommand`;
- results decode to the expected lines of "PiSCSI Devices" and "PiSCSI
  Images", and server errors, a missing password and corrupt data give the
  expected messages.

It needs a C compiler, the submodules (`git submodule update --init`) and
the `.venv` described in README.md.

## Manual: in an emulator

Everything else (Toolbox UI, Open Transport, files) is tested by hand, in
QEMU's emulation of a Macintosh Quadra 800, running System 7.5.3.

### Set up the QEMU emulator

These steps are for a Mac with [Homebrew](https://brew.sh).

**1. Install QEMU** ([QEMU on Homebrew](https://formulae.brew.sh/formula/qemu)):

```sh
brew install qemu
```

Check that it is installed, and that it can emulate a Quadra 800:

```sh
qemu-system-m68k --version
qemu-system-m68k -M help | grep q800
```

**2. Make a folder** for the ROM, the CD and the hard disk images:

```sh
mkdir ~/quadra800
```

**3. Download the ROM and the system software:**

- The Quadra 800 ROM: download #5 from the
  [Macintosh ROM archive](https://www.macintoshrepository.org/17137-macintosh-rom-archive)
  (`Q800.zip`).
- System 7.5.3: the
  [Apple Legacy Software Recovery CD](https://macintoshgarden.org/apps/apple-legacy-software-recovery-cd)
  (`Apple_Legacy_Recovery.iso_.zip`).

Unzip both into the folder (from Downloads, where the browser saves
them):

```sh
cd ~/quadra800
unzip ~/Downloads/Q800.zip
unzip ~/Downloads/Apple_Legacy_Recovery.iso_.zip
```

**4. Create two hard disk images:** one for the system, and a small one
shared with this computer, to copy each build onto the emulated Mac:

```sh
cd ~/quadra800
qemu-img create -f raw system753.img 1G
qemu-img create -f raw shared.img 200M
```

**5. Start the emulator,** with the two hard disks, the CD, a network card
(`-nic user,model=dp8393x`: QEMU's user-mode networking) and a window
that can be resized:

```sh
cd ~/quadra800
qemu-system-m68k -M q800 -m 64 \
  -bios Q800.ROM \
  -drive file=system753.img,format=raw,if=scsi,index=0 \
  -drive file=shared.img,format=raw,if=scsi,index=1 \
  -drive file='Apple Legacy Recovery.iso',media=cdrom,if=scsi,index=2 \
  -nic user,model=dp8393x \
  -display cocoa,zoom-to-fit=on
```

QEMU's window starts at 1:1, and 640x480 pixels is tiny on a Retina
display. In another Terminal window, resize it with AppleScript to
640x512 points: on a Retina display that is exactly twice the Mac's
screen, plus 32 points for the title bar, so the picture is scaled by a
whole number, with no blurring:

```sh
osascript -e 'tell application "System Events" to tell process "qemu-system-m68k"
  set position of window 1 to {100, 100}
  set size of window 1 to {640, 512}
end tell'
```

**6. Install the system:**

- With Drive Setup (on the CD), partition and format both hard disks.
- Install System 7.5.3 on the large one. Choose **Custom Install** and
  select the Control Strip too: on a Mac that is not a PowerBook, it is
  not installed by default.
- Restart.

**7. Set up networking:**

- Open Network Software Selector, in the Apple Extras folder, and choose
  Open Transport instead of MacTCP ("Classic Networking"). Restart.
- Open the TCP/IP control panel. (If it isn't there, Open Transport is
  not selected yet; don't set up the MacTCP control panel instead.)
- QEMU offers DHCP, but it didn't work here. Configure manually, with
  the addresses QEMU's user-mode networking provides:
  - IP Address: `10.0.2.15`
  - Subnet mask: `255.255.255.0`
  - Router address: `10.0.2.2` (this computer)
  - Name server address: `10.0.2.3`

**8. Copy a build onto the shared disk.** Shut down the emulated Mac
first: only one computer may use the shared disk at a time. Then, on
this computer, use hfsutils (`brew install hfsutils`; Retro68 also
builds it, in its `toolchain/bin`):

```sh
hmount ~/quadra800/shared.img
hvol
cd <the project's folder>
hcopy "build/PiSCSI Client.img.bin" :
humount
```

`hvol` shows the mounted volume, and `:` is its top folder. hcopy
decodes a `.bin` file as MacBinary, so the file on the disk is
`PiSCSI Client.img`, with Disk Copy's type and creator.

Start the emulator again: the file is in the shared volume. Double-click
it to open it in Disk Copy, which mounts the "PiSCSI" disk.

To list or delete files on the shared disk (mounted with `hmount` as
above):

```sh
hls
hdel "PiSCSI Client.img"
```

### Checklist

Before a release, go through this list with a fresh build.

#### Preferences

- [ ] With no "PiSCSI Prefs" file: the dialog opens with empty fields and
      "Default (6868)" selected.
- [ ] All labels are shown in full ("Password (optional)" on one line).
- [ ] Save, reopen: the values are kept. The file has no Port line for the
      default port and no Password line for an empty password.
- [ ] Typing in the port field selects "Custom:". A custom port of 0, 70000
      or "abc" shows an alert and keeps the dialog open.
- [ ] Cancel, Esc and ⌘. close without saving.

#### Reload

- [ ] Without a prefs file: an alert says to use Preferences.
- [ ] With an IP address and with a host name: both connect.
- [ ] Wrong host, wrong port (connection refused), PiSCSI stopped: clear
      alerts.
- [ ] Server with a password, wrong or no password: the password alert.
- [ ] Stop (button, Esc, ⌘.) during the lookup, the connect and the
      transfer: stops at once (or after "Stopping…" during an open), and no
      partial files are left.
- [ ] "PiSCSI Devices" and "PiSCSI Images" open in SimpleText (File >
      Open) and match `scsictl -l` and `scsictl -e`.
- [ ] The three files in the Preferences folder show the preferences
      icon (by Icon and by Small Icon, at every screen depth), also when
      they were created by version 0.9 (they get it at the next Reload or
      Save); Get Info shows creator PiSCSI. Also with the app on another
      disk than the System Folder.
- [ ] Double-clicking one launches PiSCSI (which ignores it).

#### Insert Image

- [ ] Insert Image opens at once, with no Reload.
- [ ] No removable devices: the matching alert.
- [ ] The pop-up lists the removable devices; it starts on an empty drive.
- [ ] The list shows only images of the device's type, also for a drive
      with a disc; switching devices updates it.
- [ ] Force Eject is at the bottom left, Cancel and Insert at the right.
      Force Eject is enabled only for a drive with a disc.
- [ ] Insert is dimmed until an image is selected; arrow keys and
      double-click work.
- [ ] Insert on an empty drive: one progress dialog (the check), then
      another (insert and reload); the Mac mounts the disc.
- [ ] Eject the PiSCSI CD in the Finder (drag to the Trash) without
      reloading: the dialog still shows the old disc in the label, but
      Insert works with no warning.
- [ ] Insert on a drive with a disc: after the check, the warning names
      the device and the image (a long name: see how it wraps); Return,
      Esc and Cmd-. cancel, and nothing is inserted.
- [ ] In the warning, Force Eject: one progress dialog ejects, inserts
      and reloads. (Try with the disc mounted on the Mac too, to see
      what the Mac does.)
- [ ] Force Eject button in the dialog: the same warning; Force Eject
      ejects and reloads; Cancel does nothing.
- [ ] Server unreachable at Insert: the error alert, nothing inserted.
      Stopping the check also inserts nothing.
- [ ] A type with no images: the "no images" message, Insert dimmed.

#### Control Strip module

Copy "PiSCSI Strip" (from `PiSCSI Client.dsk` or `PiSCSI Strip.dsk`) into
the System Folder's "Control Strip Modules" folder and restart.

- [ ] `PiSCSI Client.dsk` mounts as "PiSCSI" and shows the three files, each
      with its icon; the application runs from it.
- [ ] `PiSCSI Client.img.bin`, decoded on the Mac (or copied with
      `hcopy -m`), is a Disk Copy document with no `hattrib` step; it
      opens in Disk Copy, mounts as "PiSCSI" with the three files, and Disk
      Copy reports no checksum error.
- [ ] Mounted by Disk Copy (read-only), the "PiSCSI" disk shows
      PiSCSI and PiSCSI Strip with their own icons (by Icon and by
      Small Icon), with no other copy of PiSCSI on the Mac's disks;
      no "Desktop" file is visible.
- [ ] Converted to a read/write image in Disk Copy and mounted, the disk
      shows the same icons, and stays fine after it is unmounted and
      mounted again (the Finder rewrites its Desktop file).
- [ ] "README for PiSCSI" on the image has SimpleText's document icon
      and opens in SimpleText by double-click; the lines are separate
      (no boxes for line feeds), paragraphs wrap to the window, and
      nothing is cut off.

- [ ] The module file shows the strip icon in the Finder (by Icon and by
      Small Icon).
- [ ] The Control Strip shows PiSCSI's small icon, at every screen depth.
- [ ] Clicking it shows the devices (labels as in the Insert dialog),
      a bullet on one, a separator, that device's images, a separator,
      Reload; clicking outside closes it.
- [ ] Before any Reload (no files): "Choose Reload…" and Reload only.
- [ ] Choosing another device moves the bullet and changes the images.
      After a restart, the same device is still selected.
- [ ] A device with no images of its type: "No SCCD images." (dimmed).
- [ ] An image whose name has `;`, `(` or `^` appears unchanged.
- [ ] Choosing an image, with PiSCSI in the background: PiSCSI comes to
      the front by itself (no blinking icon in the Application menu),
      checks, inserts, then the previous application is in front again.
      On a drive with a disc: the warning.
- [ ] Choosing an image with PiSCSI not running, with the Finder in
      front: PiSCSI starts, comes to the front, inserts, then the Finder
      is in front again (PiSCSI keeps running in the background).
- [ ] Quit the application that was in front when the module was first
      used, then use the module again (its memory is in the system heap).
- [ ] Reload with PiSCSI running in the background: PiSCSI comes to the
      front, reloads with its progress dialog, then the previous
      application is in front again.
- [ ] Reload with PiSCSI running in front, and with a PiSCSI dialog open
      (the Reload waits until the dialog is closed).
- [ ] Reload with PiSCSI not running, with the Finder in front: PiSCSI
      starts, comes to the front, reloads, then the Finder is in front
      again.
- [ ] Reload with no PiSCSI application on any disk: a beep.
- [ ] PiSCSI quits normally when choosing Shut Down or Restart in the
      Finder (the quit Apple event).

#### Other

- [ ] About box: version from `vers` 1, all lines visible (the project
      URL on one line, the credits on two).
- [ ] About box: the application icon in the top left corner, matching
      the screen depth (black and white, 16 colors, 256 colors,
      thousands), with no white square around it; Return, Enter, Esc and
      Cmd-. close the box.
- [ ] Get Info in the Finder shows the version, for the application and
      for the "PiSCSI Strip" module (the same, 1.0).
- [ ] The red panda icon for PiSCSI: in the Finder (by Icon and by Small
      Icon), in Get Info and in the Application menu (the app switcher),
      at every screen depth (black and white, 16 colors, 256 colors,
      thousands).
- [ ] Menu shortcuts: ⌘R, ⌘I, ⌘,, ⌘Q.
- [ ] Black-and-white screen: the progress bar uses a gray pattern.
