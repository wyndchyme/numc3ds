#include "pack_binary_json.h"
#include "../../util/native_json.h"
#include "../../util/binary_json_format.h"
#include "../resource_pack_discovery.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

enum { BINARY_JSON_BYTE_LIMIT = 4 * 1024 * 1024, BINARY_JSON_DEPTH_LIMIT = 64 };

struct BinaryJsonCounts {
    u32 values;
    u32 strings;
    u32 arrays;
    u32 members;
    u32 names;
};

struct BinaryJsonWriter {
    BinaryJsonCounts counts;
    BinaryJsonCounts cursor;
    BinaryJsonValue *values;
    u8 *strings;
    u32 *arrays;
    BinaryJsonMember *members;
    u8 *names;
};

struct BinaryJsonObject {
    BinaryJsonWriter *writer;
    u32 depth;
    u32 next_member;
};

static int measure_value(BinaryJsonWriter *writer, void *value, u32 depth);
static int encode_value(BinaryJsonWriter *writer, void *value, u32 depth, u32 *index);

static int measure_member(void *context, const char *name, void *value) {
    BinaryJsonObject *object = static_cast<BinaryJsonObject *>(context);
    u32 length = text_len(name) + 1;
    object->writer->counts.members++;
    if (length > BINARY_JSON_BYTE_LIMIT - object->writer->counts.names) {
        return 0;
    }
    object->writer->counts.names += length;
    return measure_value(object->writer, value, object->depth + 1);
}

static int measure_value(BinaryJsonWriter *writer, void *value, u32 depth) {
    if (!value || depth > BINARY_JSON_DEPTH_LIMIT ||
        writer->counts.values >= BINARY_JSON_BYTE_LIMIT / sizeof(BinaryJsonValue)) {
        return 0;
    }
    writer->counts.values++;
    if (native_json_is_object(value)) {
        BinaryJsonObject object = {writer, depth, 0};
        return pack_json_visit(value, measure_member, &object);
    }
    if (native_json_value_is_array_or_null(value) && !native_json_value_is_null(value)) {
        u32 count = pack_json_size(value);
        if (count > BINARY_JSON_BYTE_LIMIT / sizeof(u32) - writer->counts.arrays) {
            return 0;
        }
        writer->counts.arrays += count;
        for (u32 index = 0; index < count; index++) {
            if (!measure_value(writer, pack_json_index(value, index), depth + 1)) {
                return 0;
            }
        }
    } else if (pack_json_string(value)) {
        u32 length = text_len(pack_json_string(value)) + 1;
        if (length > BINARY_JSON_BYTE_LIMIT - writer->counts.strings) {
            return 0;
        }
        writer->counts.strings += length;
    }
    return 1;
}

static int encode_member(void *context, const char *name, void *value) {
    BinaryJsonObject *object = static_cast<BinaryJsonObject *>(context);
    BinaryJsonWriter *writer = object->writer;
    BinaryJsonMember *member = &writer->members[object->next_member++];
    u32 length = text_len(name) + 1;
    member->hash = resource_pack_joaat_hash(name);
    member->name = writer->cursor.names;
    cp(writer->names + writer->cursor.names, name, length);
    writer->cursor.names += length;
    return encode_value(writer, value, object->depth + 1, &member->value);
}

static int encode_value(BinaryJsonWriter *writer, void *value, u32 depth, u32 *index) {
    if (depth > BINARY_JSON_DEPTH_LIMIT || writer->cursor.values >= writer->counts.values) {
        return 0;
    }
    *index = writer->cursor.values++;
    BinaryJsonValue *encoded = &writer->values[*index];
    if (native_json_value_is_null(value)) {
        encoded->type = BINARY_JSON_NULL;
        return 1;
    }
    if (native_json_value_is_bool(value)) {
        encoded->type = BINARY_JSON_BOOLEAN;
        encoded->value = native_json_value_as_bool(value, 0) != 0;
        return 1;
    }
    if (native_json_value_is_int(value) || native_json_value_is_uint(value)) {
        s64 integer = native_json_value_as_int64(value);
        if (integer < -2147483648LL || integer > 2147483647LL) {
            return 0;
        }
        encoded->type = BINARY_JSON_INTEGER;
        encoded->value = static_cast<u32>(integer);
        return 1;
    }
    const char *text = pack_json_string(value);
    if (text) {
        u32 length = text_len(text) + 1;
        encoded->type = BINARY_JSON_STRING;
        encoded->value = resource_pack_joaat_hash(text);
        encoded->offset = writer->cursor.strings;
        cp(writer->strings + writer->cursor.strings, text, length);
        writer->cursor.strings += length;
        return 1;
    }
    if (native_json_is_object(value)) {
        u32 count = pack_json_size(value);
        u32 first = writer->cursor.members;
        BinaryJsonObject object = {writer, depth, first};
        encoded->type = BINARY_JSON_OBJECT;
        encoded->value = count;
        encoded->offset = first;
        writer->cursor.members += count;
        if (!pack_json_visit(value, encode_member, &object)) {
            return 0;
        }
        for (u32 member = first + 1; member < first + count; member++) {
            BinaryJsonMember entry = writer->members[member];
            u32 position = member;
            while (position > first && writer->members[position - 1].hash > entry.hash) {
                writer->members[position] = writer->members[position - 1];
                position--;
            }
            if ((position > first && writer->members[position - 1].hash == entry.hash) ||
                (position < member && writer->members[position].hash == entry.hash)) {
                return 0;
            }
            writer->members[position] = entry;
        }
        return 1;
    }
    if (native_json_value_is_array_or_null(value)) {
        u32 count = pack_json_size(value);
        u32 first = writer->cursor.arrays;
        encoded->type = BINARY_JSON_ARRAY;
        encoded->value = count;
        encoded->offset = first;
        writer->cursor.arrays += count;
        for (u32 child = 0; child < count; child++) {
            if (!encode_value(writer, pack_json_index(value, child), depth + 1, &writer->arrays[first + child])) {
                return 0;
            }
        }
        return 1;
    }
    if (native_json_value_is_double(value)) {
        double number = native_json_value_as_double(value);
        if (!(number >= -3.402823466e38 && number <= 3.402823466e38)) {
            return 0;
        }
        float narrowed = static_cast<float>(number);
        encoded->type = BINARY_JSON_FLOAT;
        cp(&encoded->value, &narrowed, sizeof(narrowed));
        return 1;
    }
    return 0;
}

