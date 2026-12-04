#include "pack_storage_cache.h"
#include "../util/string_util.h"

/* the player clears these folders, NuMC3DS only deletes entries it fails to finish writing */
static const char *const roots[PACK_STORAGE_COUNT] = {
    [PACK_STORAGE_DOWNLOADS] = "sdmc:/Minecraft 3DS/cache/resourcepacks/downloads",
    [PACK_STORAGE_STACKS] = "sdmc:/Minecraft 3DS/cache/resourcepacks/stacks",
    [PACK_STORAGE_HOST] = "sdmc:/Minecraft 3DS/cache/resourcepacks/host",
    [PACK_STORAGE_FINGERPRINTS] = "sdmc:/Minecraft 3DS/cache/resourcepacks/fingerprints",
};

const char *pack_storage_cache_root(PackStorageKind kind) {
    return static_cast<u32>(kind) < PACK_STORAGE_COUNT ? roots[kind] : nullptr;
}

const char *pack_storage_cache_entry(PackStorageKind kind, const char *path) {
    const char *root = pack_storage_cache_root(kind);
    if (!root || !path || !text_starts_with(path, root)) {
        return nullptr;
    }
    const char *rest = path + text_len(root);
    return *rest == '/' ? rest + 1 : nullptr;
}
