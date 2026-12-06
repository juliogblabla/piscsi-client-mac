/*
 * dsk2img - convert a raw floppy disk image (.dsk) into a Disk Copy 4.2
 * image, which Apple's Disk Copy opens on the Mac.
 *
 *   dsk2img input.dsk output.img "Disk name"
 *
 * A program for the development machine, built by cmake/DiskImage.cmake
 * (ADR-0025). Plain C99, no dependencies.
 *
 * The Disk Copy 4.2 format (from the DiskCopy 4.2 format specification,
 * 68kMLA wiki, copied at discferret.com/wiki/Apple_DiskCopy_4.2): an
 * 84-byte header, then the disk's data, then the sector tags (none here).
 * All numbers are big-endian.
 *
 *   0x00  64 bytes  the disk's name, a Pascal string (length byte, then
 *                   up to 63 characters, zero-padded)
 *   0x40  4         data size in bytes
 *   0x44  4         tag size in bytes (0: no tags)
 *   0x48  4         data checksum
 *   0x4C  4         tag checksum (0 without tags)
 *   0x50  1         disk encoding: 0 = 400K, 1 = 800K (GCR), 2 = 720K,
 *                   3 = 1440K (MFM)
 *   0x51  1         format byte: 0x02 = Mac 400K; 0x22 = Mac 800K, and
 *                   double-sided MFM with 512-byte sectors
 *   0x52  2         0x0100, which marks the file as Disk Copy 4.2
 *
 * Only these four floppy sizes exist in the format. On the Mac the file
 * needs type 'dImg' and creator 'dCpy' for Disk Copy to recognize it;
 * this program can't set them (a host file has no Finder info).
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE 0x54

/* Each disk size the format knows, with its encoding and format bytes. */
static const struct {
    uint32_t size;
    uint8_t  encoding, format;
} kSizes[] = {
    {  409600, 0, 0x02 },       /* 400K, single-sided GCR */
    {  819200, 1, 0x22 },       /* 800K, double-sided GCR */
    {  737280, 2, 0x22 },       /* 720K, double-sided MFM */
    { 1474560, 3, 0x22 }        /* 1440K, high-density MFM */
};

/* The checksum: for each big-endian 16-bit word, add it to a 32-bit sum,
   then rotate the sum right by one bit. */
static uint32_t Checksum(const uint8_t *data, uint32_t size)
{
    uint32_t sum = 0, i;

    for (i = 0; i + 1 < size; i += 2) {
        sum += ((uint32_t)data[i] << 8) | data[i + 1];
        sum = (sum >> 1) | (sum << 31);
    }
    return sum;
}

static void PutLong(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

int main(int argc, char *argv[])
{
    FILE    *in, *out;
    uint8_t  header[HEADER_SIZE];
    uint8_t *data;
    long     size;
    size_t   nameLen, i;

    if (argc != 4) {
        fprintf(stderr, "usage: dsk2img input.dsk output.img \"Disk name\"\n");
        return 2;
    }

    /* Read the whole raw image. */
    in = fopen(argv[1], "rb");
    if (in == NULL) {
        perror(argv[1]);
        return 1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (size = ftell(in)) < 0 ||
        fseek(in, 0, SEEK_SET) != 0) {
        perror(argv[1]);
        return 1;
    }
    for (i = 0; i < sizeof(kSizes) / sizeof(kSizes[0]); i++)
        if (kSizes[i].size == (uint32_t)size)
            break;
    if (i == sizeof(kSizes) / sizeof(kSizes[0])) {
        fprintf(stderr, "dsk2img: %s is %ld bytes; Disk Copy 4.2 only "
                "has 400K, 720K, 800K and 1440K disks\n", argv[1], size);
        return 1;
    }
    data = malloc((size_t)size);
    if (data == NULL || fread(data, 1, (size_t)size, in) != (size_t)size) {
        fprintf(stderr, "dsk2img: can't read %s\n", argv[1]);
        return 1;
    }
    fclose(in);

    /* The header. */
    memset(header, 0, sizeof(header));
    nameLen = strlen(argv[3]);
    if (nameLen > 63)
        nameLen = 63;
    header[0] = (uint8_t)nameLen;
    memcpy(header + 1, argv[3], nameLen);
    PutLong(header + 0x40, (uint32_t)size);         /* data size */
    PutLong(header + 0x44, 0);                      /* tag size */
    PutLong(header + 0x48, Checksum(data, (uint32_t)size));
    PutLong(header + 0x4C, 0);                      /* tag checksum */
    header[0x50] = kSizes[i].encoding;
    header[0x51] = kSizes[i].format;
    header[0x52] = 0x01;
    header[0x53] = 0x00;

    out = fopen(argv[2], "wb");
    if (out == NULL) {
        perror(argv[2]);
        return 1;
    }
    if (fwrite(header, 1, sizeof(header), out) != sizeof(header) ||
        fwrite(data, 1, (size_t)size, out) != (size_t)size ||
        fclose(out) != 0) {
        fprintf(stderr, "dsk2img: can't write %s\n", argv[2]);
        remove(argv[2]);
        return 1;
    }
    free(data);
    return 0;
}
