/*
 * fetch.h - requests to the PiSCSI server, with Open Transport and a
 * progress dialog. File > Reload gets the removable devices and the image
 * files into "PiSCSI Devices" and "PiSCSI Images" in the Preferences
 * folder.
 */
#ifndef FETCH_H
#define FETCH_H

#include <MacTypes.h>

/* Run the fetch with a progress dialog. Errors are reported in an alert.
   Returns true if it completed, false if it failed or was stopped. */
Boolean DoFetch(void);

/* Insert the image file into the removable device id:unit, then reload
   (as DoFetch). The server must know the file (a name from "PiSCSI
   Images"), and the device must have no medium. */
void FetchInsertImage(short id, short unit, ConstStr255Param file);

/* Eject the medium of the removable device id:unit, then reload. The
   server ejects even if the Mac has locked the medium: the Mac isn't
   asked. */
void FetchForceEject(short id, short unit);

/* Force-eject the medium of id:unit, insert the image file, then
   reload: all with one progress dialog. */
void FetchEjectAndInsert(short id, short unit, ConstStr255Param file);

/* Call once before quitting: shuts Open Transport down if it was used. */
void FetchShutdown(void);

#endif
