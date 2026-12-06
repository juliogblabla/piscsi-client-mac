/*
 * PiSCSI resources (Rez source).
 * Resource IDs and item numbers come from constants.r, which the C
 * sources include too.
 */

#include "constants.r"

#include "Menus.r"
#include "Dialogs.r"
#include "Controls.r"
#include "ControlDefinitions.r"
#include "Processes.r"
#include "MacTypes.r"          /* 'vers' */
#include "Finder.r"            /* 'FREF', 'BNDL' */

/* ---------------- Menus ---------------- */

resource 'MBAR' (kMenuBarID) {
    { kAppleMenuID, kFileMenuID }
};

resource 'MENU' (kAppleMenuID, "Apple") {
    kAppleMenuID, textMenuProc,
    allEnabled,     /* "-" dividers are always dimmed by the Menu Manager */
    enabled, apple,
    {
        "About PiSCSI\0xC9",   noIcon, noKey, noMark, plain;  /* \0xC9 = ellipsis in MacRoman */
        "-",                   noIcon, noKey, noMark, plain;
    }
};

resource 'MENU' (kFileMenuID, "File") {
    kFileMenuID, textMenuProc,
    allEnabled,     /* "-" dividers are always dimmed by the Menu Manager */
    enabled, "File",
    {
        "Reload",           noIcon, "R",   noMark, plain;   /* Cmd-R */
        "Insert Image\0xC9", noIcon, "I",  noMark, plain;   /* Cmd-I */
        "-",                noIcon, noKey, noMark, plain;
        "Preferences\0xC9", noIcon, ",",   noMark, plain;   /* Cmd-, */
        "-",                noIcon, noKey, noMark, plain;
        "Quit",             noIcon, "Q",   noMark, plain;
    }
};

/* ---------------- About box (modal dialog) ---------------- */

/* A dialog rather than an alert, because DoAbout() in app.c must reach the
   dialog to draw the application icon in its user item (Alert() never
   hands the dialog to the program). "^0" is the version line, filled in
   from the 'vers' resource by DoAbout(), so the version is written in one
   place only. */
resource 'DLOG' (kAboutDialogID) {
    { 0, 0, 180, 460 },
    dBoxProc,                   /* plain modal box, like an alert */
    invisible,                  /* shown after setup in DoAbout() */
    noGoAway,
    0,
    kAboutDialogID,             /* DITL id */
    "",
    alertPositionMainScreen
};

/* Dialog color table. GetNewDialog makes a color graphics port (a
   CGrafPort) for the dialog only when a 'dctb' with the dialog's ID
   exists; otherwise the port is black and white, and PlotIconID in that
   port always draws the 1-bit 'ICN#', whatever the screen's depth. An
   empty table (no entries) keeps the standard dialog colors.
   Written as raw bytes because Retro68's Rez fails on an empty array in
   the 'dctb' template: ctSeed (4 bytes) = 0, ctFlags (2) = 0, ctSize (2)
   = -1, the number of entries minus one. */
data 'dctb' (kAboutDialogID) {
    $"0000 0000"                /* ctSeed */
    $"0000"                     /* ctFlags */
    $"FFFF"                     /* ctSize: -1, no entries */
};

/* Item order = the item numbers in constants.r (kAboutOK, kAboutIcon). */
resource 'DITL' (kAboutDialogID) {
    {
        { 148, 380, 168, 440 },
        Button { enabled, "OK" };

        /* 32x32: the icon family is drawn here by DoAbout()'s user item
           procedure, at the depth that suits the screen */
        { 16, 20, 48, 52 },
        UserItem { disabled };

        { 16, 68, 32, 440 },
        StaticText { disabled, "PiSCSI Client for Macintosh" };

        { 34, 68, 50, 440 },
        StaticText { disabled, "Version ^0" };

        /* \0xA9 = the copyright sign in MacRoman */
        { 52, 68, 68, 440 },
        StaticText { disabled, "Copyright \0xA9 2026 Julio Gerchman" };

        { 76, 68, 92, 440 },
        StaticText { disabled, "https://github.com/juliogblabla/piscsi-client-mac" };

        /* two lines: the Dialog Manager wraps the text in the box */
        { 104, 68, 136, 440 },
        StaticText { disabled,
            "Built using the open-source projects PiSCSI, Retro68, nanopb, and png2rez." };
    }
};

