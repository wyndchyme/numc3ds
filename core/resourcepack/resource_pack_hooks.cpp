#include "global_resources_recovery.h"
#include "pack_resource_merge.h"
#include "pack_extension_textures.h"
#include "pack_extension_language.h"
#include "pack_binary_resource.h"
#include "../external_loader.h"
#include "resource_pack_hooks.h"
#include "resource_pack_colormap.h"
#include "resource_pack_service.h"
#include "world_pack_service.h"
#include "pack_dependency_lookup.h"
#include "pack_repository_order.h"
#include "server_pack_resources.h"
#include "server_pack_texture.h"
#include "resource_read_cache.h"
#include "pack_resource_enumeration.h"
#include "behavior_pack_service.h"
#include "conversion/pack_asset_reader.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../util/string_util.h"
#include "../../state.h"
#include "../../seams.h"

enum {
    PACK_LOADED_FILE_HASHES = 0x28,
    PACK_LOADED_FILE_COUNT = 0x2C,
};

using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);
using StrAssignRangeFn = void (*)(void *str, const char *buf, u32 len);
using VectorStringPushBackFn = void (*)(void *vec, void *str_obj);

constinit static NuMC3DS_Hook s_init_packs_hook{};
constinit static NuMC3DS_Hook s_load_resource_hook{};
constinit static NuMC3DS_Hook s_has_resource_hook{};
constinit static NuMC3DS_Hook s_get_file_hook{};
constinit static NuMC3DS_Hook s_resource_location_path_hook{};
constinit static NuMC3DS_Hook s_resource_location_read_hook{};

