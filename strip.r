/*
 * PiSCSI Control Strip module resources (Rez source, ADR-0022). The
 * module file has type 'sdev' and creator kAppCreator; its Finder icon
 * comes from the application's 'BNDL' (app.r).
 */

#include "constants.r"
#include "version.r"            /* 'vers' 1 and 2: Get Info's version */

/* The module's code: strip.c linked as a flat code resource (the entry
   point, StripMain, comes first). The Control Strip calls it at its
   first byte. */
data 'sdev' (kStripCodeID, locked) {
    $$read("PiSCSIStrip.flt")
};

/* The icon shown in the Control Strip: PiSCSI's small icon (the same
   16x16 PNGs as the application's, converted by png2rez). The module
   loads it with SBGetDetachIconSuite while initializing. */
data 'ics#' (kStripIconID, purgeable) { $$read("app-ics.bin") };
data 'ics4' (kStripIconID, purgeable) { $$read("app-ics4.bin") };
data 'ics8' (kStripIconID, purgeable) { $$read("app-ics8.bin") };
