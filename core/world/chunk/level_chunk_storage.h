#ifndef NUMC3DS_LEVEL_CHUNK_STORAGE_H
#define NUMC3DS_LEVEL_CHUNK_STORAGE_H
#include <3ds/types.h>
#include <atomic>

#include "subchunk.h"
#include "../world_rules.h"

inline constexpr u32 LEVEL_CHUNK_STORAGE_SECTION_COUNT_OFFSET = EXTENDED_SUBCHUNK_COUNT * sizeof(SubChunk *);

struct DirtyTicksCounter {
    int ticks;
    int last_change;
};

struct LevelChunkStorage {
    SubChunk *sections[EXTENDED_SUBCHUNK_COUNT];
    u32 section_count;
    DirtyTicksCounter *counters[21];
    u32 counter_count;
    u32 decoration_pending;
    std::atomic<u32> mutation_revision;
    u32 saved_revision;
    std::atomic<u32> biome_color_generation;

    [[gnu::always_inline]] SubChunk *section(u32 index) const noexcept {
        return index < EXTENDED_SUBCHUNK_COUNT && index < section_count ? sections[index] : nullptr;
    }
};

void level_chunk_storage_initialize(void *chunk);
void level_chunk_storage_destroy(void *chunk) asm("level_chunk_storage_destroy");
SubChunk *level_chunk_subchunk(const void *chunk, u32 index) asm("level_chunk_subchunk");
u32 level_chunk_subchunk_count(const void *chunk) asm("level_chunk_subchunk_count");
SubChunk *const *level_chunk_subchunks(const void *chunk) asm("level_chunk_subchunks");
SubChunk **level_chunk_subchunk_slot(void *chunk, u32 index) asm("level_chunk_subchunk_slot");
SubChunk *level_chunk_create_subchunk(void *chunk, u32 index, int initialize_lighting);
DirtyTicksCounter *const *level_chunk_dirty_counters(const void *chunk, u32 *count);
u32 *level_chunk_decoration_pending(void *chunk, int create);
void level_chunk_record_mutation(void *chunk);
void level_chunk_begin_save(void *chunk);
int level_chunk_save_is_current(const void *chunk);
std::atomic<u32> *level_chunk_biome_color_generation(void *chunk);

#endif
