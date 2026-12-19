/*
 * The Finder's 'Desktop' file for PiSCSI's disk images (Rez source,
 * ADR-0027).
 *
 * The Finder doesn't read a file's icon from the application each time:
 * it keeps a desktop database on every volume, and copies an
 * application's bundle into it the first time it sees the application.
 * On a volume it can't write to, such as a disk image that Disk Copy
 * mounts read-only, it can't do that, and every file gets a generic
 * icon, unless the database is already there.
 *
 * On a small volume (a floppy disk, or a floppy-sized image like ours),
 * System 7's Finder keeps the database in the old format: an invisible
 * resource file named "Desktop" in the root folder, type 'FNDR', creator
 * 'ERIK'. This file is one, written by Rez; cmake/DiskImage.cmake puts it
 * on the images (DESKTOP) and makes it invisible. Its contents copy what
 * the Finder of System 7.5.3 wrote on our image when it could, and were
 * tested in QEMU:
 *
 *   'STR ' 0       the Finder's version marker
 *   'APPL' 0       the applications on the volume: creator, folder, name
 *   creator 0      for each creator code, the ID of its 'BNDL' here
 *   the bundle     the application's 'BNDL', 'FREF's and icon families
 *                  (bundle.r, the same file app.r includes)
 *
 * The Finder gives each resource it copies a new, random ID; any ID works
 * as long as the creator resource names the 'BNDL'. We keep the IDs the
 * application uses.
 *
 * APP_NAME is the application's file name, given by CMakeLists.txt
 * (Rez -D), and the application must be in the volume's root folder.
 */

/* The attributes the Finder gives the bundle's resources in a Desktop
   file: purgeable, and loaded when the file is opened (preload). */
#define BUNDLE_ATTRIBUTES purgeable, preload
#include "bundle.r"
#include "Types.r"              /* 'STR ' */

#ifndef APP_NAME
#error "APP_NAME (the application's file name) must be defined"
#endif

/* The version marker, as the Finder writes it. */
resource 'STR ' (0, preload) {
    "Finder 1.0"
};

/* The applications on this volume, one entry each: the creator code, the
   ID of the folder it is in (2 is always the root folder) and its file
   name. Each entry is padded to an even length. */
type 'APPL' {
    array {
        literal longint;        /* creator code */
        longint;                /* folder ID */
        pstring;                /* file name */
        align word;
    };
};

resource 'APPL' (0, preload) {
    {
        kAppCreator, 2, APP_NAME
    }
};

/* For each creator code, a resource of that type, ID 0: 4 bytes the
   Finder fills with a value we couldn't identify (it ignores them: zeros
   work), then the ID of the creator's 'BNDL' in this file. (In the
   application, a resource of the same type and ID holds the Get Info
   string: app.r.) */
type kAppCreator {
    unsigned longint = 0;
    integer;                    /* the 'BNDL' resource's ID */
};

resource kAppCreator (0, purgeable, preload) {
    kAppBNDLID
};
