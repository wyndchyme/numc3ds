#ifndef NUMC3DS_CHUNK_STORAGE_INDEX_H
#define NUMC3DS_CHUNK_STORAGE_INDEX_H

#include "../../rt.h"
#include "chunk_storage_key.h"

struct ChunkSlotMetadata {
    u32 words[3];
};

/* the extent workers keep their native metadata offsets */
struct ChunkIndexRecord {
    u32 key_low;
    ChunkSlotMetadata metadata;
    u32 key_high;
    u32 reserved[3];
};

struct ChunkStorageIndex {
    u32 vtable;
    ChunkIndexRecord *records;
    u32 count, capacity;
    u32 *dirty_files;
    u32 dirty_count, dirty_capacity;
    u32 mutex[3];
    u32 active_key_high, failed;
};

static_assert(sizeof(ChunkIndexRecord) == 32, "native chunk index stride");
static_assert(sizeof(ChunkStorageIndex) == 48, "native chunk index allocation");
static_assert(offsetof(ChunkStorageIndex, mutex) == 0x1C, "native index mutex");

int chunk_storage_index_find(ChunkStorageIndex *index, ChunkStorageKey key, ChunkSlotMetadata *metadata);
void chunk_storage_index_assign(ChunkStorageIndex *index, ChunkStorageKey key, const ChunkSlotMetadata *metadata);
int chunk_storage_index_install();

#endif
