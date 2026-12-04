/*
 * piscsi.c - PiSCSI protocol messages with nanopb. See piscsi.h.
 *
 * nanopb basics, as used here
 * ---------------------------
 *  - For each message in the .proto, the generator made a C struct
 *    (piscsi_interface_PbCommand, ...), a zero initializer
 *    (..._init_zero) and a field table (..._fields) that describes the
 *    message to the encoder and decoder.
 *  - pb_encode(stream, fields, &struct) writes a message, and
 *    pb_decode(stream, fields, &struct) reads one. The streams here are
 *    plain memory buffers (pb_ostream_from_buffer / pb_istream_from_buffer).
 *  - Strings, repeated fields and maps are *callbacks* (pb_callback_t, see
 *    proto/piscsi_interface.options): before decoding, set
 *    field.funcs.decode to a function and field.arg to a pointer of your
 *    choice. The decoder calls the function once for each value (each
 *    string, each element of a repeated field) with a sub-stream holding
 *    just that value. A callback left NULL makes the decoder skip the
 *    field. This way a list of any length is processed one element at a
 *    time, without having to store all of it.
 */

#include "piscsi.h"

#include <Files.h>
#include <stdio.h>
#include <string.h>

#include <pb_decode.h>
#include <pb_encode.h>

/* ------------------------------------------------------------------ */
/* Requests                                                            */

/* Encode callback for a string field: arg is a C string. Callbacks for
   encoding must write the field's tag themselves, then its value. */
static bool EncodeString(pb_ostream_t *stream, const pb_field_t *field,
                         void * const *arg)
{
    const char *s = (const char *)*arg;

    return pb_encode_tag_for_field(stream, field) &&
           pb_encode_string(stream, (const pb_byte_t *)s, strlen(s));
}

/* One map entry: key and value. */
typedef struct {
    const char *key;
    const char *value;
} StringPair;

/* Encode callback for a map<string, string> (PbCommand.params,
   PbDeviceDefinition.params). arg is an array of StringPairs ending with a
   NULL key.

   On the wire, a Protobuf map is just a repeated message: each entry is a
   small message with the key as field 1 and the value as field 2
   (PbCommand_ParamsEntry in the generated code). So for each pair: write
   the params field's tag, then the entry as a submessage.
   PbDeviceDefinition_ParamsEntry is the same message under another name
   (string key = 1, string value = 2), so the bytes on the wire are the
   same and this one function serves both maps. */
static bool EncodeParams(pb_ostream_t *stream, const pb_field_t *field,
                         void * const *arg)
{
    const StringPair *pair;

    for (pair = (const StringPair *)*arg; pair->key != NULL; pair++) {
        piscsi_interface_PbCommand_ParamsEntry entry =
            piscsi_interface_PbCommand_ParamsEntry_init_zero;

        entry.key.funcs.encode = EncodeString;
        entry.key.arg = (void *)pair->key;
        entry.value.funcs.encode = EncodeString;
        entry.value.arg = (void *)pair->value;

        /* pb_encode_submessage calls the callbacks twice: once to measure
           the entry's size (written before it), once to write it. */
        if (!pb_encode_tag_for_field(stream, field) ||
            !pb_encode_submessage(stream,
                                  piscsi_interface_PbCommand_ParamsEntry_fields,
                                  &entry))
            return false;
    }
    return true;
}

/* Encode callback for PbCommand.devices (a repeated PbDeviceDefinition):
   arg is one PiscsiDevice. As for a map entry: the field's tag, then the
   message as a submessage. Only id, unit and the "file" parameter are
   sent; the other fields keep their default values, which are not
   written at all. */
static bool EncodeDevice(pb_ostream_t *stream, const pb_field_t *field,
                         void * const *arg)
{
    const PiscsiDevice *device = (const PiscsiDevice *)*arg;
    piscsi_interface_PbDeviceDefinition def =
        piscsi_interface_PbDeviceDefinition_init_zero;
    StringPair params[2];

    def.id = device->id;
    def.unit = device->unit;
    if (device->file != NULL) {
        params[0].key = "file";
        params[0].value = device->file;
        params[1].key = NULL;
        params[1].value = NULL;
        def.params.funcs.encode = EncodeParams;
        def.params.arg = params;
    }

    return pb_encode_tag_for_field(stream, field) &&
           pb_encode_submessage(stream,
                                piscsi_interface_PbDeviceDefinition_fields,
                                &def);
}

