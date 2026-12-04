#include "chunk_packet_validation.h"

enum NbtTagType {
    NBT_END = 0,
    NBT_BYTE = 1,
    NBT_SHORT = 2,
    NBT_INT = 3,
    NBT_LONG = 4,
    NBT_FLOAT = 5,
    NBT_DOUBLE = 6,
    NBT_BYTE_ARRAY = 7,
    NBT_STRING = 8,
    NBT_LIST = 9,
    NBT_COMPOUND = 10,
    NBT_INT_ARRAY = 11,
};

struct PacketCursor {
    const u8 *data;
    u32 remaining;
};

/* bound the native NBT loader's recursive calls on the game thread's stack */
enum { MAX_TAG_DEPTH = 64, SUBCHUNK_BYTES = 10240 };

static int skip(PacketCursor *cursor, u32 size) {
    if (size > cursor->remaining) {
        return 0;
    }
    cursor->data += size;
    cursor->remaining -= size;
    return 1;
}

static int byte(PacketCursor *cursor, u32 *value) {
    if (!cursor->remaining) {
        return 0;
    }
    *value = *cursor->data++;
    --cursor->remaining;
    return 1;
}

static int varint(PacketCursor *cursor, u32 bits, u32 *value) {
    u32 result = 0;
    for (u32 shift = 0; shift < bits; shift += 7) {
        u32 part;
        if (!byte(cursor, &part) || (bits - shift < 7 && (part >> (bits - shift)))) {
            return 0;
        }
        if (shift < 32) {
            result |= (part & 0x7Fu) << shift;
        }
        if (!(part & 0x80u)) {
            *value = result;
            return 1;
        }
    }
    return 0;
}

static int count(PacketCursor *cursor, u32 *value) {
    u32 encoded;
    if (!varint(cursor, 32, &encoded) || (encoded & 1)) {
        return 0;
    }
    *value = encoded >> 1;
    return *value <= cursor->remaining;
}

static int string(PacketCursor *cursor) {
    u32 size;
    return varint(cursor, 32, &size) && skip(cursor, size);
}

/* packet IDataInput uses ZigZag integers and varint-prefixed strings */
static int tag(PacketCursor *cursor, u32 type, u32 depth) {
    u32 size, value;
    if (depth > MAX_TAG_DEPTH) {
        return 0;
    }
    switch (type) {
        case NBT_BYTE:
            return skip(cursor, 1);
        case NBT_SHORT:
            return skip(cursor, 2);
        case NBT_INT:
            return varint(cursor, 32, &value);
        case NBT_LONG:
            return varint(cursor, 64, &value);
        case NBT_FLOAT:
            return skip(cursor, 4);
        case NBT_DOUBLE:
            return skip(cursor, 8);
        case NBT_BYTE_ARRAY:
            return count(cursor, &size) && skip(cursor, size);
        case NBT_STRING:
            return string(cursor);
        case NBT_LIST:
            if (!byte(cursor, &type) || !varint(cursor, 32, &value)) {
                return 0;
            }
            /* MCPE treats nonpositive signed list lengths as empty */
            size = value & 1u ? 0 : value >> 1;
            if (size > cursor->remaining || (size && (type == NBT_END || type > NBT_INT_ARRAY))) {
                return 0;
            }
            for (u32 i = 0; i < size; i++) {
                if (!tag(cursor, type, depth + 1)) {
                    return 0;
                }
            }
            return 1;
        case NBT_COMPOUND:
            while (byte(cursor, &type)) {
                if (type == NBT_END) {
                    return 1;
                }
                if (!string(cursor) || !tag(cursor, type, depth + 1)) {
                    return 0;
                }
            }
            return 0;
        case NBT_INT_ARRAY:
            if (!count(cursor, &size) || size > 0x7FFFFFFFu / 4) {
                return 0;
            }
            for (u32 i = 0; i < size; i++) {
                if (!varint(cursor, 32, &value)) {
                    return 0;
                }
            }
            return 1;
        default:
            return 0;
    }
}

int chunk_packet_validate(const u8 *data, u32 size) {
    PacketCursor cursor = {data, size};
    u32 subchunks, value;
    if (!data || !byte(&cursor, &subchunks) || subchunks > 16) {
        return 0;
    }
    for (u32 i = 0; i < subchunks; i++) {
        if (!byte(&cursor, &value) || value != 0 || !skip(&cursor, SUBCHUNK_BYTES)) {
            return 0;
        }
    }
    u32 entries;
    if (!skip(&cursor, 0x300) || !byte(&cursor, &value) || !skip(&cursor, value) || !count(&cursor, &entries) ||
        entries > cursor.remaining / 3) {
        return 0;
    }
    for (u32 i = 0; i < entries; i++) {
        if (!varint(&cursor, 32, &value) || !skip(&cursor, 2)) {
            return 0;
        }
    }
    while (cursor.remaining) {
        if (!byte(&cursor, &value) || value != NBT_COMPOUND || !string(&cursor) || !tag(&cursor, value, 0)) {
            return 0;
        }
    }
    return 1;
}
