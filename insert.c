/*
 * insert.c - File > Insert Image: pick a removable device and an image
 * file, then let fetch.c insert it (or force-eject the medium) and reload.
 *
 * The dialog shows what the last Reload wrote:
 *   "PiSCSI Devices"  lines "<id>:<lun> <type>[ <image>]" (no image: empty)
 *   "PiSCSI Images"   lines "<type> <size> <ro|rw> <name>"
 * Both files are read into memory and split into lines *in place*: each
 * CR becomes a 0, so a line is a C string, and the records below just
 * point into the buffer.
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
#include <stdlib.h>
#include <string.h>

#define kScrollBarWidth 15

/* Character codes of the keys the list handles. */
#define kUpArrowKey     0x1E
#define kDownArrowKey   0x1F

typedef struct {
    short       id, unit;
    const char *type;           /* e.g. "SCCD" */
    const char *image;          /* the inserted image, or NULL: no medium */
} DeviceRec;

typedef struct {
    const char *type;
    const char *name;
} ImageRec;

/* What the dialog shows in the list's place. */
typedef enum {
    kShowList,                  /* the matching images */
    kShowNoImages,              /* a message: nothing to insert */
    kShowEject                  /* a message: eject first (Force Eject) */
} ShowMode;

typedef struct {
    Ptr         devData, imgData;       /* the files' contents */
    DeviceRec  *devices;
    short       deviceCount;
    ImageRec   *images;
    short       imageCount;

    short       device;                 /* index of the chosen device */
    ShowMode    mode;
    ListHandle  list;
    Rect        listBox;                /* the user item: frame + list */
} InsertState;

/* ------------------------------------------------------------------ */
/* Reading the files                                                   */

/* Read the whole file called name in the Preferences folder into a new
   Ptr, followed by a 0. */
static OSErr ReadWholeFile(ConstStr255Param name, Ptr *data, long *len)
{
    FSSpec spec;
    short  ref;
    OSErr  err;

    *data = NULL;
    err = GetPrefsFolderFileSpec(name, false, &spec);
    if (err != noErr)
        return err;
    err = FSpOpenDF(&spec, fsRdPerm, &ref);
    if (err != noErr)
        return err;

    err = GetEOF(ref, len);
    if (err == noErr) {
        *data = NewPtr(*len + 1);
        if (*data == NULL)
            err = memFullErr;
    }
    if (err == noErr)
        err = FSRead(ref, len, *data);
    FSClose(ref);

    if (err != noErr) {
        if (*data != NULL)
            DisposePtr(*data);
        *data = NULL;
        return err;
    }
    (*data)[*len] = 0;
    return noErr;
}

/* Cut the text into lines in place (CR and LF become 0) and return the
   number of lines; lines[] gets their starts if not NULL. Empty lines are
   skipped. */
static short SplitLines(char *text, long len, char **lines)
{
    short count = 0;
    long  i, start = 0;

    for (i = 0; i <= len; i++) {
        if (i == len || text[i] == '\r' || text[i] == '\n') {
            if (lines != NULL)
                text[i] = 0;
            if (i > start) {
                if (lines != NULL)
                    lines[count] = text + start;
                count++;
            }
            start = i + 1;
        }
    }
    return count;
}

/* Split off the first space-separated field of *s: returns it (0-ended)
   and moves *s to what follows, or NULL if there was nothing left. */
static char *NextField(char **s)
{
    char *field = *s;

    if (*field == 0)
        return NULL;
    while (**s != 0 && **s != ' ')
        (*s)++;
    if (**s == ' ')
        *(*s)++ = 0;
    return field;
}

/* Read a file and split it into lines: *lines is a new Ptr (NULL if the
   file is empty). */
static OSErr ReadLines(ConstStr255Param name, Ptr *data, char ***lines,
                       short *count)
{
    long  len;
    OSErr err = ReadWholeFile(name, data, &len);

    *lines = NULL;
    *count = 0;
    if (err != noErr)
        return err;
    *count = SplitLines(*data, len, NULL);      /* count only */
    if (*count == 0)
        return noErr;
    *lines = (char **)NewPtr(*count * sizeof(char *));
    if (*lines == NULL)
        return memFullErr;
    SplitLines(*data, len, *lines);
    return noErr;
}

