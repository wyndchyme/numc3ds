#include "hidden_block_fast.h"
#include "leaf_occlusion.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/mesh_cost_timing.h"

using ShadeBlock = unsigned (*)(void *, const void *, const int *, unsigned, const void *, const unsigned *);
using TessellateInWorld = int (*)(void *, void *, const int *, unsigned, unsigned);

enum {
    ALL_FACES = 63,
    TESSELLATOR_EXTRA_BLOCK_PASS = 0x00,
    TESSELLATOR_REGION = 0x04,
    TESSELLATOR_USE_FACE_MASK = 0x41,
    TESSELLATOR_IN_WORLD = 0x42,
    TESSELLATOR_RENDER_ALL_FACES = 0x48,
    TESSELLATOR_FACE_STATE = 0x4A,
    TESSELLATOR_FACE_ROTATIONS = 0xD4,
    TESSELLATOR_VISUAL_SHAPE = 0x2F0,
    TESSELLATOR_REGION_CACHE = 0x344,
    VISUAL_SHAPE_WORDS = 6,
    VISUAL_SHAPE_FLAG = 0x18,
    BLOCK_ID = 0x04,
    BLOCK_FACE_FLAGS = 0x14,
    FACE_FLAG_SLAB = 0x2,
    FACE_FLAG_LEAVES = 0x20,
    BLOCK_MATERIAL = 0x30,
    MATERIAL_LIQUID = 0x08,
    REGION_CACHE_SOURCE = 3,
    REGION_CACHE_BLOCKS = 0xFA4,
    REGION_CACHE_SIZE = 20,
    SOURCE_HEIGHT = 0x18,
    FACE_UP = 1,
    FLOAT_ONE = 0x3F800000,
    BLOCK_LOCAL_BOUNDS = 0x5C, /* AABB returned by CBlock__getLocalBoundsFromData */
    BLOCK_BOUNDS_FROM_DATA_SLOT = 0x180 / 4,
    GRAPHICS_BLOCK = 0x08,
    GRAPHICS_BOUNDS = 0x38, /* float min[3], max[3] */
    BLOCK_RENDER_LAYER = 0x12,
    BLOCK_HAS_EXTRA_BLOCK_SLOT = 0x144 / 4,
    BLOCK_VISUAL_SHAPE_SLOT = 0x17C / 4,
    GRAPHICS_SHAPE = 0x14,
    SHAPE_STANDARD = 0x00,
    SHAPE_STANDARD_ALIAS = 0x43
};

constinit static NuMC3DS_Hook ambient_hook{}, flat_hook{}, in_world_hook{};

/* both native shading paths clear these face rotations even when the occluder
   rejects every face, keep that cleanup when skipping them */
static void clear_face_state(void *tessellator) {
    unsigned char *bytes = static_cast<unsigned char *>(tessellator);
    bytes[TESSELLATOR_FACE_STATE] = 0;
    unsigned *rotations = reinterpret_cast<unsigned *>(bytes + TESSELLATOR_FACE_ROTATIONS);
    for (unsigned face = 0; face < 6; face++) {
        rotations[face] = 0;
    }
}

static int skip_hidden(void *tessellator, const unsigned *occluder) {
    if (!occluder || (*occluder & ALL_FACES) != ALL_FACES) {
        return 0;
    }
    clear_face_state(tessellator);
    return 1;
}

static unsigned ambient(void *tessellator, const void *block, const int *position, unsigned data, const void *tint,
                        const unsigned *occluder) {
    if (skip_hidden(tessellator, occluder)) {
        return 0;
    }
    return (reinterpret_cast<ShadeBlock>(ambient_hook.trampoline))(tessellator, block, position, data, tint, occluder);
}

static unsigned flat(void *tessellator, const void *block, const int *position, unsigned data, const void *tint,
                     const unsigned *occluder) {
    if (skip_hidden(tessellator, occluder)) {
        return 0;
    }
    return (reinterpret_cast<ShadeBlock>(flat_hook.trampoline))(tessellator, block, position, data, tint, occluder);
}

[[gnu::always_inline]] static inline void *cached_neighbor(int *cache, void *const *cell, const int *position,
                                                           const signed char *offset) {
    void *block = *cell;
    if (block != *reinterpret_cast<void *const *>(SEAM_BlockTessellatorCache_unresolvedBlock)) {
        return block;
    }
    int neighbor[3] = {position[0] + offset[0], position[1] + offset[1], position[2] + offset[2]};
    return (reinterpret_cast<void *(*)(int *, const int *)>(SEAM_BlockRegionCache_getBlock))(cache, neighbor);
}

