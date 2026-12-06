/*
 * insert.c - File > Insert Image: pick a removable device and an image
 * file, then let fetch.c insert it and reload (ADR-0013, ADR-0023).
 *
 * The dialog shows what the last Reload wrote in "PiSCSI Devices" and
 * "PiSCSI Images" (read by lists.c). Those files may be out of date (the
 * Finder may have ejected a CD since), so Insert doesn't trust them:
 * InsertImage reloads first and looks at the device again. If it has a
 * medium, the Force Eject warning explains how to eject it safely, and
 * offers Force Eject anyway.
 *
 * Toolbox pieces used here
 * ------------------------
 *   - A pop-up menu *control* (the "Device:" menu): a 'CNTL' resource with
 *     the pop-up CDEF (procID popupMenuProc), placed in the dialog by a
 *     Control item. Its menu is filled in at run time.
 *   - The List Manager: a scrolling list of cells, drawn in a dialog
 *     user item. The Dialog Manager knows nothing about lists, so the
 *     filter procedure passes clicks and arrow keys to it, and the user
 *     item's draw procedure redraws it on update events.
 *   - HideDialogItem / ShowDialogItem to switch between the list and a
 *     message in the same place.
 */

#include "insert.h"
#include "fetch.h"
#include "lists.h"
#include "prefs.h"
#include "pstr.h"
#include "constants.r"     /* resource IDs, shared with app.r */

#include <ControlDefinitions.h>
#include <Controls.h>
#include <Dialogs.h>
#include <Lists.h>
#include <Memory.h>
#include <Menus.h>
#include <Sound.h>
#include <TextUtils.h>
#include <string.h>

#define kScrollBarWidth 15

/* Character codes of the keys the list handles. */
#define kUpArrowKey     0x1E
#define kDownArrowKey   0x1F

/* What the dialog shows in the list's place. */
typedef enum {
    kShowList,                  /* the matching images */
    kShowNoImages               /* a message: nothing to insert */
} ShowMode;

typedef struct {
    PiscsiLists lists;                  /* the files' contents */
    short       device;                 /* index of the chosen device */
    ShowMode    mode;
    ListHandle  list;
    Rect        listBox;                /* the user item: frame + list */
} InsertState;

static void FreeState(InsertState *st)
{
    FreePiscsiLists(&st->lists);
    DisposePtr((Ptr)st);
}

/* ------------------------------------------------------------------ */
/* Dialog helpers                                                      */

static Handle ItemHandle(DialogPtr dlg, short item)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, item, &type, &h, &box);
    return h;
}

/* The menu of the pop-up control. (GetControlPopupMenuHandle is the
   modern accessor, but it isn't there on 68K Macs: the menu is in the
   control's private data.) */
static MenuHandle PopupMenu(ControlHandle popup)
{
    PopupPrivateDataHandle data = (PopupPrivateDataHandle)(**popup).contrlData;
    return (**data).mHandle;
}

static void FillDeviceMenu(DialogPtr dlg, InsertState *st)
{
    ControlHandle popup = (ControlHandle)ItemHandle(dlg, kInsertDevice);
    MenuHandle    menu = PopupMenu(popup);
    Str255        label;
    short         i;

    while (CountMenuItems(menu) > 0)
        DeleteMenuItem(menu, 1);
    for (i = 0; i < st->lists.deviceCount; i++) {
        /* AppendMenu would interpret characters such as ';' or '(' in
           the text; SetMenuItemText takes it literally. */
        AppendMenu(menu, (ConstStr255Param)"\px");
        DeviceLabel(&st->lists.devices[i], label);
        SetMenuItemText(menu, i + 1, label);
    }
    SetControlMaximum(popup, st->lists.deviceCount);
    SetControlValue(popup, st->device + 1);
}

/* Enable or dim a button. */
static void EnableButton(DialogPtr dlg, short item, Boolean enable)
{
    HiliteControl((ControlHandle)ItemHandle(dlg, item), enable ? 0 : 255);
}

static Boolean ListHasSelection(InsertState *st)
{
    Cell cell = { 0, 0 };
    return LGetSelect(true, &cell, st->list);
}

