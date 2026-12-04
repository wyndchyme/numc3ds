#include "discovery.h"
#include "../protocol/wire.h"
#include "../raknet/offline_magic.h"

static const u8 discovery_announcement_header[4] = {0x4du, 0x43u, 0x50u, 0x45u};

static int discovery_append_byte(u8 *output, u32 capacity, u32 *length, u8 value) {
    if (!output || !length || *length >= capacity) {
        return WIRE_NO_SPACE;
    }
    output[*length] = value;
    *length += 1;
    return WIRE_OK;
}

static int discovery_append_text(u8 *output, u32 capacity, u32 *length, const char *text, u32 text_length, int escape) {
    int result;
    if (text_length && !text) {
        return WIRE_INVALID_ARGUMENT;
    }
    for (u32 i = 0; i < text_length; i++) {
        if (escape && (text[i] == ';' || text[i] == '\\')) {
            result = discovery_append_byte(output, capacity, length, '\\');
            if (result) {
                return result;
            }
        }
        result = discovery_append_byte(output, capacity, length, static_cast<u8>(text[i]));
        if (result) {
            return result;
        }
    }
    return WIRE_OK;
}

static int discovery_append_u32(u8 *output, u32 capacity, u32 *length, u32 value) {
    char digits[11];
    u32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value);
    for (u32 i = 0; i < count; i++) {
        int result = discovery_append_byte(output, capacity, length, static_cast<u8>(digits[count - i - 1]));
        if (result) {
            return result;
        }
    }
    return WIRE_OK;
}

static int discovery_append_field(u8 *output, u32 capacity, u32 *length, const char *text, u32 text_length) {
    int result = discovery_append_byte(output, capacity, length, ';');
    if (result) {
        return result;
    }
    return discovery_append_text(output, capacity, length, text, text_length, 1);
}

static int discovery_append_u32_field(u8 *output, u32 capacity, u32 *length, u32 value) {
    int result = discovery_append_byte(output, capacity, length, ';');
    if (result) {
        return result;
    }
    return discovery_append_u32(output, capacity, length, value);
}

static int discovery_copy_field(char *destination, u32 capacity, const char *source, u32 length) {
    if (!destination || !source || !capacity || length >= capacity) {
        return WIRE_LIMIT;
    }
    cp(destination, source, length);
    destination[length] = '\0';
    return WIRE_OK;
}

static int discovery_parse_u32(const char *text, u32 length, u32 *value) {
    u32 result = 0;
    if (!text || !length || !value) {
        return WIRE_INVALID_VALUE;
    }
    for (u32 i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return WIRE_INVALID_VALUE;
        }
        u32 digit = static_cast<u32>(text[i] - '0');
        if (result > 429496729u || (result == 429496729u && digit > 5u)) {
            return WIRE_OVERFLOW;
        }
        result = result * 10u + digit;
    }
    *value = result;
    return WIRE_OK;
}

static int discovery_parse_u64(const char *text, u32 length, u64 *value) {
    u64 result = 0;
    if (!text || !length || !value) {
        return WIRE_INVALID_VALUE;
    }
    for (u32 i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return WIRE_INVALID_VALUE;
        }
        u64 digit = static_cast<u64>(text[i] - '0');
        if (result > 1844674407370955161ULL || (result == 1844674407370955161ULL && digit > 5u)) {
            return WIRE_OVERFLOW;
        }
        result = result * 10u + digit;
    }
    *value = result;
    return WIRE_OK;
}

static int discovery_valid_version(const char *text, u32 length) {
    if (!text || !length) {
        return 0;
    }
    for (u32 i = 0; i < length; i++) {
        if ((text[i] < '0' || text[i] > '9') && text[i] != '.') {
            return 0;
        }
    }
    return 1;
}

int discovery_build_unconnected_ping(void *output, u32 capacity, u64 timestamp, u64 client_guid, u32 *length) {
    WireWriter writer;
    if (!length) {
        return WIRE_INVALID_ARGUMENT;
    }
    *length = 0;
    wire_writer_init(&writer, output, capacity);
    int result = wire_write_u8(&writer, 0x01);
    if (result) {
        return result;
    }
    result = wire_write_be64(&writer, timestamp);
    if (result) {
        return result;
    }
    result = wire_write_bytes(&writer, raknet_offline_magic, RAKNET_OFFLINE_MAGIC_SIZE);
    if (result) {
        return result;
    }
    result = wire_write_be64(&writer, client_guid);
    if (result) {
        return result;
    }
    *length = wire_writer_size(&writer);
    return wire_writer_status(&writer);
}