/* the slot 0x17C / 0x180 impls most blocks keep: getLocalBoundsAtPosition reads block data via BlockSource,
   passes it to getLocalBoundsFromData which ignores it and returns the block's stored AABB */

/* GetBlockOcclusionFlag (0x0071FCEC) */
static int is_opaque(const void *block) {
    return (reinterpret_cast<const signed char *>(
               SEAM_Block_solidById))[static_cast<const unsigned char *>(block)[BLOCK_ID]] != 0;
}

/* IsBlockShapeUnitCubeOccluder (0x0020147C): a standard-like graphics shape in
   an opaque render layer whose graphics bounds are one block on every axis */
static int is_unit_cube_occluder(const void *block) {
    const unsigned char *graphics = static_cast<const unsigned char *>(
        reinterpret_cast<void *const *>(SEAM_BlockGraphics_byId)[static_cast<const unsigned char *>(block)[BLOCK_ID]]);
    unsigned char layer =
        (*reinterpret_cast<const unsigned char *const *>(graphics + GRAPHICS_BLOCK))[BLOCK_RENDER_LAYER];
    int shape = *reinterpret_cast<const int *>(graphics + GRAPHICS_SHAPE);
    if (!(shape == 0 || shape == 0x1F || shape == 0x54 || shape == 0x55) || !(layer == 3 || layer == 7)) {
        return 0;
    }
    const float *bounds = reinterpret_cast<const float *>(graphics + GRAPHICS_BOUNDS);
    return bounds[3] - bounds[0] == 1.0f && bounds[4] - bounds[1] == 1.0f && bounds[5] - bounds[2] == 1.0f;
}

/* for default unit cubes, evaluateFace (0x00202B28) hides faces covered by opaque unit neighbors or carpet
   above, test those cache cells directly within y=1..height-2, Special block flags and other neighbors use
   the native mask */
