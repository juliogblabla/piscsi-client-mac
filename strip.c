/*
 * strip.c - the PiSCSI Control Strip module (ADR-0022, ADR-0023).
 *
 * The Control Strip (System 7.5) is the row of small buttons at the
 * bottom of the screen. Each button is a "module": a code resource of
 * type 'sdev' in a file in the System Folder's "Control Strip Modules"
 * folder. The Control Strip loads it and calls its single entry point,
 * StripMain, with a message number saying what to do (Apple Technical
 * Note OS 06, "Control Strip Modules").
 *
 * The module shows PiSCSI's icon. Clicking it shows a pop-up menu built
 * from the files the last Reload wrote (lists.c):
 *
 *     * 3:0 SCCD                 the removable devices; the bullet marks
 *       4:0 SCCD - Disk.iso      the one the images go into
 *       ----------
 *       MacOS 8.1.iso            the images of that device's type
 *       Utilities.iso
 *       ----------
 *       Reload
 *
 * Choosing a device moves the bullet (remembered across restarts in the
 * Control Strip's preferences file). Choosing an image sends our Insert
 * Apple event, choosing Reload our Reload event, to the PiSCSI
 * application, starting it first if needed. The module never talks to
 * the PiSCSI server itself: the application does the networking and the
 * checks (ADR-0007): Insert reloads first and warns if the device has a
 * medium.
 *
 * A code resource is not an application: it has no A5 world of its own
 * and runs inside whatever application is in front when the Control
 * Strip calls it. So:
 *   - no global variables: the module's state lives in a handle returned
 *     by sdevInitModule, which the Control Strip passes back as "params";
 *   - RETRO68_RELOCATE() first, on every call: it fixes up the code's
 *     absolute addresses (of its functions and constant strings) for
 *     where the resource is in memory now;
 *   - resources (the icons) are loaded at sdevInitModule, the only time
 *     the module's resource file is open, and "detached" from it;
 *   - memory that must last is allocated in the system heap
 *     (NewHandleSys): the current heap may belong to the application in
 *     front, and disappear when that application quits. Memory used
 *     during one call only (the files, the menu) can be anywhere.
 */

#include <ControlStrip.h>
#include <Memory.h>
#include <Menus.h>
#include <Icons.h>
#include <Files.h>
#include <AppleEvents.h>
#include <Processes.h>
#include <Sound.h>
#include <Retro68Runtime.h>
#include <string.h>

#include "constants.r"     /* kAppCreator, event IDs, resource IDs */
#include "lists.h"
#include "pstr.h"

/* Width of the module's display in the Control Strip: one small icon. */
#define kDisplayWidth   16

/* The name of our resource in the Control Strip's preferences file. */
#define kPrefsName      ((ConstStr255Param)"\pPiSCSI Strip")

/* What we keep in it: the selected device. */
typedef struct {
    short id, unit;
} StripPrefs, **StripPrefsHandle;

/* The module's state, kept in a handle (no globals in a code resource). */
typedef struct {
    Handle           icon;      /* PiSCSI's small icon suite, or NULL */
    StripPrefsHandle prefs;     /* the selected device, or NULL: none
                                   chosen yet */
} StripState, **StripStateHandle;

/* ------------------------------------------------------------------ */
/* Finding and starting the PiSCSI application                        */

/* Find the PiSCSI application through the Finder's desktop database: on
   each mounted volume, ask for an application with our creator code. */
static OSErr FindApplication(FSSpec *app)
{
    HParamBlockRec vol;
    DTPBRec        dt;
    Str255         name;
    short          index;

    for (index = 1; ; index++) {
        vol.volumeParam.ioCompletion = NULL;
        vol.volumeParam.ioNamePtr = NULL;
        vol.volumeParam.ioVRefNum = 0;
        vol.volumeParam.ioVolIndex = index;
        if (PBHGetVInfoSync(&vol) != noErr)
            return fnfErr;              /* no more volumes */

        /* The volume's desktop database... */
        dt.ioCompletion = NULL;
        dt.ioNamePtr = NULL;
        dt.ioVRefNum = vol.volumeParam.ioVRefNum;
        if (PBDTGetPath(&dt) != noErr)
            continue;

        /* ...and the most recent application with our creator in it. */
        dt.ioNamePtr = name;
        dt.ioIndex = 0;
        dt.ioFileCreator = kAppCreator;
        if (PBDTGetAPPLSync(&dt) != noErr)
            continue;

        if (FSMakeFSSpec(vol.volumeParam.ioVRefNum, dt.ioAPPLParID, name,
                         app) == noErr)
            return noErr;
    }
}

