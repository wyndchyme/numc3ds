#include "game_views.h"
#include "server_pack_native.h"
#include "server_pack_resources.h"
#include "world_pack_service.h"
#include "pack_catalogue.h"
#include "resource_pack_manager_view.h"
#include "pack_stack_runtime.h"
#include "conversion/pack_asset_reader.h"
#include "../state.h"
#include "../world_transfer/world_transfer_fs.h"
#include "resource_pack_packet_views.h"
#include "pack_view.h"

struct NativeServerPack {
    ServerPackOffer offer;
    char directory[WT_FS_MAX_PATH];
    void *pack;
    void *metadata;
    int local;
};

struct NativeStackEntry {
    void *pack;
    u32 flags;
};

struct ServerPackNative {
    void *game;
    void *repository;
    void *client_manager;
    NativeServerPack packs[SERVER_PACK_LIMIT];
    u32 count;
    PackStackRuntime *runtime;
    int activated;
    int catalogue_ready;
};

static void *native_allocate(u32 length) {
    return (reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector))(
        length, reinterpret_cast<void *>(SEAM_game_alloc_selector));
}

ServerPackNative *server_pack_native_begin(void *game) {
    if (!game) {
        return nullptr;
    }
    ServerPackNative *native;
    native = static_cast<ServerPackNative *>(s->host.heap_alloc(sizeof(*native)));
    if (native) {
        zero(native, sizeof(*native));
        native->game = game;
        world_pack_service_bind_game(game);
        native->repository = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackRepository)(game);
        {
            void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
            void *minecraft = client ? static_cast<ClientInstanceView *>(client)->storage_owner : nullptr;
            native->client_manager = minecraft ? static_cast<MinecraftView *>(minecraft)->client_pack_manager : nullptr;
        }
    }
    return native;
}

int server_pack_native_register(ServerPackNative *native, const ServerPackOffer *offer, const char *assets) {
    char directory[WT_FS_MAX_PATH];
    NativeGstdString path;
    u32 scratch = 0;
    if (!native || !native->repository || !offer || !assets || native->count == SERVER_PACK_LIMIT ||
        !wt_fs_copy_text(directory, sizeof(directory), assets)) {
        return 0;
    }
    u32 length = text_len(directory);
    if (length + 2 > sizeof(directory)) {
        return 0;
    }
    if (!length || directory[length - 1] != '/') {
        directory[length++] = '/';
        directory[length] = 0;
    }
    void *slot = native_allocate(64);
    if (!slot) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&path, directory, &scratch);
    reinterpret_cast<void *(*)(void *, void *, int, int, int)>(SEAM_ResourcePack_ctor)(slot, &path, 0, 2, 0);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&path);
    if (!server_pack_resources_bind_native(slot, assets) || !server_pack_resources_prepare_native(slot)) {
        server_pack_resources_unbind(slot);
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(slot))[NATIVE_VTBL_DELETE])(slot);
        return 0;
    }
    NativeServerPack *entry = &native->packs[native->count];
    entry->pack = slot;
    void *registered = reinterpret_cast<void *(*)(void *, void **, void *, void *)>(
        SEAM_ResourcePackRepository_registerHelper)(native->repository, &slot, nullptr, nullptr);
    if (!registered) {
        server_pack_resources_unbind(entry->pack);
        if (slot) {
            reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(slot))[NATIVE_VTBL_DELETE])(slot);
        }
        zero(entry, sizeof(*entry));
        return 0;
    }
    entry->pack = registered;
    entry->metadata = static_cast<PackView *>(registered)->metadata;
    entry->offer = *offer;
    zero(entry->offer.content_key, sizeof(entry->offer.content_key));
    entry->offer.key_length = 0;
    wt_fs_copy_text(entry->directory, sizeof(entry->directory), assets);
    native->count++;
    return 1;
}

int server_pack_native_use_local(ServerPackNative *native, const ServerPackOffer *offer) {
    if (!native || !offer || native->count == SERVER_PACK_LIMIT) {
        return -1;
    }
    if (!native->catalogue_ready) {
        native->catalogue_ready = pack_catalogue_refresh(native->game) ? 1 : -1;
    }
    PackIdentity identity;
    if (native->catalogue_ready < 0 || !wt_fs_copy_text(identity.uuid, sizeof(identity.uuid), offer->uuid) ||
        !wt_fs_copy_text(identity.version, sizeof(identity.version), offer->version)) {
        return 0;
    }
    for (u32 index = 0; identity.uuid[index]; index++) {
        if (identity.uuid[index] >= 'A' && identity.uuid[index] <= 'F') {
            identity.uuid[index] += 'a' - 'A';
        }
    }
    const PackCatalogueEntry *entry = pack_catalogue_find(&identity);
    if (!entry || !entry->pack) {
        return 0;
    }
    /* Built-in packs read directly from romfs; installed packs inventory their sources first, as for local worlds */
    if (!static_cast<PackView *>(entry->pack)->builtin_location && !server_pack_resources_prepare_native(entry->pack)) {
        return -1;
    }
    NativeServerPack *slot = &native->packs[native->count++];
    zero(slot, sizeof(*slot));
    slot->pack = entry->pack;
    slot->local = 1;
    slot->offer = *offer;
    zero(slot->offer.content_key, sizeof(slot->offer.content_key));
    slot->offer.key_length = 0;
    return 1;
}