static int is_enclosed_unit_cube(void *region_cache, const void *block, const int *position,
                                 const unsigned *visual_shape) {
    int *cache = static_cast<int *>(region_cache);
    const unsigned char *source =
        static_cast<const unsigned char *>(reinterpret_cast<void **>(cache)[REGION_CACHE_SOURCE]);
    if (position[1] < 1 || position[1] + 1 >= *reinterpret_cast<const short *>(source + SOURCE_HEIGHT)) {
        return 0;
    }
    const unsigned char *bytes = static_cast<const unsigned char *>(block);
    if (bytes[BLOCK_ID] ==
            *(static_cast<const unsigned char *>(*reinterpret_cast<void *const *>(SEAM_Block_glass)) + BLOCK_ID) ||
        (*reinterpret_cast<const unsigned *>(bytes + BLOCK_FACE_FLAGS) & SEAM_BlockOccluder_defaultFaceFlags) ||
        (*reinterpret_cast<const unsigned char *const *>(bytes + BLOCK_MATERIAL))[MATERIAL_LIQUID]) {
        return 0;
    }
    for (unsigned word = 0; word < VISUAL_SHAPE_WORDS; word++) {
        if (visual_shape[word] != (word < 3 ? 0u : static_cast<int>(FLOAT_ONE))) {
            return 0;
        }
    }
    static const signed char offsets[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    static const short cell_offsets[6] = {-REGION_CACHE_SIZE,
                                          REGION_CACHE_SIZE,
                                          -1,
                                          1,
                                          -REGION_CACHE_SIZE * REGION_CACHE_SIZE,
                                          REGION_CACHE_SIZE * REGION_CACHE_SIZE};
    void *const *center = reinterpret_cast<void *const *>(cache) + REGION_CACHE_BLOCKS + (position[2] - cache[2]) +
                          ((position[1] - cache[1]) + (position[0] - cache[0]) * REGION_CACHE_SIZE) * REGION_CACHE_SIZE;
    const void *classified = nullptr;
    int occludes = 0;
    for (unsigned face = 0; face < 6; face++) {
        void *other = cached_neighbor(cache, center + cell_offsets[face], position, offsets[face]);
        if (face == FACE_UP && other == *reinterpret_cast<void *const *>(SEAM_Block_carpet)) {
            continue;
        }
        if (other != classified) {
            occludes = is_opaque(other) && is_unit_cube_occluder(other);
            classified = other;
        }
        if (!occludes) {
            return 0;
        }
    }
    return 1;
}

/* tessellateStandardBlock (0x002FA2C4) emits geometry only for exposed faces, Fetch its visual shape and
   reject enclosed cubes before render-data, light, tint, and shading setup, Extra geometry keeps native dispatch */
static int is_hidden_standard_block(unsigned char *tessellator, void *block, const int *position) {
    if (!tessellator[TESSELLATOR_IN_WORLD] || !tessellator[TESSELLATOR_USE_FACE_MASK] ||
        tessellator[TESSELLATOR_RENDER_ALL_FACES] || !block) {
        return 0;
    }
    const unsigned char *graphics = static_cast<const unsigned char *>(
        reinterpret_cast<void **>(SEAM_BlockGraphics_byId)[*(static_cast<const unsigned char *>(block) + BLOCK_ID)]);
    if (!graphics) {
        return 0;
    }
    unsigned shape = *reinterpret_cast<const unsigned *>(graphics + GRAPHICS_SHAPE);
    if (shape != SHAPE_STANDARD && shape != SHAPE_STANDARD_ALIAS) {
        return 0;
    }
    void **methods = *static_cast<void ***>(block);
    if (!tessellator[TESSELLATOR_EXTRA_BLOCK_PASS] &&
        reinterpret_cast<int (*)(void *)>(methods[BLOCK_HAS_EXTRA_BLOCK_SLOT])(block)) {
        return 0;
    }
    void *region = *reinterpret_cast<void **>(tessellator + TESSELLATOR_REGION);
    unsigned *visual_shape = reinterpret_cast<unsigned *>(tessellator + TESSELLATOR_VISUAL_SHAPE);
    const unsigned *shape_result;
    if (reinterpret_cast<unsigned>(methods[BLOCK_VISUAL_SHAPE_SLOT]) == SEAM_Block_defaultLocalBoundsAtPosition &&
        reinterpret_cast<unsigned>(methods[BLOCK_BOUNDS_FROM_DATA_SLOT]) == SEAM_Block_defaultLocalBoundsFromData) {
        shape_result =
            reinterpret_cast<const unsigned *>(static_cast<const unsigned char *>(block) + BLOCK_LOCAL_BOUNDS);
    } else {
        shape_result = reinterpret_cast<const unsigned *(*)(void *, void *, const int *, void *)>(
            methods[BLOCK_VISUAL_SHAPE_SLOT])(block, region, position, visual_shape);
    }
    for (unsigned word = 0; word < VISUAL_SHAPE_WORDS; word++) {
        visual_shape[word] = shape_result[word];
    }
    tessellator[TESSELLATOR_VISUAL_SHAPE + VISUAL_SHAPE_FLAG] =
        *(reinterpret_cast<const unsigned char *>(shape_result) + VISUAL_SHAPE_FLAG);
    unsigned face_flags =
        *reinterpret_cast<const unsigned *>(static_cast<const unsigned char *>(block) + BLOCK_FACE_FLAGS);
    int enclosed;
    const unsigned char *bytes = static_cast<const unsigned char *>(block);
    int leaf_faces =
        (face_flags & (FACE_FLAG_SLAB | FACE_FLAG_LEAVES)) == FACE_FLAG_LEAVES &&
        bytes[BLOCK_ID] !=
            *(static_cast<const unsigned char *>(*reinterpret_cast<void *const *>(SEAM_Block_glass)) + BLOCK_ID) &&
        !(*reinterpret_cast<const unsigned char *const *>(bytes + BLOCK_MATERIAL))[MATERIAL_LIQUID];
    if (leaf_faces) {
        enclosed = leaf_occlusion_is_hidden(tessellator + TESSELLATOR_REGION_CACHE, position);
    } else {
        enclosed = is_enclosed_unit_cube(tessellator + TESSELLATOR_REGION_CACHE, block, position, visual_shape);
    }
    mesh_cost_count(enclosed ? MESH_COUNT_ENCLOSED : MESH_COUNT_NOT_ENCLOSED);
    return enclosed;
}

static int in_world(void *tessellator, void *block, const int *position, unsigned data, unsigned flags) {
    unsigned started = mesh_cost_sample();
    int hidden = is_hidden_standard_block(static_cast<unsigned char *>(tessellator), block, position);
    mesh_cost_add(MESH_COST_HIDDEN_TEST, started);
    if (hidden) {
        clear_face_state(tessellator);
        return 0;
    }
    return (reinterpret_cast<TessellateInWorld>(in_world_hook.trampoline))(tessellator, block, position, data, flags);
}

int hidden_block_fast_install_hooks() {
    int result =
        hook_install_layer_pair(&ambient_hook, SEAM_BlockTessellator_shadeAmbient, ambient, 0xE92D4FFFu, 0xE24DD08Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&flat_hook, SEAM_BlockTessellator_shadeFlat, flat, 0xE92D4FF0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&in_world_hook, SEAM_BlockTessellator_tessellateInWorld, in_world, 0xE92D4FF0u,
                                   0xE24DD06Cu);
}
