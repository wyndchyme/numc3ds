#include "world_pack_bundle.h"
#include "world_pack_selection.h"
#include "behavior_pack_service.h"
#include "../world_transfer/world_transfer_walk.h"
#include "../state.h"

struct BundledPack {
    char source[WT_FS_MAX_PATH];
    char folder[128];
};
struct WorldPackBundle {
    WtWalk walk;
    BundledPack packs[PACK_CATALOGUE_LIMIT];
    char destination[WT_FS_MAX_PATH];
    u32 count, measure, copy;
    u64 bytes;
};

WorldPackBundle *world_pack_bundle_begin(const char *world, const char *destination) {
    WorldPackBundle *bundle = static_cast<WorldPackBundle *>(s->host.heap_alloc(sizeof(*bundle)));
    WorldPackSelection *selection = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*selection)));
    void *stack = nullptr;
    if (!bundle || !selection) {
        goto failure;
    }
    zero(bundle, sizeof(*bundle));
    if (!wt_fs_copy_text(bundle->destination, sizeof(bundle->destination), destination)) {
        goto failure;
    }
    for (u32 kind = 0; kind < 2; kind++) {
        int result =
            kind ? behavior_pack_selection_load(world, selection) : world_pack_selection_load(world, selection);
        if (result < 0) {
            goto failure;
        }
        if (result) {
            int missing = 0;
            stack = world_pack_selection_stack(selection, &missing);
            if (!stack || missing) {
                goto failure;
            }
            const WorldPackStackEntry *entries;
            u32 count = world_pack_stack_entries(stack, &entries);
            for (u32 i = 0; i < count; i++) {
                const PackCatalogueEntry *entry = pack_catalogue_pack(entries[i].pack);
                if (!entry || !entry->external) {
                    continue;
                }
                int duplicate = 0;
                for (u32 j = 0; j < bundle->count; j++) {
                    if (streq(bundle->packs[j].source, entry->directory)) {
                        duplicate = 1;
                        break;
                    }
                }
                if (duplicate) {
                    continue;
                }
                if (bundle->count == PACK_CATALOGUE_LIMIT) {
                    goto failure;
                }
                BundledPack *pack = &bundle->packs[bundle->count++];
                if (!wt_fs_copy_text(pack->source, sizeof(pack->source), entry->directory)) {
                    goto failure;
                }
                u32 a = text_len(entry->identity.uuid);
                u32 b = text_len(entry->identity.version);
                if (a + b + 2 > sizeof(pack->folder)) {
                    goto failure;
                }
                char identity[128];
                cp(identity, entry->identity.uuid, a);
                identity[a++] = '_';
                cp(identity + a, entry->identity.version, b + 1);
                if (!wt_fs_join(pack->folder, sizeof(pack->folder),
                                entry->modules & PACK_MODULE_DATA ? "behavior_packs" : "resource_packs", identity)) {
                    goto failure;
                }
                if (!wt_fs_validate_relative(pack->folder)) {
                    goto failure;
                }
            }
        }
        reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
    }
    s->host.heap_free(selection);
    return bundle;
failure:
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
    if (selection) {
        s->host.heap_free(selection);
    }
    if (bundle) {
        s->host.heap_free(bundle);
    }
    return nullptr;
}

int world_pack_bundle_measure_step(WorldPackBundle *bundle) {
    if (!bundle) {
        return -1;
    }
    if (bundle->measure == bundle->count) {
        return 1;
    }
    if (!bundle->walk.active &&
        !wt_walk_begin(&bundle->walk, WT_WALK_METADATA, bundle->packs[bundle->measure].source, "", 0)) {
        return -1;
    }
    int result = wt_walk_step(&bundle->walk);
    if (result == 1) {
        bundle->bytes += bundle->walk.manifest.bytes;
        bundle->measure++;
        return bundle->measure == bundle->count ? 1 : 0;
    }
    return result;
}

int world_pack_bundle_copy_step(WorldPackBundle *bundle) {
    if (!bundle || bundle->measure != bundle->count) {
        return -1;
    }
    if (bundle->copy == bundle->count) {
        return 1;
    }
    if (!bundle->walk.active) {
        char destination[WT_FS_MAX_PATH];
        if (!wt_fs_mkdirs(bundle->destination) ||
            !wt_fs_join(destination, sizeof(destination), bundle->destination, bundle->packs[bundle->copy].folder) ||
            !wt_fs_mkdirs(destination) ||
            !wt_walk_begin(&bundle->walk, WT_WALK_COPY, bundle->packs[bundle->copy].source, destination, 0)) {
            return -1;
        }
    }
    int result = wt_walk_step(&bundle->walk);
    if (result == 1) {
        bundle->copy++;
        return bundle->copy == bundle->count ? 1 : 0;
    }
    return result;
}

u64 world_pack_bundle_bytes(WorldPackBundle *bundle) {
    return bundle ? bundle->bytes : 0;
}
void world_pack_bundle_close(WorldPackBundle *bundle) {
    if (!bundle) {
        return;
    }
    wt_walk_abort(&bundle->walk);
    s->host.heap_free(bundle);
}