/* ---------------- Preferences (modal, no title bar) ---------------- */

/* DITL items are numbered by their order (1-based); the order must match
   the item numbers in constants.r. */

resource 'DLOG' (kPrefsDialogID) {
    { 0, 0, 184, 370 },
    dBoxProc,                   /* plain modal box: no title bar */
    invisible,                  /* shown after setup in DoPreferences() */
    noGoAway,
    0,
    kPrefsDialogID,             /* DITL id */
    "",
    alertPositionMainScreen
};

/* Labels on the left (x 20-180, wide enough for "Password (optional)"
   in the system font), fields and radio buttons on the right (from x
   186-190). */
resource 'DITL' (kPrefsDialogID) {
    {
        /* kPrefsSave */          { 149, 280, 169, 350 },
        Button { enabled, "Save" };

        /* kPrefsCancel */        { 149, 195, 169, 265 },
        Button { enabled, "Cancel" };

        /* kPrefsHostLabel */     { 20, 20, 36, 180 },
        StaticText { disabled, "Hostname" };

        /* kPrefsHostField */     { 20, 190, 36, 350 },
        EditText { enabled, "" };

        /* kPrefsPortLabel */     { 52, 20, 68, 180 },
        StaticText { disabled, "Port" };

        /* the custom port, next to the "Custom:" radio button */
        /* kPrefsPortField */     { 76, 270, 92, 330 },
        EditText { enabled, "" };

        /* kPrefsPasswordLabel */ { 108, 20, 124, 180 },
        StaticText { disabled, "Password (optional)" };

        /* kPrefsPasswordField */ { 108, 190, 124, 350 },
        EditText { enabled, "" };

        /* The code turns these on and off (they don't do it themselves).
           6868 is kPiscsiDefaultPort in piscsi.h. */
        /* kPrefsPortDefault */   { 51, 186, 69, 350 },
        RadioButton { enabled, "Default (6868)" };

        /* kPrefsPortCustom */    { 75, 186, 93, 265 },
        RadioButton { enabled, "Custom:" };
    }
};

/* ---------------- Error alert (used by Fetch) ---------------- */

/* StopAlert() draws the stop icon at the top left; "^0" is replaced by
   the text passed to ParamText() (ShowErrorAlert() in pstr.c). */
resource 'ALRT' (kErrorAlertID) {
    { 0, 0, 150, 360 },
    kErrorAlertID,              /* DITL id */
    {
        OK, visible, sound1;
        OK, visible, sound1;
        OK, visible, sound1;
        OK, visible, sound1
    },
    alertPositionMainScreen
};

resource 'DITL' (kErrorAlertID) {
    {
        { 118, 280, 138, 345 },
        Button { enabled, "OK" };

        { 10, 74, 110, 345 },
        StaticText { disabled, "^0" };
    }
};

/* ---------------- Fetch progress (modal, no title bar) ---------------- */

/* Item order must match kFetchStop, kFetchStatus, kFetchBar. */

resource 'DLOG' (kFetchDialogID) {
    { 0, 0, 110, 320 },
    dBoxProc,
    invisible,
    noGoAway,
    0,
    kFetchDialogID,             /* DITL id */
    "",
    alertPositionMainScreen
};

resource 'DITL' (kFetchDialogID) {
    {
        /* kFetchStop */   { 78, 230, 98, 300 },
        Button { enabled, "Stop" };

        /* current status, set by the code */
        /* kFetchStatus */ { 12, 20, 44, 300 },
        StaticText { disabled, "Starting\0xC9" };

        /* progress bar, drawn by DrawProgressBar() in fetch.c */
        /* kFetchBar */    { 52, 20, 64, 300 },
        UserItem { disabled };
    }
};

/* ---------------- Insert Image (modal, no title bar) ---------------- */

/* Item order must match kInsertOK ... kInsertForceEject. The list and
   the message share the same place; the code shows one or the other.
   Force Eject is on the left, away from Cancel and Insert (ADR-0023). */

resource 'DLOG' (kInsertDialogID) {
    { 0, 0, 320, 400 },
    dBoxProc,
    invisible,
    noGoAway,
    0,
    kInsertDialogID,            /* DITL id */
    "",
    alertPositionMainScreen
};

