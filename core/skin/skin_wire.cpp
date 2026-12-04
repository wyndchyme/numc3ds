#include "../util/texture_3dst_format.h"
#include "skin/skin_native_views.h"
#include "../../diagnostics/skin_trace.h"
#include "skin_wire.h"
#include "remote_skin_service.h"
#include "skin_service.h"
#include "skin_picker_hooks.h"
#include "skin_texture_decode.h"
#include "../util/string_util.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../../diagnostics/network_debug.h"
#include "../world_transfer/world_transfer_fs.h"

enum {
    APP_PLATFORM_VTBL_MAP_PATH = 83,
};

using AppPlatformSingletonFn = void *(*)();
using AppPlatformMapPathFn = void *(*)(void *out, void *platform, const void *path);
using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);

enum { SKIN_WIRE_HEADER_BYTES = sizeof(Texture3dstHeader), SKIN_WIRE_MAX_SOURCE_BYTES = 0x100000u };

static int sd_path(const char *path) {
    static const char prefix[] = "sdmc:";
    if (!path) {
        return 0;
    }
    for (u32 i = 0; prefix[i]; i++) {
        if (path[i] != prefix[i]) {
            return 0;
        }
    }
    return 1;
}

static int read_file(const char *path, u8 **bytes_out, u32 *length_out) {
    u32 file[6];
    u8 *bytes;
    if (!path || !bytes_out || !length_out || !s || !s->host.heap_alloc) {
        return 0;
    }
    zero(file, sizeof(file));
    *bytes_out = nullptr;
    *length_out = 0;
    if (sd_path(path)) {
        WtFsFile sd_file;
        u32 read = 0;
        if (!wt_fs_open_file(path, 0, &sd_file)) {
            return 0;
        }
        long long sd_size;
        if (!wt_fs_get_file_size(&sd_file, &sd_size) || sd_size <= 0 || sd_size > SKIN_WIRE_MAX_SOURCE_BYTES) {
            wt_fs_close_file(&sd_file);
            return 0;
        }
        bytes = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(sd_size)));
        int success = bytes && wt_fs_read(&sd_file, 0, bytes, static_cast<u32>(sd_size), &read) &&
                      read == static_cast<u32>(sd_size);
        wt_fs_close_file(&sd_file);
        if (!success) {
            if (bytes) {
                s->host.heap_free(bytes);
            }
            return 0;
        }
        *bytes_out = bytes;
        *length_out = static_cast<u32>(sd_size);
        return 1;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_constructor)(file);
    if (!reinterpret_cast<int (*)(void *, const char *)>(SEAM_ResourceFile_open)(file, path)) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    u32 size = reinterpret_cast<u32 (*)(void *)>(SEAM_ResourceFile_getSize)(file);
    if (!size || size > SKIN_WIRE_MAX_SOURCE_BYTES) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    bytes = static_cast<u8 *>(s->host.heap_alloc(size));
    if (!bytes) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    if (!reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_ResourceFile_read)(file, bytes, size)) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
        s->host.heap_free(bytes);
        return 0;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(file);
    *bytes_out = bytes;
    *length_out = size;
    return 1;
}

static u32 pica_morton(u32 x, u32 y) {
    return (x & 1u) | ((y & 1u) << 1) | ((x & 2u) << 1) | ((y & 2u) << 2) | ((x & 4u) << 2) | ((y & 4u) << 3);
}

static int build_from_path(const char *path, const char *skin_id, u8 slim, SkinWireAsset *asset) {
    u8 *source;
    u32 source_length;
    if (!read_file(path, &source, &source_length)) {
        return 0;
    }
    if (!skin_texture_decode(source, source_length, &asset->bytes, &asset->length)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_skin_wire_texture_rejected(path, source_length));
        s->host.heap_free(source);
        return 0;
    }
    s->host.heap_free(source);
    asset->skin_id = skin_id;
    asset->slim = slim;
    return 1;
}