/* Start PiSCSI with the event as its first event, instead of the usual
   "open application" one (Inside Macintosh: Interapplication
   Communication: launching an application with an Apple event). */
static OSErr LaunchWithEvent(const AppleEvent *event)
{
    FSSpec             app;
    AEDesc             params;
    LaunchParamBlockRec launch;
    OSErr              err;

    err = FindApplication(&app);
    if (err != noErr)
        return err;

    /* The Apple Event Manager turns the event into the AppParameters
       record LaunchApplication wants. */
    err = AECoerceDesc(event, typeAppParameters, &params);
    if (err != noErr)
        return err;
    HLock(params.dataHandle);

    launch.launchBlockID = extendedBlock;
    launch.launchEPBLength = extendedBlockLen;
    launch.launchFileFlags = 0;
    /* launchDontSwitch: start PiSCSI in the background, leaving the
       current application in front. Otherwise the launch makes PiSCSI
       the front process before its event handler runs, the handler
       records PiSCSI itself as the application to give the front back
       to, and the user is left in PiSCSI. This way a launch goes through
       the same path as a running PiSCSI (see RequestFront in app.c). */
    launch.launchControlFlags = launchContinue | launchNoFileFlags |
                                launchDontSwitch;
    launch.launchAppSpec = &app;
    launch.launchAppParameters = (AppParametersPtr)*params.dataHandle;
    err = LaunchApplication(&launch);

    AEDisposeDesc(&params);
    return err;
}

/* Make one of our events, addressed to the PiSCSI application. */
static OSErr NewEvent(AEEventID eventID, AppleEvent *event)
{
    OSType        creator = kAppCreator;
    AEAddressDesc target;
    OSErr         err;

    err = AECreateDesc(typeApplSignature, &creator, sizeof(creator),
                       &target);
    if (err != noErr)
        return err;
    err = AECreateAppleEvent(kPiscsiEventClass, eventID, &target,
                             kAutoGenerateReturnID, kAnyTransactionID,
                             event);
    AEDisposeDesc(&target);
    return err;
}

/* Send the event, then dispose of it. kAENoReply: the module doesn't
   wait for an answer (waiting would run events inside the module, which
   the Control Strip technote warns against). kAECanInteract: the
   application may interact with the user; it brings itself to the front
   (kAECanSwitchLayer would only work with kAEWaitReply; see app.c). */
static OSErr SendEvent(AppleEvent *event)
{
    AppleEvent reply;
    OSErr      err;

    reply.descriptorType = typeNull;
    reply.dataHandle = NULL;
    err = AESend(event, &reply,
                 kAENoReply | kAECanInteract,
                 kAENormalPriority, kAEDefaultTimeout, NULL, NULL);

    /* No process with our signature: PiSCSI isn't running. */
    if (err == procNotFound || err == connectionInvalid)
        err = LaunchWithEvent(event);

    AEDisposeDesc(event);
    AEDisposeDesc(&reply);
    return err;
}

static OSErr SendReload(void)
{
    AppleEvent event;
    OSErr      err = NewEvent(kPiscsiReloadEvent, &event);

    return (err == noErr) ? SendEvent(&event) : err;
}

/* Insert: the device and the image's name go in the event's parameters
   (keys and types in constants.r, read by HandleInsert in app.c). */
static OSErr SendInsert(short id, short unit, const char *image)
{
    AppleEvent event;
    OSErr      err = NewEvent(kPiscsiInsertEvent, &event);

    if (err != noErr)
        return err;
    err = AEPutParamPtr(&event, kPiscsiKeyID, typeShortInteger, &id,
                        sizeof(id));
    if (err == noErr)
        err = AEPutParamPtr(&event, kPiscsiKeyUnit, typeShortInteger,
                            &unit, sizeof(unit));
    if (err == noErr)
        err = AEPutParamPtr(&event, kPiscsiKeyImage, typeChar, image,
                            strlen(image));
    if (err != noErr) {
        AEDisposeDesc(&event);
        return err;
    }
    return SendEvent(&event);
}

/* ------------------------------------------------------------------ */
/* The selected device, kept across restarts                          */
/*
 * SBLoadPreferences and SBSavePreferences keep a module's settings as a
 * named resource in the Control Strip's own preferences file, shared by
 * all modules: no file of our own. The technote doesn't say whether
 * SBSavePreferences keeps the handle it is given, so the module keeps
 * its handle for as long as it runs and never disposes of it.
 */