int discovery_encode_announcement(const DiscoveryAdvertisement *advertisement, void *output, u32 capacity,
                                  u32 *length) {
    u8 *bytes = static_cast<u8 *>(output);
    u32 used = 0;
    if (!advertisement || !output || !length) {
        return WIRE_INVALID_ARGUMENT;
    }
    *length = 0;
    int result =
        discovery_append_text(bytes, capacity, &used, reinterpret_cast<const char *>(discovery_announcement_header),
                              sizeof(discovery_announcement_header), 0);
    if (result) {
        return result;
    }
    result = discovery_append_field(bytes, capacity, &used, advertisement->name, advertisement->name_length);
    if (result) {
        return result;
    }
    result = discovery_append_u32_field(bytes, capacity, &used, PROTOCOL_VERSION);
    if (result) {
        return result;
    }
    result = discovery_append_field(bytes, capacity, &used, advertisement->version, advertisement->version_length);
    if (result) {
        return result;
    }
    result = discovery_append_u32_field(bytes, capacity, &used, advertisement->current_players);
    if (result) {
        return result;
    }
    result = discovery_append_u32_field(bytes, capacity, &used, advertisement->maximum_players);
    if (result) {
        return result;
    }
    result = discovery_append_field(bytes, capacity, &used, advertisement->guid, advertisement->guid_length);
    if (result) {
        return result;
    }
    result = discovery_append_field(bytes, capacity, &used, advertisement->world, advertisement->world_length);
    if (result) {
        return result;
    }
    result = discovery_append_field(bytes, capacity, &used, advertisement->game_type, advertisement->game_type_length);
    if (result) {
        return result;
    }
    *length = used;
    return WIRE_OK;
}

int discovery_encode_unconnected_pong(const DiscoveryAdvertisement *advertisement, u64 timestamp, u64 server_guid,
                                      void *output, u32 capacity, u32 *length) {
    u8 announcement[MAX_ANNOUNCEMENT_BYTES];
    WireWriter writer;
    if (!advertisement || !output || !length) {
        return WIRE_INVALID_ARGUMENT;
    }
    u32 announcement_length;
    int result = discovery_encode_announcement(advertisement, announcement, sizeof(announcement), &announcement_length);
    if (result) {
        return result;
    }
    if (announcement_length > 0xffffu) {
        return WIRE_LIMIT;
    }
    *length = 0;
    wire_writer_init(&writer, output, capacity);
    result = wire_write_u8(&writer, 0x1cu);
    if (result) {
        return result;
    }
    result = wire_write_be64(&writer, timestamp);
    if (result) {
        return result;
    }
    result = wire_write_be64(&writer, server_guid);
    if (result) {
        return result;
    }
    result = wire_write_bytes(&writer, raknet_offline_magic, RAKNET_OFFLINE_MAGIC_SIZE);
    if (result) {
        return result;
    }
    result = wire_write_be16(&writer, static_cast<u16>(announcement_length));
    if (result) {
        return result;
    }
    result = wire_write_bytes(&writer, announcement, announcement_length);
    if (result) {
        return result;
    }
    *length = wire_writer_size(&writer);
    return wire_writer_status(&writer);
}

