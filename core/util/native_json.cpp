#include "native_json.h"
#include "json_limits.h"

enum { NATIVE_JSON_DEPTH_LIMIT = 64, NATIVE_JSON_TOKEN_LIMIT = 65536 };

namespace {

struct alignas(8) NativeJsonReader {
    u8 storage[0x74];
    bool allow_comments;
    bool strict_root;
    u8 tail[0x0a];
};
static_assert(sizeof(NativeJsonReader) == 0x80);
static_assert(offsetof(NativeJsonReader, allow_comments) == 0x74);
static_assert(offsetof(NativeJsonReader, strict_root) == 0x75);

int parse(const u8 *bytes, u32 length, NativeJsonValue *value, bool strict) {
    if (!value) {
        return 0;
    }
    zero(value, sizeof(*value));
    if (!json_limits_validate(bytes, length, NATIVE_JSON_DEPTH_LIMIT, NATIVE_JSON_TOKEN_LIMIT)) {
        return 0;
    }
    NativeJsonReader reader{};
    reinterpret_cast<void (*)(void *)>(SEAM_TagResourceReader_constructor)(&reader);
    if (strict) {
        reader.allow_comments = false;
        reader.strict_root = true;
    }
    int valid = reinterpret_cast<int (*)(void *, const u8 *, const u8 *, void *, int)>(SEAM_TagResourceReader_parse)(
        &reader, bytes, bytes + length, value, !strict);
    reinterpret_cast<void (*)(void *)>(SEAM_TagResourceReader_destructor)(&reader);
    if (!valid) {
        native_json_release(value);
    }
    return valid;
}

}  // namespace

int native_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value) {
    return parse(bytes, length, value, false);
}

int native_json_parse_strict(const u8 *bytes, u32 length, NativeJsonValue *value) {
    return parse(bytes, length, value, true);
}

void native_json_release(NativeJsonValue *value) {
    reinterpret_cast<void (*)(void *)>(SEAM_Tag_destructByType)(value);
    zero(value, sizeof(*value));
}

void *native_json_member(void *object, const char *name) {
    NativeGstdString key = {};
    u32 scratch = 0;
    if (!object || !native_json_is_object(object)) {
        return nullptr;
    }
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&key, name, &scratch);
    void *value = native_json_value_find(object, &key);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&key);
    return value;
}

u32 native_json_size(void *value) {
    return value ? native_json_value_size(value) : 0;
}

int native_json_is_array(void *value) {
    return value && !native_json_value_is_null(value) && native_json_value_is_array_or_null(value);
}

int native_json_bool(void *value) {
    return value && native_json_value_is_bool(value) && native_json_value_as_bool(value, 0);
}

int native_json_read_int64(void *value, s64 *number) {
    if (!value || !number || !(native_json_value_is_int(value) || native_json_value_is_uint(value))) {
        return 0;
    }
    *number = native_json_value_as_int64(value);
    return 1;
}

void *native_json_index(void *array, u32 index) {
    if (!native_json_is_array(array) || index >= native_json_size(array)) {
        return nullptr;
    }
    return native_json_value_at(array, index);
}

const char *native_json_string(void *value) {
    if (!value || !native_json_value_is_string(value)) {
        return nullptr;
    }
    return *static_cast<const char **>(value);
}

int native_json_value_as_string(NativeGstdString *out, void *value) {
    if (!value ||
        !(native_json_value_is_string(value) || native_json_value_is_bool(value) || native_json_value_is_null(value))) {
        return 0;
    }
    NativeGstdString fallback;
    native_string_construct(&fallback, "");
    reinterpret_cast<void (*)(void *, void *, const void *)>(SEAM_Json_Value_asString)(out, value, &fallback);
    native_string_release(&fallback);
    return 1;
}

NativeJsonMemberNames::NativeJsonMemberNames(void *object) {
    if (native_json_is_object(object)) {
        native_json_value_member_names(&names_, object);
    }
}

NativeJsonMemberNames::~NativeJsonMemberNames() {
    for (auto *name = begin(); name != end(); name++) {
        native_string_release(name);
    }
    if (names_.begin) {
        reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
            begin(), (names_.capacity - names_.begin) / sizeof(NativeGstdString), 0);
    }
}
