/*
 * lists.h - reading the device and image lists that Reload writes to the
 * Preferences folder ("PiSCSI Devices" and "PiSCSI Images", ADR-0007).
 *
 * Used by the application (insert.c) and by the Control Strip module
 * (strip.c), so it has no global variables and calls no library function
 * that might use one: a code resource can't have them (ADR-0022).
 */
#ifndef LISTS_H
#define LISTS_H

#include <MacTypes.h>

typedef struct {
    short       id, unit;
    const char *type;           /* e.g. "SCCD" */
    const char *image;          /* the inserted image, or NULL: no medium */
} DeviceRec;

typedef struct {
    const char *type;
    const char *name;
} ImageRec;

/* The two files' contents, split into records. The strings point into
   the files' text, kept in devData and imgData. */
typedef struct {
    Ptr         devData, imgData;
    DeviceRec  *devices;
    short       deviceCount;
    ImageRec   *images;
    short       imageCount;
} PiscsiLists;

/* Read "PiSCSI Devices" (and "PiSCSI Images" too, if withImages) into
   *lists, which must start zeroed. fnfErr: a file doesn't exist (no
   Reload yet). Free the lists with FreePiscsiLists, even after an
   error. */
OSErr ReadPiscsiLists(PiscsiLists *lists, Boolean withImages);
void  FreePiscsiLists(PiscsiLists *lists);

/* The index of the device id:unit in lists, or -1. */
short FindDevice(const PiscsiLists *lists, short id, short unit);

/* The label for a device, the same in the Insert dialog and the Control
   Strip: "6:0 SCCD", or "6:0 SCCD - name" (an en dash) with a medium. */
void DeviceLabel(const DeviceRec *d, Str255 label);

#endif
