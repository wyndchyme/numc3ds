#include "stun_message.h"
#include "../auth/bearssl/inc/bearssl_hmac.h"

enum { STUN_COOKIE = 0x2112a442, STUN_MAX_BODY = 65532 };

static u16 read_short(const u8 *bytes) {
    return static_cast<u16>(static_cast<u16>(bytes[0]) << 8 | bytes[1]);
}

static u32 read_word(const u8 *bytes) {
    return static_cast<u32>(bytes[0]) << 24 | static_cast<u32>(bytes[1]) << 16 | static_cast<u32>(bytes[2]) << 8 |
           bytes[3];
}

static void write_short(u8 *bytes, u16 value) {
    bytes[0] = static_cast<u8>(value >> 8);
    bytes[1] = static_cast<u8>(value);
}

static void write_word(u8 *bytes, u32 value) {
    bytes[0] = static_cast<u8>(value >> 24);
    bytes[1] = static_cast<u8>(value >> 16);
    bytes[2] = static_cast<u8>(value >> 8);
    bytes[3] = static_cast<u8>(value);
}

int stun_writer_begin(StunWriter *writer, void *bytes, u32 capacity, u16 type,
                      const u8 transaction[STUN_TRANSACTION_BYTES]) {
    if (!writer || !bytes || !transaction || capacity < STUN_HEADER_BYTES || (type & 0xc000)) {
        return 0;
    }
    writer->bytes = static_cast<u8 *>(bytes);
    writer->length = STUN_HEADER_BYTES;
    writer->capacity = capacity;
    writer->sealed = 0;
    write_short(writer->bytes, type);
    write_short(writer->bytes + 2, 0);
    write_word(writer->bytes + 4, STUN_COOKIE);
    cp(writer->bytes + 8, transaction, STUN_TRANSACTION_BYTES);
    return 1;
}

int stun_writer_attribute(StunWriter *writer, u16 type, const void *bytes, u32 length) {
    if (!writer || !writer->bytes || writer->sealed || length > STUN_MAX_BODY || (length && !bytes)) {
        return 0;
    }
    u32 padded = (length + 3) & ~3u;
    u32 needed = 4 + padded;
    if (writer->length > writer->capacity || needed > writer->capacity - writer->length ||
        writer->length < STUN_HEADER_BYTES || needed > STUN_MAX_BODY - (writer->length - STUN_HEADER_BYTES)) {
        return 0;
    }
    u8 *attribute = writer->bytes + writer->length;
    write_short(attribute, type);
    write_short(attribute + 2, static_cast<u16>(length));
    cp(attribute + 4, bytes, length);
    for (u32 index = length; index < padded; index++) {
        attribute[4 + index] = 0;
    }
    writer->length += needed;
    write_short(writer->bytes + 2, static_cast<u16>(writer->length - STUN_HEADER_BYTES));
    return 1;
}

int stun_writer_uint(StunWriter *writer, u16 type, u32 value) {
    u8 bytes[4];
    write_word(bytes, value);
    return stun_writer_attribute(writer, type, bytes, sizeof(bytes));
}

int stun_writer_address(StunWriter *writer, u16 type, const DatagramEndpoint *endpoint) {
    u8 bytes[20] = {};
    if (!writer || !writer->bytes || !endpoint || !endpoint->port) {
        return 0;
    }
    write_short(bytes + 2, static_cast<u16>(endpoint->port ^ (STUN_COOKIE >> 16)));
    if (endpoint->family == DATAGRAM_IPV4) {
        bytes[1] = 1;
        write_word(bytes + 4, endpoint->address_v4 ^ STUN_COOKIE);
        return stun_writer_attribute(writer, type, bytes, 8);
    }
    if (endpoint->family != DATAGRAM_IPV6 || endpoint->scope_id) {
        return 0;
    }
    bytes[1] = 2;
    for (u32 index = 0; index < 16; index++) {
        bytes[4 + index] = endpoint->address_v6[index] ^ writer->bytes[4 + index];
    }
    return stun_writer_attribute(writer, type, bytes, sizeof(bytes));
}

static void integrity_tag(const u8 *bytes, u32 offset, const u8 *key, u32 key_length, u8 tag[20]) {
    br_hmac_key_context key_context;
    br_hmac_context context;
    u8 header[STUN_HEADER_BYTES];
    cp(header, bytes, sizeof(header));
    /* RFC 8489: hash the preceding bytes with the length through MESSAGE-INTEGRITY */
    write_short(header + 2, static_cast<u16>(offset + 24 - STUN_HEADER_BYTES));
    br_hmac_key_init(&key_context, &br_sha1_vtable, key, key_length);
    br_hmac_init(&context, &key_context, STUN_INTEGRITY_BYTES);
    br_hmac_update(&context, header, sizeof(header));
    br_hmac_update(&context, bytes + STUN_HEADER_BYTES, offset - STUN_HEADER_BYTES);
    br_hmac_out(&context, tag);
}