/* Show the list (with its label) or the message in its place. */
static void ShowListOrMessage(DialogPtr dlg, InsertState *st, Boolean list)
{
    if (list) {
        HideDialogItem(dlg, kInsertMessage);
        ShowDialogItem(dlg, kInsertImageLabel);
        ShowDialogItem(dlg, kInsertList);
        ShowControl((**st->list).vScroll);
        LSetDrawingMode(true, st->list);
    } else {
        LSetDrawingMode(false, st->list);
        HideControl((**st->list).vScroll);
        HideDialogItem(dlg, kInsertList);
        HideDialogItem(dlg, kInsertImageLabel);
        ShowDialogItem(dlg, kInsertMessage);
    }
}

/* Update everything below the pop-up for the device st->device. */
static void ShowDevice(DialogPtr dlg, InsertState *st)
{
    const DeviceRec *d = &st->lists.devices[st->device];
    char             msg[300];
    Cell             cell;
    short            i, rows = 0;

    /* Force Eject only if the last Reload saw a medium in the device. */
    EnableButton(dlg, kInsertForceEject, d->image != NULL);

    /* Fill the list with the images of the device's type. Drawing is off
       meanwhile, so the list is drawn once, at the end. */
    LSetDrawingMode(false, st->list);
    LDelRow(0, 0, st->list);                    /* 0 rows: delete all */
    for (i = 0; i < st->lists.imageCount; i++) {
        const char *name = st->lists.images[i].name;

        if (strcmp(st->lists.images[i].type, d->type) != 0)
            continue;
        LAddRow(1, rows, st->list);
        cell.h = 0;
        cell.v = rows++;
        LSetCell(name, (short)strlen(name), cell, st->list);
    }
    EnableButton(dlg, kInsertOK, false);        /* until one is chosen */

    if (rows > 0) {
        st->mode = kShowList;
    } else {
        st->mode = kShowNoImages;
        msg[0] = 0;
        CCat(msg, sizeof(msg), "There are no ");
        CCat(msg, sizeof(msg), d->type);
        CCat(msg, sizeof(msg), " images in PiSCSI's image folder. (After adding "
                   "some, choose Reload from the File menu.)");
        SetLongItemText(dlg, kInsertMessage, msg);
    }

    ShowListOrMessage(dlg, st, st->mode == kShowList);
    if (st->mode == kShowList) {
        SetPort(dlg);
        InvalRect(&st->listBox);    /* redraw it all on the next update */
    }
}

/* ------------------------------------------------------------------ */
/* The Force Eject warning                                             */

/* Ask before ejecting the medium of d without the Mac. Returns true for
   Force Eject. Cancel is the default button, so Return, Esc and Cmd-.
   all cancel: forcing must be a deliberate click. */
static Boolean ConfirmForceEject(const DeviceRec *d)
{
    DialogPtr dlg;
    Str255    device, image;
    short     itemHit;

    device[0] = 0;
    PCatNum(device, d->id);
    PCatC(device, ":");
    PCatNum(device, d->unit);
    PCatC(device, " ");
    PCatC(device, d->type);
    image[0] = 0;
    PCatC(image, d->image);
    ParamText(device, image, NULL, NULL);

    dlg = GetNewDialog(kEjectDialogID, NULL, (WindowPtr)-1);
    if (dlg == NULL) {
        SysBeep(10);
        return false;
    }
    SetDialogDefaultItem(dlg, kEjectCancel);
    SetDialogCancelItem(dlg, kEjectCancel);
    ShowWindow(dlg);
    do {
        ModalDialog(NULL, &itemHit);
    } while (itemHit != kEjectCancel && itemHit != kEjectForce);
    DisposeDialog(dlg);
    return itemHit == kEjectForce;
}

/* ------------------------------------------------------------------ */
/* The list in the dialog                                              */

/* User item draw procedure: a frame and the list. */
static pascal void DrawList(DialogPtr dlg, short item)
{
    InsertState *st = (InsertState *)GetWRefCon(dlg);
    Rect         frame = st->listBox;

    (void)item;
    FrameRect(&frame);
    LUpdate(dlg->visRgn, st->list);
}