static int build_3dst_path(char *out, unsigned capacity, const char *path) {
    if (!out || !capacity || !path) {
        return 0;
    }
    if (!wt_fs_copy_text(out, capacity, path)) {
        return 0;
    }
    unsigned int length = text_len(out);
    if (length < 4u || length + 2u > capacity) {
        return 0;
    }
    if (out[length - 4u] != '.' || !((out[length - 3u] == 'p' && out[length - 2u] == 'n' && out[length - 1u] == 'g') ||
                                     (out[length - 3u] == 't' && out[length - 2u] == 'g' && out[length - 1u] == 'a'))) {
        return 0;
    }
    out[length - 3u] = '3';
    out[length - 2u] = 'd';
    out[length - 1u] = 's';
    out[length] = 't';
    out[length + 1u] = '\0';
    return 1;
}

static int build_from_native_skin(void *skin, const char *skin_id, u8 slim, SkinWireAsset *asset) {
    u32 logical_path_string = 0;
    u32 mapped_path_string = 0;
    u32 scratch = 0;
    char texture_path[WT_FS_MAX_PATH];
    int result = 0;
    texture_path[0] = 0;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_skin_wire_native_begin(reinterpret_cast<u32>(skin), skin_id));
    if (!skin || !asset) {
        return 0;
    }
    const char *logical_path = static_cast<SkinNativeView *>(skin)->texture_path;
    if (sd_path(logical_path)) {
        return build_3dst_path(texture_path, sizeof(texture_path), logical_path) &&
               build_from_path(texture_path, skin_id, slim, asset);
    }
    void *platform = reinterpret_cast<AppPlatformSingletonFn>(SEAM_AppPlatform_singleton)();
    void **vtable = platform ? *static_cast<void ***>(platform) : nullptr;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_skin_wire_native_source(logical_path, reinterpret_cast<u32>(platform)));
    if (!logical_path || !logical_path[0] || !vtable || !vtable[APP_PLATFORM_VTBL_MAP_PATH]) {
        return 0;
    }
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&logical_path_string, logical_path, &scratch);
    reinterpret_cast<AppPlatformMapPathFn>(vtable[APP_PLATFORM_VTBL_MAP_PATH])(&mapped_path_string, platform,
                                                                               &logical_path_string);
    const char *mapped_path = reinterpret_cast<const char *>(mapped_path_string);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_skin_wire_mapped(mapped_path));
    if (mapped_path && build_3dst_path(texture_path, sizeof(texture_path), mapped_path)) {
        result = build_from_path(texture_path, skin_id, slim, asset);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_skin_wire_native_result(texture_path, result));
    if (mapped_path_string) {
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&mapped_path_string);
    }
    if (logical_path_string) {
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&logical_path_string);
    }
    return result;
}

