#include "leaf_occlusion.h"
#include "leaf_depth_cache.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "block_region_cache.h"

/* MCPE 1.2.13 BlockOccluder::_shouldOccludeLeaves (0x015E9508) hides faces toward deeply enclosed leaves and
   draws faces toward air. isDeepLeafBlock (0x015E9C64) is inlined here using region-cache reads */

enum {
    OCCLUDER_CACHE = 0x04,
    BLOCK_ID = 0x04,
    BLOCK_RENDER_LAYER = 0x12,
    BLOCK_PROPERTIES = 0x14,
    PROPERTY_LEAVES = 0x20,
    PROPERTY_LEAVES_OR_SNOW = 0x28,
    LAYER_OPAQUE_LEAVES = 3,
    FACE_DOWN = 0,
    FACE_UP = 1,
    TOP_SNOW_MAX_HEIGHT = 8
};

constinit static NuMC3DS_Hook occlude_hook{};

static unsigned cache_data(unsigned char *cache, const BlockRegionPos *p) {
    return (reinterpret_cast<unsigned char (*)(void *, const BlockRegionPos *)>(SEAM_BlockRegionCache_getBlockData))(
        cache, p);
}

static int has_property(const void *block, unsigned property) {
    return (*reinterpret_cast<const unsigned *>(static_cast<const unsigned char *>(block) + BLOCK_PROPERTIES) &
            property) != 0;
}

static int is_block(const void *block, unsigned global) {
    return block == *reinterpret_cast<void *const *>(global);
}

static int leaves_render_opaque() {
    return (static_cast<const unsigned char *>(
               *reinterpret_cast<void *const *>(SEAM_LeavesBlock_mLeaves)))[BLOCK_RENDER_LAYER] == LAYER_OPAQUE_LEAVES;
}

/* a leaf is deep when each neighbor is leaves or fully opaque, the upper neighbor also accepts snow */
static int blocks_deep(unsigned char *cache, const BlockRegionPos *p, unsigned property) {
    const unsigned char *block = static_cast<const unsigned char *>(block_region_cache_block(cache, p));
    return !has_property(block, property) &&
           reinterpret_cast<const float *>(SEAM_Block_translucencyById)[block[BLOCK_ID]] > 0.0f;
}

static int calculate_deep_leaf(unsigned char *cache, const BlockRegionPos *p) {
    BlockRegionPos below = {p->x, p->y - 1, p->z}, north = {p->x, p->y, p->z - 1}, south = {p->x, p->y, p->z + 1},
                   west = {p->x - 1, p->y, p->z}, east = {p->x + 1, p->y, p->z}, above = {p->x, p->y + 1, p->z};
    return !(blocks_deep(cache, &below, PROPERTY_LEAVES) || blocks_deep(cache, &north, PROPERTY_LEAVES) ||
             blocks_deep(cache, &south, PROPERTY_LEAVES) || blocks_deep(cache, &west, PROPERTY_LEAVES) ||
             blocks_deep(cache, &east, PROPERTY_LEAVES) || blocks_deep(cache, &above, PROPERTY_LEAVES_OR_SNOW));
}

static int memoized_deep_leaf(unsigned char *cache, const BlockRegionPos *p, LeafDepthCache *memo, int index) {
    if (!memo || index < 0) {
        return calculate_deep_leaf(cache, p);
    }
    unsigned word = static_cast<unsigned>(index) >> 5;
    unsigned bit = 1u << (static_cast<unsigned>(index) & 31u);
    if (memo->known[word] & bit) {
        return (memo->deep[word] & bit) != 0;
    }
    int deep = calculate_deep_leaf(cache, p);
    memo->known[word] |= bit;
    if (deep) {
        memo->deep[word] |= bit;
    } else {
        memo->deep[word] &= ~bit;
    }
    return deep;
}

static const unsigned char *relative_block(unsigned char *cache, void *const *center, const int *position,
                                           const signed char *offset) {
    const unsigned char *block =
        static_cast<const unsigned char *>(center[offset[0] * BLOCK_REGION_CACHE_SIZE * BLOCK_REGION_CACHE_SIZE +
                                                  offset[1] * BLOCK_REGION_CACHE_SIZE + offset[2]]);
    if (block != *reinterpret_cast<void *const *>(SEAM_BlockTessellatorCache_unresolvedBlock)) {
        return block;
    }
    BlockRegionPos neighbor = {position[0] + offset[0], position[1] + offset[1], position[2] + offset[2]};
    return static_cast<const unsigned char *>(block_region_cache_block(cache, &neighbor));
}

