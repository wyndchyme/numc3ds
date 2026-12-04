#include "pack_storage_cache.h"
#include "pack_stack_runtime.h"
#include "pack_catalogue.h"
#include "world_pack_selection.h"
#include "server_pack_resources.h"
#include "server_pack_identity.h"
#include "conversion/pack_asset_reader.h"
#include "../state.h"
#include "resource_pack_manager_view.h"

struct StackVector {
    void *begin, *end, *capacity;
};
struct StackEntry {
    void *pack;
    u32 flags;
};

struct PackStackRuntime {
    PackAssetLayer layers[PACK_STACK_MAX_LAYERS];
    const char *geometry[PACK_STACK_MAX_LAYERS];
    char base_geometry[64];
    u32 count;
    PackStackFingerprint *fingerprint;
    PackStackCache *cache;
};

void *pack_stack_native_create(void *repository, void *const *packs, u32 count) {
    StackVector vector = {const_cast<void **>(packs), const_cast<void **>(packs), const_cast<void **>(packs)};
    if (count) {
        vector.end = vector.capacity = const_cast<void **>(packs + count);
    }
    if (!repository || count >= PACK_STACK_MAX_LAYERS) {
        return nullptr;
    }
    void *stack = reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector)(
        16, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (stack) {
        reinterpret_cast<void *(*)(void *, void *, void *)>(SEAM_ResourcePackStack_constructorFromPacks)(stack, &vector,
                                                                                                         repository);
    }
    return stack;
}

void *pack_stack_native_combine(void *repository, void *first, void *second) {
    void *packs[PACK_STACK_MAX_LAYERS];
    void *stacks[] = {first, second};
    u32 used = 0;
    for (u32 stack = 0; stack < 2; stack++) {
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(stacks[stack], &entries);
        for (u32 i = 0; i < count; i++) {
            u32 j = 0;
            while (j < used && packs[j] != entries[i].pack) {
                j++;
            }
            if (j == used) {
                if (used == PACK_STACK_MAX_LAYERS - 1) {
                    return nullptr;
                }
                packs[used++] = entries[i].pack;
            }
        }
    }
    return pack_stack_native_create(repository, packs, used);
}

static int append_layer_stack(PackStackRuntime *runtime, void *stack) {
    if (!stack) {
        return 1;
    }
    const StackVector *vector = reinterpret_cast<const StackVector *>(static_cast<u8 *>(stack) + 4);
    u32 bytes = reinterpret_cast<u32>(vector->end) - reinterpret_cast<u32>(vector->begin);
    if (reinterpret_cast<u32>(vector->end) < reinterpret_cast<u32>(vector->begin) || bytes % sizeof(StackEntry)) {
        return 0;
    }
    u32 count = bytes / sizeof(StackEntry);
    if (count >= PACK_STACK_MAX_LAYERS - runtime->count) {
        return 0;
    }
    const StackEntry *entries = static_cast<const StackEntry *>(vector->begin);
    for (u32 index = 0; index < count; index++) {
        void *pack = entries[index].pack;
        const PackCatalogueEntry *metadata = pack_catalogue_pack(pack);
        const u32 modules = metadata ? metadata->modules : server_pack_resources_module_types(pack);
        if (modules && !(modules & PACK_MODULE_RESOURCES)) {
            continue;
        }
        u32 layer = runtime->count++;
        int external = server_pack_resources_contains(pack);
        if (external && !server_pack_resources_prepare_native(pack)) {
            return 0;
        }
        runtime->layers[layer].read = external ? server_pack_resources_read : pack_asset_read_native;
        runtime->layers[layer].context = pack;
        runtime->geometry[layer] = external ? ".numc3ds-geometry.bin" : runtime->base_geometry;
    }
    return 1;
}

