#include "pack_json.h"
#include "../../util/native_json.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/resourcepack/application_trace.h"

enum { PACK_JSON_MAX_BYTES = 2 * 1024 * 1024 };

int pack_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value) {
    if (!value) {
        return 0;
    }
    zero(value, sizeof(*value));
    if (length > PACK_JSON_MAX_BYTES || !native_json_parse(bytes, length, value)) {
        return 0;
    }
    if (!native_json_is_object(value) &&
        (native_json_value_is_null(value) || !native_json_value_is_array_or_null(value))) {
        native_json_release(value);
        return 0;
    }
    return 1;
}

int pack_json_read(const char *path, NativeJsonValue *value) {
    WtFsFile file;
    if (!value) {
        return 0;
    }
    zero(value, sizeof(*value));
    if (!wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long length;
    if (!wt_fs_get_file_size(&file, &length) || length <= 0 || length > PACK_JSON_MAX_BYTES) {
        wt_fs_close_file(&file);
        return 0;
    }
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(length)));
    if (!bytes) {
        wt_fs_close_file(&file);
        return 0;
    }
    u32 read;
    int valid = wt_fs_read(&file, 0, bytes, length, &read) && read == length;
    wt_fs_close_file(&file);
    if (valid) {
        valid = pack_json_parse(bytes, length, value);
    }
    s->host.heap_free(bytes);
    return valid;
}

int pack_json_write(const char *path, NativeJsonValue *value) {
    NativeGstdString text = {};
    WtFsFile file;
    int success = 0;
    const char *stage = "serialize_failed";
    /* r0 is the returned string and r1 is the value, as in BaseCommandBlock::save */
    native_json_value_write_string(&text, value);
    const char *bytes;
    u32 length;
    if (!native_string_view(&text, &bytes, &length) || length > PACK_JSON_MAX_BYTES) {
        goto cleanup;
    }
    if (wt_fs_exists(path, nullptr) && !wt_fs_delete_file(path)) {
        stage = "remove_failed";
        goto cleanup;
    }
    stage = "create_failed";
    if (!wt_fs_create_file(path, length)) {
        goto cleanup;
    }
    stage = "open_failed";
    if (!wt_fs_open_file(path, 1, &file)) {
        goto cleanup;
    }
    u32 written;
    success = wt_fs_write(&file, 0, bytes, length, &written) && written == length;
    stage = success ? "written" : "write_failed";
    wt_fs_close_file(&file);
cleanup:
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("json_write", stage, path, success));
    if (text.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&text);
    }
    return success;
}

int pack_json_export(NativeJsonValue *value, const PackExportStream *stream, u32 *size) {
    NativeGstdString text = {};
    *size = 0;
    native_json_value_write_string(&text, value);
    const char *bytes;
    u32 length;
    int success = native_string_view(&text, &bytes, &length) && length <= PACK_JSON_MAX_BYTES;
    if (success && stream && length) {
        success = stream->write(stream->context, bytes, length);
    }
    if (success) {
        *size = length;
    }
    if (text.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&text);
    }
    return success;
}

void pack_json_release(NativeJsonValue *value) {
    native_json_release(value);
}

void *pack_json_member(void *object, const char *name) {
    return native_json_member(object, name);
}

u32 pack_json_size(void *value) {
    return native_json_size(value);
}

void *pack_json_index(void *array, u32 index) {
    return native_json_index(array, index);
}

const char *pack_json_string(void *value) {
    return native_json_string(value);
}

int pack_json_copy_member(void *object, const char *name, void *value) {
    if (!object || !name || !value || native_json_value_is_null(value)) {
        return 0;
    }
    void *destination = native_json_value_insert_cstring(object, name);
    native_json_value_assign(destination, value);
    return 1;
}

int pack_json_visit(void *object, PackJsonVisitFn visit, void *context) {
    NativeVector names = {};
    int success = 1;
    if (!object || !visit || !native_json_is_object(object)) {
        return 0;
    }
    native_json_value_member_names(&names, object);
    for (u32 cursor = names.begin; cursor != names.end; cursor += sizeof(NativeGstdString)) {
        NativeGstdString *name = reinterpret_cast<NativeGstdString *>(cursor);
        if (success) {
            void *value = native_json_value_find(object, name);
            success = visit(context, reinterpret_cast<const char *>(name->handle), value);
        }
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(name);
    }
    if (names.begin) {
        u32 capacity = (names.capacity - names.begin) / sizeof(NativeGstdString);
        reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(names.begin), capacity, 0);
    }
    return success;
}

int pack_json_set_string(void *object, const char *name, const char *text) {
    NativeGstdString string = {};
    NativeJsonValue value;
    u32 scratch = 0;
    zero(&value, sizeof(value));
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&string, text, &scratch);
    native_json_value_construct_string(&value, &string);
    int success = pack_json_copy_member(object, name, &value);
    pack_json_release(&value);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&string);
    return success;
}

int pack_json_set_uint(void *object, const char *name, u32 number) {
    NativeJsonValue value = {};
    if (number > 0x7FFFFFFFu) {
        return 0;
    }
    native_json_value_construct_int(&value, static_cast<int>(number));
    int success = pack_json_copy_member(object, name, &value);
    pack_json_release(&value);
    return success;
}