long PiscsiBuildRequest(piscsi_interface_PbOperation operation,
                        const PiscsiDevice *device, const char *token,
                        UInt8 *buf, long bufSize)
{
    piscsi_interface_PbCommand command = piscsi_interface_PbCommand_init_zero;
    StringPair   params[2];
    pb_ostream_t stream;
    long size;

    if (bufSize < 6 + kPiscsiHeaderSize)
        return -1;

    /* The command: the operation, the device if there is one, and the
       password if there is one. Without a device the "devices" callback
       stays NULL, so no devices are sent (DEVICES_INFO then returns all
       devices). */
    command.operation = operation;
    if (device != NULL) {
        command.devices.funcs.encode = EncodeDevice;
        command.devices.arg = (void *)device;
    }
    if (token != NULL && token[0] != 0) {
        params[0].key = "token";
        params[0].value = token;
        params[1].key = NULL;       /* end of the list */
        params[1].value = NULL;
        command.params.funcs.encode = EncodeParams;
        command.params.arg = params;
    }

    /* Encode it after room for the magic and the length header. */
    stream = pb_ostream_from_buffer(buf + 6 + kPiscsiHeaderSize,
                                    bufSize - 6 - kPiscsiHeaderSize);
    if (!pb_encode(&stream, piscsi_interface_PbCommand_fields, &command))
        return -1;
    size = stream.bytes_written;

    /* "RASCSI", then the size, little-endian: the 68K is big-endian, so
       write the bytes one by one, least significant first. */
    memcpy(buf, "RASCSI", 6);
    buf[6] = (UInt8)(size);
    buf[7] = (UInt8)(size >> 8);
    buf[8] = (UInt8)(size >> 16);
    buf[9] = (UInt8)(size >> 24);

    return 6 + kPiscsiHeaderSize + size;
}

long PiscsiMessageLength(const UInt8 header[kPiscsiHeaderSize])
{
    return  (long)header[0]        | ((long)header[1] << 8) |
           ((long)header[2] << 16) | ((long)header[3] << 24);
}

/* ------------------------------------------------------------------ */
/* Decoding helpers                                                    */

/* A string callback's target: a C string buffer. */
typedef struct {
    char  *buf;
    size_t size;
} StringTarget;

/* Decode callback for a string: copy it into a StringTarget, truncating
   it if it doesn't fit. */
static bool DecodeString(pb_istream_t *stream, const pb_field_t *field,
                         void **arg)
{
    StringTarget *target = (StringTarget *)*arg;
    size_t len = stream->bytes_left;
    size_t n = len < target->size - 1 ? len : target->size - 1;

    (void)field;
    if (!pb_read(stream, (pb_byte_t *)target->buf, n))
        return false;
    target->buf[n] = 0;
    return pb_read(stream, NULL, len - n);  /* skip what didn't fit */
}

/* What the item callbacks write to. */
typedef struct {
    short fileRef;
    OSErr err;          /* first file error, if any */
    long  count;        /* lines written */
} Output;

static bool WriteLine(Output *out, const char *line)
{
    long count = strlen(line);

    out->err = FSWrite(out->fileRef, &count, line);
    if (out->err != noErr)
        return false;   /* makes pb_decode stop */
    out->count++;
    return true;
}

/* Unsigned 64-bit number to decimal (printf's %llu isn't always there). */
static void U64ToString(uint64_t n, char *buf)
{
    char tmp[24];
    int  i = 0;

    do {
        tmp[i++] = (char)('0' + (int)(n % 10));
        n /= 10;
    } while (n != 0);
    while (i > 0)
        *buf++ = tmp[--i];
    *buf = 0;
}

static const char *TypeName(piscsi_interface_PbDeviceType type)
{
    /* Generated by nanopb because of the enum_to_string option. */
    const char *name = piscsi_interface_PbDeviceType_name(type);
    return name ? name : "?";
}

/* ------------------------------------------------------------------ */
/* DEVICES_INFO: called once for each PbDevice in devices_info.devices */