resource 'DITL' (kInsertDialogID) {
    {
        /* kInsertOK */         { 285, 305, 305, 385 },
        Button { enabled, "Insert" };

        /* kInsertCancel */     { 285, 210, 305, 290 },
        Button { enabled, "Cancel" };

        /* kInsertDevice */     { 15, 15, 35, 385 },
        Control { enabled, kInsertDeviceCntlID };

        /* kInsertImageLabel */ { 50, 15, 66, 385 },
        StaticText { disabled, "Image:" };

        /* list, drawn by DrawList() in insert.c (with a scroll bar) */
        /* kInsertList */       { 70, 15, 270, 385 },
        UserItem { disabled };

        /* the message is set with SetLongItemText (pstr.c): it can be
           longer than 255 characters. About 12 lines fit. */
        /* kInsertMessage */    { 70, 15, 270, 385 },
        StaticText { disabled, "" };

        /* kInsertForceEject: enabled only when the device has a medium */
        /* kInsertForceEject */ { 285, 15, 305, 115 },
        Button { enabled, "Force Eject" };
    }
};

/* ---------------- Force Eject warning (modal) ---------------- */

/* Shown before a Force Eject: from the Insert dialog's button, or when
   Insert finds the device full (ADR-0023). A dialog rather than an
   alert, so that Cancel is both the default button (Return) and the
   cancel one (Esc, Cmd-.). ^0 and ^1 are set with ParamText. */
resource 'DLOG' (kEjectDialogID) {
    { 0, 0, 214, 420 },
    dBoxProc,
    invisible,
    noGoAway,
    0,
    kEjectDialogID,             /* DITL id */
    "",
    alertPositionMainScreen
};

/* Item order = kEjectCancel ... kEjectNote. */
resource 'DITL' (kEjectDialogID) {
    {
        /* kEjectCancel */      { 182, 320, 202, 400 },
        Button { enabled, "Cancel" };

        /* kEjectForce */       { 182, 20, 202, 120 },
        Button { enabled, "Force Eject" };

        /* kEjectIcon: the system's caution icon ('ICON' 2) */
        /* kEjectIcon */        { 12, 20, 44, 52 },
        Icon { disabled, 2 };

        /* kEjectText */        { 12, 72, 94, 400 },
        StaticText { disabled, "^0 contains \0xD2^1\0xD3. To insert "
            "another image, click Cancel, drag the disk's icon to the "
            "Trash in the Finder, and try again." };

        /* kEjectNote */        { 100, 72, 172, 400 },
        StaticText { disabled, "Force Eject is not recommended: it "
            "removes the image without telling the Mac, which may still "
            "show the disk and ask for it again. Changes not yet saved "
            "to a writable disk are lost." };
    }
};

/* A pop-up menu control. When created, its fields mean: value = title
   style (0: plain, left-justified), max = title width in pixels, min =
   the 'MENU' ID. Afterwards min..max are the menu's items, and value the
   chosen one. popupFixedWidth: the control keeps its width, instead of
   shrinking to fit the menu. */
resource 'CNTL' (kInsertDeviceCntlID) {
    { 15, 15, 35, 385 },
    popupTitleLeftJust,
    visible,
    60,                         /* title width */
    kInsertDeviceMenuID,
    popupMenuProc + popupFixedWidth,
    0,
    "Device:"
};

/* Filled with the devices at run time. */
resource 'MENU' (kInsertDeviceMenuID) {
    kInsertDeviceMenuID, textMenuProc,
    allEnabled,
    enabled, "",
    {
    }
};

/* ---------------- Version ---------------- */

/* 'vers' 1 is the application's version: the Finder's Get Info window
   shows the long version string, and the About box shows it too.
   'vers' 2 is the version of the package the application belongs to;
   Get Info shows its long string under the name.

   The numeric version is in BCD: 0x00, 0x95 = 0.9.5 (the second byte
   holds the minor version and the bug fix version, 4 bits each), the
   closest form of "0.95". The Finder and the About box show the
   strings, not the numbers. */
resource 'vers' (1) {
    0x00, 0x95,
    release, 0x00,
    0,                          /* region code: 0 = US */
    "0.95",
    "0.95 \0xD0 December 2026"   /* \0xD0 = en dash in MacRoman */
};

resource 'vers' (2) {
    0x00, 0x95,
    release, 0x00,
    0,
    "0.95",
    "PiSCSI Client for Macintosh 0.95"
};

