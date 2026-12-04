#include "region_cache_fast.h"
#include "leaf_depth_cache.h"
#include "../../render/chunk_layer_queue.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../world/chunk/level_chunk_storage.h"
#include "../../game_views.h"
#include "../../../diagnostics/mesh_cost_timing.h"
#include <algorithm>
#include <array>

enum {
    LIGHT_OFFSET = 0x10,
    BLOCK_OFFSET = 0x3e90,
    DATA_OFFSET = 0xbb90,
    CACHE_SIZE = 20,
    CACHE_CELLS = CACHE_SIZE * CACHE_SIZE * CACHE_SIZE,
    TESSELLATOR_REGION_CACHE = 0x344,
    TESSELLATOR_LAYER = 0x44,
    BUILDER_TESSELLATOR = 0x14,
    BUILDER_AIR_CACHE = 0x30,
    BUILDER_KEEP_REGION = 0x4C,
    SOURCE_HEIGHT = 0x18,
    /* below this many blocks a layer touches too few cells to repay the fill */
    PREFILL_MIN_LAYER_BLOCKS = 512
};

constinit static NuMC3DS_Hook reset_hook{}, air_hook{};

/* cache arrays are word-aligned and their sizes are multiples of 32 bytes */
static void fill_words(unsigned *destination, unsigned value, unsigned words) {
    unsigned *end = destination + words;
    do {
        destination[0] = value;
        destination[1] = value;
        destination[2] = value;
        destination[3] = value;
        destination[4] = value;
        destination[5] = value;
        destination[6] = value;
        destination[7] = value;
        destination += 8;
    } while (destination != end);
}

static void initialize(void *cache, void *source, const int *origin, unsigned light, unsigned block) {
    leaf_depth_cache_reset(cache);
    int *coordinates = static_cast<int *>(cache);
    coordinates[0] = origin[0] - 2;
    coordinates[1] = origin[1] - 2;
    coordinates[2] = origin[2] - 2;
    static_cast<void **>(cache)[3] = source;
    unsigned char *bytes = static_cast<unsigned char *>(cache);
    fill_words(reinterpret_cast<unsigned *>(bytes + LIGHT_OFFSET), light * 0x01010101u, CACHE_CELLS / 2);
    fill_words(reinterpret_cast<unsigned *>(bytes + BLOCK_OFFSET), block, CACHE_CELLS);
    fill_words(reinterpret_cast<unsigned *>(bytes + DATA_OFFSET), ~0u, CACHE_CELLS / 4);
}

static void reset(void *cache, void *source, const int *origin) {
    initialize(cache, source, origin, *reinterpret_cast<const unsigned char *>(SEAM_Light_notComputed),
               *reinterpret_cast<const unsigned *>(SEAM_BlockTessellatorCache_unresolvedBlock));
}

static void air(void *cache, void *source, const int *origin) {
    initialize(cache, source, origin, *reinterpret_cast<const unsigned char *>(SEAM_Light_maxLight),
               *reinterpret_cast<const unsigned *>(SEAM_BlockTessellatorCache_airBlock));
}

/* in-height cells resolve through Block::mBlocks[getBlockId(source, pos)] like getBlock (0x00408FA0)
   block_read_fast.c gives air for missing chunks/sections. data, light and out of height stay lazy */
static void prefill_blocks(int *cache) {
    const unsigned char *source = static_cast<const unsigned char *>(reinterpret_cast<void **>(cache)[3]);
    int height = *reinterpret_cast<const short *>(source + SOURCE_HEIGHT);
    void *const *blocks = reinterpret_cast<void *const *>(SEAM_BlockRegistry_byNumericId);
    unsigned char air = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
    void **cells = reinterpret_cast<void **>(reinterpret_cast<unsigned char *>(cache) + BLOCK_OFFSET);
    int chunk_x = cache[0] >> 4;
    int chunk_z = cache[2] >> 4;
    const LevelChunkStorage *storage[3][3];
    /* the lookup remembers the last chunk it found, so finish on the center one, which the lazy data and light reads
       mostly hit */
    for (unsigned order = 0; order < 9; order++) {
        unsigned x = (order + 5) % 9 / 3;
        unsigned z = (order + 5) % 9 % 3;
        int position[2] = {chunk_x + static_cast<int>(x), chunk_z + static_cast<int>(z)};
        const auto *chunk = reinterpret_cast<const LevelChunkView *(*)(const void *, const int *)>(SEAM_GetLevelChunk)(
            source, position);
        storage[x][z] = chunk ? chunk->extended_storage : nullptr;
    }
    const int first_y = std::max(cache[1], 0);
    const int last_y = std::min(cache[1] + CACHE_SIZE, height);
    if (first_y >= last_y) {
        return;
    }
    const unsigned first_section = static_cast<unsigned>(first_y) >> 4;
    const unsigned section_count = (static_cast<unsigned>(last_y - 1) >> 4) - first_section + 1;
    const u8 *sections[3][3][3]{};
    for (unsigned x = 0; x < 3; x++) {
        for (unsigned z = 0; z < 3; z++) {
            for (unsigned section = 0; section < section_count; section++) {
                sections[x][z][section] =
                    storage[x][z] ? reinterpret_cast<const u8 *>(storage[x][z]->section(first_section + section))
                                  : nullptr;
            }
        }
    }
    struct Span {
        int first;
        int last;
    };
    std::array<Span, 3> spans;
    for (unsigned z = 0; z < spans.size(); z++) {
        const int first = (chunk_z + static_cast<int>(z)) * 16 - cache[2];
        spans[z] = {std::max(first, 0), std::min<int>(first + 16, CACHE_SIZE)};
    }
    for (int dx = 0; dx < CACHE_SIZE; dx++) {
        const int x = cache[0] + dx;
        const unsigned grid_x = static_cast<unsigned>((x >> 4) - chunk_x);
        for (int y = first_y; y < last_y; y++) {
            void **row = cells + (dx * CACHE_SIZE + y - cache[1]) * CACHE_SIZE;
            const unsigned section_index = (static_cast<unsigned>(y) >> 4) - first_section;
            const unsigned column = ((static_cast<unsigned>(x) & 15u) << 8) | (static_cast<unsigned>(y) & 15u);
            for (unsigned z = 0; z < spans.size(); z++) {
                const Span span = spans[z];
                if (span.first >= span.last) {
                    continue;
                }
                const u8 *section = sections[grid_x][z][section_index];
                void **cell = row + span.first;
                void **end = row + span.last;
                if (!section) {
                    std::fill(cell, end, blocks[air]);
                    continue;
                }
                unsigned index = column | ((static_cast<unsigned>(cache[2] + span.first) & 15u) << 4);
                for (; cell != end; cell++, index += 16) {
                    *cell = blocks[section[index]];
                }
            }
        }
    }
}

