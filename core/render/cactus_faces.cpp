#include "cactus_faces.h"
#include "../hook_manager.h"
#include "../seams.h"

enum {
    TESSELLATOR_RENDER_ALL_FACES = 0x48,
    TESSELLATOR_REGION_CACHE = 0x344,
    CACTUS_BLOCK_ID = 81,
};

[[gnu::used, gnu::noinline]] static int cactus_cap_occludes(const void *occluder, int face, unsigned char *tessellator,
                                                            const int *position) asm("cactus_cap_occludes");
[[gnu::used, gnu::noinline]] static int cactus_cap_occludes(const void *occluder, int face, unsigned char *tessellator,
                                                            const int *position) {
    int occluded = reinterpret_cast<int (*)(const void *, int)>(SEAM_BlockOccluder_occludes)(occluder, face);
    if (occluded || tessellator[TESSELLATOR_RENDER_ALL_FACES]) {
        return occluded;
    }
    const int adjacent[] = {position[0], position[1] + (face == 0 ? -1 : 1), position[2]};
    const void *neighbor = reinterpret_cast<const void *(*)(void *, const int *)>(SEAM_BlockRegionCache_getBlock)(
        tessellator + TESSELLATOR_REGION_CACHE, adjacent);
    const auto *blocks = reinterpret_cast<const void *const *>(SEAM_BlockRegistry_byNumericId);
    return neighbor && neighbor == blocks[CACTUS_BLOCK_ID];
}

// the cactus tessellator keeps its context in r4 and its block position in r5
[[gnu::naked]] static void on_cactus_cap() {
    __asm__ volatile("mov r2, r4\nmov r3, r5\nb cactus_cap_occludes\n");
}

int cactus_faces_install() {
    int result = hook_manager_patch_call(SEAM_CactusTessellator_bottomOccludesCall, 0xEB0EFABFu,
                                         reinterpret_cast<u32>(on_cactus_cap));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_CactusTessellator_topOccludesCall, 0xEB0EFABAu,
                                   reinterpret_cast<u32>(on_cactus_cap));
}
