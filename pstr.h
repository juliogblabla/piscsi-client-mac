/*
 * pstr.h - building texts: appending to Pascal strings (Str255, at most
 * 255 characters) and to longer C strings, and showing long texts in
 * dialogs.
 *
 * Pascal strings are what most Toolbox calls take, but 255 characters is
 * not much for a message: a long message is built as a C string and given
 * to the Toolbox with SetLongItemText or ShowErrorAlert.
 */
#ifndef PSTR_H
#define PSTR_H

#include <MacTypes.h>
#include <Dialogs.h>

/* Append to a Pascal string; whatever doesn't fit is dropped. */
void PCatC(Str255 dst, const char *src);           /* a C string */
void PCatP(Str255 dst, ConstStr255Param src);      /* a Pascal string */
void PCatNum(Str255 dst, long n);                  /* a number */

/* Append to the C string dst, a buffer of size bytes; whatever doesn't
   fit is dropped. */
void CCat(char *dst, long size, const char *src);
void CCatP(char *dst, long size, ConstStr255Param src);
void CCatNum(char *dst, long size, long n);

/* Set the text of a static text item to a C string of any length.
   (SetDialogItemText only takes up to 255 characters.) */
void SetLongItemText(DialogPtr dlg, short item, const char *text);

/* Show text in the error alert (kErrorAlertID). Only the first 255
   characters are shown. */
void ShowErrorAlert(const char *text);

#endif