static void *make_stack(ServerPackNative *native, const ServerPackNativeVector *ids) {
    void *packs[SERVER_PACK_LIMIT];
    ServerPackNativeVector selected = {packs, packs, packs + SERVER_PACK_LIMIT};
    const ServerPackNativeId *entry = static_cast<const ServerPackNativeId *>(ids->begin);
    u32 count = (reinterpret_cast<u32>(ids->end) - reinterpret_cast<u32>(ids->begin)) / sizeof(*entry);
    if (reinterpret_cast<u32>(ids->end) < reinterpret_cast<u32>(ids->begin) ||
        (reinterpret_cast<u32>(ids->end) - reinterpret_cast<u32>(ids->begin)) % sizeof(*entry) ||
        count > SERVER_PACK_LIMIT) {
        return nullptr;
    }
    for (u32 index = 0; index < count; index++) {
        char uuid[SERVER_PACK_ID_BYTES];
        char version[SERVER_PACK_ID_BYTES];
        void *found = nullptr;
        if (!server_pack_packets_text(&entry[index].uuid, uuid, sizeof(uuid)) ||
            !server_pack_packets_text(&entry[index].version, version, sizeof(version))) {
            return nullptr;
        }
        for (u32 candidate = 0; candidate < native->count; candidate++) {
            NativeServerPack *pack = &native->packs[candidate];
            if (streq(pack->offer.uuid, uuid) && streq(pack->offer.version, version)) {
                found = pack->pack;
                break;
            }
        }
        if (!found) {
            return nullptr;
        }
        packs[index] = found;
        selected.end = packs + index + 1;
    }
    void *stack = native_allocate(16);
    if (stack) {
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
            stack, &selected, native->repository);
    }
    return stack;
}

PackStackFingerprint *server_pack_native_prepare(ServerPackNative *native, const void *packet) {
    void *resources = nullptr;
    void *behavior = nullptr;
    void *resource_dependencies = nullptr;
    void *data = nullptr;
    ServerPackNativeVector empty = {};
    PackStackFingerprint *fingerprint = nullptr;
    if (!native || !packet) {
        return nullptr;
    }
    if (!pack_catalogue_refresh(native->game)) {
        return nullptr;
    }
    void *manager;
    manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(native->game);
    if (!manager) {
        return nullptr;
    }
    resources = make_stack(native, &static_cast<const ResourcePackStackPacketView *>(packet)->resource_packs);
    behavior = make_stack(native, &static_cast<const ResourcePackStackPacketView *>(packet)->behavior_packs);
    resource_dependencies = native_allocate(16);
    data = native_allocate(16);
    {
        if (!resources || !behavior || !resource_dependencies || !data) {
            if (resource_dependencies) {
                reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
                    resource_dependencies, &empty, native->repository);
            }
            if (data) {
                reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
                    data, &empty, native->repository);
            }
            goto cleanup;
        }
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
            resource_dependencies, &empty, native->repository);
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
            data, &empty, native->repository);
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_ResourcePackStack_getSplitStacks)(
            behavior, resource_dependencies, data);
        if (native->runtime) {
            pack_stack_runtime_close(native->runtime);
        }
        void *combined = pack_stack_native_combine(native->repository, resources, resource_dependencies);
        native->runtime = combined ? pack_stack_runtime_begin(manager, combined, data) : nullptr;
        pack_stack_native_destroy(&combined);
        fingerprint = pack_stack_runtime_fingerprint(native->runtime);
    }
cleanup:
    pack_stack_native_destroy(&data);
    pack_stack_native_destroy(&resource_dependencies);
    pack_stack_native_destroy(&behavior);
    pack_stack_native_destroy(&resources);
    return fingerprint;
}

int server_pack_native_set_compiled(ServerPackNative *native, const char *directory) {
    if (!native || !directory) {
        return 0;
    }
    for (u32 index = 0; index < native->count; index++) {
        if (native->packs[index].local) {
            continue;
        }
        if (!server_pack_resources_set_compiled(native->packs[index].pack, directory)) {
            return 0;
        }
    }
    return server_pack_resources_activate(directory);
}