/* native tessellateRenderLayers visits every nonempty queue in ascending order, its first nonempty layer resets the
   cache for this build, and later layers can keep samples for the same region and source */
enum { CACHE_REUSABLE = 1, CACHE_PREFILLED = 2 };

static unsigned layer_cache_state(const int *cache, const int *origin, const void *source, const void *builder,
                                  unsigned layer) {
    if (reinterpret_cast<void *const *>(cache)[3] != source || cache[0] != origin[0] - 2 || cache[1] != origin[1] - 2 ||
        cache[2] != origin[2] - 2) {
        return 0;
    }
    unsigned state = 0;
    for (unsigned earlier = 0; earlier < layer; earlier++) {
        const unsigned count = chunk_layer_queue_count(builder, earlier);
        if (count) {
            state |= CACHE_REUSABLE;
        }
        if (count >= PREFILL_MIN_LAYER_BLOCKS) {
            return state | CACHE_PREFILLED;
        }
    }
    return state;
}

/* Air-cache builders replace the region after invalidation, so keep their native resets, normal builders keep light
   and data samples between layers */
[[gnu::used, gnu::noinline]] static void invalidate_for_layer(void *tessellator, const int *origin, void *source,
                                                              const unsigned char *builder) asm("invalidate_for_layer");
[[gnu::used, gnu::noinline]] static void invalidate_for_layer(void *tessellator, const int *origin, void *source,
                                                              const unsigned char *builder) {
    unsigned started = mesh_cost_start();
    int air_cache = builder[BUILDER_AIR_CACHE] && !builder[BUILDER_KEEP_REGION];
    unsigned layer =
        *reinterpret_cast<const unsigned *>(static_cast<const unsigned char *>(tessellator) + TESSELLATOR_LAYER);
    int *cache = reinterpret_cast<int *>(static_cast<unsigned char *>(tessellator) + TESSELLATOR_REGION_CACHE);
    const unsigned state = air_cache ? 0 : layer_cache_state(cache, origin, source, builder, layer);
    if (air_cache || !(state & CACHE_REUSABLE)) {
        reinterpret_cast<void (*)(void *, const int *, void *)>(SEAM_BlockTessellator_invalidateRegionCache)(
            tessellator, origin, source);
    }
    if (air_cache) {
        mesh_cost_add(MESH_COST_LAYER_RESET, started);
        return;
    }
    if (!(state & CACHE_PREFILLED) && chunk_layer_queue_count(builder, layer) >= PREFILL_MIN_LAYER_BLOCKS) {
        prefill_blocks(cache);
    }
    mesh_cost_add(MESH_COST_LAYER_RESET, started);
}

/* entry at the patched call: r0/r1/r2 are tessellator/origin/source,
   r4 is RenderChunkBuilder, and lr is the native continuation, tail-call with the
   builder in r3, preserving the native frame and normal call ABI */
[[gnu::naked]] static void on_invalidate_for_layer() {
    __asm__ volatile("mov r3, r4\nb invalidate_for_layer\n");
}

int region_cache_fast_install_hooks() {
    int result =
        hook_install_layer_pair(&reset_hook, SEAM_BlockTessellatorCache_reset, reset, 0xE92D0030u, 0xE580100Cu);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&air_hook, SEAM_BlockTessellatorCache_initializeAir, air, 0xE92D0030u, 0xE580100Cu);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_RenderChunkBuilder_invalidateRegionCacheCall, 0xEB018C1Eu,
                                   reinterpret_cast<u32>(on_invalidate_for_layer));
}
