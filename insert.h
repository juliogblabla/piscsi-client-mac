/*
 * insert.h - File > Insert Image: the dialog that picks a removable
 * device and an image file, and inserting an image after checking that
 * the device is empty (ADR-0023). The requests are made by fetch.c.
 */
#ifndef INSERT_H
#define INSERT_H

#include <MacTypes.h>

/* Show the dialog; on Insert, InsertImage; on Force Eject, the warning,
   then the eject with a progress dialog. Errors are reported in
   alerts. */
void DoInsertImage(void);

/* Insert the image file into the device id:unit: reload first to see
   whether the device has a medium now; if it has, show the Force Eject
   warning, and eject it first only if the user chooses Force Eject. Used
   by the dialog and by the Control Strip module's Insert event. */
void InsertImage(short id, short unit, ConstStr255Param image);

#endif
