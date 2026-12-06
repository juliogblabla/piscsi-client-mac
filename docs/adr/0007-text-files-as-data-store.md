---
status: accepted; creator code superseded by ADR-0020
date: 2026-12-04 (recorded after the fact; decided earlier during development)
---

# ADR-0007: Text files as the data store

> Since [ADR-0020](0020-preferences-files-creator-and-icon.md) the files'
> creator is PiSCSI's own (`PiSC`), for their icon; they are still `TEXT`.

## Context and problem

Reload gets the removable devices and the image files from the PiSCSI
server; the Insert dialog needs them.

Looking further ahead, the project's goal is a globally available menu that
inserts an image with one click ([ADR-0004](0004-no-global-menu.md)). That
menu would not live in this application but in a small component that
runs alongside every application: a desk accessory, a system extension
(INIT) or a Control Strip module. Such components run in a restricted
environment:

- They should stay as small and simple as possible, and can't
  realistically use complex libraries such as Open Transport (or nanopb).
- They must respond at once: a menu has to appear the moment it's
  clicked, so there's no time for network requests.

So the way the data is stored also decides how easily such a component can
be built later.

## Considered options

- Plain text files in the Preferences folder
- Lists kept in memory only
- A binary file format

## Decision

Chosen: **text files** ("PiSCSI Devices", "PiSCSI Images"), type TEXT /
creator ttxt, CR line endings. Fields are separated by one space; the name
is always last so it may contain spaces, and the fields before it are
always present (so `ro|rw` comes before the name). A device with no medium
has no image field, rather than a "(no medium)" marker that could be a real
file name.

The files are meant as a simple, clean **interface between two kinds of
program**:

- A complex program (this application today) does the slow work: it talks
  to the server over the network, asynchronously, and refreshes the files.
- A simple component (a future desk accessory, INIT or Control Strip
  module) only reads the files with the File Manager, which every
  environment has, and builds its menu from the lines almost as they are,
  with next to no processing. Reads are fast, and it needs no networking
  and no Protobuf code.

## Consequences

- Good: a future global menu can be small and fast; the networking stays
  in one program.
- Good: viewable in SimpleText; trivial to parse; decoding writes lines
  as it goes, so no list is kept in memory.
- Bad: readers see what the last refresh saw, not live data (the Insert
  dialog today; the global menu later).
- The file formats are now an interface: change them with care, and keep
  the readers in step (document any change here or in a new ADR).
- Readers never see a half-written file (reviewed on 2026-12-05, for a
  future Control Strip module that reads the files). The files are
  rewritten in place (emptied, then written), but each one is written
  completely in one step: `StepWriteFile` in fetch.c (the whole response
  is already in memory) and `SavePrefs` in prefs.c open, write and close
  the file without any event call (`WaitNextEvent`, `GetNextEvent`,
  `EventAvail`, `SystemTask`, `ModalDialog`). Classic Mac OS multitasking
  is cooperative: other applications, and the Control Strip (which gets
  clicks and time from event calls), only run when the current
  application asks for an event. A click during a write is only queued
  (the mouse driver posts it at interrupt time) and handled after the
  file is closed. This holds as long as:
  - writers keep writing each file in one step, never yielding in the
    middle (for example to update a progress bar while writing in
    pieces);
  - readers read the whole file with one synchronous `FSRead` and close
    it before showing a menu or making event calls (as `ReadWholeFile`
    in insert.c does);
  - nobody reads the files at interrupt time, where synchronous File
    Manager calls aren't allowed anyway.
  Not covered: a remote Mac reading the files over File Sharing (served
  in the background) could catch one half-written, and a crash or a
  failed write leaves the file empty or deleted. Writing a temporary
  file and swapping it in (`FSpExchangeFiles`) would fix those; not done,
  because it isn't needed for local readers.
