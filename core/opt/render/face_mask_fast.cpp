#include <atomic>
#include "face_mask_fast.h"
#include "leaf_occlusion.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/mesh_cost_timing.h"
#include "../../../diagnostics/sd_logger.h"
#include "block_region_cache.h"

/* port of initializeFaceMask (0x0020337C), evaluateFace (0x00202B28), isFaceExposedByNeighbor (0x002028E8) and
   isFaceHiddenByNeighborMaterial (0x00203174) from disasm. neighbor reads hit region cache cells directly
   leaves use the 1.2 rule in leaf_occlusion.c, native evaluateFace gets there too
   mask is { u32 occluded bits, region cache } */

struct FaceMask {
    unsigned bits;
    unsigned char *cache;
};

struct FaceList {
    const int *faces;
    unsigned count;
};

enum {
    BLOCK_ID = 0x04,
    BLOCK_RENDER_LAYER = 0x12,
    BLOCK_FACE_FLAGS = 0x14,
    BLOCK_MATERIAL = 0x30,
    BLOCK_VISUAL_SHAPE_SLOT = 0x180 / 4,
    MATERIAL_LIQUID = 0x08,
    MATERIAL_TYPE_MATCHES_LIQUID = 0x12,
    GRAPHICS_BLOCK = 0x08,
    GRAPHICS_SHAPE = 0x14,
    GRAPHICS_BOUNDS = 0x38,
    FLAG_SLAB = 0x2,
    FLAG_LEAVES = 0x20,
    FLAG_SAME_ID = 0x40,
    FLAG_TOP_ONLY = 0x80,
    FLAG_JOINS = 0x800,
    FLAG_SLIME_SIDE = 0x40000,
    ALL_FACES = 0x3F,
    FACE_DOWN = 0,
    FACE_UP = 1,
    MIN_EXPOSED = 0x3A03126F, /* 0.0005f */
    MAX_EXPOSED = 0x3F7FDF3B, /* 0.9995f */
    FLOAT_ONE = 0x3F800000,
    CHECK_INTERVAL = 32
};

using InitializeFaceMask = FaceMask *(*)(FaceMask *, void *, const void *, const BlockRegionPos *, const void *,
                                         const FaceList *, int);

constinit static NuMC3DS_Hook mask_hook{};
constinit static std::atomic<u32> check_counter{};

static unsigned id_of(const void *block) {
    return (static_cast<const unsigned char *>(block))[BLOCK_ID];
}

static unsigned flags_of(const void *block) {
    return *reinterpret_cast<const unsigned *>(static_cast<const unsigned char *>(block) + BLOCK_FACE_FLAGS);
}

static int is_block(const void *block, unsigned global) {
    return block == *reinterpret_cast<void *const *>(global);
}

/* GetBlockOcclusionFlag (0x0071FCEC) */
static int is_opaque(const void *block) {
    return (reinterpret_cast<const signed char *>(SEAM_Block_solidById))[id_of(block)] != 0;
}

/* IsBlockShapeUnitCubeOccluder (0x0020147C) */
static int is_unit_cube_occluder(const void *block) {
    const unsigned char *graphics =
        static_cast<const unsigned char *>(reinterpret_cast<void *const *>(SEAM_BlockGraphics_byId)[id_of(block)]);
    unsigned char layer =
        (*reinterpret_cast<const unsigned char *const *>(graphics + GRAPHICS_BLOCK))[BLOCK_RENDER_LAYER];
    int shape = *reinterpret_cast<const int *>(graphics + GRAPHICS_SHAPE);
    if (!(shape == 0 || shape == 0x1F || shape == 0x54 || shape == 0x55) || !(layer == 3 || layer == 7)) {
        return 0;
    }
    const float *bounds = reinterpret_cast<const float *>(graphics + GRAPHICS_BOUNDS);
    return bounds[3] - bounds[0] == 1.0f && bounds[4] - bounds[1] == 1.0f && bounds[5] - bounds[2] == 1.0f;
}

static BlockRegionPos offset(const BlockRegionPos *p, int face) {
    const int *direction = reinterpret_cast<const int *>(SEAM_BlockPos_facingDirections) + face * 3;
    BlockRegionPos result = {p->x + direction[0], p->y + direction[1], p->z + direction[2]};
    return result;
}