static OSErr ReadDevices(InsertState *st)
{
    char **lines;
    short  count, i;
    OSErr  err = ReadLines((ConstStr255Param)"\pPiSCSI Devices",
                           &st->devData, &lines, &count);

    if (err != noErr || count == 0)
        return err;
    st->devices = (DeviceRec *)NewPtr(count * sizeof(DeviceRec));
    if (st->devices == NULL) {
        DisposePtr((Ptr)lines);
        return memFullErr;
    }

    /* "<id>:<lun> <type>[ <image>]": the image is the rest of the line. */
    for (i = 0; i < count; i++) {
        char      *s = lines[i], *idLun, *colon;
        DeviceRec *d = &st->devices[st->deviceCount];

        idLun = NextField(&s);
        d->type = NextField(&s);
        if (idLun == NULL || d->type == NULL ||
            (colon = strchr(idLun, ':')) == NULL)
            continue;                           /* not a device line */
        d->id = (short)atoi(idLun);
        d->unit = (short)atoi(colon + 1);
        d->image = (*s != 0) ? s : NULL;
        st->deviceCount++;
    }
    DisposePtr((Ptr)lines);
    return noErr;
}

static OSErr ReadImages(InsertState *st)
{
    char **lines;
    short  count, i;
    OSErr  err = ReadLines((ConstStr255Param)"\pPiSCSI Images",
                           &st->imgData, &lines, &count);

    if (err != noErr || count == 0)
        return err;
    st->images = (ImageRec *)NewPtr(count * sizeof(ImageRec));
    if (st->images == NULL) {
        DisposePtr((Ptr)lines);
        return memFullErr;
    }

    /* "<type> <size> <ro|rw> <name>": the name is the rest of the line. */
    for (i = 0; i < count; i++) {
        char     *s = lines[i];
        ImageRec *im = &st->images[st->imageCount];

        im->type = NextField(&s);
        if (im->type == NULL || NextField(&s) == NULL ||
            NextField(&s) == NULL || *s == 0)
            continue;                           /* not an image line */
        im->name = s;
        st->imageCount++;
    }
    DisposePtr((Ptr)lines);
    return noErr;
}