int stun_writer_integrity(StunWriter *writer, const u8 *key, u32 key_length) {
    u8 tag[STUN_INTEGRITY_BYTES] = {};
    if (!writer || !key || !key_length || !stun_writer_attribute(writer, STUN_MESSAGE_INTEGRITY, tag, sizeof(tag))) {
        return 0;
    }
    u32 offset = writer->length - 24;
    integrity_tag(writer->bytes, offset, key, key_length, writer->bytes + offset + 4);
    writer->sealed = 1;
    return 1;
}

static u32 fingerprint_crc(const u8 *bytes, u32 length) {
    u32 value = ~0u;
    for (u32 index = 0; index < length; index++) {
        value ^= bytes[index];
        for (u32 bit = 0; bit < 8; bit++) {
            value = (value >> 1) ^ (0xedb88320u & (0u - (value & 1)));
        }
    }
    return ~value ^ 0x5354554eu;
}

int stun_message_parse(StunMessage *message, const void *input, u32 length) {
    const u8 *bytes = static_cast<const u8 *>(input);
    if (!message || !bytes || length < STUN_HEADER_BYTES || (bytes[0] & 0xc0) || read_word(bytes + 4) != STUN_COOKIE ||
        (read_short(bytes + 2) & 3) || read_short(bytes + 2) != length - STUN_HEADER_BYTES) {
        return 0;
    }
    int has_integrity = 0;
    for (u32 offset = STUN_HEADER_BYTES; offset < length;) {
        if (length - offset < 4) {
            return 0;
        }
        u16 type = read_short(bytes + offset);
        u32 size = read_short(bytes + offset + 2);
        u32 padded = (size + 3) & ~3u;
        if (padded > length - offset - 4 || (has_integrity && type != STUN_FINGERPRINT)) {
            return 0;
        }
        if (type == STUN_MESSAGE_INTEGRITY) {
            if (size != STUN_INTEGRITY_BYTES) {
                return 0;
            }
            has_integrity = 1;
        }
        if (type == STUN_FINGERPRINT &&
            (size != 4 || offset + 8 != length || read_word(bytes + offset + 4) != fingerprint_crc(bytes, offset))) {
            return 0;
        }
        offset += 4 + padded;
    }
    message->bytes = bytes;
    message->length = length;
    message->type = read_short(bytes);
    return 1;
}

int stun_message_transaction(const StunMessage *message, const u8 transaction[STUN_TRANSACTION_BYTES]) {
    if (!message || !transaction) {
        return 0;
    }
    for (u32 index = 0; index < STUN_TRANSACTION_BYTES; index++) {
        if (message->bytes[8 + index] != transaction[index]) {
            return 0;
        }
    }
    return 1;
}

int stun_message_attribute(const StunMessage *message, u16 type, StunAttribute *attribute) {
    if (!message || !attribute) {
        return 0;
    }
    for (u32 offset = STUN_HEADER_BYTES; offset < message->length;) {
        u32 length = read_short(message->bytes + offset + 2);
        if (read_short(message->bytes + offset) == type) {
            attribute->bytes = message->bytes + offset + 4;
            attribute->length = length;
            attribute->offset = offset;
            return 1;
        }
        offset += 4 + ((length + 3) & ~3u);
    }
    return 0;
}

int stun_message_address(const StunMessage *message, u16 type, DatagramEndpoint *endpoint) {
    StunAttribute attribute;
    if (!endpoint || !stun_message_attribute(message, type, &attribute) || attribute.length < 4 ||
        attribute.bytes[0] != 0) {
        return 0;
    }
    u16 port = read_short(attribute.bytes + 2) ^ (STUN_COOKIE >> 16);
    if (!port) {
        return 0;
    }
    if (attribute.bytes[1] == 1 && attribute.length == 8) {
        datagram_endpoint_ipv4(endpoint, read_word(attribute.bytes + 4) ^ STUN_COOKIE, port);
        return 1;
    }
    if (attribute.bytes[1] != 2 || attribute.length != 20) {
        return 0;
    }
    u8 address[16];
    for (u32 index = 0; index < sizeof(address); index++) {
        address[index] = attribute.bytes[4 + index] ^ message->bytes[4 + index];
    }
    datagram_endpoint_ipv6(endpoint, address, port, 0);
    return 1;
}

int stun_message_integrity(const StunMessage *message, const u8 *key, u32 key_length) {
    StunAttribute attribute;
    u8 tag[STUN_INTEGRITY_BYTES];
    if (!key || !key_length || !stun_message_attribute(message, STUN_MESSAGE_INTEGRITY, &attribute)) {
        return 0;
    }
    integrity_tag(message->bytes, attribute.offset, key, key_length, tag);
    u8 difference = 0;
    for (u32 index = 0; index < sizeof(tag); index++) {
        difference |= tag[index] ^ attribute.bytes[index];
    }
    return !difference;
}

int stun_message_error(const StunMessage *message) {
    StunAttribute attribute;
    if (!stun_message_attribute(message, STUN_ERROR_CODE, &attribute) || attribute.length < 4 ||
        attribute.bytes[2] < 3 || attribute.bytes[2] > 6 || attribute.bytes[3] > 99) {
        return 0;
    }
    return attribute.bytes[2] * 100 + attribute.bytes[3];
}

u32 stun_attribute_uint(const StunAttribute *attribute) {
    return attribute && attribute->length == 4 ? read_word(attribute->bytes) : 0;
}
