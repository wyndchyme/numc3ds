#include <atomic>
#include "leaf_depth_cache.h"
#include "../../state.h"
#include "../../hook_manager.h"

enum { BUILDER_SLOTS = 12 };

struct BuilderMemo {
    std::atomic<void *> owner;
    LeafDepthCache *data;
};

/* native builders exclusively use their region cache until its next reset */
constinit static BuilderMemo builders[BUILDER_SLOTS]{};
constinit static NuMC3DS_Hook destructor_hook{};

static void *destroy_tessellator(void *tessellator) {
    void *region_cache = static_cast<unsigned char *>(tessellator) + 0x344;
    for (unsigned i = 0; i < BUILDER_SLOTS; i++) {
        BuilderMemo *memo = &builders[i];
        if (std::atomic_load_explicit(&memo->owner, std::memory_order_relaxed) == region_cache) {
            if (memo->data) {
                s->host.heap_free(memo->data);
                memo->data = nullptr;
            }
            std::atomic_store_explicit(&memo->owner, nullptr, std::memory_order_release);
            break;
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(destructor_hook.trampoline))(tessellator);
}

LeafDepthCache *leaf_depth_cache_get(void *region_cache) {
    BuilderMemo *vacant = nullptr;
    for (unsigned i = 0; i < BUILDER_SLOTS; i++) {
        BuilderMemo *memo = &builders[i];
        void *owner = std::atomic_load_explicit(&memo->owner, std::memory_order_relaxed);
        if (!owner && !vacant) {
            vacant = memo;
        }
        if (owner != region_cache) {
            continue;
        }
        if (!memo->data) {
            memo->data = static_cast<LeafDepthCache *>(s->host.heap_alloc(sizeof(*memo->data)));
            if (memo->data) {
                zero(memo->data, sizeof(*memo->data));
            }
        }
        return memo->data;
    }
    void *empty = nullptr;
    if (vacant && std::atomic_compare_exchange_strong_explicit(&vacant->owner, &empty, region_cache,
                                                               std::memory_order_acq_rel, std::memory_order_acquire)) {
        vacant->data = static_cast<LeafDepthCache *>(s->host.heap_alloc(sizeof(*vacant->data)));
        if (vacant->data) {
            zero(vacant->data, sizeof(*vacant->data));
        }
        return vacant->data;
    }
    return nullptr;
}

void leaf_depth_cache_reset(void *region_cache) {
    for (unsigned i = 0; i < BUILDER_SLOTS; i++) {
        BuilderMemo *memo = &builders[i];
        if (std::atomic_load_explicit(&memo->owner, std::memory_order_relaxed) == region_cache) {
            if (memo->data) {
                zero(memo->data->known, sizeof(memo->data->known));
            }
            return;
        }
    }
}

int leaf_depth_cache_index(const void *region_cache, const int *position) {
    const int *origin = static_cast<const int *>(region_cache);
    unsigned coordinate[3];
    for (unsigned i = 0; i < 3; i++) {
        coordinate[i] = static_cast<unsigned>(position[i]) - static_cast<unsigned>(origin[i]) - 1u;
        if (coordinate[i] >= LEAF_DEPTH_SIDE) {
            return -1;
        }
    }
    return static_cast<int>((coordinate[0] * LEAF_DEPTH_SIDE + coordinate[1]) * LEAF_DEPTH_SIDE + coordinate[2]);
}

int leaf_depth_cache_install() {
    return hook_install_layer_pair(&destructor_hook, SEAM_DestructLevelRendererMeshCacheResources, destroy_tessellator,
                                   0xE92D4030u, 0xE2804FCAu);
}
