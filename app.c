/*
 * PiSCSI (piscsi-client-mac) - a classic Macintosh client for PiSCSI.
 *
 * Demonstrates:
 *   - Toolbox initialization
 *   - Building a menu bar from 'MBAR'/'MENU' resources
 *   - The Apple menu (About item + desk accessories)
 *   - A main event loop with WaitNextEvent
 *   - Showing an alert (About box) and a modal dialog (Preferences)
 *   - Reading/writing a text file in the Preferences folder (prefs.c)
 *   - Protobuf requests to a PiSCSI server over Open Transport, with a
 *     progress dialog (fetch.c, piscsi.c)
 *   - A dialog with a pop-up menu and a List Manager list (insert.c)
 *   - Apple events: the four required ones, and our own Reload and
 *     Insert events, sent by the Control Strip module (strip.c)
 *
 * Resources live in app.r.
 */

#include <Quickdraw.h>
#include <Fonts.h>
#include <Windows.h>
#include <Menus.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Events.h>
#include <ToolUtils.h>
#include <Devices.h>
#include <Memory.h>
#include <Sound.h>
#include <Resources.h>
#include <Icons.h>
#include <AppleEvents.h>
#include <Processes.h>

#include "prefs.h"
#include "pstr.h"
#include "constants.r"     /* resource IDs, shared with app.r */
#include "fetch.h"
#include "insert.h"

static Boolean gQuit = false;

/* ------------------------------------------------------------------ */

static void InitToolbox(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
}

static void SetUpMenus(void)
{
    Handle     menuBar = GetNewMBar(kMenuBarID);
    MenuHandle appleMenu;

    SetMenuBar(menuBar);
    DisposeHandle(menuBar);

    /* Fill the Apple menu with the installed desk accessories /
       Apple Menu Items folder contents. */
    appleMenu = GetMenuHandle(kAppleMenuID);
    AppendResMenu(appleMenu, 'DRVR');

    DrawMenuBar();
}

/* ------------------------------------------------------------------ */
/* Dialog item text helpers                                            */

static void SetItemText(DialogPtr dlg, short item, ConstStr255Param text)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, item, &type, &h, &box);
    SetDialogItemText(h, text);
}

static void GetItemText(DialogPtr dlg, short item, Str255 text)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, item, &type, &h, &box);
    GetDialogItemText(h, text);
}

/* ------------------------------------------------------------------ */

/* User item procedure for the About box: draws the application icon.
   PlotIconID (System 7's Icon Utilities) looks up the icon family with
   that resource ID ('ICN#', 'icl4', 'icl8' and the small 'ics' ones) and
   draws the member that best suits the rectangle's size and the screen's
   depth: 'icl8' with 256 colors or more, 'icl4' with 16, 'ICN#' in black
   and white. It uses the family's mask, so the dialog's white background
   shows around the icon, as in the Finder. */
static pascal void DrawAppIcon(DialogPtr dlg, short item)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, item, &type, &h, &box);
    PlotIconID(&box, kAlignNone, kTransformNone, kAppIconID);
}

static void DoAbout(void)
{
    static UserItemUPP drawIconUPP = NULL;
    VersRecHndl vers;
    Str255      longVersion;
    DialogPtr   dlg;
    short       itemHit, type;
    Handle      h;
    Rect        box;

    /* The version line comes from the 'vers' 1 resource (see version.r). Its
       long version string is packed right after the short one, so it
       starts after shortVersion's length byte and characters. */
    longVersion[0] = 0;
    vers = (VersRecHndl)GetResource('vers', 1);
    if (vers != NULL) {
        unsigned char *s = (**vers).shortVersion;
        unsigned char *l = s + s[0] + 1;

        BlockMoveData(l, longVersion, l[0] + 1);
        ReleaseResource((Handle)vers);
    }
    ParamText(longVersion, NULL, NULL, NULL);

    dlg = GetNewDialog(kAboutDialogID, NULL, (WindowPtr)-1);
    if (dlg == NULL)
        return;

    /* A user item is an empty rectangle in the 'DITL'; the Dialog Manager
       calls the procedure stored in its handle field whenever the item
       needs drawing. Store DrawAppIcon there, keeping the item's type and
       rectangle from the resource. */
    if (drawIconUPP == NULL)
        drawIconUPP = NewUserItemUPP(DrawAppIcon);
    GetDialogItem(dlg, kAboutIcon, &type, &h, &box);
    SetDialogItem(dlg, kAboutIcon, type, (Handle)drawIconUPP, &box);

    /* Like an alert: OK is the default button (outlined; Return and
       Enter), and Esc or Cmd-. close the box too. */
    SetDialogDefaultItem(dlg, kAboutOK);
    SetDialogCancelItem(dlg, kAboutOK);
    ShowWindow(dlg);

    do {
        ModalDialog(NULL, &itemHit);
    } while (itemHit != kAboutOK);

    DisposeDialog(dlg);
}

