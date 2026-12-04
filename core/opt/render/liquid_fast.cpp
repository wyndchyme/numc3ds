#include "liquid_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/mesh_cost_timing.h"

using TessellateLiquid = unsigned (*)(void *, void *, const int *, unsigned);
using InitializeFaceMask = void *(*)(unsigned *, void *, void *, const int *, void *, void *, int);
using GetCacheData = unsigned char (*)(void *, const int *);
using DepthFromData = float (*)(unsigned);

enum {
    ALL_FACES = 63,
    TESSELLATOR_RENDER_ALL_FACES = 0x48,
    TESSELLATOR_FIXED_DATA = 0x49,
    TESSELLATOR_VISUAL_SHAPE = 0x2F0,
    TESSELLATOR_REGION_CACHE = 0x344,
    BLOCK_MATERIAL = 0x30,
    MATERIAL_SOLID = 0x11,
    CACHE_BLOCKS = 0xFA4, /* words */
    CACHE_SIZE = 20,
    CACHE_SOURCE = 0x0C,
    SOURCE_HEIGHT = 0x18
};

constinit static NuMC3DS_Hook liquid_hook{}, corner_hook{};

/* the material of a block through the tessellator's region cache, which the
   rebuild fills from the same BlockSource, CBlockSource__getMaterial
   (0x001751A4) is Block::mBlocks[getBlockId(pos)]->material */
static const void *cache_material(unsigned char *cache, const int *position) {
    const int *origin = reinterpret_cast<const int *>(cache);
    void *block = nullptr;
    if (static_cast<unsigned>(position[1]) <
        static_cast<unsigned>(*reinterpret_cast<const short *>(
            *reinterpret_cast<const unsigned char *const *>(cache + CACHE_SOURCE) + SOURCE_HEIGHT))) {
        block = reinterpret_cast<void **>(
            cache)[CACHE_BLOCKS + (position[2] - origin[2]) +
                   ((position[1] - origin[1]) + (position[0] - origin[0]) * CACHE_SIZE) * CACHE_SIZE];
    }
    if (!block || block == *reinterpret_cast<void *const *>(SEAM_BlockTessellatorCache_unresolvedBlock)) {
        block = reinterpret_cast<void *(*)(void *, const int *)>(SEAM_BlockRegionCache_getBlock)(cache, position);
    }
    return *reinterpret_cast<const void *const *>(static_cast<const unsigned char *>(block) + BLOCK_MATERIAL);
}

/* CBlockTessellator::getLiquidCornerHeight (0x002ECA40) averages the four columns sharing each corner, read
   material and data through the region cache while retaining native float-operation order */
static float liquid_corner_height(unsigned char *tessellator, const int *position, const void *material) {
    unsigned char *cache = tessellator + TESSELLATOR_REGION_CACHE;
    float sum = 0.0f;
    int weight = 0;
    for (unsigned i = 0; i < 4; i++) {
        int column[3] = {position[0] - static_cast<int>(i & 1), position[1],
                         position[2] - static_cast<int>((i >> 1) & 1)};
        int above[3] = {column[0], position[1] + 1, column[2]};
        if (cache_material(cache, above) == material) {
            return 1.0f;
        }
        const unsigned char *other = static_cast<const unsigned char *>(cache_material(cache, column));
        if (other == material) {
            unsigned data = tessellator[TESSELLATOR_RENDER_ALL_FACES]
                                ? tessellator[TESSELLATOR_FIXED_DATA]
                                : reinterpret_cast<GetCacheData>(SEAM_BlockRegionCache_getBlockData)(cache, column);
            if (static_cast<int>(data) >= 8 || data == 0) {
                sum = sum + reinterpret_cast<DepthFromData>(SEAM_LiquidBlock_depthFromData)(data) * 10.0f;
                weight += 10;
            }
            sum = reinterpret_cast<DepthFromData>(SEAM_LiquidBlock_depthFromData)(data) + sum;
            weight += 1;
        } else if (!reinterpret_cast<const signed char *>(other)[MATERIAL_SOLID]) {
            sum = sum + 1.0f;
            weight += 1;
        }
    }
    return 1.0f - sum / static_cast<float>(weight);
}

/* tessellateLiquidInWorld (0x002FD6EC) emits nothing and returns 0 when all 6 faces are occluded and no corner is
   under 0.85. getLiquidCornerHeight (0x002ECA40) returns 1.0 everywhere once the same liquid is above, since each
   corner samples its own column. but native still blends 9 biome colors, computes heights and builds 4 side sprites
   first, all wasted. and enclosed liquid is most of a sea section */
static int is_enclosed_liquid(unsigned char *tessellator, void *block, const int *position) {
    if (tessellator[TESSELLATOR_RENDER_ALL_FACES]) {
        return 0;
    }
    void *material = *reinterpret_cast<void **>(static_cast<unsigned char *>(block) + BLOCK_MATERIAL);
    int above[3] = {position[0], position[1] + 1, position[2]};
    if (cache_material(tessellator + TESSELLATOR_REGION_CACHE, above) != material) {
        return 0;
    }
    unsigned mask[2];
    reinterpret_cast<InitializeFaceMask>(SEAM_BlockOccluder_initializeFaceMask)(
        mask, tessellator + TESSELLATOR_REGION_CACHE, block, position, tessellator + TESSELLATOR_VISUAL_SHAPE,
        *reinterpret_cast<void **>(SEAM_BlockTessellator_liquidFaceListLiteral), 0);
    return (mask[0] & ALL_FACES) == ALL_FACES;
}

static unsigned tessellate_liquid(void *tessellator, void *block, const int *position, unsigned data) {
    if (is_enclosed_liquid(static_cast<unsigned char *>(tessellator), block, position)) {
        mesh_cost_count(MESH_COUNT_LIQUID_HIDDEN);
        return 0;
    }
    return (reinterpret_cast<TessellateLiquid>(liquid_hook.trampoline))(tessellator, block, position, data);
}

int liquid_fast_install_hook() {
    int result = hook_install_pair(&corner_hook, SEAM_BlockTessellator_getLiquidCornerHeight, liquid_corner_height,
                                   0xE92D43F0u, 0xE3A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&liquid_hook, SEAM_BlockTessellator_tessellateLiquidInWorld, tessellate_liquid,
                                   0xE92D4FFFu, 0xE1A04002u);
}
