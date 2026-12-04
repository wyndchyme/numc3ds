#include "world/world_views.h"
#include "game_views.h"
#include "level_chunk_storage.h"
#include "../../seams.h"
#include <atomic>
#include <memory>

enum {
    CHUNK_NATIVE_DIRTY_COUNTER_COUNT = 0x8FC,
};

static_assert(sizeof(LevelChunkStorage) == 0xAC, "Section owner, preparation, save state, and biome colors");
static_assert(offsetof(LevelChunkStorage, section_count) == LEVEL_CHUNK_STORAGE_SECTION_COUNT_OFFSET);

using GameHeapAllocFn = void *(*)(u32);
using HeapFreeFn = void (*)(void *, int);

static LevelChunkStorage **storage_slot(const void *chunk) {
    /* the first five native entries remain available to fixed-index callers, section registration and whole-list
       consumers use our list */
    return &static_cast<LevelChunkView *>(const_cast<void *>(chunk))->extended_storage;
}

static DirtyTicksCounter **native_counters(const void *chunk) {
    return &static_cast<LevelChunkView *>(const_cast<void *>(chunk))->extended_dirty_counters;
}

void level_chunk_storage_initialize(void *chunk) {
    *storage_slot(chunk) = nullptr;
}

static LevelChunkStorage *create_storage(void *chunk) {
    LevelChunkStorage *storage = static_cast<LevelChunkStorage *>(
        reinterpret_cast<GameHeapAllocFn>(SEAM_GameHeap_allocDefault)(sizeof(LevelChunkStorage)));
    if (!storage) {
        return nullptr;
    }
    for (u32 i = 0; i < 16; i++) {
        storage->sections[i] = nullptr;
    }
    storage->section_count = 0;
    for (u32 i = 0; i < 5; i++) {
        storage->counters[i] = native_counters(chunk)[i];
    }
    storage->counter_count = 5;
    storage->decoration_pending = 0;
    std::construct_at(&storage->mutation_revision, 0u);
    storage->saved_revision = 0;
    std::construct_at(&storage->biome_color_generation, 0u);
    *storage_slot(chunk) = storage;
    return storage;
}

std::atomic<u32> *level_chunk_biome_color_generation(void *chunk) {
    LevelChunkStorage *storage = *storage_slot(chunk);
    return storage ? &storage->biome_color_generation : nullptr;
}

void level_chunk_record_mutation(void *chunk) {
    if (LevelChunkStorage *storage = *storage_slot(chunk)) {
        storage->mutation_revision.fetch_add(1, std::memory_order_release);
    }
}

void level_chunk_begin_save(void *chunk) {
    if (LevelChunkStorage *storage = *storage_slot(chunk)) {
        storage->saved_revision = storage->mutation_revision.load(std::memory_order_acquire);
    }
}

int level_chunk_save_is_current(const void *chunk) {
    const LevelChunkStorage *storage = *storage_slot(chunk);
    return !storage || storage->saved_revision == storage->mutation_revision.load(std::memory_order_acquire);
}

u32 *level_chunk_decoration_pending(void *chunk, int create) {
    LevelChunkStorage *storage = *storage_slot(chunk);
    if (!storage && create) {
        storage = create_storage(chunk);
    }
    return storage ? &storage->decoration_pending : nullptr;
}

SubChunk *level_chunk_subchunk(const void *chunk, u32 index) asm("level_chunk_subchunk");
SubChunk *level_chunk_subchunk(const void *chunk, u32 index) {
    if (!chunk || index >= 16) {
        return nullptr;
    }
    const LevelChunkStorage *storage = *storage_slot(chunk);
    return storage ? storage->section(index) : nullptr;
}

u32 level_chunk_subchunk_count(const void *chunk) asm("level_chunk_subchunk_count");
u32 level_chunk_subchunk_count(const void *chunk) {
    const LevelChunkStorage *storage = *storage_slot(chunk);
    return storage ? storage->section_count : 0;
}

SubChunk *const *level_chunk_subchunks(const void *chunk) asm("level_chunk_subchunks");
SubChunk *const *level_chunk_subchunks(const void *chunk) {
    const LevelChunkStorage *storage = *storage_slot(chunk);
    return storage ? storage->sections : nullptr;
}

SubChunk **level_chunk_subchunk_slot(void *chunk, u32 index) asm("level_chunk_subchunk_slot");
SubChunk **level_chunk_subchunk_slot(void *chunk, u32 index) {
    if (!chunk || index >= 16) {
        return nullptr;
    }
    LevelChunkStorage *storage = *storage_slot(chunk);
    return storage && index < storage->section_count ? &storage->sections[index] : nullptr;
}

SubChunk *level_chunk_create_subchunk(void *chunk, u32 index, int initialize_lighting) {
    if (!chunk || index >= 16) {
        return nullptr;
    }
    LevelChunkStorage *storage = *storage_slot(chunk);
    if (!storage) {
        storage = create_storage(chunk);
        if (!storage) {
            return nullptr;
        }
    }
    while (storage->section_count <= index) {
        int skylight = initialize_lighting && static_cast<LevelChunkView *>(chunk)->default_sky_light >
                                                  *reinterpret_cast<const u8 *>(SEAM_Light_minLight);
        SubChunk *section = subchunk_create(skylight, 0);
        if (!section) {
            return nullptr;
        }
        u32 next = storage->section_count;
        storage->sections[next] = section;
        storage->counters[storage->counter_count++] = &reinterpret_cast<SubChunkView *>(section)->dirty_ticks;
        storage->section_count = next + 1;
        if (next < 8) {
            (static_cast<LevelChunkView *>(chunk)->native_sections)[next] = section;
            static_cast<LevelChunkView *>(chunk)->native_section_count = next + 1;
        }
    }
    return storage->sections[index];
}

DirtyTicksCounter *const *level_chunk_dirty_counters(const void *chunk, u32 *count) {
    const LevelChunkStorage *storage = *storage_slot(chunk);
    if (storage) {
        *count = storage->counter_count;
        return storage->counters;
    }
    *count = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(chunk) + CHUNK_NATIVE_DIRTY_COUNTER_COUNT);
    return native_counters(chunk);
}

void level_chunk_storage_destroy(void *chunk) asm("level_chunk_storage_destroy");
void level_chunk_storage_destroy(void *chunk) {
    LevelChunkStorage *storage = *storage_slot(chunk);
    *storage_slot(chunk) = nullptr;
    if (!storage) {
        return;
    }
    static_cast<LevelChunkView *>(chunk)->native_section_count = 0;
    for (u32 i = 0; i < 8; i++) {
        (static_cast<LevelChunkView *>(chunk)->native_sections)[i] = nullptr;
    }
    for (u32 i = 0; i < storage->section_count; i++) {
        subchunk_destroy(storage->sections[i]);
    }
    reinterpret_cast<HeapFreeFn>(SEAM_Heap_free)(storage, -1);
}
