#include "pack_repository.h"
#include "server_pack_resources.h"
#include "conversion/pack_manifest.h"
#include "conversion/pack_binary_json.h"
#include "conversion/pack_json.h"
#include "pack_catalogue.h"
#include "../state.h"
#include "../world_transfer/world_transfer_fs.h"
#include "pack_view.h"

void *pack_repository_register_directory(void *repository, const char *directory, int source) {
    char path[WT_FS_MAX_PATH];
    NativeJsonValue manifest;
    if (!repository || !wt_fs_join(path, sizeof(path), directory, "manifest.json") ||
        !pack_json_read(path, &manifest)) {
        if (!repository || !wt_fs_join(path, sizeof(path), directory, "pack_manifest.json") ||
            !pack_json_read(path, &manifest)) {
            return nullptr;
        }
    }
    PackIdentity identity;
    int valid = pack_identity_parse(pack_json_member(&manifest, "header"), &identity);
    u32 modules = pack_manifest_module_types(&manifest);
    pack_json_release(&manifest);
    if (!valid) {
        return nullptr;
    }
    if (!pack_manifest_convert(directory, identity.uuid, identity.version)) {
        return nullptr;
    }
    if (!wt_fs_join(path, sizeof(path), directory, "pack_manifest.json") || !pack_binary_json_convert(path)) {
        return nullptr;
    }
    if (!wt_fs_join(path, sizeof(path), directory, "")) {
        return nullptr;
    }
    NativeGstdString name;
    u32 scratch = 0;
    void *slot = reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector)(
        64, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!slot) {
        return nullptr;
    }
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&name, path, &scratch);
    reinterpret_cast<void *(*)(void *, void *, int, int, int)>(SEAM_ResourcePack_ctor)(slot, &name, 0, source, 0);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&name);
    void *created = slot;
    int bound = (modules & PACK_MODULE_RESOURCES) ? server_pack_resources_bind_native(created, directory)
                                                  : server_pack_resources_bind(created, directory, nullptr);
    if (!bound) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(created))[NATIVE_VTBL_DELETE])(created);
        return nullptr;
    }
    void *registered = reinterpret_cast<void *(*)(void *, void **, void *, void *)>(
        SEAM_ResourcePackRepository_registerHelper)(repository, &slot, nullptr, nullptr);
    if (!registered) {
        server_pack_resources_unbind(created);
    }
    if (slot) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(slot))[NATIVE_VTBL_DELETE])(slot);
    }
    return registered;
}

static int erase(void *vector, void *pointer) {
    void ***view = static_cast<void ***>(vector);
    for (void **entry = view[0]; entry != view[1]; entry++) {
        if (*entry != pointer) {
            continue;
        }
        for (void **next = entry + 1; next != view[1]; next++) {
            next[-1] = *next;
        }
        view[1]--;
        *view[1] = nullptr;
        return 1;
    }
    return 0;
}

void pack_repository_unregister(void *repository, void *pack) {
    if (!repository || !pack) {
        return;
    }
    void *metadata = static_cast<PackView *>(pack)->metadata;
    int owned = erase(static_cast<u8 *>(repository) + 4, pack) || erase(static_cast<u8 *>(repository) + 16, pack);
    if (erase(static_cast<u8 *>(repository) + 28, metadata) || erase(static_cast<u8 *>(repository) + 40, metadata)) {
        reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackMetadataOwnedPointer_destroy)(&metadata);
    }
    server_pack_resources_unbind(pack);
    if (owned) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(pack))[NATIVE_VTBL_DELETE])(pack);
    }
}
