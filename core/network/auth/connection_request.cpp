#include "connection_request.h"

static int connection_request_write_long_string(WireWriter *writer, const u8 *value, u32 length, int allow_empty) {
    if (length > MAX_BATCH_BYTES || (length && !value) || (!allow_empty && !length)) {
        return WIRE_INVALID_VALUE;
    }
    int result = wire_write_le32(writer, length);
    if (result) {
        return result;
    }
    return wire_write_bytes(writer, value, length);
}

static int connection_request_read_long_string(WireReader *reader, const u8 **value, u32 *length, int allow_empty) {
    if (!reader || !value || !length) {
        return WIRE_INVALID_ARGUMENT;
    }
    u32 size;
    int result = wire_read_le32(reader, &size);
    if (result) {
        return result;
    }
    if (size > MAX_BATCH_BYTES || (!allow_empty && !size)) {
        reader->error = WIRE_INVALID_VALUE;
        return WIRE_INVALID_VALUE;
    }
    result = wire_read_bytes(reader, value, size);
    if (result) {
        return result;
    }
    *length = size;
    return WIRE_OK;
}

int connection_request_encode(const ConnectionRequestView *request, void *output, u32 capacity, u32 *length) {
    WireWriter writer;
    if (!request || !length) {
        return WIRE_INVALID_ARGUMENT;
    }
    *length = 0;
    wire_writer_init(&writer, output, capacity);
    int result = connection_request_write_long_string(&writer, request->certificate, request->certificate_length, 0);
    if (result) {
        return result;
    }
    result = connection_request_write_long_string(&writer, request->web_token, request->web_token_length, 1);
    if (result) {
        return result;
    }
    *length = wire_writer_size(&writer);
    return wire_writer_status(&writer);
}

int connection_request_decode(const void *payload, u32 length, ConnectionRequestView *request) {
    WireReader reader;
    if (!request || (!payload && length)) {
        return WIRE_INVALID_ARGUMENT;
    }
    request->certificate = nullptr;
    request->certificate_length = 0;
    request->web_token = nullptr;
    request->web_token_length = 0;
    wire_reader_init(&reader, payload, length);
    int result = connection_request_read_long_string(&reader, &request->certificate, &request->certificate_length, 0);
    if (result) {
        return result;
    }
    result = connection_request_read_long_string(&reader, &request->web_token, &request->web_token_length, 1);
    if (result) {
        return result;
    }
    if (wire_reader_remaining(&reader) != 0) {
        reader.error = WIRE_INVALID_VALUE;
        return WIRE_INVALID_VALUE;
    }
    return wire_reader_status(&reader);
}
