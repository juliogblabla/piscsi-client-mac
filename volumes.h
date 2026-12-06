/*
 * volumes.h - the list of mounted volumes on SCSI devices, used to decide
 * when Insert Image must reload first (ADR-0021).
 */
#ifndef VOLUMES_H
#define VOLUMES_H

#include <MacTypes.h>

/* At most this many SCSI volumes are kept; more is unusual (a SCSI bus
   has 7 devices, a few with several partitions). Volumes past the limit
   are ignored. */
#define kMaxScsiVolumes 16

/* One mounted, online volume on a SCSI device. Together the fields
   identify the volume: vRefNum alone could be reused by the File Manager
   for a different volume mounted later. */
typedef struct {
    short         vRefNum;      /* volume reference number */
    short         drvNum;       /* drive number (never 0: online only) */
    short         dRefNum;      /* driver reference number, -33..-40 */
    unsigned long crDate;       /* volume creation date */
    Str31         name;         /* volume name (HFS: at most 27) */
} ScsiVolume;

typedef struct {
    short      count;
    ScsiVolume volumes[kMaxScsiVolumes];
} ScsiVolumeList;

/* Fill list with the volumes that are mounted, online and on a SCSI
   device, in the File Manager's order. See volumes.c for how "on a SCSI
   device" is decided. */
void ListScsiVolumes(ScsiVolumeList *list);

/* True if list differs from the one last given to RememberScsiVolumes,
   or if none was remembered yet (the first time after launch). */
Boolean ScsiVolumesChanged(const ScsiVolumeList *list);

/* Remember list, after a successful Reload made the files match it. */
void RememberScsiVolumes(const ScsiVolumeList *list);

#endif
