#include "block_arrival_fast.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../world/chunk/level_chunk_blocks.h"
#include "../../world/chunk/level_chunk_storage.h"

enum {
    BLOCK_ON_LOADED_VTABLE_OFFSET = 0xA0,
    ARM_BX_LR = 0xE12FFF1Eu,
    BLOCK_ID_COUNT = 256,
};

constinit static NuMC3DS_Hook next_cell_hook{};
constinit static u8 has_handler[BLOCK_ID_COUNT]{};

/* a finished chunk calls "on loaded" on each of its blocks, most block types inherit the empty default.
   only a function that is a bare return counts as empty, so a hooked or overridden one is still called */
static bool calls_something(const u8 *block) {
    if (!block) {
        return true; /* leave the odd case to the native loop */
    }
    const u8 *vtable = *reinterpret_cast<const u8 *const *>(block);
    u32 function = *reinterpret_cast<const u32 *>(vtable + BLOCK_ON_LOADED_VTABLE_OFFSET);
    return (function & 3u) != 0 || *reinterpret_cast<const u32 *>(function) != ARM_BX_LR;
}

static void find_handlers() {
    const u8 *const *blocks = reinterpret_cast<const u8 *const *>(SEAM_BlockRegistry_byNumericId);
    for (u32 id = 0; id < BLOCK_ID_COUNT; ++id) {
        has_handler[id] = calls_something(blocks[id]);
    }
    has_handler[*reinterpret_cast<const u8 *>(SEAM_BlockID_air)] = 0; /* the native loop skips air */
}

/* returns the y the native loop continues at. cells are read live after each callback, like the native loop does,
   and its last step (y == height) is kept */
[[gnu::used, gnu::noinline]] static int next_arrival_y(const LevelChunkView *chunk,
                                                       const ChunkBlockPos *cell) asm("next_arrival_y");
[[gnu::used, gnu::noinline]] static int next_arrival_y(const LevelChunkView *chunk, const ChunkBlockPos *cell) {
    if ((cell->x | cell->z | cell->y) == 0) {
        find_handlers(); /* once per chunk, so changed blocks are noticed */
    }
    int y = cell->y + 1;
    const LevelChunkStorage *storage = chunk->extended_storage;
    const int height = storage ? static_cast<int>(storage->section_count * 16) : 0;
    const u32 column = (static_cast<u32>(cell->x) << 8) | (static_cast<u32>(cell->z) << 4);
    while (y < height) {
        const u8 *section = reinterpret_cast<const u8 *>(storage->section(static_cast<u32>(y) >> 4));
        if (!section) {
            y = (y | 15) + 1;
            continue;
        }
        do {
            if (has_handler[section[column | (static_cast<u32>(y) & 15u)]]) {
                return y;
            }
            ++y;
        } while (y & 15);
    }
    return y;
}

/* entry at 0x0015C0C8, the loop's y + 1: r4 = LevelChunk, SP+0xC = its ChunkBlockPos.
   the resume point sign extends r0 and stores it, r1-r3/r12/lr are dead there */
[[gnu::naked]] static void on_next_cell() {
    __asm__ volatile(
        "mov r0, r4\n"
        "add r1, sp, #0xc\n"
        "bl next_arrival_y\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_addedBlocks_nextCellResume));
}

int block_arrival_fast_install_hook() {
    return hook_install_pair(&next_cell_hook, SEAM_LevelChunk_addedBlocks_nextCellHook, on_next_cell, 0xE1DD00BEu,
                             0xE2800001u);
}