int server_pack_native_apply(ServerPackNative *native, const void *packet) {
    void *client_resources = nullptr;
    void *server_data = nullptr;
    ServerPackNativeVector empty = {};
    int success = 0;
    if (!native || !packet || !native->client_manager) {
        return 0;
    }
    void *resources;
    resources = make_stack(native, &static_cast<const ResourcePackStackPacketView *>(packet)->resource_packs);
    void *behavior;
    behavior = make_stack(native, &static_cast<const ResourcePackStackPacketView *>(packet)->behavior_packs);
    void *resource_dependencies;
    resource_dependencies = native_allocate(16);
    void *data;
    data = native_allocate(16);
    if (resource_dependencies) {
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
            resource_dependencies, &empty, native->repository);
    }
    if (data) {
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(
            data, &empty, native->repository);
    }
    if (resources && behavior && resource_dependencies && data) {
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_ResourcePackStack_getSplitStacks)(
            behavior, resource_dependencies, data);
        void *combined = pack_stack_native_combine(native->repository, resources, resource_dependencies);
        pack_stack_native_destroy(&resources);
        resources = combined;
        client_resources = resources ? pack_stack_native_combine(native->repository, resources, nullptr) : nullptr;
        server_data = pack_stack_native_combine(native->repository, data, nullptr);
        if (!resources || !client_resources || !server_data) {
            goto cleanup;
        }
        void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(native->game);
        native->activated = 1;
        resource_pack_manager_set_group(manager, &resources, RESOURCE_PACK_GROUP_WORLD, 0, 0);
        resource_pack_manager_set_group(manager, &server_data, RESOURCE_PACK_GROUP_BEHAVIOR, 1, 1);
        resource_pack_manager_set_group(native->client_manager, &client_resources, RESOURCE_PACK_GROUP_WORLD, 0, 0);
        resource_pack_manager_set_group(native->client_manager, &data, RESOURCE_PACK_GROUP_BEHAVIOR, 1, 1);
        success = 1;
    }
cleanup:
    pack_stack_native_destroy(&server_data);
    pack_stack_native_destroy(&client_resources);
    pack_stack_native_destroy(&data);
    pack_stack_native_destroy(&resource_dependencies);
    pack_stack_native_destroy(&behavior);
    pack_stack_native_destroy(&resources);
    return success;
}

void server_pack_native_release_preparation(ServerPackNative *native) {
    if (native && native->runtime) {
        pack_stack_runtime_close(native->runtime);
        native->runtime = nullptr;
    }
}

static int erase_pointer(ServerPackNativeVector *vector, void *pointer) {
    void **entries = static_cast<void **>(vector->begin);
    u32 count = (reinterpret_cast<u32>(vector->end) - reinterpret_cast<u32>(vector->begin)) / sizeof(void *);
    for (u32 index = 0; index < count; index++) {
        if (entries[index] == pointer) {
            for (u32 next = index + 1; next < count; next++) {
                entries[next - 1] = entries[next];
            }
            entries[count - 1] = nullptr;
            vector->end = entries + count - 1;
            return 1;
        }
    }
    return 0;
}

void server_pack_native_close(ServerPackNative *native) {
    if (!native) {
        return;
    }
    if (native->runtime) {
        pack_stack_runtime_close(native->runtime);
    }
    server_pack_resources_deactivate();
    if (native->activated) {
        void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(native->game);
        resource_pack_manager_reset_group(manager, RESOURCE_PACK_GROUP_WORLD, 0);
        resource_pack_manager_reset_group(manager, RESOURCE_PACK_GROUP_BEHAVIOR, 1);
        if (native->client_manager) {
            resource_pack_manager_reset_group(native->client_manager, RESOURCE_PACK_GROUP_WORLD, 0);
            resource_pack_manager_reset_group(native->client_manager, RESOURCE_PACK_GROUP_BEHAVIOR, 1);
        }
    }
    for (u32 index = 0; index < native->count; index++) {
        NativeServerPack *pack = &native->packs[index];
        if (pack->local) {
            continue;
        }
        int owned = erase_pointer(reinterpret_cast<ServerPackNativeVector *>(static_cast<u8 *>(native->repository) + 4),
                                  pack->pack);
        if (!owned) {
            owned = erase_pointer(
                reinterpret_cast<ServerPackNativeVector *>(static_cast<u8 *>(native->repository) + 16), pack->pack);
        }
        if (erase_pointer(reinterpret_cast<ServerPackNativeVector *>(static_cast<u8 *>(native->repository) + 28),
                          pack->metadata) ||
            erase_pointer(reinterpret_cast<ServerPackNativeVector *>(static_cast<u8 *>(native->repository) + 40),
                          pack->metadata)) {
            reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackMetadataOwnedPointer_destroy)(&pack->metadata);
        }
        server_pack_resources_unbind(pack->pack);
        if (owned) {
            reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(pack->pack))[NATIVE_VTBL_DELETE])(pack->pack);
        }
    }
    s->host.heap_free(native);
}
