# Testing

## Automated: the protocol code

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

Everything else (Toolbox UI, Open Transport, files) is tested by hand. The
author uses QEMU's 68K Mac emulation with user-mode networking
(`-nic user,model=dp8393x`): the host is 10.0.2.2, DNS 10.0.2.3, and DHCP
works.

Before a release, go through this list with a fresh build.

### Preferences

- [ ] With no "PiSCSI Prefs" file: the dialog opens with empty fields and
      "Default (6868)" selected.
- [ ] All labels are shown in full ("Password (optional)" on one line).
- [ ] Save, reopen: the values are kept. The file has no Port line for the
      default port and no Password line for an empty password.
- [ ] Typing in the port field selects "Custom:". A custom port of 0, 70000
      or "abc" shows an alert and keeps the dialog open.
- [ ] Cancel, Esc and ⌘. close without saving.

### Reload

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

### Insert Image

- [ ] First Insert Image after launch: reloads (progress dialog), then
      the dialog. Choosing it again right away: no Reload.
- [ ] Server unreachable: the first Insert Image shows the error alert
      and no dialog; once the server is back, it reloads and shows it.
      Stopping the Reload also shows no dialog.
- [ ] After Reload (⌘R), Insert Image opens without reloading.
- [ ] Eject the PiSCSI CD in the Finder (drag to the Trash), then Insert
      Image: it reloads, and the drive is shown empty (no Force Eject
      message).
- [ ] The same with Special > Eject Disk (⌘E), which may leave a dimmed
      icon: it reloads too.
- [ ] After an Insert, once the Mac has mounted the CD: the next Insert
      Image reloads once, then not again.
- [ ] Mounting or ejecting a floppy disk (or a file server volume): no
      Reload.
- [ ] No removable devices: the matching alert.
- [ ] The pop-up lists the removable devices; it starts on an empty drive.
- [ ] The list shows only images of the device's type; switching devices
      updates it.
- [ ] Insert is dimmed until an image is selected; arrow keys and
      double-click work.
- [ ] Insert: progress dialog, then the files are reloaded and the Mac
      mounts the disc.
- [ ] A drive with a disc: the eject message (with a long image name: not
      cut) and Force Eject; Force Eject ejects and reloads.
- [ ] A type with no images: the "no images" message, button dimmed.

### Control Strip module (prototype)

Copy "PiSCSI Strip" (from `PiSCSI Strip.dsk`) into the System Folder's
"Control Strip Modules" folder and restart.

- [ ] The module file shows the strip icon in the Finder (by Icon and by
      Small Icon).
- [ ] The Control Strip shows PiSCSI's small icon, at every screen depth.
- [ ] Clicking it shows a menu with Reload; clicking outside closes it.
- [ ] Reload with PiSCSI running in the background: PiSCSI comes to the
      front, reloads with its progress dialog, then the previous
      application is in front again.
- [ ] Reload with PiSCSI running in front, and with a PiSCSI dialog open
      (the Reload waits until the dialog is closed).
- [ ] Reload with PiSCSI not running: PiSCSI starts and reloads.
- [ ] Reload with no PiSCSI application on any disk: a beep.
- [ ] PiSCSI quits normally when choosing Shut Down or Restart in the
      Finder (the quit Apple event).

### Other

- [ ] About box: version from `vers` 1, all lines visible (the project
      URL on one line, the credits on two).
- [ ] About box: the application icon in the top left corner, matching
      the screen depth (black and white, 16 colors, 256 colors,
      thousands), with no white square around it; Return, Enter, Esc and
      Cmd-. close the box.
- [ ] Get Info in the Finder shows the version.
- [ ] The red panda icon for PiSCSI: in the Finder (by Icon and by Small
      Icon), in Get Info and in the Application menu (the app switcher),
      at every screen depth (black and white, 16 colors, 256 colors,
      thousands).
- [ ] Menu shortcuts: ⌘R, ⌘I, ⌘,, ⌘Q.
- [ ] Black-and-white screen: the progress bar uses a gray pattern.
