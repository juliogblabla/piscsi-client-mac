/*
 * constants.r - resource IDs and item numbers shared by the Rez source
 * (app.r) and the C sources (app.c, fetch.c).
 *
 * Both the Rez and C preprocessors understand #define, so the values live
 * only here. Use plain #defines only: Rez doesn't understand C enums,
 * typedefs or declarations, and C doesn't understand Rez resources.
 */
#ifndef CONSTANTS_R
#define CONSTANTS_R

/* ---- Menus ---- */
#define kMenuBarID          128     /* 'MBAR' */

#define kAppleMenuID        128     /* 'MENU' */
#define kAppleAbout         1       /* item 2 is a divider; desk accessories follow */

#define kFileMenuID         129     /* 'MENU' */
#define kFileReload         1
#define kFileInsert         2
/* item 3 is a divider */
#define kFilePrefs          4
/* item 5 is a divider */
#define kFileQuit           6

/* ---- About box ---- */
#define kAboutDialogID      128     /* 'DLOG' + 'DITL' */
#define kAboutOK            1       /* button */
#define kAboutIcon          2       /* user item: the application icon */

/* ---- Preferences dialog ---- */
#define kPrefsDialogID      129     /* 'DLOG' + 'DITL' */
/* Item numbers are the items' positions in the 'DITL' (1-based): keep
   the order of the items in app.r in step with these. */
#define kPrefsSave          1       /* default button */
#define kPrefsCancel        2
#define kPrefsHostLabel     3
#define kPrefsHostField     4
#define kPrefsPortLabel     5
#define kPrefsPortField     6       /* the custom port */
#define kPrefsPasswordLabel 7
#define kPrefsPasswordField 8
#define kPrefsPortDefault   9       /* radio button */
#define kPrefsPortCustom    10      /* radio button */

/* ---- Error alert (Fetch) ---- */
#define kErrorAlertID       130     /* 'ALRT' + 'DITL'; text item is "^0" */

/* ---- Fetch progress dialog ---- */
#define kFetchDialogID      131     /* 'DLOG' + 'DITL' */
#define kFetchStop          1       /* button */
#define kFetchStatus        2       /* static text */
#define kFetchBar           3       /* user item: progress bar */

/* ---- Insert Image dialog ---- */
#define kInsertDialogID     132     /* 'DLOG' + 'DITL' */
#define kInsertDeviceCntlID 132     /* 'CNTL': the "Device:" pop-up */
#define kInsertDeviceMenuID 133     /* 'MENU': its (empty) menu */
#define kInsertOK           1       /* default button: Insert */
#define kInsertCancel       2
#define kInsertDevice       3       /* control: the pop-up */
#define kInsertImageLabel   4       /* static text */
#define kInsertList         5       /* user item: the image list */
#define kInsertMessage      6       /* static text, in the list's place */
#define kInsertForceEject   7       /* button, bottom left */

/* ---- Force Eject warning (ADR-0023) ---- */
#define kEjectDialogID      134     /* 'DLOG' + 'DITL'; ^0 = device,
                                       ^1 = the image in it */
#define kEjectCancel        1       /* default button */
#define kEjectForce         2       /* button, on the left */
#define kEjectIcon          3       /* the caution icon */
#define kEjectText          4       /* static text: what to do */
#define kEjectNote          5       /* static text: why not Force Eject */

/* ---- Finder: icons ---- */
/* The application's creator code (signature). It must match CREATOR in
   CMakeLists.txt and the signature resource's type in app.r. prefs.c
   gives it to the files it writes, so they get the preferences icon. */
#define kAppCreator         'PiSC'

/* The application icon (also drawn in the About box) */
#define kAppIconID          128     /* icon family: 'ICN#' 'icl4' 'icl8'
                                       'ics#' 'ics4' 'ics8' */
#define kAppFREFID          128     /* 'FREF': the application file */
#define kAppBNDLID          128     /* 'BNDL' */

/* Apple events between the Control Strip module and the application
   (ADR-0022): our own event class (the creator code, by convention) and
   event IDs. */
#define kPiscsiEventClass   kAppCreator
#define kPiscsiReloadEvent  'Rlod'      /* File > Reload */
#define kPiscsiInsertEvent  'Insr'      /* insert an image (ADR-0023) */
/* The Insert event's parameters */
#define kPiscsiKeyID        'SCid'      /* typeShortInteger: SCSI ID */
#define kPiscsiKeyUnit      'Unit'      /* typeShortInteger: LUN */
#define kPiscsiKeyImage     'Imag'      /* typeChar: the image's name */

/* The preferences files' icon ('TEXT' files with creator kAppCreator) */
#define kPrefsIconID        129     /* icon family, like kAppIconID */
#define kPrefsFREFID        129     /* 'FREF': type 'TEXT' */

/* The Control Strip module file's icon (type 'sdev', creator kAppCreator) */
#define kStripFileIconID    130     /* icon family, like kAppIconID */
#define kStripFREFID        130     /* 'FREF': type 'sdev' */

/* ---- Control Strip module (strip.c, strip.r) ---- */
/* Apple's Control Strip technote asks modules to use resource IDs
   256-32767. */
#define kStripCodeID        256     /* 'sdev': the module's code */
#define kStripIconID        256     /* 'ics#' 'ics4' 'ics8': shown in the
                                       Control Strip (PiSCSI's small icon) */
#define kStripMenuID        29512   /* the pop-up menu. It is put in the
                                       menu list of whatever application
                                       is in front, so its ID must not
                                       clash with that application's
                                       menus: an unusual number */

#endif
