#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_asset_reader.h"
#include "pack_input_file.h"
#include "../resource_pack_hooks.h"
#include "../../commands/native_types.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum {
    RESOURCE_PACK_VTBL_READ_FILE = 2,
    RESOURCE_PACK_VTBL_CONTAINS_FILE = 5,
    RESOURCE_PACK_VTBL_RESOLVE_FILE = 3,
};

enum { ASSET_READ_LIMIT = 8 * 1024 * 1024 };

void pack_asset_read_string(void *pack, const NativeGstdString *path, NativeGstdString *output) {
    void **vtable = *static_cast<void ***>(pack);
    reinterpret_cast<void (*)(void *, const void *, void *)>(vtable[RESOURCE_PACK_VTBL_READ_FILE])(pack, path, output);
}

int pack_asset_read_native_cache(void *, const char *path, u8 **bytes, u32 *length) {
    u32 location[5] = {};
    NativeGstdString filename;
    u32 scratch = 0;
    int result = -1;
    u32 file[6];
    if (!bytes || !length || !path || !wt_fs_validate_relative(path)) {
        return -1;
    }
    *bytes = nullptr;
    *length = 0;
    reinterpret_cast<void (*)(void *, const char *, int)>(SEAM_ResourceLocation_ctor)(location, path, 6);
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&filename, "", &scratch);
    resource_pack_resolve_native_cache(location, &filename);
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_constructor)(file);
    const char *resolved;
    u32 resolved_length;
    if (native_string_view(&filename, &resolved, &resolved_length) && resolved_length) {
        /* ResourceFile applies the game's ROM/update path remapping before
           opening the file, direct nn::fs access bypasses that mapping */
        if (reinterpret_cast<int (*)(void *, const char *)>(SEAM_ResourceFile_open)(file, resolved)) {
            u32 size = reinterpret_cast<u32 (*)(void *)>(SEAM_ResourceFile_getSize)(file);
            if (size && size <= ASSET_READ_LIMIT) {
                *bytes = static_cast<u8 *>(s->host.heap_alloc(size));
                if (*bytes &&
                    reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_ResourceFile_read)(file, *bytes, size)) {
                    *length = size;
                    result = 1;
                }
            }
        } else {
            result = 0;
        }
    }
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_close)(file);
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
    if (result != 1 && *bytes) {
        s->host.heap_free(*bytes);
        *bytes = nullptr;
    }
    if (result != 1) {
        DIAGNOSTIC_IF_ENABLED(
            NET_LOG_INFO,
            diagnostic_pack_asset_reader_native_cache_read_failed(
                path, native_string_view(&filename, &resolved, &resolved_length) ? resolved : "", result));
    }
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&filename);
    return result;
}

int pack_asset_read_file(const char *path, u8 **bytes, u32 *length) {
    WtFsFile file;
    if (!bytes || !length) {
        return -1;
    }
    *bytes = nullptr;
    *length = 0;
    if (!path) {
        return -1;
    }
    if (!wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long size;
    if (!wt_fs_get_file_size(&file, &size) || size <= 0 || size > ASSET_READ_LIMIT) {
        wt_fs_close_file(&file);
        return -1;
    }
    *bytes = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(size)));
    if (!*bytes) {
        wt_fs_close_file(&file);
        return -1;
    }
    u32 read;
    int success = wt_fs_read(&file, 0, *bytes, size, &read) && read == size;
    wt_fs_close_file(&file);
    if (!success) {
        s->host.heap_free(*bytes);
        *bytes = nullptr;
        return -1;
    }
    *length = static_cast<u32>(size);
    return 1;
}

int pack_asset_read_sd(void *directory, const char *path, u8 **bytes, u32 *length) {
    char filename[WT_FS_MAX_PATH];
    if (!bytes || !length) {
        return -1;
    }
    *bytes = nullptr;
    *length = 0;
    if (!directory || !path || !wt_fs_validate_relative(path) ||
        !wt_fs_join(filename, sizeof(filename), static_cast<const char *>(directory), path)) {
        return -1;
    }
    return pack_asset_read_file(filename, bytes, length);
}

int pack_asset_read_native(void *pack, const char *path, u8 **bytes, u32 *length) {
    NativeGstdString resource = {};
    NativeGstdString name = {};
    u32 scratch = 0;
    int result = -1;
    if (!bytes || !length) {
        return -1;
    }
    *bytes = nullptr;
    *length = 0;
    if (!pack || !path || !wt_fs_validate_relative(path)) {
        return -1;
    }
    void **vtable;
    vtable = *static_cast<void ***>(pack);
    if (!vtable || !vtable[RESOURCE_PACK_VTBL_READ_FILE] || !vtable[RESOURCE_PACK_VTBL_CONTAINS_FILE]) {
        return -1;
    }
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&name, path, &scratch);
    /* reader slot 2 returns file bytes, slot 3 returns a texture filename */
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&resource, "", &scratch);
    /* a nonempty read establishes presence, avoiding a second lookup per texture */
    reinterpret_cast<void (*)(void *, void *, void *)>(vtable[RESOURCE_PACK_VTBL_READ_FILE])(pack, &name, &resource);
    const char *data;
    u32 size;
    if (!native_string_view(&resource, &data, &size) || !size) {
        if (!reinterpret_cast<int (*)(void *, void *)>(vtable[RESOURCE_PACK_VTBL_CONTAINS_FILE])(pack, &name)) {
            result = 0;
        }
        goto cleanup;
    }
    if (!native_string_view(&resource, &data, &size) || !size || size > ASSET_READ_LIMIT) {
        goto cleanup;
    }
    *bytes = static_cast<u8 *>(s->host.heap_alloc(size));
    if (!*bytes) {
        goto cleanup;
    }
    cp(*bytes, data, size);
    *length = size;
    result = 1;
cleanup:
    if (resource.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&resource);
    }
    if (name.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&name);
    }
    return result;
}

int pack_asset_input_native(void *pack, const char *path, char *filename, u32 capacity, u32 *bytes,
                            PackInputFile *file) {
    if (!pack || !path || !filename || !bytes || !wt_fs_validate_relative(path)) {
        return -1;
    }
    void **vtable = *static_cast<void ***>(pack);
    if (!vtable || !vtable[RESOURCE_PACK_VTBL_RESOLVE_FILE]) {
        return -1;
    }
    NativeGstdString name = {};
    NativeGstdString resolved = {};
    u32 scratch = 0;
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&name, path, &scratch);
    if (!reinterpret_cast<int (*)(void *, void *)>(vtable[RESOURCE_PACK_VTBL_CONTAINS_FILE])(pack, &name)) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&name);
        return 0;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(vtable[RESOURCE_PACK_VTBL_RESOLVE_FILE])(&resolved, pack, &name);
    int result = -1;
    u32 length;
    const char *text;
    if (native_string_view(&resolved, &text, &length) && length && wt_fs_copy_text(filename, capacity, text)) {
        if (length > 4 && streq(filename + length - 4, ".png")) {
            if (length + 2 > capacity) {
                goto done;
            }
            cp(filename + length - 4, ".3dst", 6);
        }
        if (pack_input_file_open_sized(filename, file, bytes)) {
            result = 1;
        }
    }
done:
    if (resolved.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&resolved);
    }
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&name);
    return result;
}