static int native_index_contains(void *pack, const char *path) {
    const u32 *hashes = *reinterpret_cast<const u32 **>(static_cast<u8 *>(pack) + PACK_LOADED_FILE_HASHES);
    int count = *reinterpret_cast<int *>(static_cast<u8 *>(pack) + PACK_LOADED_FILE_COUNT);
    if (!path || count <= 0) {
        return 0;
    }
    u32 hash = reinterpret_cast<u32 (*)(const char *)>(SEAM_StringUtils_hashCode)(path);
    int first = 0;
    int end = count;
    while (first < end) {
        int middle = first + (end - first) / 2;
        if (hashes[middle] == hash) {
            return 1;
        }
        if (hashes[middle] < hash) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return 0;
}

static void on_init_packs(void *repo, void *manager) {
    reinterpret_cast<void (*)(void *, void *)>(s_init_packs_hook.trampoline)(repo, manager);
    resource_pack_service_register_custom_packs(repo);
    behavior_pack_service_discover(repo);
}

static int load_resource(void *pack, void *rel_path_str, void *out_data) {
    if (!pack || !out_data) {
        return 0;
    }
    if (server_pack_resources_contains(pack)) {
        char filename[WT_FS_MAX_PATH];
        const char *relative = rel_path_str ? *static_cast<const char **>(rel_path_str) : nullptr;
        u8 *bytes = nullptr;
        u32 length = 0;
        if (relative && server_pack_resources_path(pack, relative, filename, sizeof(filename)) &&
            pack_asset_read_file(filename, &bytes, &length) == 1) {
            reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(
                out_data, reinterpret_cast<const char *>(bytes), length);
            s->host.heap_free(bytes);
            return 1;
        } else {
            reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(out_data, "", 0);
        }
        return 0;
    }
    const char *path = *reinterpret_cast<const char **>(static_cast<numc3ds_u8 *>(pack) + 8);
    if (path && (path[0] == 's' && path[1] == 'd' && path[2] == 'm' && path[3] == 'c')) {
        const char *rel_path = rel_path_str ? *static_cast<const char **>(rel_path_str) : nullptr;
        char *file_bytes = nullptr;
        u32 file_len = 0;
        if (rel_path && resource_pack_service_load_file(path, rel_path, &file_bytes, &file_len)) {
            reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(out_data, file_bytes, file_len);
            s->host.heap_free(file_bytes);
            return 1;
        }
        reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(out_data, "", 0);
        return 0;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(s_load_resource_hook.trampoline)(pack, rel_path_str, out_data);
    return *static_cast<u32 *>(out_data) && *reinterpret_cast<const u32 *>(*static_cast<u32 *>(out_data) - 4u) != 0;
}

static int on_load_resource(void *pack, void *rel_path_str, void *out_data) {
    if (resource_read_cache_read(pack, rel_path_str, out_data)) {
        return 1;
    }
    int result = load_resource(pack, rel_path_str, out_data);
    if (result) {
        resource_read_cache_store(pack, rel_path_str, out_data);
    }
    return result;
}

static int on_has_resource(void *pack, void *rel_path_str) {
    if (!pack || !rel_path_str) {
        return 0;
    }
    if (server_pack_resources_contains(pack)) {
        char filename[WT_FS_MAX_PATH];
        const char *relative = *static_cast<const char **>(rel_path_str);
        return server_pack_resources_path(pack, relative, filename, sizeof(filename));
    }
    const char *path = *reinterpret_cast<const char **>(static_cast<numc3ds_u8 *>(pack) + 8);
    if (path && (path[0] == 's' && path[1] == 'd' && path[2] == 'm' && path[3] == 'c')) {
        const char *rel_path = *static_cast<const char **>(rel_path_str);
        if (!rel_path || !rel_path[0]) {
            return 0;
        }
        return resource_pack_service_has_resource(pack, rel_path);
    }
    /* native presence means the file is on disk or in the index, so an index hit is enough, resource loading still
       checks the filesystem first */
    if (native_index_contains(pack, *static_cast<const char **>(rel_path_str))) {
        return 1;
    }
    return (reinterpret_cast<int (*)(void *, void *)>(s_has_resource_hook.trampoline))(pack, rel_path_str);
}

static void on_get_file(void *output, void *pack, void *resource) {
    if (server_pack_resources_contains(pack)) {
        char filename[WT_FS_MAX_PATH];
        const char *relative = resource ? *static_cast<const char **>(resource) : nullptr;
        u32 scratch = 0;
        int found = server_pack_resources_path(pack, relative, filename, sizeof(filename));
        if (!found && relative) {
            const u32 length = text_len(relative);
            char binary_name[WT_FS_MAX_PATH];
            if (length >= 5 && length + 1 < sizeof(binary_name) && streq(relative + length - 5, ".json")) {
                cp(binary_name, relative, length - 5);
                cp(binary_name + length - 5, ".bjson", sizeof(".bjson"));
                found = server_pack_resources_path(pack, binary_name, filename, sizeof(filename));
                if (found) {
                    // the native BJSON loader replaces the logical .json suffix before opening the file
                    cp(filename + text_len(filename) - 6, ".json", sizeof(".json"));
                }
            }
        }
        if (found) {
            u32 length = text_len(filename);
            if (length >= 5 && streq(filename + length - 5, ".3dst")) {
                /* the native texture loader changes .png to .3dst before opening */
                cp(filename + length - 5, ".png", 5);
            }
        }
        reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(output, found ? filename : "", &scratch);
        return;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(s_get_file_hook.trampoline)(output, pack, resource);
}

int resource_pack_resolve_native_cache(void *location, void *output) {
    return (reinterpret_cast<int (*)(void *, void *)>(s_resource_location_path_hook.trampoline))(location, output);
}

static int on_resource_location_path(void *location, void *output) {
    char filename[WT_FS_MAX_PATH];
    const char *resource = location ? *static_cast<const char **>(location) : nullptr;
    if (output && server_pack_resources_compiled_path(resource, filename, sizeof(filename))) {
        reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(output, filename, text_len(filename));
        return 1;
    }
    /* the native mapping prepends the package root, which breaks absolute SD paths such as SD skin geometry
       ResourceLoader_loadBinaryFile then reads them through the SD hook */
    if (output && resource && text_len(resource) >= 6 && !__builtin_memcmp(resource, "sdmc:/", 6)) {
        reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(output, resource, text_len(resource));
        return 1;
    }
    return (reinterpret_cast<int (*)(void *, void *)>(s_resource_location_path_hook.trampoline))(location, output);
}

static int on_resource_location_read(void *location, void *output) {
    char filename[WT_FS_MAX_PATH];
    const char *resource = location ? *static_cast<const char **>(location) : nullptr;
    int merged = output ? pack_resource_merge_read(resource, output) : 0;
    if (merged < 0) {
        external_loader_failed();
        return 0;
    }
    if (merged) {
        return 1;
    }
    if (output && server_pack_resources_compiled_path(resource, filename, sizeof(filename))) {
        u8 *bytes = nullptr;
        u32 length = 0;
        int result = pack_asset_read_file(filename, &bytes, &length);
        if (result == 1) {
            reinterpret_cast<StrAssignRangeFn>(SEAM_StdString_assignRange)(
                output, reinterpret_cast<const char *>(bytes), length);
            s->host.heap_free(bytes);
        }
        return result == 1;
    }
    return (reinterpret_cast<int (*)(void *, void *)>(s_resource_location_read_hook.trampoline))(location, output);
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 exp0, u32 exp1) {
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = exp0;
    hook->expected[1] = exp1;
    return s->host.install_hook(hook);
}

int resource_pack_install_hooks() {
    resource_pack_service_init();

    int result = pack_repository_order_install();
    if (result) {
        return result;
    }
    result = resource_pack_colormap_install();
    if (result) {
        return result;
    }
    result = pack_dependency_lookup_install();
    if (result) {
        return result;
    }

    result = pack_resource_enumeration_install();
    if (result) {
        return result;
    }

    result = server_pack_texture_install_hooks();
    if (result) {
        return result;
    }

    result = install(&s_init_packs_hook, SEAM_ResourcePackRepository_initPacks, reinterpret_cast<u32>(on_init_packs),
                     0xE5801000u, 0xE1A00000u);
    if (result) {
        return result;
    }

    result = install(&s_load_resource_hook, SEAM_ResourcePack_loadResource, reinterpret_cast<u32>(on_load_resource),
                     0xE92D40F0u, 0xE24DD00Cu);
    if (result) {
        return result;
    }

    result = install(&s_has_resource_hook, SEAM_ResourcePack_hasResource, reinterpret_cast<u32>(on_has_resource),
                     0xE92D41F0u, 0xE1A06000u);
    if (result) {
        return result;
    }

    result = install(&s_get_file_hook, SEAM_ResourcePack_getFile, reinterpret_cast<u32>(on_get_file), 0xE92D4070u,
                     0xE1A04001u);
    if (result) {
        return result;
    }
    result = install(&s_resource_location_path_hook, SEAM_ResourceLocation_dispatchSlot18,
                     reinterpret_cast<u32>(on_resource_location_path), 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = install(&s_resource_location_read_hook, SEAM_ResourceLocation_dispatchSlot10,
                     reinterpret_cast<u32>(on_resource_location_read), 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }

    result = world_pack_service_install();
    if (result) {
        return result;
    }
    result = global_resources_recovery_install();
    if (!result) {
        result = pack_binary_resource_install();
    }
    if (!result) {
        result = pack_extension_textures_install();
    }
    if (!result) {
        result = pack_extension_language_install();
    }
    return result ? result : resource_read_cache_install();
}