/* isFaceExposedByNeighbor: the face shows unless the block's own shape
   reaches that side and the neighbor covers it, AABB words are compared as
   signed integers where native does */
static int is_exposed(unsigned char *cache, const BlockRegionPos *neighbor, int face, const void *aabb) {
    const int *bits = static_cast<const int *>(aabb);
    switch (face) {
        case 0:
            if (bits[1] > MIN_EXPOSED) {
                return 1;
            }
            break;
        case 1:
            if (bits[4] < MAX_EXPOSED) {
                return 1;
            }
            break;
        case 2:
            if (bits[2] > MIN_EXPOSED) {
                return 1;
            }
            break;
        case 3:
            if (bits[5] < MAX_EXPOSED) {
                return 1;
            }
            break;
        case 4:
            if (bits[0] > MIN_EXPOSED) {
                return 1;
            }
            break;
        case 5:
            if (bits[3] < MAX_EXPOSED) {
                return 1;
            }
            break;
    }
    void *block = block_region_cache_block(cache, neighbor);
    if (face == FACE_UP && is_block(block, SEAM_Block_carpet)) {
        return 0;
    }
    if (is_opaque(block) && is_unit_cube_occluder(block)) {
        return 0;
    }
    signed char layer = static_cast<const signed char *>(block)[BLOCK_RENDER_LAYER];
    int shape = *reinterpret_cast<const int *>(
        reinterpret_cast<const unsigned char *const *>(SEAM_BlockGraphics_byId)[id_of(block)] + GRAPHICS_SHAPE);
    if (layer != 3 && layer != 7) {
        return 1;
    }
    if (shape != 0x43 && shape != 0x44 && (shape != 0 || is_opaque(block))) {
        return 1;
    }
    unsigned data = reinterpret_cast<unsigned char (*)(void *, const BlockRegionPos *)>(
        SEAM_BlockRegionCache_getBlockData)(cache, neighbor);
    unsigned scratch[7];
    void **methods = *static_cast<void ***>(block);
    const float *shape_bounds = reinterpret_cast<const float *(*)(void *, unsigned, void *, int)>(
        methods[BLOCK_VISUAL_SHAPE_SLOT])(block, data, scratch, 0);
    const int *shape_bits = reinterpret_cast<const int *>(shape_bounds);
    if (!(shape_bounds[0] <= 0.0f) || shape_bits[3] < FLOAT_ONE || !(shape_bounds[2] <= 0.0f) ||
        shape_bits[5] < FLOAT_ONE) {
        return 1;
    }
    if (face == FACE_UP) {
        return shape_bounds[1] > 0.0f;
    }
    if (face == FACE_DOWN) {
        return shape_bits[4] < FLOAT_ONE;
    }
    return !(static_cast<const float *>(aabb)[4] <= shape_bounds[4] && shape_bounds[1] == 0.0f);
}

static int occluded_by_neighbor(FaceMask *mask, const BlockRegionPos *position, int face, const void *aabb) {
    BlockRegionPos neighbor = offset(position, face);
    return !is_exposed(mask->cache, &neighbor, face, aabb);
}

/* isFaceHiddenByNeighborMaterial (0x00203174) for liquid blocks. face against same material or type 0x12 is
   hidden. top face also hidden if there's a unit cube above and every cell around it
   (offset paths in SEAM_BlockOccluder_liquidTopNeighbors) is a unit cube, same id or flowing water */
static int hidden_by_material(FaceMask *mask, int face, const void *aabb, const BlockRegionPos *position) {
    BlockRegionPos neighbor = offset(position, face);
    const unsigned char *other = static_cast<const unsigned char *>(block_region_cache_block(mask->cache, &neighbor));
    const unsigned char *self = static_cast<const unsigned char *>(block_region_cache_block(mask->cache, position));
    if (is_block(self, SEAM_BlockTessellatorCache_airBlock)) {
        return 0;
    }
    if (!is_block(other, SEAM_BlockTessellatorCache_airBlock)) {
        const int *material = *reinterpret_cast<const int *const *>(other + BLOCK_MATERIAL);
        if (material == *reinterpret_cast<const int *const *>(self + BLOCK_MATERIAL) ||
            *material == MATERIAL_TYPE_MATCHES_LIQUID) {
            return 1;
        }
    }
    if (face != FACE_UP) {
        return !is_exposed(mask->cache, &neighbor, face, aabb);
    }
    BlockRegionPos above = offset(position, FACE_UP);
    if (!is_unit_cube_occluder(block_region_cache_block(mask->cache, &above))) {
        return 0;
    }
    const FaceList *paths = *reinterpret_cast<const FaceList *const *>(SEAM_BlockOccluder_liquidTopNeighbors);
    unsigned path_count = reinterpret_cast<const unsigned *>(SEAM_BlockOccluder_liquidTopNeighbors)[1];
    unsigned flowing = id_of(*reinterpret_cast<void *const *>(SEAM_Block_flowingWater));
    for (unsigned i = 0; i < path_count; i++) {
        BlockRegionPos cell = above;
        for (unsigned step = 0; step < paths[i].count; step++) {
            cell = offset(&cell, paths[i].faces[step]);
        }
        const void *block = block_region_cache_block(mask->cache, &cell);
        if (!is_unit_cube_occluder(block) && id_of(block) != id_of(self) && id_of(block) != flowing) {
            return 0;
        }
    }
    return 1;
}

