#include "pack_binary_json.h"
#include <cstddef>
#include "pack_asset_reader.h"
#include "../../util/binary_json_format.h"
#include "../../util/binary_json_limits.h"
#include "../../state.h"
#include "../../util/native_json.h"

struct BinaryJsonReader {
    const u8 *sections[BINARY_JSON_SECTION_COUNT];
};

static u32 binary_word(const u8 *bytes) {
    return bytes[0] | static_cast<u32>(bytes[1]) << 8 | static_cast<u32>(bytes[2]) << 16 |
           static_cast<u32>(bytes[3]) << 24;
}

static int decode(const BinaryJsonReader *reader, u32 index, NativeJsonValue *out) {
    const u8 *record = reader->sections[BINARY_JSON_VALUES] + index * sizeof(BinaryJsonValue);
    u32 type = binary_word(record + offsetof(BinaryJsonValue, type));
    u32 value = binary_word(record + offsetof(BinaryJsonValue, value));
    u32 offset = binary_word(record + offsetof(BinaryJsonValue, offset));
    zero(out, sizeof(*out));
    switch (type) {
        case BINARY_JSON_NULL:
            return 1;
        case BINARY_JSON_BOOLEAN:
            native_json_value_construct_bool(out, value != 0);
            return 1;
        case BINARY_JSON_INTEGER:
            native_json_value_construct_int(out, static_cast<int>(value));
            return 1;
        case BINARY_JSON_FLOAT: {
            float number;
            cp(&number, &value, sizeof(number));
            native_json_value_construct_double(out, static_cast<double>(number));
            return 1;
        }
        case BINARY_JSON_STRING: {
            NativeGstdString text = {};
            u32 scratch = 0;
            reinterpret_cast<StrCtor>(SEAM_StrCtor)(
                &text, reinterpret_cast<const char *>(reader->sections[BINARY_JSON_STRINGS]) + offset, &scratch);
            native_json_value_construct_string(out, &text);
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&text);
            return 1;
        }
        case BINARY_JSON_ARRAY:
        case BINARY_JSON_OBJECT:
            break;
        default:
            return 0;
    }
    const char *empty = type == BINARY_JSON_ARRAY ? "[]" : "{}";
    if (!pack_json_parse(reinterpret_cast<const u8 *>(empty), 2, out)) {
        return 0;
    }
    for (u32 i = 0; i < value; i++) {
        const char *name = nullptr;
        u32 child;
        if (type == BINARY_JSON_ARRAY) {
            child = binary_word(reader->sections[BINARY_JSON_ARRAY_INDICES] + (offset + i) * sizeof(u32));
        } else {
            const u8 *member = reader->sections[BINARY_JSON_MEMBERS] + (offset + i) * sizeof(BinaryJsonMember);
            name = reinterpret_cast<const char *>(reader->sections[BINARY_JSON_MEMBER_NAMES]) +
                   binary_word(member + offsetof(BinaryJsonMember, name));
            child = binary_word(member + offsetof(BinaryJsonMember, value));
        }
        NativeJsonValue decoded;
        if (!decode(reader, child, &decoded)) {
            pack_json_release(out);
            return 0;
        }
        if (type == BINARY_JSON_ARRAY) {
            native_json_value_append(out, &decoded);
        } else {
            void *destination = native_json_value_insert_cstring(out, name);
            native_json_value_assign(destination, &decoded);
        }
        pack_json_release(&decoded);
    }
    return 1;
}

int pack_binary_json_read(const char *path, NativeJsonValue *out) {
    u8 *bytes = nullptr;
    u32 length = 0;
    zero(out, sizeof(*out));
    if (pack_asset_read_file(path, &bytes, &length) != 1) {
        return 0;
    }
    int success = 0;
    if (binary_json_limits_validate(bytes, length)) {
        static const u32 strides[BINARY_JSON_SECTION_COUNT] = {sizeof(BinaryJsonValue), sizeof(u8), sizeof(u32),
                                                               sizeof(BinaryJsonMember), sizeof(u8)};
        BinaryJsonReader reader;
        u32 offset = 0;
        for (u32 i = 0; i < BINARY_JSON_SECTION_COUNT; i++) {
            u32 count = binary_word(bytes + offset);
            reader.sections[i] = bytes + offset + sizeof(u32);
            offset += sizeof(u32) + count * strides[i];
        }
        success = decode(&reader, 0, out);
    }
    s->host.heap_free(bytes);
    return success;
}
