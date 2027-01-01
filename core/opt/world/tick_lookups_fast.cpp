#include "tick_lookups_fast.h"
#include "../../hook_manager.h"
#include "../../native_string.h"
#include "../../seams.h"
#include "../../util/native_tree.h"
#include "../../world/chunk/chunk_grid.h"

/* Lookups the world tick repeats thousands of times: mob attributes and game rules by name, and chunks by position.
   Asking whether a mob is alive looks up its health by name. */

constinit static NuMC3DS_Hook attribute_hook{};
constinit static NuMC3DS_Hook rule_hook{};
constinit static NuMC3DS_Hook chunk_hook{};
constinit static NuMC3DS_Hook level_chunk_hook{};

/* the order of gstd::string: bytes first, then length */
static int compare(u32 left, u32 right) {
    const u32 left_length = *reinterpret_cast<const u32 *>(left - 4);
    const u32 right_length = *reinterpret_cast<const u32 *>(right - 4);
    const u32 length = left_length < right_length ? left_length : right_length;
    u32 i = 0;
    if (!((left | right) & 3)) {
        for (; i + 4 <= length; i += 4) {
            const u32 a = *reinterpret_cast<const u32 *>(left + i);
            const u32 b = *reinterpret_cast<const u32 *>(right + i);
            if (a != b) {
                return __builtin_bswap32(a) < __builtin_bswap32(b) ? -1 : 1;
            }
        }
    }
    for (; i < length; i++) {
        const int difference = *reinterpret_cast<const u8 *>(left + i) - *reinterpret_cast<const u8 *>(right + i);
        if (difference) {
            return difference;
        }
    }
    return left_length < right_length ? -1 : left_length > right_length;
}

/* map<gstd::string, T>::find */
static void find_by_name(void **result, const NativeTreeView *tree, const NativeGstdString *name) {
    const u32 wanted = name->handle;
    void *node = static_cast<NativeTreeNodeView *>(tree->sentinel)->parent;
    while (node) {
        const u32 key = static_cast<NativeStringTreeNodeView *>(node)->key;
        /* copies of a string share their text */
        const int order = key == wanted ? 0 : compare(key, wanted);
        if (order == 0) {
            *result = node;
            return;
        }
        const auto *links = static_cast<NativeTreeNodeView *>(node);
        node = order < 0 ? links->right : links->left;
    }
    *result = tree->sentinel;
}

static void *existing_chunk(const ChunkGridView *grid, const int *position) {
    return chunk_grid_find(grid, position[0], position[1]);
}

/* BlockSource::getLevelChunk, keeps the last chunk it found */
static void *level_chunk(BlockSourceView *source, const int *position) {
    const auto *last = static_cast<const LevelChunkView *>(source->cached_chunk);
    if (last && last->position[0] == position[0] && last->position[1] == position[1]) {
        return source->cached_chunk;
    }
    if (const ChunkGridView *grid = chunk_grid_of(source)) {
        void *chunk = chunk_grid_find(grid, position[0], position[1]);
        if (chunk && static_cast<const LevelChunkView *>(chunk)->state >= CHUNK_STATE_LOADED) {
            source->cached_chunk = chunk;
            return chunk;
        }
    }
    /* missing or unfinished, the game keeps track of those */
    return reinterpret_cast<void *(*)(void *, const int *)>(level_chunk_hook.trampoline)(source, position);
}

int tick_lookups_fast_install() {
    int result = hook_install_pair(&attribute_hook, SEAM_AttributeMap_find, find_by_name, 0xE92D47F0u, 0xE24DD008u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&rule_hook, SEAM_GameRuleMap_find, find_by_name, 0xE92D47F0u, 0xE24DD008u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&chunk_hook, SEAM_PlayerChunkSource_getExistingChunk, existing_chunk, 0xE92D40F0u,
                               0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&level_chunk_hook, SEAM_GetLevelChunk, level_chunk, 0xE92D4070u, 0xE1A04000u);
}