static unsigned is_bottom_slab(unsigned char *cache, const BlockRegionPos *p) {
    unsigned data = reinterpret_cast<unsigned char (*)(void *, const BlockRegionPos *)>(
        SEAM_BlockRegionCache_getBlockData)(cache, p);
    return (reinterpret_cast<int (*)(unsigned)>(SEAM_SlabBlock_isBottomSlab))(data) != 0;
}

/* evaluateFace's slab branch: a side face hides behind a covering neighbor, the open half's top or bottom face
   always shows, any other face hides only against a slab of the same half */
static int slab_occluded(FaceMask *mask, const BlockRegionPos *position, int face, const void *aabb) {
    BlockRegionPos neighbor = offset(position, face);
    if (face != FACE_UP && face != FACE_DOWN && !is_exposed(mask->cache, &neighbor, face, aabb)) {
        return 1;
    }
    unsigned top = !is_bottom_slab(mask->cache, position);
    if (!top) {
        if (face == FACE_UP || (face == FACE_DOWN && is_exposed(mask->cache, &neighbor, face, aabb))) {
            return 0;
        }
    } else if (face == FACE_DOWN || (face == FACE_UP && is_exposed(mask->cache, &neighbor, face, aabb))) {
        return 0;
    }
    const void *other = block_region_cache_block(mask->cache, &neighbor);
    if (!(flags_of(other) & FLAG_SLAB)) {
        return 0;
    }
    return is_bottom_slab(mask->cache, &neighbor) != top;
}

static void set_occluded(FaceMask *mask, int face, int occluded) {
    if (occluded) {
        mask->bits |= 1u << face;
    } else {
        mask->bits &= ~(1u << face);
    }
}