/* Turn the port radio buttons on/off: one of them is always on. */
static void SetPortChoice(DialogPtr dlg, Boolean custom)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, kPrefsPortDefault, &type, &h, &box);
    SetControlValue((ControlHandle)h, custom ? 0 : 1);
    GetDialogItem(dlg, kPrefsPortCustom, &type, &h, &box);
    SetControlValue((ControlHandle)h, custom ? 1 : 0);
}

static void DoPreferences(void)
{
    DialogPtr dlg;
    short     itemHit = 0;
    Str255    hostname, port, password;
    Boolean   customPort;
    long      portNum;

    dlg = GetNewDialog(kPrefsDialogID, NULL, (WindowPtr)-1);
    if (dlg == NULL)
        return;

    /* Fill the fields from the prefs file (empty if it doesn't exist).
       No port in the file means the default port. The dialog is still
       invisible here, so nothing flickers. */
    LoadPrefs(hostname, port, password);
    customPort = (port[0] != 0);
    SetItemText(dlg, kPrefsHostField, hostname);
    SetItemText(dlg, kPrefsPortField, port);
    SetItemText(dlg, kPrefsPasswordField, password);
    SetPortChoice(dlg, customPort);

    /* System 7 Dialog Manager conveniences:
       - outline the default button and map Return/Enter to it
       - map Esc / Cmd-. to Cancel
       - show the I-beam cursor over edit fields */
    SetDialogDefaultItem(dlg, kPrefsSave);
    SetDialogCancelItem(dlg, kPrefsCancel);
    SetDialogTracksCursor(dlg, true);

    /* Put the insertion point in the Hostname field. */
    SelectDialogItemText(dlg, kPrefsHostField, 0, 32767);

    ShowWindow(dlg);

    for (;;) {
        ModalDialog(NULL, &itemHit);

        if (itemHit == kPrefsCancel)
            break;

        if (itemHit == kPrefsPortDefault) {
            customPort = false;
            SetPortChoice(dlg, customPort);
        } else if (itemHit == kPrefsPortCustom) {
            customPort = true;
            SetPortChoice(dlg, customPort);
            /* Ready to type the number. */
            SelectDialogItemText(dlg, kPrefsPortField, 0, 32767);
        } else if (itemHit == kPrefsPortField) {
            /* ModalDialog returns an edit field's item number when it is
               clicked or typed into: using the field means Custom. */
            if (!customPort) {
                customPort = true;
                SetPortChoice(dlg, customPort);
            }
        } else if (itemHit == kPrefsSave) {
            /* With Custom, the port must be valid before saving. */
            GetItemText(dlg, kPrefsPortField, port);
            if (customPort && !ParsePort(port, &portNum)) {
                ShowErrorAlert("The custom port must be a number "
                               "from 1 to 65535.");
                SelectDialogItemText(dlg, kPrefsPortField, 0, 32767);
                continue;   /* keep the dialog open */
            }
            break;
        }
    }

    if (itemHit == kPrefsSave) {
        GetItemText(dlg, kPrefsHostField, hostname);
        GetItemText(dlg, kPrefsPasswordField, password);
        if (!customPort)
            port[0] = 0;    /* default port: not stored in the file */
        if (SavePrefs(hostname, port, password) != noErr)
            SysBeep(10);    /* minimal error feedback */
    }

    DisposeDialog(dlg);
}

