#ifndef NUMC3DS_WIRE_H
#define NUMC3DS_WIRE_H

#include "types.h"

enum WireResult {
    WIRE_OK = 0,
    WIRE_INVALID_ARGUMENT = -1,
    WIRE_TRUNCATED = -2,
    WIRE_OVERFLOW = -3,
    WIRE_LIMIT = -4,
    WIRE_INVALID_VALUE = -5,
    WIRE_NO_SPACE = -6
};

struct WireReader {
    const u8 *data;
    u32 size;
    u32 offset;
    int error;
};

struct WireWriter {
    u8 *data;
    u32 capacity;
    u32 offset;
    int error;
};

void wire_reader_init(WireReader *reader, const void *data, u32 size);
void wire_writer_init(WireWriter *writer, void *data, u32 capacity);
u32 wire_reader_remaining(const WireReader *reader);
u32 wire_writer_size(const WireWriter *writer);
int wire_reader_status(const WireReader *reader);
int wire_writer_status(const WireWriter *writer);

int wire_read_u8(WireReader *reader, u8 *value);
int wire_read_le32(WireReader *reader, u32 *value);
int wire_read_be16(WireReader *reader, u16 *value);
int wire_read_be64(WireReader *reader, u64 *value);
int wire_read_bytes(WireReader *reader, const u8 **value, u32 size);

int wire_write_u8(WireWriter *writer, u8 value);
int wire_write_le32(WireWriter *writer, u32 value);
int wire_write_be16(WireWriter *writer, u16 value);
int wire_write_be64(WireWriter *writer, u64 value);
int wire_write_bytes(WireWriter *writer, const void *value, u32 size);

#endif