/* ---------------- Finder: the application's icon ---------------- */

/* The icon family (ADR-0019). png2rez converted each PNG in icons/ into
 * a file in the build directory, where Rez runs; $$read includes the
 * file's bytes as the resource's data. The Finder picks the member that
 * suits the size and the screen's colors: 'ICN#' and 'ics#' also hold the
 * mask (which pixels belong to the icon) for their size. */
data 'ICN#' (kAppIconID, purgeable) { $$read("app-ICN.bin") };
data 'icl4' (kAppIconID, purgeable) { $$read("app-icl4.bin") };
data 'icl8' (kAppIconID, purgeable) { $$read("app-icl8.bin") };
data 'ics#' (kAppIconID, purgeable) { $$read("app-ics.bin") };
data 'ics4' (kAppIconID, purgeable) { $$read("app-ics4.bin") };
data 'ics8' (kAppIconID, purgeable) { $$read("app-ics8.bin") };

/* The preferences files' icon family (ADR-0020), made the same way. */
data 'ICN#' (kPrefsIconID, purgeable) { $$read("prefs-ICN.bin") };
data 'icl4' (kPrefsIconID, purgeable) { $$read("prefs-icl4.bin") };
data 'icl8' (kPrefsIconID, purgeable) { $$read("prefs-icl8.bin") };
data 'ics#' (kPrefsIconID, purgeable) { $$read("prefs-ics.bin") };
data 'ics4' (kPrefsIconID, purgeable) { $$read("prefs-ics4.bin") };
data 'ics8' (kPrefsIconID, purgeable) { $$read("prefs-ics8.bin") };

/* The Control Strip module file's icon family (ADR-0022). */
data 'ICN#' (kStripFileIconID, purgeable) { $$read("strip-ICN.bin") };
data 'icl4' (kStripFileIconID, purgeable) { $$read("strip-icl4.bin") };
data 'icl8' (kStripFileIconID, purgeable) { $$read("strip-icl8.bin") };
data 'ics#' (kStripFileIconID, purgeable) { $$read("strip-ics.bin") };
data 'ics4' (kStripFileIconID, purgeable) { $$read("strip-ics4.bin") };
data 'ics8' (kStripFileIconID, purgeable) { $$read("strip-ics8.bin") };

/* The signature resource: its type is the application's creator code
 * (CREATOR in CMakeLists.txt, kAppCreator in constants.r), and the Finder shows its string in the
 * Get Info window. */
type 'PiSC' as 'STR ';
resource 'PiSC' (0, purgeable) {
    "PiSCSI Client for Macintosh"
};

/* File references: files of type 'APPL' (this application itself) use
 * local icon 0. Files of type 'TEXT' with our creator, the files in the
 * Preferences folder that prefs.c writes, use local icon 1. (An 'FREF'
 * also tells the Finder that the application accepts files of that type
 * dropped on its icon.) */
resource 'FREF' (kAppFREFID, purgeable) {
    'APPL', 0, ""
};

resource 'FREF' (kPrefsFREFID, purgeable) {
    'TEXT', 1, ""
};

/* The Control Strip module file ('sdev', with our creator) uses local
   icon 2. */
resource 'FREF' (kStripFREFID, purgeable) {
    'sdev', 2, ""
};

/* The bundle ties it together for the Finder: for creator 'PiSC', local
 * icon 0 is the icon family kAppIconID and local icon 1 is kPrefsIconID;
 * local FREFs 0 and 1 are kAppFREFID and kPrefsFREFID. The Finder picks a
 * file's icon from its creator and type: it finds the application with
 * that creator, then the 'FREF' for that type in its bundle. */
resource 'BNDL' (kAppBNDLID, purgeable) {
    kAppCreator, 0,
    {
        'ICN#', {0, kAppIconID, 1, kPrefsIconID, 2, kStripFileIconID},
        'FREF', {0, kAppFREFID, 1, kPrefsFREFID, 2, kStripFREFID}
    }
};

/* ---------------- Process Manager info ---------------- */

resource 'SIZE' (-1) {
    reserved,
    acceptSuspendResumeEvents,
    reserved,
    canBackground,
    doesActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    isHighLevelEventAware,      /* Apple events (ADR-0022) */
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    1024 * 1024,                /* preferred size: room for big image lists */
    384 * 1024                  /* minimum size */
};
