/*
 * strip.c - the PiSCSI Control Strip module (prototype, ADR-0022).
 *
 * The Control Strip (System 7.5) is the row of small buttons at the
 * bottom of the screen. Each button is a "module": a code resource of
 * type 'sdev' in a file in the System Folder's "Control Strip Modules"
 * folder. The Control Strip loads it and calls its single entry point,
 * StripMain, with a message number saying what to do (Apple Technical
 * Note OS 06, "Control Strip Modules").
 *
 * This prototype shows PiSCSI's icon; clicking it shows a pop-up menu
 * with one item, Reload. Choosing it sends our Reload Apple event to the
 * PiSCSI application, starting the application first if needed. The
 * module never talks to the PiSCSI server itself: the application does
 * the networking (ADR-0007).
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
 *     the module's resource file is open, and "detached" from it.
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

#include "constants.r"     /* kAppCreator, event IDs, resource IDs */

/* Width of the module's display in the Control Strip: one small icon. */
#define kDisplayWidth   16

/* The module's state, kept in a handle (no globals in a code resource). */
typedef struct {
    Handle icon;            /* PiSCSI's small icon suite, or NULL */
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
    launch.launchControlFlags = launchContinue | launchNoFileFlags;
    launch.launchAppSpec = &app;
    launch.launchAppParameters = (AppParametersPtr)*params.dataHandle;
    err = LaunchApplication(&launch);

    AEDisposeDesc(&params);
    return err;
}

/* Send one of our events to the PiSCSI application. kAENoReply: the
   module doesn't wait for an answer (waiting would run events inside the
   module, which the Control Strip technote warns against).
   kAECanInteract + kAECanSwitchLayer: the application may come to the
   front to show its progress dialog. */
static OSErr SendToApplication(AEEventID eventID)
{
    OSType      creator = kAppCreator;
    AEAddressDesc target;
    AppleEvent  event, reply;
    OSErr       err;

    err = AECreateDesc(typeApplSignature, &creator, sizeof(creator),
                       &target);
    if (err != noErr)
        return err;
    err = AECreateAppleEvent(kPiscsiEventClass, eventID, &target,
                             kAutoGenerateReturnID, kAnyTransactionID,
                             &event);
    AEDisposeDesc(&target);
    if (err != noErr)
        return err;

    reply.descriptorType = typeNull;
    reply.dataHandle = NULL;
    err = AESend(&event, &reply,
                 kAENoReply | kAECanInteract | kAECanSwitchLayer,
                 kAENormalPriority, kAEDefaultTimeout, NULL, NULL);

    /* No process with our signature: PiSCSI isn't running. */
    if (err == procNotFound || err == connectionInvalid)
        err = LaunchWithEvent(&event);

    AEDisposeDesc(&event);
    AEDisposeDesc(&reply);
    return err;
}

/* ------------------------------------------------------------------ */
/* The pop-up menu                                                     */

static void DoMouseClick(const Rect *statusRect)
{
    MenuHandle menu;
    short      item;

    /* Our menu goes into the front application's menu list for the time
       of the click: give up if that application uses the same ID. */
    if (GetMenuHandle(kStripMenuID) != NULL)
        return;
    menu = NewMenu(kStripMenuID, (ConstStr255Param)"\p");
    if (menu == NULL)
        return;
    AppendMenu(menu, (ConstStr255Param)"\pReload");

    /* SBTrackPopupMenu shows the menu next to the module's display and
       returns the chosen item (0: none). Like PopUpMenuSelect, it needs
       the menu in the menu list, as a hierarchical (-1) menu. */
    InsertMenu(menu, hierMenu);
    item = SBTrackPopupMenu(statusRect, menu);
    DeleteMenu(kStripMenuID);
    DisposeMenu(menu);

    if (item == 1) {
        if (SendToApplication(kPiscsiReloadEvent) != noErr)
            SysBeep(10);
    }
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

        state = (StripStateHandle)NewHandleClear(sizeof(StripState));
        if (state == NULL)
            return -1;                  /* don't install the module */
        if (SBGetDetachIconSuite(&icon, kStripIconID, svAllSmallData)
            != noErr)
            icon = NULL;
        (**state).icon = icon;
        result = (long)state;
        break;
    }

    case sdevCloseModule:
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
        DoMouseClick(statusRect);
        break;

    default:
        /* sdevPeriodicTickle, sdevSaveSettings, sdevShowBalloonHelp:
           nothing to do; 0 = no requests, no error. */
        break;
    }
    return result;
}
