/*
 * lists.c - see lists.h.
 *
 * The files, as fetch.c writes them (one record per line, CR endings):
 *   "PiSCSI Devices"  "<id>:<lun> <type>[ <image>]"   (no image: empty)
 *   "PiSCSI Images"   "<type> <size> <ro|rw> <name>"
 * Each file is read into memory whole and split into lines *in place*:
 * each CR becomes a 0, so a line is a C string, and the records just
 * point into the buffer.
 *
 * This file is also linked into the Control Strip module, a code
 * resource: no global or static variables here, and no C library calls
 * that keep state (atoi, for instance, may use the C library's locale
 * data), only the plain string functions.
 */

#include "lists.h"
#include "prefs.h"
#include "pstr.h"

#include <Files.h>
#include <Memory.h>
#include <string.h>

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

/* The decimal number at the start of s (0 if none). */
static short ParseNumber(const char *s)
{
    short n = 0;

    while (*s >= '0' && *s <= '9')
        n = n * 10 + (*s++ - '0');
    return n;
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

static OSErr ReadDevices(PiscsiLists *lists)
{
    char **lines;
    short  count, i;
    OSErr  err = ReadLines((ConstStr255Param)"\pPiSCSI Devices",
                           &lists->devData, &lines, &count);

    if (err != noErr || count == 0)
        return err;
    lists->devices = (DeviceRec *)NewPtr(count * sizeof(DeviceRec));
    if (lists->devices == NULL) {
        DisposePtr((Ptr)lines);
        return memFullErr;
    }

    /* "<id>:<lun> <type>[ <image>]": the image is the rest of the line. */
    for (i = 0; i < count; i++) {
        char      *s = lines[i], *idLun, *colon;
        DeviceRec *d = &lists->devices[lists->deviceCount];

        idLun = NextField(&s);
        d->type = NextField(&s);
        if (idLun == NULL || d->type == NULL ||
            (colon = strchr(idLun, ':')) == NULL)
            continue;                           /* not a device line */
        d->id = ParseNumber(idLun);
        d->unit = ParseNumber(colon + 1);
        d->image = (*s != 0) ? s : NULL;
        lists->deviceCount++;
    }
    DisposePtr((Ptr)lines);
    return noErr;
}

static OSErr ReadImages(PiscsiLists *lists)
{
    char **lines;
    short  count, i;
    OSErr  err = ReadLines((ConstStr255Param)"\pPiSCSI Images",
                           &lists->imgData, &lines, &count);

    if (err != noErr || count == 0)
        return err;
    lists->images = (ImageRec *)NewPtr(count * sizeof(ImageRec));
    if (lists->images == NULL) {
        DisposePtr((Ptr)lines);
        return memFullErr;
    }

    /* "<type> <size> <ro|rw> <name>": the name is the rest of the line. */
    for (i = 0; i < count; i++) {
        char     *s = lines[i];
        ImageRec *im = &lists->images[lists->imageCount];

        im->type = NextField(&s);
        if (im->type == NULL || NextField(&s) == NULL ||
            NextField(&s) == NULL || *s == 0)
            continue;                           /* not an image line */
        im->name = s;
        lists->imageCount++;
    }
    DisposePtr((Ptr)lines);
    return noErr;
}

OSErr ReadPiscsiLists(PiscsiLists *lists, Boolean withImages)
{
    OSErr err = ReadDevices(lists);

    if (err == noErr && withImages)
        err = ReadImages(lists);
    return err;
}

void FreePiscsiLists(PiscsiLists *lists)
{
    if (lists->devData) DisposePtr(lists->devData);
    if (lists->imgData) DisposePtr(lists->imgData);
    if (lists->devices) DisposePtr((Ptr)lists->devices);
    if (lists->images)  DisposePtr((Ptr)lists->images);
    lists->devData = lists->imgData = NULL;
    lists->devices = NULL;
    lists->images = NULL;
    lists->deviceCount = lists->imageCount = 0;
}

short FindDevice(const PiscsiLists *lists, short id, short unit)
{
    short i;

    for (i = 0; i < lists->deviceCount; i++)
        if (lists->devices[i].id == id && lists->devices[i].unit == unit)
            return i;
    return -1;
}

void DeviceLabel(const DeviceRec *d, Str255 label)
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
