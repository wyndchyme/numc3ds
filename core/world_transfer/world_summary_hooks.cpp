#include "world_transfer_service.h"
#include "../world/world_thumbnail.h"
#include "../world/world_meta.h"
#include "world_summary_hooks.h"
#include "world_summary.h"
#include "../hook_manager.h"
#include "../state.h"

enum {
    LEVEL_STORAGE_WORLD_IDENTIFIER = 0x28,
};

constinit static NuMC3DS_Hook list_hook{}, path_size_hook{}, save_marker_hook{}, file_exists_hook{}, stream_hook{};
constinit static unsigned wt_summary_enumerating{};

using WtListByMapFn = void (*)(void *, void *, void *);
using WtPathSizeFn = unsigned long long (*)(void *);
using WtSaveMarkerFn = void (*)(void *);

static void wt_on_list_by_map(void *source, void *map, void *list) {
    if (wt_summary_vector_populate(list)) {
        return;
    }
    u32 prior = wt_summary_enumerating;
    if (!prior) {
        wt_summary_begin();
    }
    wt_summary_enumerating = 1;
    reinterpret_cast<WtListByMapFn>(list_hook.trampoline)(source, map, list);
    wt_summary_enumerating = prior;
    if (!prior) {
        wt_summary_end();
    }
    wt_summary_vector_save(list);
}

static unsigned long long wt_on_path_size(void *path) {
    unsigned long long cached, size;
    char world_id[128];
    if (wt_summary_lookup_path(path, &cached)) {
        return cached;
    }
    if (wt_summary_extract_world_id(path, world_id, sizeof(world_id))) {
        size = wt_summary_calculate_world_size(world_id);
        if (size > 0) {
            wt_summary_record_path(path, size);
            return size;
        }
    }
    size = reinterpret_cast<WtPathSizeFn>(path_size_hook.trampoline)(path);
    if (size > 0) {
        wt_summary_record_path(path, size);
    }
    return size;
}

static void wt_on_save_marker(void *storage) {
    reinterpret_cast<WtSaveMarkerFn>(save_marker_hook.trampoline)(storage);
    /* other worlds keep their cached sizes while the saved world is refreshed */
    if (storage) {
        char world_id[128];
        void *path_obj = static_cast<void *>(static_cast<char *>(storage) + LEVEL_STORAGE_WORLD_IDENTIFIER);
        if (wt_summary_extract_world_id(path_obj, world_id, sizeof(world_id))) {
            wt_summary_invalidate_world(world_id);
            {
                unsigned long long size = wt_summary_calculate_world_size_force_scan(world_id);
                if (size > 0) {
                    wt_meta_write(world_id, size, static_cast<u32>(wt_thumbnail_exists(world_id)));
                    wt_summary_record_path(path_obj, size);
                }
            }
            return;
        }
    }
    wt_summary_invalidate();
}

using WtFileExistsFn = int (*)(void *);
using WtAllocateFileStreamFn = u32 (*)(void *, const char *);

static int wt_on_file_exists(void *path_obj) {
    if (wt_summary_enumerating) {
        const char *text = wt_summary_string_text(path_obj);
        if (text && wt_summary_text_suffix(text, "import_lock")) {
            const char *cleanup_path = world_transfer_cleanup_path();
            if (cleanup_path) {
                if (wt_summary_match_substring(text, cleanup_path)) {
                    return 1;
                }
            }
            return 0;
        }
    }
    return (reinterpret_cast<WtFileExistsFn>(file_exists_hook.trampoline))(path_obj);
}

static u32 wt_on_allocate_file_stream(void *file_mgr, const char *path) {
    if (wt_summary_enumerating && path && wt_summary_text_is_resource_pack(path)) {
        return 0xFFFFFFFFu;
    }
    return (reinterpret_cast<WtAllocateFileStreamFn>(stream_hook.trampoline))(file_mgr, path);
}

static int wt_prepare_hook(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second) {
    if (!hook) {
        return 0;
    }
    zero(hook, sizeof(*hook));
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    return s->host.install_hook(hook) == 0;
}
static void wt_remove_hook(NuMC3DS_Hook *hook) {
    if (hook && hook->trampoline && s->host.remove_hook) {
        s->host.remove_hook(hook);
    }
    if (hook) {
        zero(hook, sizeof(*hook));
    }
}
void world_summary_hooks_remove() {
    wt_remove_hook(&stream_hook);
    wt_remove_hook(&file_exists_hook);
    wt_remove_hook(&save_marker_hook);
    wt_remove_hook(&path_size_hook);
    wt_remove_hook(&list_hook);
}
int world_summary_hooks_install() {
    if (!s->host.remove_hook) {
        return 0;
    }
    if (!wt_prepare_hook(&list_hook, SEAM_ExternalFileLevelStorageSource_getLevelListByMap,
                         reinterpret_cast<u32>(wt_on_list_by_map), 0xE92D4070u, 0xE1A04001u)) {
        goto fail;
    }
    if (!wt_prepare_hook(&path_size_hook, SEAM_File_getPathSize, reinterpret_cast<u32>(wt_on_path_size), 0xE92D4030u,
                         0xE24DD024u)) {
        goto fail;
    }
    if (!wt_prepare_hook(&save_marker_hook, SEAM_FixedSlotStorage_writeSaveMarker,
                         reinterpret_cast<u32>(wt_on_save_marker), 0xE92D4010u, 0xE1A04000u)) {
        goto fail;
    }
    if (!wt_prepare_hook(&file_exists_hook, SEAM_File_exists, reinterpret_cast<u32>(wt_on_file_exists), 0xE92D4030u,
                         0xE24DDF43u)) {
        goto fail;
    }
    if (!wt_prepare_hook(&stream_hook, SEAM_FileManager_allocateFileStreamFromPath,
                         reinterpret_cast<u32>(wt_on_allocate_file_stream), 0xE92D4030u, 0xE24DD00Cu)) {
        goto fail;
    }
    return 1;
fail:
    world_summary_hooks_remove();
    return 0;
}
