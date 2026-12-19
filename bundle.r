/*
 * PiSCSI's Finder bundle (Rez source): the icon families, the file
 * references ('FREF') and the bundle ('BNDL') that tie them to the
 * creator code. Included by app.r, where the Finder finds them in the
 * application, and by desktop.r, which copies them into the 'Desktop'
 * file on the disk images (ADR-0027). Written once, so the two can't
 * differ.
 *
 * BUNDLE_ATTRIBUTES are the resources' attributes: app.r leaves the
 * default, purgeable; desktop.r gives them the ones the Finder itself
 * uses in a Desktop file.
 */

#ifndef BUNDLE_ATTRIBUTES
#define BUNDLE_ATTRIBUTES purgeable
#endif

#include "constants.r"
#include "Finder.r"            /* 'FREF', 'BNDL' */

/* ---------------- The icon families ---------------- */

/* The application's icon family (ADR-0019). png2rez converted each PNG in icons/ into
 * a file in the build directory, where Rez runs; $$read includes the
 * file's bytes as the resource's data. The Finder picks the member that
 * suits the size and the screen's colors: 'ICN#' and 'ics#' also hold the
 * mask (which pixels belong to the icon) for their size. */
data 'ICN#' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-ICN.bin") };
data 'icl4' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-icl4.bin") };
data 'icl8' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-icl8.bin") };
data 'ics#' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-ics.bin") };
data 'ics4' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-ics4.bin") };
data 'ics8' (kAppIconID, BUNDLE_ATTRIBUTES) { $$read("app-ics8.bin") };

/* The preferences files' icon family (ADR-0020), made the same way. */
data 'ICN#' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-ICN.bin") };
data 'icl4' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-icl4.bin") };
data 'icl8' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-icl8.bin") };
data 'ics#' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-ics.bin") };
data 'ics4' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-ics4.bin") };
data 'ics8' (kPrefsIconID, BUNDLE_ATTRIBUTES) { $$read("prefs-ics8.bin") };

/* The Control Strip module file's icon family (ADR-0022). */
data 'ICN#' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-ICN.bin") };
data 'icl4' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-icl4.bin") };
data 'icl8' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-icl8.bin") };
data 'ics#' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-ics.bin") };
data 'ics4' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-ics4.bin") };
data 'ics8' (kStripFileIconID, BUNDLE_ATTRIBUTES) { $$read("strip-ics8.bin") };

/* ---------------- File references and bundle ---------------- */

/* File references: files of type 'APPL' (this application itself) use
 * local icon 0. Files of type 'TEXT' with our creator, the files in the
 * Preferences folder that prefs.c writes, use local icon 1. (An 'FREF'
 * also tells the Finder that the application accepts files of that type
 * dropped on its icon.) */
resource 'FREF' (kAppFREFID, BUNDLE_ATTRIBUTES) {
    'APPL', 0, ""
};

resource 'FREF' (kPrefsFREFID, BUNDLE_ATTRIBUTES) {
    'TEXT', 1, ""
};

/* The Control Strip module file ('sdev', with our creator) uses local
   icon 2. */
resource 'FREF' (kStripFREFID, BUNDLE_ATTRIBUTES) {
    'sdev', 2, ""
};

/* The bundle ties it together for the Finder: for creator 'PiSC', local
 * icons 0, 1 and 2 are the icon families kAppIconID, kPrefsIconID and
 * kStripFileIconID; local FREFs 0, 1 and 2 are kAppFREFID, kPrefsFREFID
 * and kStripFREFID. The Finder picks a
 * file's icon from its creator and type: it finds the application with
 * that creator, then the 'FREF' for that type in its bundle. */
resource 'BNDL' (kAppBNDLID, BUNDLE_ATTRIBUTES) {
    kAppCreator, 0,
    {
        'ICN#', {0, kAppIconID, 1, kPrefsIconID, 2, kStripFileIconID},
        'FREF', {0, kAppFREFID, 1, kPrefsFREFID, 2, kStripFREFID}
    }
};