static void FreeState(InsertState *st)
{
    if (st->devData) DisposePtr(st->devData);
    if (st->imgData) DisposePtr(st->imgData);
    if (st->devices) DisposePtr((Ptr)st->devices);
    if (st->images)  DisposePtr((Ptr)st->images);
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

/* "6:0 SCCD", or "6:0 SCCD - name" when it has a medium. */
static void DeviceLabel(const DeviceRec *d, Str255 label)
{
    label[0] = 0;
    PCatNum(label, d->id);
    PCatC(label, ":");
    PCatNum(label, d->unit);
    PCatC(label, " ");
    PCatC(label, d->type);
    if (d->image != NULL) {
        PCatC(label, " \xD0 ");    /* en dash in MacRoman */
        PCatC(label, d->image);
    }
}

static void FillDeviceMenu(DialogPtr dlg, InsertState *st)
{
    ControlHandle popup = (ControlHandle)ItemHandle(dlg, kInsertDevice);
    MenuHandle    menu = PopupMenu(popup);
    Str255        label;
    short         i;

    while (CountMenuItems(menu) > 0)
        DeleteMenuItem(menu, 1);
    for (i = 0; i < st->deviceCount; i++) {
        /* AppendMenu would interpret characters such as ';' or '(' in
           the text; SetMenuItemText takes it literally. */
        AppendMenu(menu, (ConstStr255Param)"\px");
        DeviceLabel(&st->devices[i], label);
        SetMenuItemText(menu, i + 1, label);
    }
    SetControlMaximum(popup, st->deviceCount);
    SetControlValue(popup, st->device + 1);
}

/* Enable or dim the default button. */
static void EnableButton(DialogPtr dlg, Boolean enable)
{
    HiliteControl((ControlHandle)ItemHandle(dlg, kInsertOK),
                  enable ? 0 : 255);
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
    const DeviceRec *d = &st->devices[st->device];
    ControlHandle    button = (ControlHandle)ItemHandle(dlg, kInsertOK);
    char             msg[700];      /* the text, plus a name of up to 255 */
    Cell             cell;
    short            i, rows = 0;

    msg[0] = 0;
    if (d->image != NULL) {
        /* A medium is inserted: it must go first. Ejecting it from the
           Mac is the safe way (the Mac unmounts it, then asks PiSCSI to
           eject). Force Eject asks PiSCSI directly; the Mac isn't asked
           even if it has locked the drive. */
        st->mode = kShowEject;
        CCatNum(msg, sizeof(msg), d->id);
        CCat(msg, sizeof(msg), ":");
        CCatNum(msg, sizeof(msg), d->unit);
        CCat(msg, sizeof(msg), " contains \xD2");
        CCat(msg, sizeof(msg), d->image);
        CCat(msg, sizeof(msg), "\xD3. To insert another image, first eject this one: "
                   "click Cancel, drag its icon to the Trash, and choose "
                   "Insert Image again.\r\rForce Eject removes it without "
                   "asking the Mac. Use it only if the disk is not in use.");
        SetControlTitle(button, (ConstStr255Param)"\pForce Eject");
        EnableButton(dlg, true);
    } else {
        /* Fill the list with the images of the device's type. Drawing is
           off meanwhile, so the list is drawn once, at the end. */
        SetControlTitle(button, (ConstStr255Param)"\pInsert");
        LSetDrawingMode(false, st->list);
        LDelRow(0, 0, st->list);                /* 0 rows: delete all */
        for (i = 0; i < st->imageCount; i++) {
            const char *name = st->images[i].name;

            if (strcmp(st->images[i].type, d->type) != 0)
                continue;
            LAddRow(1, rows, st->list);
            cell.h = 0;
            cell.v = rows++;
            LSetCell(name, (short)strlen(name), cell, st->list);
        }

        if (rows > 0) {
            st->mode = kShowList;
            EnableButton(dlg, false);           /* until one is chosen */
        } else {
            st->mode = kShowNoImages;
            CCat(msg, sizeof(msg), "There are no ");
            CCat(msg, sizeof(msg), d->type);
            CCat(msg, sizeof(msg), " images in PiSCSI's image folder. (After adding "
                       "some, choose Reload from the File menu.)");
            EnableButton(dlg, false);
        }
    }

    if (msg[0] != 0)
        SetLongItemText(dlg, kInsertMessage, msg);
    ShowListOrMessage(dlg, st, st->mode == kShowList);
    if (st->mode == kShowList) {
        SetPort(dlg);
        InvalRect(&st->listBox);    /* redraw it all on the next update */
    }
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

static OSErr ReadFiles(InsertState *st)
{
    OSErr err = ReadDevices(st);

    if (err == noErr)
        err = ReadImages(st);
    if (err == fnfErr) {
        ShowErrorAlert("PiSCSI's devices and images haven't been loaded yet. "
               "Choose Reload from the File menu first.");
    } else if (err != noErr) {
        char s[100];

        s[0] = 0;
        CCat(s, sizeof(s), "The device and image lists could not be read. "
                           "Error ");
        CCatNum(s, sizeof(s), err);
        CCat(s, sizeof(s), ".");
        ShowErrorAlert(s);
    } else if (st->deviceCount == 0) {
        ShowErrorAlert("PiSCSI has no removable devices (such as a CD-ROM drive). "
               "If you have added one, choose Reload from the File menu.");
        err = fnfErr;
    }
    return err;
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
    for (i = 0; i < st->deviceCount; i++) {
        if (st->devices[i].image == NULL) {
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
            EnableButton(dlg, ListHasSelection(st));
        } else if (itemHit == kInsertOK) {
            /* Return/Enter also come here: ignore them while the button
               is dimmed. */
            if (st->mode == kShowEject ||
                (st->mode == kShowList && ListHasSelection(st)))
                break;
        }
    }

    /* Remember the choice before the dialog and files go away. */
    chosen = st->devices[st->device];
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
    FreeState(st);

    if (itemHit == kInsertOK) {
        if (image[0] != 0)
            FetchInsertImage(chosen.id, chosen.unit, image);
        else
            FetchForceEject(chosen.id, chosen.unit);
    }
}
