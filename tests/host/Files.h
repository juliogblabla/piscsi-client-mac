/* Host build of piscsi.c: FSWrite writes the file's lines to stdout. */
#ifndef FILES_STUB_H
#define FILES_STUB_H
#include <stdio.h>
#include "MacTypes.h"
static inline OSErr FSWrite(short ref, long *count, const void *buf)
{
    (void)ref;
    fwrite(buf, 1, *count, stdout);
    return noErr;
}
#endif