static int skin_name_matches(const char *a, const char *b) {
    if (!a || !b) {
        return 0;
    }
    while (*a && *b) {
        char ca = (*a == '_') ? '-' : *a;
        char cb = (*b == '_') ? '-' : *b;
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

static void set_humanoid_model(SkinWireAsset *asset, u8 slim) {
    asset->slim = slim;
    asset->geometry_name = slim ? "geometry.humanoid.customSlim" : "geometry.humanoid.custom";
}

static void set_custom_skin_id(SkinWireAsset *asset, u8 slim) {
    /* Doesn't work with MCPE (for now) because 1.1.5 gets the models from SkinId, so custom 3D models won't show */
    asset->skin_id = slim ? SKIN_WIRE_CUSTOM_SLIM_ID : "Standard_Custom";
    set_humanoid_model(asset, slim);
}

int skin_wire_build_for_skin(void *current_skin, SkinWireAsset *asset) {
    const char *sname = nullptr;
    if (!asset) {
        return 0;
    }
    zero(asset, sizeof(*asset));

    if (current_skin) {
        sname = static_cast<SkinNativeView *>(current_skin)->name;
    }

    if (current_skin && sname) {
        for (int index = 0; index < skin_service_get_count(); index++) {
            CustomSkinEntry *entry = skin_service_get_entry(index);
            if (!entry || !entry->is_valid) {
                continue;
            }
            if (current_skin != entry->skin_instance && !skin_name_matches(sname, entry->name)) {
                continue;
            }
            if (!build_from_path(entry->texture_path, sname, 0, asset)) {
                return 0;
            }
            if (entry->model_type == SKIN_MODEL_CUSTOM_3D) {
                asset->is_custom_3d = 1;
                asset->geometry_name = entry->geometry_name;
                if (entry->geometry_path[0]) {
                    read_file(entry->geometry_path, &asset->geometry_data, &asset->geometry_data_len);
                }
            } else {
                set_custom_skin_id(asset, entry->model_type == SKIN_MODEL_SLIM);
            }
            return 1;
        }

        if (build_from_native_skin(current_skin, sname, 0, asset)) {
            u32 category = static_cast<SkinNativeView *>(current_skin)->category;
            if (category == 0xf28d5423u || category == 0xc0bfc9b3u) {
                u8 slim = category == 0xf28d5423u;
                const void *skin_pack = *static_cast<void *const *>(current_skin);
                set_humanoid_model(asset, slim);
                if (skin_picker_is_custom_pack(skin_pack)) {
                    set_custom_skin_id(asset, slim);
                } else if (skin_name_matches(sname, "Base_steve") || skin_name_matches(sname, "Base_alex")) {
                    asset->skin_id = slim ? "Standard_Alex" : "Standard_Steve";
                }
            } else {
                asset->is_custom_3d = 1;
                asset->geometry_name = sname;
            }
            const char *wire_id = remote_skin_service_wire_id(current_skin);
            if (wire_id) {
                asset->skin_id = wire_id;
            }
            return 1;
        }
        /* preserve the selected skin identity when texture decoding fails */
        return 0;
    }

    return 0;
}

int skin_wire_build(SkinWireAsset *asset) {
    void *repo = skin_picker_get_repository();
    void *skin = repo ? reinterpret_cast<void *(*)(void *)>(SEAM_SkinRepository_getCurrentSkin)(repo) : nullptr;
    if (!skin) {
        skin = skin_service_get_first_dynamic_skin();
    }
    return skin_wire_build_for_skin(skin, asset);
}

void skin_wire_release(SkinWireAsset *asset) {
    if (!asset) {
        return;
    }
    if (asset->bytes && s && s->host.heap_free) {
        s->host.heap_free(asset->bytes);
    }
    if (asset->geometry_data && s && s->host.heap_free) {
        s->host.heap_free(asset->geometry_data);
    }
    zero(asset, sizeof(*asset));
}

int skin_wire_encode_3dst(const numc3ds_u8 *src_rgba, u32 width, u32 height, numc3ds_u8 *dst_3dst, u32 dst_capacity,
                          u32 *out_length) {
    Texture3dstHeader header;

    if (!src_rgba || !dst_3dst || !out_length) {
        return 0;
    }
    if (width != 64u || (height != 32u && height != 64u)) {
        return 0;
    }

    u32 pixels = width * height;
    u32 total_size = SKIN_WIRE_HEADER_BYTES + pixels * 4u;
    if (dst_capacity < total_size) {
        return 0;
    }

    header.magic = TEXTURE_3DST_MAGIC;
    header.version = TEXTURE_3DST_VERSION;
    header.format = TEXTURE_3DST_RGBA8;
    header.storage_width = width;
    header.storage_height = height;
    header.width = width;
    header.height = height;
    header.mip_count = 1u;
    cp(dst_3dst, &header, sizeof(header));

    for (u32 y = 0; y < height; y++) {
        u32 gpu_y = height - 1u - y;
        for (u32 x = 0; x < width; x++) {
            u32 morton = pica_morton(x, gpu_y);
            u32 tiled_pixel = (gpu_y & ~7u) * width + (x & ~7u) * 8u + morton;
            const u8 *pixel = src_rgba + (y * width + x) * 4u;
            u8 *destination = dst_3dst + SKIN_WIRE_HEADER_BYTES + tiled_pixel * 4u;
            destination[0] = pixel[3];
            destination[1] = pixel[2];
            destination[2] = pixel[1];
            destination[3] = pixel[0];
        }
    }

    *out_length = total_size;
    return 1;
}
