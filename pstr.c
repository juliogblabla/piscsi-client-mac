/*
 * pstr.c - see pstr.h.
 */
#include "pstr.h"
#include "constants.r"     /* kErrorAlertID */

#include <Memory.h>
#include <TextUtils.h>
#include <string.h>

void PCatC(Str255 dst, const char *src)
{
    while (*src && dst[0] < 255)
        dst[++dst[0]] = *src++;
}

void PCatP(Str255 dst, ConstStr255Param src)
{
    short i;
    for (i = 1; i <= src[0] && dst[0] < 255; i++)
        dst[++dst[0]] = src[i];
}

void PCatNum(Str255 dst, long n)
{
    Str255 s;
    NumToString(n, s);
    PCatP(dst, s);
}

void CCat(char *dst, long size, const char *src)
{
    long len = strlen(dst);

    while (*src && len < size - 1)
        dst[len++] = *src++;
    dst[len] = 0;
}

void CCatP(char *dst, long size, ConstStr255Param src)
{
    char s[256];

    CopyPascalStringToC(src, s);
    CCat(dst, size, s);
}

void CCatNum(char *dst, long size, long n)
{
    Str255 s;

    NumToString(n, s);
    CCatP(dst, size, s);
}

void SetLongItemText(DialogPtr dlg, short item, const char *text)
{
    short  type;
    Handle h;
    Rect   box;

    /* A static text item's handle simply holds its text (no length
       limit): replace it, and have the item redrawn on the next update
       event. (A hidden item's box is far off-screen: harmless.) */
    GetDialogItem(dlg, item, &type, &h, &box);
    PtrToXHand(text, h, strlen(text));
    SetPort(dlg);
    InvalRect(&box);
}

void ShowErrorAlert(const char *text)
{
    Str255 s;

    /* The alert shows "^0": at most 255 characters, the rest is cut. */
    s[0] = 0;
    PCatC(s, text);
    ParamText(s, NULL, NULL, NULL);
    StopAlert(kErrorAlertID, NULL);
}