/* At sdevInitModule: the saved selection, or NULL. */
static StripPrefsHandle LoadSelection(void)
{
    Handle           saved = NULL;
    StripPrefsHandle prefs;

    if (SBLoadPreferences(kPrefsName, &saved) != noErr || saved == NULL)
        return NULL;
    prefs = (StripPrefsHandle)NewHandleSys(sizeof(StripPrefs));
    if (prefs != NULL) {
        if (GetHandleSize(saved) >= (long)sizeof(StripPrefs))
            **prefs = *(StripPrefs *)*saved;
        else {
            DisposeHandle((Handle)prefs);
            prefs = NULL;
        }
    }
    DisposeHandle(saved);       /* a copy, ours to dispose of */
    return prefs;
}

/* The user chose the device id:unit. Returns true if it changed (it
   then needs saving). */
static Boolean SetSelection(StripStateHandle state, short id, short unit)
{
    StripPrefsHandle prefs = (**state).prefs;

    if (prefs == NULL) {
        prefs = (StripPrefsHandle)NewHandleSys(sizeof(StripPrefs));
        if (prefs == NULL)
            return false;
        (**state).prefs = prefs;
    } else if ((**prefs).id == id && (**prefs).unit == unit) {
        return false;
    }
    (**prefs).id = id;
    (**prefs).unit = unit;
    return true;
}

/* ------------------------------------------------------------------ */
/* The pop-up menu                                                     */

/* Add an item; returns its number. The text is set with SetMenuItemText,
   which takes it as it is: AppendMenu would treat characters such as
   ';' or '(' in an image's name as commands. A disabled item is a
   message, not a choice. */
static short AddItem(MenuHandle menu, ConstStr255Param text, Boolean enabled)
{
    short item;

    AppendMenu(menu, enabled ? (ConstStr255Param)"\px"
                             : (ConstStr255Param)"\p(x");
    item = CountMenuItems(menu);
    SetMenuItemText(menu, item, text);
    return item;
}

static short AddItemC(MenuHandle menu, const char *text, Boolean enabled)
{
    Str255 s;

    s[0] = 0;
    PCatC(s, text);
    return AddItem(menu, s, enabled);
}

static void AddSeparator(MenuHandle menu)
{
    AppendMenu(menu, (ConstStr255Param)"\p(-");
}

/* The device the images go into: the selected one if it is still
   there; otherwise the first empty one, or the first one. */
static short ChosenDevice(StripStateHandle state, const PiscsiLists *lists)
{
    StripPrefsHandle prefs = (**state).prefs;
    short            i;

    if (prefs != NULL) {
        i = FindDevice(lists, (**prefs).id, (**prefs).unit);
        if (i >= 0)
            return i;
    }
    for (i = 0; i < lists->deviceCount; i++)
        if (lists->devices[i].image == NULL)
            return i;
    return 0;
}

/* Show the menu and do what the user chose. Returns the sdevMouseClick
   result: sdevNeedToSave when the selected device changed. */
