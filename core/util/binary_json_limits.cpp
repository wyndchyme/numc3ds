#include "binary_json_limits.h"
#include <cstddef>
#include "binary_json_format.h"

enum {
    VALUE_LIMIT = 4096,
    DEPTH_LIMIT = 32,
    MINIMUM_DOCUMENT_BYTES = BINARY_JSON_SECTION_COUNT * sizeof(u32) + sizeof(BinaryJsonValue),
    FLOAT32_EXPONENT_MASK = 0x7F800000u
};

struct Section {
    const u8 *bytes;
    u32 count;
};

struct Frame {
    u32 type;
    u32 start;
    u32 next;
    u32 end;
};

static u32 read_word(const u8 *bytes) {
    return bytes[0] | (static_cast<u32>(bytes[1]) << 8) | (static_cast<u32>(bytes[2]) << 16) |
           (static_cast<u32>(bytes[3]) << 24);
}

static BinaryJsonValue read_value(Section section, u32 index) {
    const u8 *record = section.bytes + index * sizeof(BinaryJsonValue);
    BinaryJsonValue value;
    value.type = read_word(record + offsetof(BinaryJsonValue, type));
    value.value = read_word(record + offsetof(BinaryJsonValue, value));
    value.offset = read_word(record + offsetof(BinaryJsonValue, offset));
    return value;
}

static BinaryJsonMember read_member(Section section, u32 index) {
    const u8 *record = section.bytes + index * sizeof(BinaryJsonMember);
    BinaryJsonMember member;
    member.hash = read_word(record + offsetof(BinaryJsonMember, hash));
    member.name = read_word(record + offsetof(BinaryJsonMember, name));
    member.value = read_word(record + offsetof(BinaryJsonMember, value));
    return member;
}

static u32 read_array_index(Section section, u32 index) {
    return read_word(section.bytes + index * sizeof(u32));
}

static int string_valid(Section section, u32 offset, u32 *scanned, u32 budget) {
    if (offset >= section.count || (offset && section.bytes[offset - 1u])) {
        return 0;
    }
    do {
        if (*scanned == budget || offset == section.count) {
            return 0;
        }
        (*scanned)++;
    } while (section.bytes[offset++]);
    return 1;
}

int binary_json_limits_validate(const u8 *bytes, u32 length) {
    static const u32 strides[BINARY_JSON_SECTION_COUNT] = {[BINARY_JSON_VALUES] = sizeof(BinaryJsonValue),
                                                           [BINARY_JSON_STRINGS] = sizeof(u8),
                                                           [BINARY_JSON_ARRAY_INDICES] = sizeof(u32),
                                                           [BINARY_JSON_MEMBERS] = sizeof(BinaryJsonMember),
                                                           [BINARY_JSON_MEMBER_NAMES] = sizeof(u8)};
    Section sections[BINARY_JSON_SECTION_COUNT];
    Frame frames[DEPTH_LIMIT];
    u8 seen[VALUE_LIMIT / 8] = {};
    u32 offset = 0;
    u32 index = 0;
    u32 depth = 0;
    u32 visited = 0;
    u32 scanned = 0;
    if (!bytes || length < MINIMUM_DOCUMENT_BYTES) {
        return 0;
    }
    for (u32 section = 0; section < BINARY_JSON_SECTION_COUNT; section++) {
        if (length - offset < sizeof(u32)) {
            return 0;
        }
        u32 count = read_word(bytes + offset);
        offset += sizeof(u32);
        if (count > (length - offset) / strides[section]) {
            return 0;
        }
        sections[section] = (Section){bytes + offset, count};
        offset += count * strides[section];
    }
    Section values = sections[BINARY_JSON_VALUES];
    Section arrays = sections[BINARY_JSON_ARRAY_INDICES];
    Section members = sections[BINARY_JSON_MEMBERS];
    Section strings = sections[BINARY_JSON_STRINGS];
    Section names = sections[BINARY_JSON_MEMBER_NAMES];
    if (offset != length || !values.count || values.count > VALUE_LIMIT) {
        return 0;
    }
    for (u32 child = 0; child < arrays.count; child++) {
        if (read_array_index(arrays, child) >= values.count) {
            return 0;
        }
    }
    for (u32 child = 0; child < members.count; child++) {
        BinaryJsonMember member = read_member(members, child);
        if (member.value >= values.count || !string_valid(names, member.name, &scanned, length)) {
            return 0;
        }
    }
    for (;;) {
        if (index >= values.count || (seen[index / 8u] & (1u << (index & 7u)))) {
            return 0;
        }
        seen[index / 8u] |= static_cast<u8>(1u << (index & 7u));
        visited++;
        BinaryJsonValue value = read_value(values, index);
        if (value.type >= BINARY_JSON_TYPE_COUNT) {
            return 0;
        }
        if (value.type == BINARY_JSON_BOOLEAN && value.value > 1u) {
            return 0;
        }
        if (value.type == BINARY_JSON_FLOAT && (value.value & FLOAT32_EXPONENT_MASK) == FLOAT32_EXPONENT_MASK) {
            return 0;
        }
        if (value.type == BINARY_JSON_STRING && !string_valid(strings, value.offset, &scanned, length)) {
            return 0;
        }
        if (value.type == BINARY_JSON_ARRAY || value.type == BINARY_JSON_OBJECT) {
            Section children;
            if (value.type == BINARY_JSON_ARRAY) {
                children = arrays;
            } else {
                children = members;
            }
            if (value.offset > children.count || value.value > children.count - value.offset || depth == DEPTH_LIMIT) {
                return 0;
            }
            if (value.value) {
                frames[depth++] = (Frame){value.type, value.offset, value.offset, value.offset + value.value};
            }
        }
        while (depth && frames[depth - 1u].next == frames[depth - 1u].end) {
            depth--;
        }
        if (!depth) {
            return visited == values.count;
        }
        Frame *frame = &frames[depth - 1u];
        u32 child = frame->next++;
        if (frame->type == BINARY_JSON_ARRAY) {
            index = read_array_index(arrays, child);
        } else {
            BinaryJsonMember member = read_member(members, child);
            if (child > frame->start) {
                BinaryJsonMember previous = read_member(members, child - 1u);
                if (previous.hash >= member.hash) {
                    return 0;
                }
            }
            index = member.value;
        }
    }
}
