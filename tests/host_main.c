/*
 * host_main.c - a command-line wrapper around piscsi.c, built for the
 * development Mac (not the 68K target) by tests/run.sh. test_protocol.py
 * drives it and checks its output with Google's Protobuf library.
 *
 *   piscsi-host e <op> [token] [id unit [file]]
 *       Write the request frame for operation <op> to stdout.
 *   piscsi-host d <op>
 *       Read a response frame (length + PbResult) from stdin, write the
 *       lines PiscsiWriteResult produces, then "[result <err>|<text>]".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "piscsi.h"

static int Encode(int argc, char **argv)
{
    UInt8        buf[1024];
    PiscsiDevice dev;
    const PiscsiDevice *device = NULL;
    const char  *token = argc > 3 && argv[3][0] ? argv[3] : NULL;
    long         n;

    if (argc > 5) {
        dev.id = atol(argv[4]);
        dev.unit = atol(argv[5]);
        dev.file = argc > 6 ? argv[6] : NULL;
        device = &dev;
    }
    n = PiscsiBuildRequest(atoi(argv[2]), device, token, buf, sizeof(buf));
    if (n < 0)
        return 1;
    fwrite(buf, 1, n, stdout);
    return 0;
}

static int Decode(char **argv)
{
    static UInt8 data[1 << 20];
    size_t n = fread(data, 1, sizeof(data), stdin);
    long   len, count;
    char   err[512];
    OSErr  e;

    if (n < kPiscsiHeaderSize)
        return 1;
    len = PiscsiMessageLength(data);
    if ((size_t)len != n - kPiscsiHeaderSize) {
        printf("[bad length %ld]", len);
        return 1;
    }
    e = PiscsiWriteResult(atoi(argv[2]), data + kPiscsiHeaderSize, len, 0,
                          &count, err, sizeof(err));
    printf("[result %d|%s]", e, err);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "e") == 0)
        return Encode(argc, argv);
    if (argc >= 3 && strcmp(argv[1], "d") == 0)
        return Decode(argv);
    fprintf(stderr, "usage: piscsi-host e <op> [token] [id unit [file]] | "
                    "d <op>\n");
    return 2;
}
