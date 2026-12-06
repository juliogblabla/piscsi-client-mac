/*
 * prefs.c - the "PiSCSI Prefs" file and other files in the
 * System Folder's Preferences folder.
 *
 * "PiSCSI Prefs" is plain text with classic Mac line endings (CR, '\r'):
 *     Hostname <hostname>
 *     Port <port>              (only if not the default port)
 *     Password <password>      (only if one is set)
 * Files are type 'TEXT' with PiSCSI's creator code, kAppCreator
 * (ADR-0020): the Finder shows them with PiSCSI's preferences icon, and
 * SimpleText (or any text editor) can still open them with File > Open,
 * which lists files by type only.
 */

#include "prefs.h"

#include <Folders.h>
#include <Memory.h>
#include <Script.h>
#include <string.h>

#include "constants.r"     /* kAppCreator, shared with app.r */

#define kPrefsFileName   ((ConstStr255Param)"\pPiSCSI Prefs")
#define kTextType        'TEXT'
#define kHostnameKey     "Hostname "
#define kPortKey         "Port "
#define kPasswordKey     "Password "
#define kPrefsMaxSize    1024

OSErr GetPrefsFolderFileSpec(ConstStr255Param name, Boolean createFolder,
                             FSSpec *spec)
{
    short vRefNum;
    long  dirID;
    OSErr err;

    err = FindFolder(kOnSystemDisk, kPreferencesFolderType,
                     createFolder ? kCreateFolder : kDontCreateFolder,
                     &vRefNum, &dirID);
    if (err != noErr)
        return err;

    return FSMakeFSSpec(vRefNum, dirID, name, spec);
}

OSErr CreateTextFile(const FSSpec *spec, short *refNum)
{
    OSErr err;

    err = FSpCreate(spec, kAppCreator, kTextType, smSystemScript);
    if (err == dupFNErr) {
        /* The file already exists. Earlier versions created it with
           SimpleText's creator ('ttxt'): give it ours, so the Finder shows
           our icon. The Finder info holds the type and creator; only a
           cosmetic change, so an error here is ignored. */
        FInfo info;

        if (FSpGetFInfo(spec, &info) == noErr &&
            (info.fdCreator != kAppCreator || info.fdType != kTextType)) {
            info.fdCreator = kAppCreator;
            info.fdType    = kTextType;
            FSpSetFInfo(spec, &info);
        }
    } else if (err != noErr) {
        return err;
    }

    err = FSpOpenDF(spec, fsRdWrPerm, refNum);
    if (err != noErr)
        return err;

    err = SetEOF(*refNum, 0);           /* discard any older contents */
    if (err != noErr)
        FSClose(*refNum);
    return err;
}

/* If the line starts with key, copy the rest of it into value (a Pascal
   string) and return true. */
static Boolean ParsePrefsLine(const char *line, long len,
                              const char *key, Str255 value)
{
    long keyLen = strlen(key);

    if (len < keyLen || memcmp(line, key, keyLen) != 0)
        return false;

    len -= keyLen;
    if (len > 255)
        len = 255;
    value[0] = (unsigned char)len;
    BlockMoveData(line + keyLen, value + 1, len);
    return true;
}

OSErr LoadPrefs(Str255 hostname, Str255 port, Str255 password)
{
    FSSpec spec;
    short  refNum;
    long   count;
    char   buf[kPrefsMaxSize];
    long   start, i;
    OSErr  err;

    hostname[0] = 0;
    port[0] = 0;
    password[0] = 0;

    err = GetPrefsFolderFileSpec(kPrefsFileName, false, &spec);
    if (err != noErr)
        return err;     /* includes fnfErr: no prefs file yet */
    err = FSpOpenDF(&spec, fsRdPerm, &refNum);
    if (err != noErr)
        return err;

    count = sizeof(buf);
    err = FSRead(refNum, &count, buf);
    FSClose(refNum);
    if (err != noErr && err != eofErr)  /* eofErr is expected for short files */
        return err;

    /* Split into lines; accept CR, LF or CRLF line endings. */
    start = 0;
    for (i = 0; i <= count; i++) {
        if (i == count || buf[i] == '\r' || buf[i] == '\n') {
            const char *line = buf + start;
            long        len  = i - start;

            if (!ParsePrefsLine(line, len, kHostnameKey, hostname) &&
                !ParsePrefsLine(line, len, kPortKey, port))
                ParsePrefsLine(line, len, kPasswordKey, password);
            start = i + 1;
        }
    }
    return noErr;
}

/* Append a C string, then a Pascal string and a CR, to buf. */
static long AppendPrefsLine(char *buf, long pos, const char *key,
                            ConstStr255Param value)
{
    long keyLen = strlen(key);

    BlockMoveData(key, buf + pos, keyLen);
    pos += keyLen;
    BlockMoveData(value + 1, buf + pos, value[0]);
    pos += value[0];
    buf[pos++] = '\r';
    return pos;
}

OSErr SavePrefs(ConstStr255Param hostname, ConstStr255Param port,
                ConstStr255Param password)
{
    FSSpec spec;
    short  refNum;
    char   buf[3 * (255 + 16)];
    long   count;
    OSErr  err;

    err = GetPrefsFolderFileSpec(kPrefsFileName, true, &spec);
    if (err != noErr && err != fnfErr)
        return err;

    err = CreateTextFile(&spec, &refNum);
    if (err != noErr)
        return err;

    count = 0;
    count = AppendPrefsLine(buf, count, kHostnameKey, hostname);
    if (port[0] != 0)       /* default port: no line */
        count = AppendPrefsLine(buf, count, kPortKey, port);
    if (password[0] != 0)   /* no password: no line */
        count = AppendPrefsLine(buf, count, kPasswordKey, password);

    err = FSWrite(refNum, &count, buf);
    FSClose(refNum);

    FlushVol(NULL, spec.vRefNum);       /* make sure it hits the disk */
    return err;
}

Boolean ParsePort(ConstStr255Param s, long *port)
{
    long  n = 0;
    short i;

    if (s[0] == 0 || s[0] > 5)
        return false;
    for (i = 1; i <= s[0]; i++) {
        if (s[i] < '0' || s[i] > '9')
            return false;
        n = n * 10 + (s[i] - '0');
    }
    if (n < 1 || n > 65535)
        return false;
    *port = n;
    return true;
}