static long DoMouseClick(StripStateHandle state, const Rect *statusRect)
{
    PiscsiLists lists = { NULL, NULL, NULL, 0, NULL, 0 };
    MenuHandle  menu;
    OSErr       err;
    short       i, item, device = 0;
    short       firstImage = 0, imageItems = 0, reloadItem;
    const char *type = NULL;
    Str255      label;
    long        result = 0;

    /* Our menu goes into the front application's menu list for the time
       of the click: give up if that application uses the same ID. */
    if (GetMenuHandle(kStripMenuID) != NULL)
        return 0;
    menu = NewMenu(kStripMenuID, (ConstStr255Param)"\p");
    if (menu == NULL)
        return 0;

    /* The files are read on every click: they are small, and so always
       as fresh as the last Reload. */
    err = ReadPiscsiLists(&lists, true);
    if (err == fnfErr) {
        AddItemC(menu, "Choose Reload to get PiSCSI's devices.", false);
        AddSeparator(menu);
    } else if (err != noErr) {
        AddItemC(menu, "PiSCSI's device list could not be read.", false);
        AddSeparator(menu);
    } else if (lists.deviceCount == 0) {
        AddItemC(menu, "PiSCSI has no removable devices.", false);
        AddSeparator(menu);
    } else {
        /* The devices: items 1 to deviceCount; the same labels as in
           the application's Insert dialog. */
        device = ChosenDevice(state, &lists);
        for (i = 0; i < lists.deviceCount; i++) {
            DeviceLabel(&lists.devices[i], label);
            AddItem(menu, label, true);
        }
        SetItemMark(menu, device + 1, sdevMenuItemMark);
        AddSeparator(menu);

        /* The images of the chosen device's type, as in the dialog. */
        type = lists.devices[device].type;
        firstImage = CountMenuItems(menu) + 1;
        for (i = 0; i < lists.imageCount; i++) {
            if (strcmp(lists.images[i].type, type) != 0)
                continue;
            AddItemC(menu, lists.images[i].name, true);
            imageItems++;
        }
        if (imageItems == 0) {
            label[0] = 0;
            PCatC(label, "No ");
            PCatC(label, type);
            PCatC(label, " images.");
            AddItem(menu, label, false);
        }
        AddSeparator(menu);
    }
    reloadItem = AddItemC(menu, "Reload", true);

    /* SBTrackPopupMenu shows the menu next to the module's display and
       returns the chosen item (0: none). Like PopUpMenuSelect, it needs
       the menu in the menu list, as a hierarchical (-1) menu. */
    InsertMenu(menu, hierMenu);
    item = SBTrackPopupMenu(statusRect, menu);
    DeleteMenu(kStripMenuID);
    DisposeMenu(menu);

    if (item == reloadItem) {
        if (SendReload() != noErr)
            SysBeep(10);
    } else if (item >= 1 && item <= lists.deviceCount && type != NULL) {
        /* A device: it becomes the selected one. */
        if (SetSelection(state, lists.devices[item - 1].id,
                         lists.devices[item - 1].unit))
            result = 1L << sdevNeedToSave;
    } else if (imageItems > 0 && item >= firstImage &&
               item < firstImage + imageItems) {
        /* An image: find the (item - firstImage)th of the type. */
        short n = item - firstImage;

        for (i = 0; i < lists.imageCount; i++) {
            if (strcmp(lists.images[i].type, type) != 0)
                continue;
            if (n-- == 0)
                break;
        }
        if (SendInsert(lists.devices[device].id, lists.devices[device].unit,
                       lists.images[i].name) != noErr)
            SysBeep(10);
    }

    FreePiscsiLists(&lists);
    return result;
}

/* ------------------------------------------------------------------ */
/* Entry point: the Control Strip calls it with each message           */

pascal long StripMain(long message, long params, Rect *statusRect,
                      GrafPtr statusPort)
{
    StripStateHandle state = (StripStateHandle)params;
    long             result = 0;

    RETRO68_RELOCATE();

    switch (message) {
    case sdevInitModule: {
        /* Allocate the state and load the icon (only possible now: the
           module's resource file is open during this call only). A
           result >= 0 means success and comes back as "params". */
        Handle icon = NULL;

        state = (StripStateHandle)NewHandleSysClear(sizeof(StripState));
        if (state == NULL)
            return -1;                  /* don't install the module */
        if (SBGetDetachIconSuite(&icon, kStripIconID, svAllSmallData)
            != noErr)
            icon = NULL;
        (**state).icon = icon;
        (**state).prefs = LoadSelection();
        result = (long)state;
        break;
    }

    case sdevCloseModule:
        /* (**state).prefs is not disposed of: see LoadSelection. */
        if (state != NULL) {
            if ((**state).icon != NULL)
                DisposeIconSuite((**state).icon, true);
            DisposeHandle((Handle)state);
        }
        break;

    case sdevFeatures:
        /* We want clicks, and track them ourselves (the pop-up menu).
           Keep the code locked: Retro68's relocation patches the code
           where it is, so it shouldn't move between calls. */
        result = (1L << sdevWantMouseClicks) | (1L << sdevDontAutoTrack) |
                 (1L << sdevKeepModuleLocked);
        break;

    case sdevGetDisplayWidth:
        result = kDisplayWidth;
        break;

    case sdevDrawStatus:
        /* Draw the icon centered in our part of the strip. PlotIconSuite
           picks the member that suits the screen's depth. */
        if ((**state).icon != NULL) {
            GrafPtr savePort;

            GetPort(&savePort);
            SetPort(statusPort);
            PlotIconSuite(statusRect, kAlignAbsoluteCenter, kTransformNone,
                          (**state).icon);
            SetPort(savePort);
        }
        break;

    case sdevMouseClick:
        result = DoMouseClick(state, statusRect);
        break;

    case sdevSaveSettings:
        /* Asked for by sdevNeedToSave, when the Control Strip finds it a
           good time to write to disk. 0 = saved; an error makes the
           Control Strip ask again later. */
        if ((**state).prefs != NULL)
            result = SBSavePreferences(kPrefsName, (Handle)(**state).prefs);
        break;

    default:
        /* sdevPeriodicTickle, sdevShowBalloonHelp: nothing to do;
           0 = no requests, no error. */
        break;
    }
    return result;
}