/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Apple events (ADR-0022)                                             */
/*
 * An Apple event is a message from another program (or the system) to
 * this application. Since 'SIZE' says isHighLevelEventAware, the system
 * sends them as kHighLevelEvent events, and AEProcessAppleEvent calls
 * the handler installed for the event's class and ID. A System 7
 * application that accepts them must handle the four "required" events:
 * open application, open documents, print documents and quit.
 */

/* Open application: sent when the app is launched without documents. */
static pascal OSErr HandleOpenApp(const AppleEvent *event, AppleEvent *reply,
                                  long refCon)
{
    (void)event; (void)reply; (void)refCon;
    return noErr;
}

/* Open documents: sent when the user double-clicks one of our files (the
   text files in the Preferences folder have our creator, ADR-0020).
   There is nothing to open them in; accept and ignore them. */
static pascal OSErr HandleOpenDocs(const AppleEvent *event, AppleEvent *reply,
                                   long refCon)
{
    (void)event; (void)reply; (void)refCon;
    return noErr;
}

/* Print documents: not supported. */
static pascal OSErr HandlePrintDocs(const AppleEvent *event, AppleEvent *reply,
                                    long refCon)
{
    (void)event; (void)reply; (void)refCon;
    return errAEEventNotHandled;
}

/* Quit: sent at shutdown or restart, among others. */
static pascal OSErr HandleQuit(const AppleEvent *event, AppleEvent *reply,
                               long refCon)
{
    (void)event; (void)reply; (void)refCon;
    gQuit = true;
    return noErr;
}

/* Our events come from the Control Strip module when the user chooses
 * an item in its menu. They need dialogs (progress, warnings), and a
 * background application must not show windows: PiSCSI has to be in
 * front first.
 *
 * AEInteractWithUser, the usual way, brings a background application
 * straight to the front only if the sender waits for the reply
 * (kAEWaitReply with kAECanSwitchLayer; Inside Macintosh:
 * Interapplication Communication, "Interacting With the User"). The
 * module can't wait (ADR-0022), so AEInteractWithUser would only post a
 * notification (the blinking icon in the Application menu) and wait
 * for the user to switch.
 *
 * So the handlers just record the request and ask the Process Manager
 * to bring PiSCSI to the front (SetFrontProcess). The switch happens
 * when the front application next calls WaitNextEvent; the event loop
 * runs the request once PiSCSI is in front (RunPendingRequest), then
 * gives the front back to the application that had it, so the user
 * stays where they were.
 */
typedef enum {
    kRequestNone,
    kRequestReload,
    kRequestInsert
} RequestKind;

static struct {
    RequestKind         kind;
    short               id, unit;       /* Insert: the device... */
    Str255              image;          /* ...and the image */
    ProcessSerialNumber previous;       /* in front when it came */
} gRequest;

static Boolean IsMe(const ProcessSerialNumber *psn)
{
    ProcessSerialNumber me;
    Boolean             same;

    GetCurrentProcess(&me);
    return SameProcess(psn, &me, &same) == noErr && same;
}

/* Remember which application is in front, and come to the front. */
static void RequestFront(void)
{
    ProcessSerialNumber me;

    GetFrontProcess(&gRequest.previous);
    if (!IsMe(&gRequest.previous)) {
        GetCurrentProcess(&me);
        SetFrontProcess(&me);
    }
}

/* Called by the event loop after each event: run the request, if there
   is one and PiSCSI is in front. */
static void RunPendingRequest(void)
{
    ProcessSerialNumber front;
    RequestKind         kind = gRequest.kind;

    if (kind == kRequestNone)
        return;
    if (GetFrontProcess(&front) != noErr || !IsMe(&front))
        return;                         /* not yet: try again later */

    gRequest.kind = kRequestNone;
    if (kind == kRequestReload)
        (void)DoFetch();
    else
        InsertImage(gRequest.id, gRequest.unit, gRequest.image);

    if (!IsMe(&gRequest.previous))
        SetFrontProcess(&gRequest.previous);
}

/* Reload: as File > Reload. */
static pascal OSErr HandleReload(const AppleEvent *event, AppleEvent *reply,
                                 long refCon)
{
    (void)event; (void)reply; (void)refCon;
    gRequest.kind = kRequestReload;
    RequestFront();
    return noErr;
}