static void evaluate_face(FaceMask *mask, const void *block, const BlockRegionPos *position, const void *aabb,
                          int face) {
    if (position->y < 0 && face != FACE_UP) {
        set_occluded(mask, face, 1);
        return;
    }
    unsigned flags = flags_of(block);
    int occluded;
    if (id_of(block) == id_of(*reinterpret_cast<void *const *>(SEAM_Block_glass))) {
        /* Glass hides a face toward the same block id or a unit cube */
        BlockRegionPos neighbor = offset(position, face);
        void *other = block_region_cache_block(mask->cache, &neighbor);
        void *self = block_region_cache_block(mask->cache, position);
        occluded = !is_block(other, SEAM_BlockTessellatorCache_airBlock) &&
                           (id_of(self) == id_of(other) || is_unit_cube_occluder(other))
                       ? 1
                       : occluded_by_neighbor(mask, position, face, aabb);
    } else if (is_block(block, SEAM_Block_stainedGlass)) {
        BlockRegionPos neighbor = offset(position, face);
        const void *other = block_region_cache_block(mask->cache, &neighbor);
        if (id_of(block) == id_of(other)) {
            auto get_data = reinterpret_cast<unsigned char (*)(void *, const BlockRegionPos *)>(
                SEAM_BlockRegionCache_getBlockData);
            // MCPE 1.2.13 keeps the interface between different glass colors
            const int *bounds = static_cast<const int *>(aabb);
            unsigned axis = face < 2 ? 1u : (face < 4 ? 2u : 0u);
            bool touches_neighbor = (face & 1) ? bounds[axis + 3] >= MAX_EXPOSED : bounds[axis] <= MIN_EXPOSED;
            occluded = touches_neighbor && get_data(mask->cache, position) == get_data(mask->cache, &neighbor);
        } else {
            occluded = occluded_by_neighbor(mask, position, face, aabb);
        }
    } else if ((*reinterpret_cast<const signed char *const *>(static_cast<const unsigned char *>(block) +
                                                              BLOCK_MATERIAL))[MATERIAL_LIQUID]) {
        occluded = hidden_by_material(mask, face, aabb, position);
    } else if (!(flags & SEAM_BlockOccluder_defaultFaceFlags)) {
        occluded = occluded_by_neighbor(mask, position, face, aabb);
    } else if (flags & FLAG_SLAB) {
        occluded = slab_occluded(mask, position, face, aabb);
    } else if (flags & FLAG_LEAVES) {
        occluded = leaf_occlusion_should_occlude(mask, face, aabb, &position->x);
    } else if (flags & FLAG_SAME_ID) {
        BlockRegionPos neighbor = offset(position, face);
        void *other = block_region_cache_block(mask->cache, &neighbor);
        void *self = block_region_cache_block(mask->cache, position);
        occluded = !is_block(other, SEAM_BlockTessellatorCache_airBlock) && id_of(self) == id_of(other)
                       ? 0
                       : occluded_by_neighbor(mask, position, face, aabb);
    } else if (flags & FLAG_TOP_ONLY) {
        occluded = face != FACE_DOWN ? 0 : occluded_by_neighbor(mask, position, face, aabb);
    } else if (flags & FLAG_JOINS) {
        BlockRegionPos neighbor = offset(position, face);
        void *other = block_region_cache_block(mask->cache, &neighbor);
        occluded = !is_block(other, SEAM_BlockTessellatorCache_airBlock) && (flags_of(other) & FLAG_JOINS)
                       ? 1
                       : occluded_by_neighbor(mask, position, face, aabb);
    } else if (flags & FLAG_SLIME_SIDE) {
        BlockRegionPos neighbor = offset(position, face);
        void *other = block_region_cache_block(mask->cache, &neighbor);
        occluded = is_block(other, SEAM_Block_slime) && static_cast<const int *>(aabb)[3] >= FLOAT_ONE
                       ? 1
                       : occluded_by_neighbor(mask, position, face, aabb);
    } else {
        occluded = occluded_by_neighbor(mask, position, face, aabb);
    }
    set_occluded(mask, face, occluded);
}

static FaceMask *build(FaceMask *mask, void *cache, const void *block, const BlockRegionPos *position, const void *aabb,
                       const FaceList *faces, int skip_occlusion) {
    mask->cache = static_cast<unsigned char *>(cache);
    mask->bits = 0;
    if (!skip_occlusion) {
        mask->bits = ALL_FACES;
        for (unsigned i = 0; i < faces->count; i++) {
            evaluate_face(mask, block, position, aabb, faces->faces[i]);
        }
    }
    return mask;
}

/* with SD logging, one mask in CHECK_INTERVAL is also built natively and
   compared, both read the same cache cells, so the native run sees the same
   state */
static FaceMask *initialize_face_mask(FaceMask *mask, void *cache, const void *block, const BlockRegionPos *position,
                                      const void *aabb, const FaceList *faces, int skip_occlusion) {
    build(mask, cache, block, position, aabb, faces, skip_occlusion);
    if (sd_logger_enabled() && !is_block(block, SEAM_Block_stainedGlass)) {
        unsigned count = std::atomic_load_explicit(&check_counter, std::memory_order_relaxed) + 1;
        std::atomic_store_explicit(&check_counter, count, std::memory_order_relaxed);
        if (count % CHECK_INTERVAL == 0) {
            FaceMask native;
            reinterpret_cast<InitializeFaceMask>(mask_hook.trampoline)(&native, cache, block, position, aabb, faces,
                                                                       skip_occlusion);
            mesh_cost_count(MESH_COUNT_MASK_CHECKED);
            if (native.bits != mask->bits) {
                mesh_cost_count(MESH_COUNT_MASK_MISMATCHED);
            }
        }
    }
    return mask;
}

int face_mask_fast_install_hook() {
    return hook_install_pair(&mask_hook, SEAM_BlockOccluder_initializeFaceMask, initialize_face_mask, 0xE92D43F8u,
                             0xE1A05000u);
}
