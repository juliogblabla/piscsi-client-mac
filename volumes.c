/*
 * volumes.c - the list of mounted volumes on SCSI devices (ADR-0021).
 *
 * Why: when the Finder ejects a CD from PiSCSI's emulated CD-ROM drive,
 * PiSCSI removes the medium, but nothing tells this application (classic
 * Mac OS has no "volume unmounted" notification). So "PiSCSI Devices"
 * still shows the old CD. Insert Image compares the SCSI volumes mounted
 * now with those of the last successful Reload, and reloads first when
 * they differ.
 *
 * How a volume is recognized as being on a SCSI device
 * ----------------------------------------------------
 * PBHGetVInfo returns, for each mounted volume, the reference number of
 * the device driver that reads and writes it (ioVDRefNum). On a 68K Mac,
 * a driver's reference number is fixed by its slot in the Device
 * Manager's unit table:
 *
 *     refNum = ~(unit number)          i.e. -(unit number) - 1
 *
 * and Apple reserves a range of unit numbers for SCSI drivers:
 *
 *   - Technical Note DV 23, "Driver Education", lists unit numbers 32
 *     through 39 (reference numbers -33 through -40) as "SCSI devices",
 *     and gives the formula above.
 *     https://developer.apple.com/library/archive/technotes/dv/dv_23.html
 *
 *   - Inside Macintosh: Devices, chapter 4 "SCSI Manager 4.3", section
 *     "Writing a SCSI Device Driver": unit table entries 32 through 38
 *     are reserved for the drivers of the devices at SCSI ID 0 through 6
 *     on the virtual SCSI bus (the Mac's built-in bus), so the driver of
 *     SCSI ID n is at unit 32 + n, reference number -33 - n. (ID 7 is the
 *     Mac itself.)
 *     https://developer.apple.com/library/archive/documentation/mac/Devices/Devices-154.html
 *
 * So a volume whose ioVDRefNum is between -40 and -33 is on a SCSI
 * device: a CD-ROM drive or a hard disk, PiSCSI's emulated ones included.
 * Floppy disks (the .Sony driver, reference number -5), file server
 * volumes and RAM disks have other drivers and are left out, so mounting
 * or ejecting them doesn't cause a Reload.
 *
 * Limits: the same Inside Macintosh section says drivers for devices that
 * are NOT on the virtual bus (extra SCSI buses, with SCSI Manager 4.3)
 * choose unit numbers outside this range; their volumes aren't seen.
 * PiSCSI is on the Mac's built-in SCSI port, so its devices are on the
 * virtual bus. SCSI hard disks are included too, but they are rarely
 * mounted or unmounted.
 *
 * Offline volumes: System 7's Eject Disk command can leave a volume
 * mounted but offline (a dimmed icon). Its drive number is then 0, so
 * only volumes with a drive number are listed: going offline makes the
 * volume drop out of the list, which counts as a change.
 */

#include "volumes.h"

#include <Files.h>
#include <Memory.h>

/* The SCSI range of driver reference numbers (Technote DV 23): unit 32
   (SCSI ID 0) is reference number -33, unit 39 is -40. */
#define kFirstScsiRefNum    (-33)
#define kLastScsiRefNum     (-40)

static ScsiVolumeList gRemembered;
static Boolean        gHaveRemembered = false;

void ListScsiVolumes(ScsiVolumeList *list)
{
    HParamBlockRec pb;
    Str255         name;
    short          index;

    list->count = 0;

    /* With ioVolIndex > 0, PBHGetVInfo returns the index-th mounted
       volume (and ignores ioVRefNum); past the last one it returns
       nsvErr ("no such volume"). */
    for (index = 1; ; index++) {
        ScsiVolume *v;
        short       dRefNum;

        pb.volumeParam.ioCompletion = NULL;
        pb.volumeParam.ioNamePtr = name;
        pb.volumeParam.ioVRefNum = 0;
        pb.volumeParam.ioVolIndex = index;
        if (PBHGetVInfoSync(&pb) != noErr)
            break;

        /* Online and on a SCSI device (see the comment at the top). Note
           the order: -40 is less than -33. */
        dRefNum = pb.volumeParam.ioVDRefNum;
        if (pb.volumeParam.ioVDrvInfo == 0 ||
            dRefNum > kFirstScsiRefNum || dRefNum < kLastScsiRefNum)
            continue;

        if (list->count == kMaxScsiVolumes)
            break;
        v = &list->volumes[list->count++];
        v->vRefNum = pb.volumeParam.ioVRefNum;
        v->drvNum  = pb.volumeParam.ioVDrvInfo;
        v->dRefNum = dRefNum;
        v->crDate  = pb.volumeParam.ioVCrDate;
        if (name[0] > 31)
            name[0] = 31;
        BlockMoveData(name, v->name, name[0] + 1);
    }
}

/* Same volume: every field equal (names compared byte for byte, length
   byte included). */
static Boolean SameVolume(const ScsiVolume *a, const ScsiVolume *b)
{
    short i;

    if (a->vRefNum != b->vRefNum || a->drvNum != b->drvNum ||
        a->dRefNum != b->dRefNum || a->crDate != b->crDate)
        return false;
    for (i = 0; i <= a->name[0]; i++)
        if (a->name[i] != b->name[i])
            return false;
    return true;
}

Boolean ScsiVolumesChanged(const ScsiVolumeList *list)
{
    short i;

    if (!gHaveRemembered || list->count != gRemembered.count)
        return true;
    /* The File Manager keeps mounted volumes in mounting order, so the
       same volumes come in the same order. */
    for (i = 0; i < list->count; i++)
        if (!SameVolume(&list->volumes[i], &gRemembered.volumes[i]))
            return true;
    return false;
}

void RememberScsiVolumes(const ScsiVolumeList *list)
{
    gRemembered = *list;
    gHaveRemembered = true;
}
