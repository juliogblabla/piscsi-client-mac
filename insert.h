/*
 * insert.h - File > Insert Image: the dialog that picks a removable
 * device and an image file. The request itself is made by fetch.c.
 */
#ifndef INSERT_H
#define INSERT_H

/* Show the dialog; on Insert (or Force Eject), make the request with a
   progress dialog, then reload. Errors are reported in alerts. */
void DoInsertImage(void);

#endif