/* reuse the same enclosure predicates during early rejection and face selection */
int leaf_occlusion_is_hidden(void *region_cache, const int *position) {
    unsigned char *cache = static_cast<unsigned char *>(region_cache);
    const int *origin = static_cast<const int *>(region_cache);
    const BlockSourceView *source =
        *reinterpret_cast<const BlockSourceView *const *>(cache + BLOCK_REGION_CACHE_SOURCE);
    if (leaves_render_opaque() || position[1] < 2 || position[1] + 2 >= source->height) {
        return 0;
    }
    for (unsigned axis = 0; axis < 3; axis++) {
        unsigned coordinate = static_cast<unsigned>(position[axis]) - static_cast<unsigned>(origin[axis]);
        if (coordinate < 2 || coordinate >= BLOCK_REGION_CACHE_SIZE - 2) {
            return 0;
        }
    }
    void *const *center = reinterpret_cast<void *const *>(cache) + BLOCK_REGION_CACHE_BLOCKS +
                          (position[0] - origin[0]) * BLOCK_REGION_CACHE_SIZE * BLOCK_REGION_CACHE_SIZE +
                          (position[1] - origin[1]) * BLOCK_REGION_CACHE_SIZE + position[2] - origin[2];
    static const signed char adjacent[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    if (!has_property(relative_block(cache, center, position, adjacent[0]), PROPERTY_LEAVES)) {
        return 0;
    }
    LeafDepthCache *memo = leaf_depth_cache_get(cache);
    int index = leaf_depth_cache_index(cache, position);
    static const int adjacent_indices[6] = {-18, 18, -1, 1, -18 * 18, 18 * 18};
    for (unsigned i = 0; i < 6; i++) {
        unsigned neighbor_index = static_cast<unsigned>(index + adjacent_indices[i]);
        unsigned word = neighbor_index >> 5;
        unsigned bit = 1u << (neighbor_index & 31u);
        if (memo && (memo->known[word] & bit)) {
            if (!(memo->deep[word] & bit)) {
                return 0;
            }
            continue;
        }
        if (i && !has_property(relative_block(cache, center, position, adjacent[i]), PROPERTY_LEAVES)) {
            return 0;
        }
        BlockRegionPos neighbor = {position[0] + adjacent[i][0], position[1] + adjacent[i][1],
                                   position[2] + adjacent[i][2]};
        if (!memoized_deep_leaf(cache, &neighbor, memo, static_cast<int>(neighbor_index))) {
            return 0;
        }
    }
    return 1;
}

static int should_occlude_leaves(unsigned char *occluder, int face, const void *aabb, const BlockRegionPos *position) {
    unsigned char *cache = *reinterpret_cast<unsigned char **>(occluder + OCCLUDER_CACHE);
    const int *direction = reinterpret_cast<const int *>(SEAM_BlockPos_facingDirections) + face * 3;
    BlockRegionPos neighbor = {position->x + direction[0], position->y + direction[1], position->z + direction[2]};
    void *block = block_region_cache_block(cache, &neighbor);
    if (is_block(block, SEAM_BlockTessellatorCache_airBlock)) {
        return 0;
    }
    if (leaves_render_opaque()) {
        return !reinterpret_cast<int (*)(void *, const BlockRegionPos *, int, const void *)>(
            SEAM_BlockOccluder_shouldRenderFace)(occluder, &neighbor, face, aabb);
    }
    if (reinterpret_cast<int (*)(const void *)>(SEAM_Block_isUnitCubeOccluder)(block)) {
        return 1;
    }
    if (has_property(block, PROPERTY_LEAVES)) {
        LeafDepthCache *memo = leaf_depth_cache_get(cache);
        if (memoized_deep_leaf(cache, &neighbor, memo,
                               leaf_depth_cache_index(cache, reinterpret_cast<const int *>(&neighbor)))) {
            return 1;
        }
        if (memoized_deep_leaf(cache, position, memo,
                               leaf_depth_cache_index(cache, reinterpret_cast<const int *>(position)))) {
            return 0;
        }
        return face == 1 || face == 2 || face == 4;
    }
    if (is_block(block, SEAM_Block_invisibleBedrock)) {
        return 1;
    }
    if (is_block(block, SEAM_Block_stoneSlab) || is_block(block, SEAM_Block_woodenSlab)) {
        int top = !reinterpret_cast<int (*)(unsigned)>(SEAM_SlabBlock_isBottomSlab)(cache_data(cache, &neighbor));
        if ((face == FACE_UP && !top) || (face == FACE_DOWN && top)) {
            return 1;
        }
    }
    if (is_block(block, SEAM_Block_snow)) {
        return 1;
    }
    if (is_block(block, SEAM_Block_topSnow)) {
        if (face == FACE_UP) {
            return 1;
        }
        if (face == FACE_DOWN && reinterpret_cast<int (*)(unsigned)>(SEAM_TopSnowBlock_layerCountFromData)(
                                     cache_data(cache, &neighbor)) == TOP_SNOW_MAX_HEIGHT) {
            return 1;
        }
    }
    return 0;
}

int leaf_occlusion_should_occlude(void *occluder, int face, const void *aabb, const int *position) {
    return should_occlude_leaves(static_cast<unsigned char *>(occluder), face, aabb,
                                 reinterpret_cast<const BlockRegionPos *>(position));
}

int leaf_occlusion_install_hook() {
    int result = leaf_depth_cache_install();
    if (result) {
        return result;
    }
    return hook_install_pair(&occlude_hook, SEAM_BlockOccluder_shouldOccludeLeaves, should_occlude_leaves, 0xE92D41F0u,
                             0xE1A05000u);
}
