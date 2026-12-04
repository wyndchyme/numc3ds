#ifndef NUMC3DS_LEVEL_CHUNK_BUILDER_DATA_H
#define NUMC3DS_LEVEL_CHUNK_BUILDER_DATA_H

#include <atomic>
#include "chunk_build_order_policy.h"

/* each request holds one chunk ref and joins the ready set on main, ChunkBuildOrderPolicy sorts by priority
   only in_flight is shared w/ workers. follows MCPE 1.2.13 LevelChunkBuilderData within the 3DS lifecycle */

struct ChunkReadyForProcessingElement {
    ChunkBuildOrderPosition position;
    int priority;
};

struct ChunkPositionSet {
    ChunkBuildOrderPosition *slots;
    unsigned char *occupied;
    unsigned capacity;
    unsigned count;
};

struct LevelChunkBuilderData {
    ChunkPositionSet ready;
    ChunkReadyForProcessingElement *sorted;
    unsigned sorted_count;
    unsigned sorted_capacity;
    std::atomic<int> in_flight;
    unsigned char spawning;
};

enum LevelChunkQueueResult {
    LEVEL_CHUNK_QUEUE_FAILED = 0,
    LEVEL_CHUNK_QUEUE_ADDED = 1,
    LEVEL_CHUNK_QUEUE_ALREADY_PENDING = 2
};

void level_chunk_builder_data_construct(LevelChunkBuilderData *data);
void level_chunk_builder_data_destroy(LevelChunkBuilderData *data);
LevelChunkQueueResult level_chunk_builder_data_queue(LevelChunkBuilderData *data,
                                                     const ChunkBuildOrderPosition *position);
int level_chunk_builder_data_sort_ready(LevelChunkBuilderData *data, const ChunkBuildOrderPolicy *policy);
int level_chunk_builder_data_pop_nearest(LevelChunkBuilderData *data, ChunkBuildOrderPosition *position);
int level_chunk_builder_data_take_position(LevelChunkBuilderData *data, const ChunkBuildOrderPosition *position);
/* removes and returns any pending position, for teardown */
int level_chunk_builder_data_take_any(LevelChunkBuilderData *data, ChunkBuildOrderPosition *position);

#endif
