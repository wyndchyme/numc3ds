#include "extended_chunk_storage.h"
#include "../util/math_util.h"
#include "chunk/chunk_grid.h"
#include "chunk/level_chunk_storage.h"
#include "chunk/level_chunk_dirty.h"
#include "chunk/level_chunk_blocks.h"
#include "chunk/level_chunk_bulk.h"
#include "chunk/level_chunk_height.h"
#include "chunk/level_chunk_tick_hooks.h"
#include "chunk/level_chunk_serialization_hooks.h"
#include "chunk/level_chunk_extra_data.h"
#include "seasons/seasons_postprocess_hooks.h"
#include "chunk/subchunk_relighter.h"
#include "chunk/runtime_lighting_pending.h"
#include "dimension/dimension_bounds.h"
#include "block_source_blocks.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"

using LevelChunkCtorFn = void *(*)(void *, void *, void *, int);
using GenerateUnloadedChunkAABBFn = void (*)(void *, const float *, void *);

constinit static NuMC3DS_Hook ctor_hook{}, new_subchunk_hook{}, create_subchunk_hook{}, section_destroy_hook{};
constinit static NuMC3DS_Hook gen_unloaded_aabb_hook{};

u8 *extended_chunk_get_subchunk(const void *chunk, u32 subchunk_index) {
    return reinterpret_cast<u8 *>(level_chunk_subchunk(chunk, subchunk_index));
}

u8 *extended_chunk_get_or_create_subchunk(void *chunk, u32 subchunk_index) {
    return reinterpret_cast<u8 *>(level_chunk_create_subchunk(chunk, subchunk_index, 0));
}

static void *on_levelchunk_ctor(void *chunk, void *dimension, void *position, int client) {
    void *result = reinterpret_cast<LevelChunkCtorFn>(ctor_hook.trampoline)(chunk, dimension, position, client);
    level_chunk_storage_initialize(result);
    return result;
}

static void on_levelchunk_new_subchunk(void *chunk, unsigned int index, int initialize_lighting) {
    if (index < EXTENDED_SUBCHUNK_COUNT && !level_chunk_create_subchunk(chunk, index, initialize_lighting)) {
        reinterpret_cast<void (*)()>(SEAM_Runtime_breakHandlerThunk)();
    }
}

/* entry r4 points 0x780 bytes into LevelChunk, return r8 at its
   native section storage, and release extended storage using chunk = r8-0x5C
   preserve r0-r3/r12/lr and the native frame across teardown */
[[gnu::naked]] static void on_section_destroy() {
    __asm__ volatile(
        "sub r8, r4, #0x400\n"
        "sub r8, r8, #0x324\n"
        "push {r0-r3, r12, lr}\n"
        "sub r0, r8, #0x5c\n"
        "bl level_chunk_storage_destroy\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_destructor_sectionsResume));
}

static void on_generate_unloaded_chunk_aabb(void *bs, const float *aabb, void *out_vec) {
    if (!aabb) {
        return;
    }
    if (aabb[0] < -32000000.0f || aabb[0] > 32000000.0f || aabb[3] < -32000000.0f || aabb[3] > 32000000.0f ||
        aabb[2] < -32000000.0f || aabb[2] > 32000000.0f || aabb[5] < -32000000.0f || aabb[5] > 32000000.0f ||
        (aabb[3] - aabb[0]) > 512.0f || (aabb[5] - aabb[2]) > 512.0f || aabb[3] < aabb[0] || aabb[5] < aabb[2]) {
        return;
    }
    /* Every mob that moves asks this. It adds a box for each missing chunk from 16 blocks before to 32 behind, usually none.
       The game looks up 16 chunks to find out, and forgets the one the mob is in. Its BlockPos(Vec3) is patched to round down. */
    const ChunkGridView *grid = chunk_grid_of(bs);
    if (grid && chunk_grid_all_loaded(grid, (fast_floor(aabb[0]) - 16) >> 4, (fast_floor(aabb[2]) - 16) >> 4,
                                      (fast_floor(aabb[3]) + 32) >> 4, (fast_floor(aabb[5]) + 32) >> 4)) {
        return;
    }
    reinterpret_cast<GenerateUnloadedChunkAABBFn>(gen_unloaded_aabb_hook.trampoline)(bs, aabb, out_vec);
}

int extended_chunk_storage_install_hooks() {
    zero(&new_subchunk_hook, sizeof(new_subchunk_hook));
    new_subchunk_hook.target = SEAM_LevelChunk_newSubChunk;
    new_subchunk_hook.replacement = reinterpret_cast<u32>(on_levelchunk_new_subchunk);
    new_subchunk_hook.expected[0] = 0xE92D4FF0u;
    new_subchunk_hook.expected[1] = 0xE1A06000u;
    if (s->host.install_hook(&new_subchunk_hook)) {
        return -90;
    }

    int result =
        hook_install_pair(&ctor_hook, SEAM_LevelChunk_constructor, on_levelchunk_ctor, 0xE92D43F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&create_subchunk_hook, SEAM_LevelChunk_createSubchunk, on_levelchunk_new_subchunk,
                               0xE3510008u, 0x2A000000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&section_destroy_hook, SEAM_LevelChunk_destructor_sectionsHook, on_section_destroy,
                               0xE2448B01u, 0xE2488FC9u);
    if (result) {
        return result;
    }
    result = level_chunk_dirty_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_blocks_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_bulk_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_height_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_tick_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_serialization_install_hooks();
    if (result) {
        return result;
    }
    result = level_chunk_extra_data_install_hooks();
    if (result) {
        return result;
    }
    result = seasons_postprocess_install_hooks();
    if (result) {
        return result;
    }
    result = subchunk_relighter_install_hooks();
    if (result) {
        return result;
    }
    result = runtime_lighting_manager_install_hooks();
    if (result) {
        return result;
    }
    result = block_source_blocks_install_hooks();
    if (result) {
        return result;
    }

    result = dimension_bounds_install_hooks();
    if (result) {
        return result;
    }

    zero(&gen_unloaded_aabb_hook, sizeof(gen_unloaded_aabb_hook));
    gen_unloaded_aabb_hook.target = SEAM_BlockSource_generateUnloadedChunkAABB;
    gen_unloaded_aabb_hook.replacement = reinterpret_cast<u32>(on_generate_unloaded_chunk_aabb);
    gen_unloaded_aabb_hook.expected[0] = 0xE92D4FF0u;
    gen_unloaded_aabb_hook.expected[1] = 0xE1A04001u;
    if (s->host.install_hook(&gen_unloaded_aabb_hook)) {
        return -93;
    }

    return 0;
}
