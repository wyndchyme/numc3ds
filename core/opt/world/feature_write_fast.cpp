#include <atomic>
#include "world/world_views.h"
#include "game_views.h"
#include "feature_write_fast.h"
#include "../../seams.h"
#include "../../hook_manager.h"
#include "../../world/chunk/level_chunk_storage.h"
#include "../../world/chunk/level_chunk_dirty.h"
#include "../../world/block_source_chunk_lookup.h"
#include "../../network/platform/network_clock.h"
#include "../../../diagnostics/sd_logger.h"

/* worldgen features write via Feature::_setBlock (0x0072B878) and the tree one (0x0072B834):
   setBlockStateDiscardOldState(source, position, block, 3, actor). for non-final chunks or sources allowing unloaded
   chunks, setBlockAndData (0x00176B88) passes no BlockSource to the chunk mutation (0x00157BF0) so no block change
   event, and flag 3 doesn't ask for one. then it only runs block entity callbacks, which do nothing unless old/new
   block has one. leaves just the section write + rain height reset below. everything else goes native */

enum {
    BLOCK_SOURCE_ALLOW_UNLOADED = 0x08,
    LEVEL_CHUNK_READ_ONLY = 0x28,
    CHUNK_STATE_FINAL = 6,
    BLOCK_ENTITY_TYPE = 0x18,
    SECTION_DATA = 0x1000,
    /* setBlockStateWithCallbacks literal 0x00157DF0 */
    RAIN_HEIGHT_UNKNOWN = -999,
};

using FeatureWriteFn = void (*)(void *feature, void *source, const int *position, const u8 *block);

enum WriteOutcome { WRITE_DONE, WRITE_NATIVE_FINAL, WRITE_NATIVE_OTHER, WRITE_OUTCOMES };

constinit static NuMC3DS_Hook world_hook{}, tree_hook{};
/* diagnostics: writes per outcome and CPU ticks spent in native fallbacks */
constinit static std::atomic<u32> outcome_counts[WRITE_OUTCOMES]{};
constinit static std::atomic<u32> native_ticks{};

static int has_block_entity(u8 id) {
    const u8 *block = reinterpret_cast<const u8 *const *>(SEAM_BlockRegistry_byNumericId)[id];
    return block && *reinterpret_cast<const u32 *>(block + BLOCK_ENTITY_TYPE);
}

/* completes the write or reports why the native path must run */
static WriteOutcome write_without_callbacks(void *source, const int *position, const u8 *block) {
    u8 id = block[0];
    u8 data = block[1];
    int y = position[1];
    if (data > 15) {
        return WRITE_NATIVE_OTHER;
    }
    if (y < 0 || y >= static_cast<BlockSourceView *>(source)->height) {
        return WRITE_DONE;
    }
    auto *chunk = static_cast<u8 *>(block_source_find_chunk(source, position));
    if (!chunk || chunk[LEVEL_CHUNK_READ_ONLY]) {
        return WRITE_DONE;
    }
    if (!static_cast<const u8 *>(source)[BLOCK_SOURCE_ALLOW_UNLOADED] &&
        reinterpret_cast<LevelChunkView *>(chunk)->state == CHUNK_STATE_FINAL) {
        return WRITE_NATIVE_FINAL;
    }
    /* the native mutation's ensureSubChunk allocates at or above the native section count */
    unsigned section_index = static_cast<unsigned>(y) >> 4;
    const auto *storage = reinterpret_cast<const LevelChunkView *>(chunk)->extended_storage;
    if (!storage || section_index >= storage->section_count ||
        section_index >= reinterpret_cast<LevelChunkView *>(chunk)->native_section_count) {
        return WRITE_NATIVE_OTHER;
    }
    auto *section = reinterpret_cast<u8 *>(storage->section(section_index));
    if (!section) {
        return WRITE_NATIVE_OTHER;
    }
    unsigned x = static_cast<unsigned>(position[0]) & 15u;
    unsigned z = static_cast<unsigned>(position[2]) & 15u;
    unsigned index = (x << 8) | (z << 4) | (static_cast<unsigned>(y) & 15u);
    unsigned column = x + z * 16u;
    u8 *nibble = &section[SECTION_DATA + (index >> 1)];
    unsigned shift = (index & 1u) * 4u;
    u8 old_id = section[index];
    u8 old_data = (*nibble >> shift) & 15u;
    if (old_id == id && old_data == data) {
        return WRITE_DONE;
    }
    if (old_id != id && (has_block_entity(old_id) || has_block_entity(id))) {
        return WRITE_NATIVE_OTHER;
    }
    /* Population uses the terrain heightmap computed before decoration, native
       placeCallbacks preserves it when no BlockSource callbacks are supplied;
       only the rain-height cache is invalidated here */
    s16 *rain_height = &reinterpret_cast<LevelChunkView *>(chunk)->rain_heightmap[column];
    if (*rain_height - 1 <= y) {
        *rain_height = RAIN_HEIGHT_UNKNOWN;
    }
    section[index] = id;
    *nibble = static_cast<u8>((*nibble & ~(15u << shift)) | (static_cast<unsigned>(data) << shift));
    level_chunk_touch_final_section(chunk, section);
    return WRITE_DONE;
}

static void write_feature_block(const NuMC3DS_Hook *hook, void *feature, void *source, const int *position,
                                const u8 *block) {
    WriteOutcome outcome = write_without_callbacks(source, position, block);
    int measured = sd_logger_enabled();
    if (measured) {
        std::atomic_fetch_add_explicit(&outcome_counts[outcome], 1, std::memory_order_relaxed);
    }
    if (outcome == WRITE_DONE) {
        return;
    }
    u32 started = measured ? network_clock_ticks() : 0;
    reinterpret_cast<FeatureWriteFn>(hook->trampoline)(feature, source, position, block);
    if (measured) {
        std::atomic_fetch_add_explicit(&native_ticks, network_clock_ticks() - started, std::memory_order_relaxed);
    }
}

static void write_world_feature_block(void *feature, void *source, const int *position, const u8 *block) {
    write_feature_block(&world_hook, feature, source, position, block);
}

static void write_tree_feature_block(void *feature, void *source, const int *position, const u8 *block) {
    write_feature_block(&tree_hook, feature, source, position, block);
}

void feature_write_fast_sample(FeatureWriteCounts *counts) {
    counts->fast = std::atomic_exchange_explicit(&outcome_counts[WRITE_DONE], 0, std::memory_order_relaxed);
    counts->final_chunk =
        std::atomic_exchange_explicit(&outcome_counts[WRITE_NATIVE_FINAL], 0, std::memory_order_relaxed);
    counts->other_native =
        std::atomic_exchange_explicit(&outcome_counts[WRITE_NATIVE_OTHER], 0, std::memory_order_relaxed);
    counts->native_ticks = std::atomic_exchange_explicit(&native_ticks, 0, std::memory_order_relaxed);
}

int feature_write_fast_install_hooks() {
    int result =
        hook_install_pair(&world_hook, SEAM_Feature_setBlock, write_world_feature_block, 0xE92D4010u, 0xE1A04001u);
    if (result) {
        return result;
    }
    return hook_install_pair(&tree_hook, SEAM_Feature_setTreeBlock, write_tree_feature_block, 0xE92D4010u, 0xE1A04001u);
}