PackStackRuntime *pack_stack_runtime_begin_composed(void *manager, void *resources, void *behavior, void *global,
                                                    u32 hash) {
    if (!manager || !resources) {
        return nullptr;
    }
    PackStackRuntime *runtime = static_cast<PackStackRuntime *>(s->host.heap_alloc(sizeof(*runtime)));
    if (!runtime) {
        return nullptr;
    }
    zero(runtime, sizeof(*runtime));
    if (!hash || hash == pack_catalogue_builtin_theme(0)) {
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(global, &entries);
        hash = pack_catalogue_builtin_theme(0);
        for (u32 i = 0; i < count; i++) {
            const PackCatalogueEntry *entry = pack_catalogue_pack(entries[i].pack);
            if (entry && entry->builtin_index > 0) {
                hash += pack_catalogue_builtin_theme(entry->builtin_index);
                break;
            }
        }
    }

    static const char prefix[] = "tessellatedtextures/uvs_";
    static const char digits[] = "0123456789ABCDEF";
    u32 offset = sizeof(prefix) - 1;
    cp(runtime->base_geometry, prefix, offset);
    for (u32 index = 0; index < 8; index++) {
        runtime->base_geometry[offset + index] = digits[(hash >> (28 - index * 4)) & 15];
    }
    cp(runtime->base_geometry + offset + 8, ".bin", 5);
    /* native category order: priority, behavior, world, global, vanilla */
    {
        if (!append_layer_stack(runtime, resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_PRIORITY]) ||
            !append_layer_stack(
                runtime,
                behavior ? behavior : resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_BEHAVIOR]) ||
            !append_layer_stack(runtime, resources) || !append_layer_stack(runtime, global) ||
            !append_layer_stack(runtime, resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_VANILLA])) {
            goto failure;
        }
        PackGeometryLayer base = {{pack_asset_read_native_cache, nullptr}, runtime->base_geometry};
        runtime->fingerprint = pack_stack_fingerprint_begin(runtime->layers, runtime->geometry, runtime->count, &base);
        if (!runtime->fingerprint) {
            goto failure;
        }
        u8 key[32];
        if (server_pack_identity(runtime->layers, runtime->geometry, runtime->count, runtime->base_geometry, key)) {
            pack_stack_fingerprint_use_cache(runtime->fingerprint, key);
        }
        return runtime;
    }
failure:
    pack_stack_runtime_close(runtime);
    return nullptr;
}

PackStackRuntime *pack_stack_runtime_begin_geometry(void *manager, void *resources, void *behavior, u32 hash) {
    return manager ? pack_stack_runtime_begin_composed(
                         manager, resources, behavior,
                         resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_GLOBAL], hash)
                   : nullptr;
}

PackStackRuntime *pack_stack_runtime_begin(void *manager, void *resources, void *behavior) {
    return manager ? pack_stack_runtime_begin_geometry(manager, resources, behavior,
                                                       resource_pack_manager_view(manager)->geometry_hash)
                   : nullptr;
}

PackStackFingerprint *pack_stack_runtime_fingerprint(PackStackRuntime *runtime) {
    return runtime ? runtime->fingerprint : nullptr;
}

int pack_stack_runtime_step(PackStackRuntime *runtime) {
    if (!runtime) {
        return -1;
    }
    if (!runtime->cache) {
        int result = pack_stack_fingerprint_step(runtime->fingerprint);
        if (result != 1) {
            return result;
        }
        runtime->cache = pack_stack_cache_begin(pack_stack_fingerprint_recipe(runtime->fingerprint));
        return runtime->cache ? 0 : -1;
    }
    return pack_stack_cache_step(runtime->cache);
}

const char *pack_stack_runtime_path(PackStackRuntime *runtime) {
    return runtime && runtime->cache ? pack_stack_cache_path(runtime->cache) : nullptr;
}

void pack_stack_runtime_close(PackStackRuntime *runtime) {
    if (!runtime) {
        return;
    }
    if (runtime->cache) {
        pack_stack_cache_close(runtime->cache);
    }
    if (runtime->fingerprint) {
        pack_stack_fingerprint_close(runtime->fingerprint);
    }
    s->host.heap_free(runtime);
}