/* Up/down arrows: select the previous/next cell. */
static void ArrowKey(InsertState *st, char key)
{
    Cell  cell = { 0, 0 };
    short rows = (**st->list).dataBounds.bottom;
    short row;

    if (rows == 0)
        return;
    if (LGetSelect(true, &cell, st->list)) {
        row = cell.v + (key == kUpArrowKey ? -1 : 1);
        if (row < 0 || row >= rows)
            return;
        LSetSelect(false, cell, st->list);
    } else {
        row = (key == kUpArrowKey) ? rows - 1 : 0;
    }
    cell.h = 0;
    cell.v = row;
    LSetSelect(true, cell, st->list);
    LAutoScroll(st->list);
}

static pascal Boolean InsertFilter(DialogPtr dlg, EventRecord *event,
                                   short *itemHit)
{
    InsertState   *st = (InsertState *)GetWRefCon(dlg);
    ModalFilterUPP stdFilter;

    if (st->mode == kShowList) {
        if (event->what == mouseDown) {
            Point pt = event->where;

            SetPort(dlg);
            GlobalToLocal(&pt);
            if (PtInRect(pt, &st->listBox)) {
                /* LClick tracks the mouse (also in the scroll bar) and
                   returns true for a double click: that means Insert. */
                if (LClick(pt, event->modifiers, st->list) &&
                    ListHasSelection(st))
                    *itemHit = kInsertOK;
                else
                    *itemHit = kInsertList;
                return true;
            }
        } else if (event->what == keyDown || event->what == autoKey) {
            char key = (char)(event->message & charCodeMask);

            if ((key == kUpArrowKey || key == kDownArrowKey) &&
                !(event->modifiers & cmdKey)) {
                ArrowKey(st, key);
                *itemHit = kInsertList;
                return true;
            }
        }
    }

    /* The standard filter: Return/Enter press the default button,
       Esc/Cmd-. press Cancel. */
    if (GetStdFilterProc(&stdFilter) == noErr)
        return InvokeModalFilterUPP(dlg, event, itemHit, stdFilter);
    return false;
}

/* ------------------------------------------------------------------ */

/* Report an error reading the lists. */
static void ShowListsError(OSErr err)
{
    char s[100];

    if (err == fnfErr) {
        ShowErrorAlert("PiSCSI's devices and images haven't been loaded yet. "
               "Choose Reload from the File menu first.");
        return;
    }
    s[0] = 0;
    CCat(s, sizeof(s), "The device and image lists could not be read. "
                       "Error ");
    CCatNum(s, sizeof(s), err);
    CCat(s, sizeof(s), ".");
    ShowErrorAlert(s);
}

static OSErr ReadFiles(InsertState *st)
{
    OSErr err = ReadPiscsiLists(&st->lists, true);

    if (err != noErr) {
        ShowListsError(err);
    } else if (st->lists.deviceCount == 0) {
        ShowErrorAlert("PiSCSI has no removable devices (such as a CD-ROM drive). "
               "If you have added one, choose Reload from the File menu.");
        err = fnfErr;
    }
    return err;
}

void InsertImage(short id, short unit, ConstStr255Param image)
{
    PiscsiLists lists = { NULL, NULL, NULL, 0, NULL, 0 };
    OSErr       err;
    short       i;
    Boolean     insert = false, eject = false;

    /* The files may be out of date: get the devices as they are now. */
    if (!DoFetch())
        return;                 /* failed (alert shown) or stopped */

    err = ReadPiscsiLists(&lists, false);
    i = (err == noErr) ? FindDevice(&lists, id, unit) : -1;
    if (err != noErr) {
        ShowListsError(err);
    } else if (i < 0) {
        char s[120];

        s[0] = 0;
        CCat(s, sizeof(s), "PiSCSI has no removable device ");
        CCatNum(s, sizeof(s), id);
        CCat(s, sizeof(s), ":");
        CCatNum(s, sizeof(s), unit);
        CCat(s, sizeof(s), " any more. Choose Insert Image again.");
        ShowErrorAlert(s);
    } else if (lists.devices[i].image != NULL) {
        /* Full: the Mac may still be using the medium. */
        insert = eject = ConfirmForceEject(&lists.devices[i]);
    } else {
        insert = true;
    }
    FreePiscsiLists(&lists);

    if (eject)
        FetchEjectAndInsert(id, unit, image);
    else if (insert)
        FetchInsertImage(id, unit, image);
}

