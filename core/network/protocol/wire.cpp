#include "wire.h"
#include "byte_order.h"

/* errors are sticky: once a reader or writer fails, later calls return the same error */
static int wire_reader_take(WireReader *reader, u32 size, const u8 **value) {
    if (!reader || (!reader->data && reader->size) || reader->error) {
        return reader ? reader->error : WIRE_INVALID_ARGUMENT;
    }
    if (size > reader->size - reader->offset) {
        reader->error = WIRE_TRUNCATED;
        return reader->error;
    }
    if (value) {
        *value = reader->data + reader->offset;
    }
    reader->offset += size;
    return WIRE_OK;
}

static int wire_writer_take(WireWriter *writer, u32 size, u8 **value) {
    if (!writer || (!writer->data && writer->capacity) || writer->error) {
        return writer ? writer->error : WIRE_INVALID_ARGUMENT;
    }
    if (size > writer->capacity - writer->offset) {
        writer->error = WIRE_NO_SPACE;
        return writer->error;
    }
    if (value) {
        *value = writer->data + writer->offset;
    }
    writer->offset += size;
    return WIRE_OK;
}

void wire_reader_init(WireReader *reader, const void *data, u32 size) {
    if (!reader) {
        return;
    }
    reader->data = static_cast<const u8 *>(data);
    reader->size = size;
    reader->offset = 0;
    reader->error = (!data && size) ? WIRE_INVALID_ARGUMENT : WIRE_OK;
}

void wire_writer_init(WireWriter *writer, void *data, u32 capacity) {
    if (!writer) {
        return;
    }
    writer->data = static_cast<u8 *>(data);
    writer->capacity = capacity;
    writer->offset = 0;
    writer->error = (!data && capacity) ? WIRE_INVALID_ARGUMENT : WIRE_OK;
}

u32 wire_reader_remaining(const WireReader *reader) {
    if (!reader || reader->offset > reader->size) {
        return 0;
    }
    return reader->size - reader->offset;
}

u32 wire_writer_size(const WireWriter *writer) {
    return writer ? writer->offset : 0;
}

int wire_reader_status(const WireReader *reader) {
    return reader ? reader->error : WIRE_INVALID_ARGUMENT;
}

int wire_writer_status(const WireWriter *writer) {
    return writer ? writer->error : WIRE_INVALID_ARGUMENT;
}

int wire_read_u8(WireReader *reader, u8 *value) {
    if (!value) {
        return WIRE_INVALID_ARGUMENT;
    }
    const u8 *bytes;
    int result = wire_reader_take(reader, 1, &bytes);
    if (result) {
        return result;
    }
    *value = bytes[0];
    return WIRE_OK;
}

int wire_read_le32(WireReader *reader, u32 *value) {
    if (!value) {
        return WIRE_INVALID_ARGUMENT;
    }
    const u8 *bytes;
    int result = wire_reader_take(reader, 4, &bytes);
    if (result) {
        return result;
    }
    *value = load_le32(bytes);
    return WIRE_OK;
}

int wire_read_be16(WireReader *reader, u16 *value) {
    if (!value) {
        return WIRE_INVALID_ARGUMENT;
    }
    const u8 *bytes;
    int result = wire_reader_take(reader, 2, &bytes);
    if (result) {
        return result;
    }
    *value = load_be16(bytes);
    return WIRE_OK;
}

int wire_read_be64(WireReader *reader, u64 *value) {
    if (!value) {
        return WIRE_INVALID_ARGUMENT;
    }
    const u8 *bytes;
    int result = wire_reader_take(reader, 8, &bytes);
    if (result) {
        return result;
    }
    *value = load_be64(bytes);
    return WIRE_OK;
}

int wire_read_bytes(WireReader *reader, const u8 **value, u32 size) {
    if (!value) {
        return WIRE_INVALID_ARGUMENT;
    }
    return wire_reader_take(reader, size, value);
}

int wire_write_u8(WireWriter *writer, u8 value) {
    u8 *bytes;
    int result = wire_writer_take(writer, 1, &bytes);
    if (result) {
        return result;
    }
    bytes[0] = value;
    return WIRE_OK;
}

int wire_write_le32(WireWriter *writer, u32 value) {
    u8 *bytes;
    int result = wire_writer_take(writer, 4, &bytes);
    if (result) {
        return result;
    }
    store_le32(bytes, value);
    return WIRE_OK;
}

int wire_write_be16(WireWriter *writer, u16 value) {
    u8 *bytes;
    int result = wire_writer_take(writer, 2, &bytes);
    if (result) {
        return result;
    }
    store_be16(bytes, value);
    return WIRE_OK;
}

int wire_write_be64(WireWriter *writer, u64 value) {
    u8 *bytes;
    int result = wire_writer_take(writer, 8, &bytes);
    if (result) {
        return result;
    }
    store_be64(bytes, value);
    return WIRE_OK;
}

int wire_write_bytes(WireWriter *writer, const void *value, u32 size) {
    if (size && !value) {
        return WIRE_INVALID_ARGUMENT;
    }
    u8 *bytes;
    int result = wire_writer_take(writer, size, &bytes);
    if (result) {
        return result;
    }
    cp(bytes, value, size);
    return WIRE_OK;
}