static int write_section(WtFsFile *file, u32 *offset, const void *bytes, u32 count, u32 stride) {
    u32 length = count * stride;
    u32 written;
    if (!wt_fs_write_unflushed(file, *offset, &count, sizeof(count), &written) || written != sizeof(count)) {
        return 0;
    }
    *offset += sizeof(count);
    if (length && (!wt_fs_write_unflushed(file, *offset, bytes, length, &written) || written != length)) {
        return 0;
    }
    *offset += length;
    return 1;
}

int pack_binary_json_write(const char *path, void *root) {
    BinaryJsonWriter writer = {};
    WtFsFile file;
    if (!path || !measure_value(&writer, root, 0)) {
        return 0;
    }
    u64 total = BINARY_JSON_SECTION_COUNT * sizeof(u32) +
                static_cast<u64>(writer.counts.values) * sizeof(BinaryJsonValue) + writer.counts.strings +
                static_cast<u64>(writer.counts.arrays) * sizeof(u32) +
                static_cast<u64>(writer.counts.members) * sizeof(BinaryJsonMember) + writer.counts.names;
    if (total > BINARY_JSON_BYTE_LIMIT) {
        return 0;
    }
    u8 *storage = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(total) + 3u * sizeof(u32)));
    if (!storage) {
        return 0;
    }
    zero(storage, static_cast<u32>(total) + 3u * sizeof(u32));
    writer.values = reinterpret_cast<BinaryJsonValue *>(storage);
    u32 offset = writer.counts.values * sizeof(BinaryJsonValue);
    writer.strings = storage + offset;
    offset = (offset + writer.counts.strings + 3u) & ~3u;
    writer.arrays = reinterpret_cast<u32 *>(storage + offset);
    offset += writer.counts.arrays * sizeof(u32);
    writer.members = reinterpret_cast<BinaryJsonMember *>(storage + offset);
    offset += writer.counts.members * sizeof(BinaryJsonMember);
    writer.names = storage + offset;
    u32 root_index;
    int success = encode_value(&writer, root, 0, &root_index);
    if (success && (!wt_fs_exists(path, nullptr) || wt_fs_delete_file(path)) && wt_fs_create_file(path, total)) {
        if (wt_fs_open_file(path, 1, &file)) {
            offset = 0;
            success = write_section(&file, &offset, writer.values, writer.counts.values, sizeof(BinaryJsonValue)) &&
                      write_section(&file, &offset, writer.strings, writer.counts.strings, sizeof(u8)) &&
                      write_section(&file, &offset, writer.arrays, writer.counts.arrays, sizeof(u32)) &&
                      write_section(&file, &offset, writer.members, writer.counts.members, sizeof(BinaryJsonMember)) &&
                      write_section(&file, &offset, writer.names, writer.counts.names, sizeof(u8)) && offset == total &&
                      wt_fs_flush(&file);
            wt_fs_close_file(&file);
        } else {
            success = 0;
        }
        if (!success) {
            wt_fs_delete_file(path);
        }
    } else {
        success = 0;
    }
    s->host.heap_free(storage);
    return success;
}

int pack_binary_json_convert(const char *source) {
    NativeJsonValue root;
    char output[WT_FS_MAX_PATH];
    u32 length = source ? text_len(source) : 0;
    if (length < 5 || length + 2 > sizeof(output) || !pack_json_read(source, &root)) {
        return 0;
    }
    cp(output, source, length - 5);
    cp(output + length - 5, ".bjson", 7);
    int success = pack_binary_json_write(output, &root);
    pack_json_release(&root);
    return success;
}