/* Insert: the device (SCSI ID and LUN) and the image's name are the
   event's parameters, chosen in the module's menu. As the Insert
   button: reload, check that the device is empty, then insert. */
static pascal OSErr HandleInsert(const AppleEvent *event, AppleEvent *reply,
                                 long refCon)
{
    short    id, unit;
    Str255   image;
    DescType type;
    Size     size;
    OSErr    err;

    (void)reply; (void)refCon;
    err = AEGetParamPtr(event, kPiscsiKeyID, typeShortInteger, &type,
                        &id, sizeof(id), &size);
    if (err == noErr)
        err = AEGetParamPtr(event, kPiscsiKeyUnit, typeShortInteger, &type,
                            &unit, sizeof(unit), &size);
    if (err == noErr)
        err = AEGetParamPtr(event, kPiscsiKeyImage, typeChar, &type,
                            image + 1, 255, &size);
    if (err != noErr)
        return err;
    image[0] = (unsigned char)(size > 255 ? 255 : size);

    gRequest.kind = kRequestInsert;
    gRequest.id = id;
    gRequest.unit = unit;
    BlockMoveData(image, gRequest.image, image[0] + 1);
    RequestFront();
    return noErr;
}

static void InstallAppleEventHandlers(void)
{
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                          NewAEEventHandlerUPP(HandleOpenApp), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                          NewAEEventHandlerUPP(HandleOpenDocs), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,
                          NewAEEventHandlerUPP(HandlePrintDocs), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                          NewAEEventHandlerUPP(HandleQuit), 0, false);
    AEInstallEventHandler(kPiscsiEventClass, kPiscsiReloadEvent,
                          NewAEEventHandlerUPP(HandleReload), 0, false);
    AEInstallEventHandler(kPiscsiEventClass, kPiscsiInsertEvent,
                          NewAEEventHandlerUPP(HandleInsert), 0, false);
}

static void DoMenuCommand(long menuResult)
{
    short menuID = HiWord(menuResult);
    short item   = LoWord(menuResult);

    switch (menuID) {
    case kAppleMenuID:
        if (item == kAppleAbout) {
            DoAbout();
        } else {
            /* Open the chosen desk accessory. */
            Str255 daName;
            GetMenuItemText(GetMenuHandle(kAppleMenuID), item, daName);
            OpenDeskAcc(daName);
        }
        break;

    case kFileMenuID:
        if (item == kFilePrefs)
            DoPreferences();
        else if (item == kFileReload)
            (void)DoFetch();
        else if (item == kFileInsert)
            DoInsertImage();
        else if (item == kFileQuit)
            gQuit = true;
        break;
    }

    HiliteMenu(0);  /* un-highlight the menu title */
}

static void DoMouseDown(EventRecord *event)
{
    WindowPtr window;
    short     part = FindWindow(event->where, &window);

    switch (part) {
    case inMenuBar:
        DoMenuCommand(MenuSelect(event->where));
        break;
    case inSysWindow:
        /* A click in a desk accessory window. */
        SystemClick(event, window);
        break;
    }
}

static void EventLoop(void)
{
    EventRecord event;

    while (!gQuit) {
        /* A request from the Control Strip module waits here until
           PiSCSI is in front (see RunPendingRequest). */
        RunPendingRequest();
        if (!WaitNextEvent(everyEvent, &event, 30, NULL))
            continue;   /* null event: nothing to do */

        switch (event.what) {
        case mouseDown:
            DoMouseDown(&event);
            break;

        case keyDown:
        case autoKey:
            if (event.modifiers & cmdKey)
                DoMenuCommand(MenuKey((char)(event.message & charCodeMask)));
            break;

        case kHighLevelEvent:
            /* An Apple event: calls the matching handler above. Only
               here, in the main loop, never inside a dialog: ModalDialog
               leaves high-level events in the queue, so a request from
               the Control Strip waits until any dialog is closed. */
            AEProcessAppleEvent(&event);
            break;
        }
    }
}

int main(void)
{
    InitToolbox();
    InstallAppleEventHandlers();
    SetUpMenus();
    EventLoop();
    FetchShutdown();
    return 0;
}