int discovery_decode_announcement(const void *payload, u32 length, DiscoveryRecord *record) {
    const u8 *bytes = static_cast<const u8 *>(payload);
    char fields[16][DISCOVERY_FIELD_BYTES];
    u32 field_lengths[16];
    u32 field = 0;
    u32 field_length = 0;
    int escaped = 0;
    if (!bytes || !record || !length) {
        return WIRE_INVALID_VALUE;
    }
    zero(record, sizeof(*record));
    zero(field_lengths, sizeof(field_lengths));
    for (u32 i = 0; i < length; i++) {
        u8 byte = bytes[i];
        if (escaped) {
            if (field < 16 && field_length + 1 < DISCOVERY_FIELD_BYTES) {
                fields[field][field_length++] = static_cast<char>(byte);
            }
            escaped = 0;
        } else if (byte == '\\') {
            escaped = 1;
        } else if (byte == ';') {
            if (field < 16) {
                fields[field][field_length] = '\0';
                field_lengths[field++] = field_length;
            }
            field_length = 0;
        } else {
            if (field < 16 && field_length + 1 < DISCOVERY_FIELD_BYTES) {
                fields[field][field_length++] = static_cast<char>(byte);
            }
        }
    }
    if (escaped) {
        return WIRE_INVALID_VALUE;
    }
    if (field < 16) {
        fields[field][field_length] = '\0';
        field_lengths[field++] = field_length;
    }
    if (field < 4 || field_lengths[0] != sizeof(discovery_announcement_header) ||
        !bytes_equal(fields[0], discovery_announcement_header,
                               sizeof(discovery_announcement_header)) ||
        field_lengths[1] == 0 || field_lengths[2] == 0 || field_lengths[3] == 0) {
        return WIRE_INVALID_VALUE;
    }
    if (!discovery_valid_version(fields[3], field_lengths[3])) {
        return WIRE_INVALID_VALUE;
    }
    int result = discovery_parse_u32(fields[2], field_lengths[2], &record->protocol);
    if (result) {
        return result;
    }
    record->current_players = -1;
    record->maximum_players = -1;
    if (field > 4 && field_lengths[4]) {
        u32 parsed;
        result = discovery_parse_u32(fields[4], field_lengths[4], &parsed);
        if (result) {
            return result;
        }
        record->current_players = static_cast<s32>(parsed);
    }
    if (field > 5 && field_lengths[5]) {
        u32 parsed;
        result = discovery_parse_u32(fields[5], field_lengths[5], &parsed);
        if (result) {
            return result;
        }
        record->maximum_players = static_cast<s32>(parsed);
    }
    result = discovery_copy_field(record->name, sizeof(record->name), fields[1], field_lengths[1]);
    if (result) {
        return result;
    }
    result = discovery_copy_field(record->version, sizeof(record->version), fields[3], field_lengths[3]);
    if (result) {
        return result;
    }
    if (field > 6 && field_lengths[6] > 0) {
        (void)discovery_copy_field(record->guid, sizeof(record->guid), fields[6], field_lengths[6]);
        (void)discovery_parse_u64(fields[6], field_lengths[6], &record->server_guid);
    } else {
        record->guid[0] = '\0';
    }
    if (field > 7 && field_lengths[7] > 0) {
        (void)discovery_copy_field(record->world, sizeof(record->world), fields[7], field_lengths[7]);
    } else {
        record->world[0] = '\0';
    }
    if (field > 8 && field_lengths[8] > 0) {
        (void)discovery_copy_field(record->game_type, sizeof(record->game_type), fields[8], field_lengths[8]);
    } else {
        record->game_type[0] = '\0';
    }
    return WIRE_OK;
}

int discovery_decode_unconnected_pong(const void *payload, u32 length, DiscoveryRecord *record) {
    const u8 *bytes = static_cast<const u8 *>(payload);
    WireReader reader;
    if (!bytes || !record || !length) {
        return WIRE_INVALID_VALUE;
    }
    wire_reader_init(&reader, bytes, length);
    u8 packet_id;
    int result = wire_read_u8(&reader, &packet_id);
    if (result || packet_id != 0x1cu) {
        return WIRE_INVALID_VALUE;
    }
    u64 timestamp;
    result = wire_read_be64(&reader, &timestamp);
    if (result) {
        return result;
    }
    u64 server_guid;
    result = wire_read_be64(&reader, &server_guid);
    if (result) {
        return result;
    }
    const u8 *magic;
    result = wire_read_bytes(&reader, &magic, RAKNET_OFFLINE_MAGIC_SIZE);
    if (result) {
        return result;
    }
    if (!bytes_equal(magic, raknet_offline_magic, RAKNET_OFFLINE_MAGIC_SIZE)) {
        return WIRE_INVALID_VALUE;
    }
    u16 announcement_length;
    result = wire_read_be16(&reader, &announcement_length);
    if (result) {
        return result;
    }
    const u8 *announcement;
    result = wire_read_bytes(&reader, &announcement, announcement_length);
    if (result) {
        return result;
    }
    if (wire_reader_remaining(&reader) != 0) {
        return WIRE_INVALID_VALUE;
    }
    result = discovery_decode_announcement(announcement, announcement_length, record);
    if (!result && !record->server_guid) {
        record->server_guid = server_guid;
    }
    return result;
}

int discovery_record_same_identity(const DiscoveryRecord *left, const DiscoveryRecord *right) {
    if (!left || !right) {
        return 0;
    }
    if (left->guid[0] && right->guid[0] && text_equal_within(left->guid, right->guid, DISCOVERY_GUID_BYTES)) {
        return 1;
    }
    return datagram_endpoint_equal(&left->endpoint, &right->endpoint);
}
