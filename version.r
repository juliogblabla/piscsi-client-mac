/*
 * version.r - the version of PiSCSI Client for Macintosh, as 'vers'
 * resources (Rez source, ADR-0014). Included by app.r (the application)
 * and strip.r (the Control Strip module), so both files show the same
 * version in the Finder's Get Info window.
 *
 * 'vers' 1 is the file's own version: Get Info shows its long string,
 * and the application's About box shows it too (DoAbout in app.c).
 * 'vers' 2 is the version of the package the file belongs to; Get Info
 * shows its long string under the name.
 *
 * The numeric version is in BCD: 0x01, 0x00 = 1.0.0 (the first byte is
 * the major version; the second holds the minor version and the bug fix
 * version, 4 bits each). The Finder and the About box show the strings,
 * not the numbers.
 *
 * To release a version, edit the four strings and the two numbers here,
 * CHANGELOG.md, and the version line at the top of
 * docs/README for PiSCSI.txt.
 */
#ifndef VERSION_R
#define VERSION_R

#include "MacTypes.r"          /* the 'vers' type */

resource 'vers' (1) {
    0x01, 0x00,
    release, 0x00,
    0,                          /* region code: 0 = US */
    "1.0",
    "1.0 \0xD0 December 2026"   /* \0xD0 = en dash in MacRoman */
};

resource 'vers' (2) {
    0x01, 0x00,
    release, 0x00,
    0,
    "1.0",
    "PiSCSI Client for Macintosh 1.0"
};

#endif
