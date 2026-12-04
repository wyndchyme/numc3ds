#ifndef NUMC3DS_BLOCK_READ_INLINE_H
#define NUMC3DS_BLOCK_READ_INLINE_H

#include "../../world/world_views.h"
#include "../../game_views.h"
#include "../../seams.h"
#include "../../world/chunk/level_chunk_storage.h"
#include "../../world/block_source_chunk_lookup.h"

[[gnu::always_inline]] static inline const unsigned char *resolve_section(const void *source, const int position[3],
                                                                          unsigned int *index,
                                                                          const unsigned char **resolved_chunk) {
    *resolved_chunk = nullptr;
    if (position[1] < 0 || position[1] >= static_cast<const BlockSourceView *>(source)->height) {
        return nullptr;
    }
    const auto *chunk = static_cast<const unsigned char *>(block_source_find_chunk(source, position));
    if (!chunk) {
        return nullptr;
    }
    *resolved_chunk = chunk;
    *index = ((static_cast<unsigned int>(position[0]) & 15u) << 8) |
             ((static_cast<unsigned int>(position[2]) & 15u) << 4) | (static_cast<unsigned int>(position[1]) & 15u);
    const auto *storage = reinterpret_cast<const LevelChunkView *>(chunk)->extended_storage;
    return storage
               ? reinterpret_cast<const unsigned char *>(storage->section(static_cast<unsigned int>(position[1]) >> 4))
               : nullptr;
}

[[gnu::always_inline]] static inline unsigned char block_id(const void *source, const int position[3]) {
    unsigned int index;
    const unsigned char *chunk;
    const unsigned char *section = resolve_section(source, position, &index, &chunk);
    return section ? section[index] : *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
}

#endif
