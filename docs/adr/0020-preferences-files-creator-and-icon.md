---
status: accepted
date: 2026-12-05
---

# ADR-0020: Preferences files with PiSCSI's creator and their own icon

Supersedes the creator code (`ttxt`) in
[ADR-0007](0007-text-files-as-data-store.md); the rest of ADR-0007 stands.

## Context and problem

The app writes three text files in the Preferences folder: "PiSCSI Prefs",
"PiSCSI Devices" and "PiSCSI Images". ADR-0007 made them type `TEXT`,
creator `ttxt` (SimpleText), so they showed SimpleText's document icon
and opened in SimpleText with a double-click. They should show PiSCSI's
own preferences icon, and still be readable in SimpleText.

The Finder picks a document's icon from its **creator and type
together**: it finds the application with the file's creator, and in that
application's `BNDL` the `FREF` for the file's type, which names one of
its icon families. So the files need PiSCSI's creator. SimpleText's
File > Open dialog (`StandardGetFile`) lists files by **type only**, so a
`TEXT` file with any creator still appears there.

## Considered options

- **Type `TEXT`, creator `PiSC`, and an `FREF` for `TEXT`**
- Type `'pref'`, as TN1134 recommends for preferences files (ssheven does
  this since July 2026), creator `PiSC`
- A private type (such as ssheven's earlier `'SH7p'`), creator `PiSC`
- Keep `TEXT` / `ttxt`, with no custom icon
- A custom icon stored in each file (an icon family with ID -16455 and the
  Finder's "has custom icon" flag)

## Decision

Chosen: **type `TEXT`, creator `PiSC`** (`kAppCreator` in `constants.r`),
with a second icon family (ID 129, from `icons/prefs-*.png`, converted by
png2rez as in [ADR-0019](0019-application-icons-with-png2rez.md)), an
`FREF` 129 for type `'TEXT'` with local icon 1, and both in the `BNDL`.

- `CreateTextFile` in `prefs.c`, used for all three files, creates them
  with that type and creator. When a file already exists (created by
  version 0.9 with `ttxt`), it sets the type and creator with
  `FSpSetFInfo`, so existing installations get the icon at the next
  write. That update is cosmetic: an error is ignored.
- `'pref'` and a private type were rejected because SimpleText's Open
  dialog wouldn't list the files. A custom icon in each file means
  writing a resource fork into every file, for no gain.

The approach was checked against ssheven 0.9.0, whose preferences file
(type `'SH7p'`, creator `SSH7`, with an `FREF` for `'SH7p'`) shows its
icon in the Finder (tested by the author in QEMU).

## Consequences

- Good: the files show PiSCSI's preferences icon; they are still plain
  text, readable with File > Open in SimpleText or any text editor, and
  by a future global menu ([ADR-0007](0007-text-files-as-data-store.md)).
- Bad: double-clicking a file launches PiSCSI (which ignores it: the app
  doesn't handle the "open documents" Apple event), not SimpleText.
- Bad: an `FREF` also tells the Finder which file types an application
  accepts, so the Finder lets any `TEXT` file be dropped on PiSCSI's
  icon; PiSCSI starts and ignores it.
- All three files share one icon: icons are chosen by type, and they have
  the same type.
- The Finder only knows the icon once it has seen the application (its
  desktop database); until then, or with a stale desktop database, the
  files show a generic document icon.
