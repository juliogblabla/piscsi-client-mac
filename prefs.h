/*
 * prefs.h - files in the System Folder's Preferences folder.
 */
#ifndef PREFS_H
#define PREFS_H

#include <Files.h>

/* Find a file called 'name' in the Preferences folder. Returns noErr, or
   fnfErr if the file doesn't exist yet (the FSSpec is still valid for
   creating it); anything else is a real error. With createFolder, the
   Preferences folder itself is created if missing. */
OSErr GetPrefsFolderFileSpec(ConstStr255Param name, Boolean createFolder,
                             FSSpec *spec);

/* Create (if needed) a 'TEXT' file with PiSCSI's creator (an existing
   file gets that type and creator too), open its data fork for writing
   and truncate it to zero length. Close it with FSClose. */
OSErr CreateTextFile(const FSSpec *spec, short *refNum);

/* Read "PiSCSI Prefs" into hostname/port/password (empty strings if a
   value is missing). Returns noErr, fnfErr if the file doesn't exist, or
   another File Manager error. */
OSErr LoadPrefs(Str255 hostname, Str255 port, Str255 password);

/* Write hostname/port/password to "PiSCSI Prefs", creating it if needed.
   An empty port (= the default port) or password is left out of the
   file. */
OSErr SavePrefs(ConstStr255Param hostname, ConstStr255Param port,
                ConstStr255Param password);

/* If s is a port number from 1 to 65535 (digits only), store it in *port
   and return true. */
Boolean ParsePort(ConstStr255Param s, long *port);

#endif