static bool DecodeDevice(pb_istream_t *stream, const pb_field_t *field,
                         void **arg)
{
    Output *out = (Output *)*arg;
    piscsi_interface_PbDevice device = piscsi_interface_PbDevice_init_zero;
    char         fileName[256];
    StringTarget fileTarget;
    char         line[64 + sizeof(fileName)];

    (void)field;

    /* Callbacks for the nested strings we want; the others stay NULL. */
    fileName[0] = 0;
    fileTarget.buf = fileName;
    fileTarget.size = sizeof(fileName);
    device.file.name.funcs.decode = DecodeString;
    device.file.name.arg = &fileTarget;

    if (!pb_decode(stream, piscsi_interface_PbDevice_fields, &device))
        return false;

    if (!device.properties.removable)
        return true;    /* only removable devices go to the file */

    /* "<id>:<lun> <type> <image>": the image name is last, so it may
       contain spaces. With no medium, the line ends after the type. */
    if (device.status.removed || fileName[0] == 0)
        snprintf(line, sizeof(line), "%ld:%ld %s\r",
                 (long)device.id, (long)device.unit, TypeName(device.type));
    else
        snprintf(line, sizeof(line), "%ld:%ld %s %s\r",
                 (long)device.id, (long)device.unit, TypeName(device.type),
                 fileName);
    return WriteLine(out, line);
}

/* ------------------------------------------------------------------ */
/* DEFAULT_IMAGE_FILES_INFO: called once for each PbImageFile          */

static bool DecodeImageFile(pb_istream_t *stream, const pb_field_t *field,
                            void **arg)
{
    Output *out = (Output *)*arg;
    piscsi_interface_PbImageFile image = piscsi_interface_PbImageFile_init_zero;
    char         name[256];
    StringTarget nameTarget;
    char         size[24];
    char         line[64 + sizeof(name)];

    (void)field;

    name[0] = 0;
    nameTarget.buf = name;
    nameTarget.size = sizeof(name);
    image.name.funcs.decode = DecodeString;
    image.name.arg = &nameTarget;

    if (!pb_decode(stream, piscsi_interface_PbImageFile_fields, &image))
        return false;

    U64ToString(image.size, size);
    /* "<type> <size> <ro|rw> <name>": the name is last, so it may contain
       spaces; the fields before it are always present. */
    snprintf(line, sizeof(line), "%s %s %s %s\r",
             TypeName(image.type), size,
             image.read_only ? "ro" : "rw", name);
    return WriteLine(out, line);
}

/* ------------------------------------------------------------------ */

OSErr PiscsiWriteResult(piscsi_interface_PbOperation operation,
                        const UInt8 *data, long len, short fileRef,
                        long *itemCount, char *errorText, long errorTextSize)
{
    /* PbResult is a few hundred bytes (all callbacks and small
       submessages): fine on the stack. */
    piscsi_interface_PbResult result = piscsi_interface_PbResult_init_zero;
    pb_istream_t stream;
    char         msg[256];
    StringTarget msgTarget;
    Output       out;
    bool         ok;

    *itemCount = 0;
    errorText[0] = 0;

    out.fileRef = fileRef;
    out.err = noErr;
    out.count = 0;

    /* The server's message (an error description when status is false). */
    msg[0] = 0;
    msgTarget.buf = msg;
    msgTarget.size = sizeof(msg);
    result.msg.funcs.decode = DecodeString;
    result.msg.arg = &msgTarget;

    /* The list we asked for. (no_unions in the .options file makes these
       normal fields, so their callbacks can be set before decoding.) */
    if (operation == piscsi_interface_PbOperation_DEVICES_INFO) {
        result.devices_info.devices.funcs.decode = DecodeDevice;
        result.devices_info.devices.arg = &out;
    } else if (operation ==
               piscsi_interface_PbOperation_DEFAULT_IMAGE_FILES_INFO) {
        result.image_files_info.image_files.funcs.decode = DecodeImageFile;
        result.image_files_info.image_files.arg = &out;
    }

    stream = pb_istream_from_buffer(data, len);
    ok = pb_decode(&stream, piscsi_interface_PbResult_fields, &result);
    *itemCount = out.count;

    if (out.err != noErr)
        return out.err;     /* a file error stopped the decoding */
    if (!ok) {
        snprintf(errorText, errorTextSize,
                 "The response from PiSCSI could not be decoded (%s).",
                 PB_GET_ERROR(&stream));
        return kPiscsiResultErr;
    }
    if (!result.status) {
        if (result.error_code ==
            piscsi_interface_PbErrorCode_UNAUTHORIZED)
            snprintf(errorText, errorTextSize,
                     "PiSCSI requires a password, or the password is "
                     "wrong (%s). Check the Password in Preferences\xC9 "
                     "in the File menu.", msg);
        else
            snprintf(errorText, errorTextSize, "PiSCSI reported an error: %s",
                     msg[0] ? msg : "(no details)");
        return kPiscsiResultErr;
    }
    return noErr;
}
