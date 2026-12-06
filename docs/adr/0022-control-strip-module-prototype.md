---
status: accepted
date: 2026-12-05
---

# ADR-0022: Control Strip module, first prototype: Reload through an Apple event

## Context and problem

The project's goal is one-click access from any application
([ADR-0004](0004-no-global-menu.md)). System 7.5's Control Strip is a
supported way to get there: a module is a code resource of type `'sdev'`
that the Control Strip loads and calls (Apple Technical Note OS 06,
"Control Strip Modules"). The planned module shows a pop-up menu of
devices and images read from the text files in the Preferences folder
([ADR-0007](0007-text-files-as-data-store.md)), but it must not do the
networking itself: it has to ask the application.

This prototype checks the risky parts before the design is settled:
building an `'sdev'` with Retro68, and a module asking the application to
do something.

## Considered options

How the module asks the application:

- **A custom Apple event, sent with `AESend`; if the application isn't
  running, `LaunchApplication` with the event as its first event**
- A "request" file in the Preferences folder that the application polls
- Launching the application with a document

## Decision

Chosen, for the prototype: **a custom Apple event**, class `'PiSC'` (the
creator code), ID `'Rlod'` (Reload).

- The module ("PiSCSI Strip", `strip.c` and `strip.r`) shows PiSCSI's
  small icon; a click shows a pop-up menu (`SBTrackPopupMenu`) with one
  item, Reload.
- It sends the event to the application with signature `'PiSC'`, with
  `kAENoReply` (no waiting inside the module, which the technote warns
  could re-enter it) and `kAECanInteract | kAECanSwitchLayer`. If no such
  process exists, it finds the application in the desktop database
  (`PBDTGetAPPL`) and starts it with the event coerced to
  `typeAppParameters` as `launchAppParameters`.
- The application is now high-level-event aware (`SIZE`), handles the
  four required Apple events, and on `'Rlod'` comes to the front
  (`AEInteractWithUser`), runs the usual Reload with its progress dialog,
  then gives the front back to the previous application.
- Built as in Retro68's WDEF and SystemExtension samples: flat code
  (`-Wl,--mac-flat`), entry point `StripMain` (`-Wl,-eSTRIPMAIN`),
  `RETRO68_RELOCATE()` on every call, no global variables (the state is in
  the handle returned by `sdevInitModule`), icons loaded and detached at
  initialization. The code is kept locked (`sdevKeepModuleLocked`).
- The module file is type `'sdev'`, creator `'PiSC'`; its Finder icon (the
  strip PNGs) comes from an `FREF` for `'sdev'` in the application's
  `BNDL`. It is built as `PiSCSI Strip.dsk` / `.bin`.

Changed on 2026-12-06: with the Finder in front, `AEInteractWithUser`
only blinked PiSCSI's icon in the Application menu until the user
switched. It brings a background application straight to the front only
when the sender waits for the reply (`kAEWaitReply` with
`kAECanSwitchLayer`; Inside Macintosh: Interapplication Communication,
"Interacting With the User"), and the module must not wait. Now the
handler records the request and calls `SetFrontProcess` for PiSCSI; the
event loop runs the request once PiSCSI is in front, then gives the front
back. The module sends with `kAENoReply | kAECanInteract` only.

Changed on 2026-12-06: when the module had to start PiSCSI, the front
was not given back. `LaunchApplication` makes the new application the
front process unless `launchDontSwitch` is set (Inside Macintosh:
Processes, "Launching Applications"), so PiSCSI's handler found itself
in front and recorded itself as the application to return to. The
module now launches with `launchDontSwitch`: PiSCSI starts in the
background, and its handler brings it forward and back as when it was
already running. Tested by the author in QEMU on 2026-12-06: Reload
and Insert from the module, with PiSCSI not running and the Finder in
front, end with the Finder in front again.

The full design (devices and images in the menu, the Insert event, and
how out-of-date data is handled) is in
[ADR-0023](0023-check-the-device-at-insert-and-control-strip-menu.md).

## Consequences

- Good: tests the build of a code resource and the module-to-application
  path with very little code.
- Bad: the application comes to the front briefly for every request (a
  silent background Reload would need fetch.c's state machine to run
  without its dialog).
- When PiSCSI is started by the module it stays in front afterwards (the
  previous application isn't known at that point).
- The module and the application are on separate disk images for now.
