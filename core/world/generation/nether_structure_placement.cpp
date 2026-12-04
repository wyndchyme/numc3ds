#include "nether_structure_placement.h"
#include "generation_random.h"
#include "generation_world.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook fortress_hook{};

static int fortress_candidate(void *feature, const void *biomes, void *random, const int chunk[2], int size) {
    /* Nether construction embeds this feature at +0x6C */
    const auto *source = static_cast<const u8 *>(feature) - 0x6C;
    const void *level = *reinterpret_cast<void *const *>(source + 8);
    if (!generation_world_is_infinite(level)) {
        return reinterpret_cast<int (*)(void *, const void *, void *, const int *, int)>(fortress_hook.trampoline)(
            feature, biomes, random, chunk, size);
    }
    auto *mutex = static_cast<u8 *>(feature) + 0x30;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(mutex);
    u32 seed = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(biomes) + 0x30);
    generation_random_seed(random, seed ^ static_cast<u32>(chunk[0] >> 4) ^
                                       (static_cast<u32>(chunk[1] >> 4) << 4));
    auto next = reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt);
    next(random);
    int result = 0;
    if (next(random) % 3 == 0 &&
        chunk[0] == (chunk[0] >> 4) * 16 + 4 + static_cast<int>(next(random) & 7u) &&
        chunk[1] == (chunk[1] >> 4) * 16 + 4 + static_cast<int>(next(random) & 7u)) {
        result = 1;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(mutex);
    return result;
}

int nether_structure_placement_install() {
    return hook_install_pair(&fortress_hook, SEAM_NetherBridgeFeature_isFeatureChunk, fortress_candidate,
                             0xE92D4FF0u, 0xE2805030u);
}