void DoInsertImage(void)
{
    static ModalFilterUPP filterUPP = NULL;
    static UserItemUPP    drawListUPP = NULL;
    InsertState *st;
    DialogPtr    dlg;
    short        itemHit, type, i;
    Handle       h;
    Rect         box, view;
    ListBounds   bounds = { 0, 0, 0, 1 };      /* 0 rows, 1 column */
    Point        cellSize = { 0, 0 };          /* default size */
    DeviceRec    chosen;
    Str255       image;

    if (filterUPP == NULL) {
        filterUPP   = NewModalFilterUPP(InsertFilter);
        drawListUPP = NewUserItemUPP(DrawList);
    }

    st = (InsertState *)NewPtrClear(sizeof(InsertState));
    if (st == NULL) {
        SysBeep(10);
        return;
    }
    if (ReadFiles(st) != noErr) {
        FreeState(st);
        return;
    }

    dlg = GetNewDialog(kInsertDialogID, NULL, (WindowPtr)-1);
    if (dlg == NULL) {
        FreeState(st);
        SysBeep(10);
        return;
    }
    SetWRefCon(dlg, (long)st);
    SetPort(dlg);

    /* The list goes inside the user item's frame, with the scroll bar on
       the right (the List Manager puts it just outside its view). */
    GetDialogItem(dlg, kInsertList, &type, &h, &box);
    SetDialogItem(dlg, kInsertList, type, (Handle)drawListUPP, &box);
    st->listBox = box;
    view = box;
    InsetRect(&view, 1, 1);
    view.right -= kScrollBarWidth;
    st->list = LNew(&view, &bounds, cellSize, 0, dlg,
                    true, false, false, true);
    if (st->list == NULL) {
        DisposeDialog(dlg);
        FreeState(st);
        SysBeep(10);
        return;
    }
    (**st->list).selFlags = lOnlyOne;      /* one image at a time */

    /* Start with the first device that has no medium. */
    st->device = 0;
    for (i = 0; i < st->lists.deviceCount; i++) {
        if (st->lists.devices[i].image == NULL) {
            st->device = i;
            break;
        }
    }
    FillDeviceMenu(dlg, st);
    ShowDevice(dlg, st);

    SetDialogDefaultItem(dlg, kInsertOK);
    SetDialogCancelItem(dlg, kInsertCancel);
    ShowWindow(dlg);
    LActivate(true, st->list);

    for (;;) {
        ModalDialog(filterUPP, &itemHit);

        if (itemHit == kInsertCancel)
            break;
        if (itemHit == kInsertDevice) {
            /* The pop-up has tracked the mouse; its value is the item
               chosen (1-based). */
            short value = GetControlValue((ControlHandle)ItemHandle(
                                              dlg, kInsertDevice));
            if (value - 1 != st->device) {
                st->device = value - 1;
                ShowDevice(dlg, st);
            }
        } else if (itemHit == kInsertList) {
            EnableButton(dlg, kInsertOK, ListHasSelection(st));
        } else if (itemHit == kInsertOK) {
            /* Return/Enter also come here: ignore them while the button
               is dimmed. */
            if (st->mode == kShowList && ListHasSelection(st))
                break;
        } else if (itemHit == kInsertForceEject) {
            break;                      /* only enabled with a medium */
        }
    }

    /* Remember the choice before the dialog goes away. */
    chosen = st->lists.devices[st->device];
    image[0] = 0;
    if (itemHit == kInsertOK && st->mode == kShowList) {
        Cell  cell = { 0, 0 };
        short len = 255;

        LGetSelect(true, &cell, st->list);
        LGetCell(image + 1, &len, cell, st->list);
        image[0] = (unsigned char)len;
    }

    LDispose(st->list);
    DisposeDialog(dlg);

    /* The warning uses the device's texts: ask before freeing them. */
    if (itemHit == kInsertForceEject && ConfirmForceEject(&chosen))
        FetchForceEject(chosen.id, chosen.unit);
    FreeState(st);

    if (itemHit == kInsertOK)
        InsertImage(chosen.id, chosen.unit, image);
}
