#ifndef NUMC3DS_CHUNK_BUILD_ORDER_POLICY_H
#define NUMC3DS_CHUNK_BUILD_ORDER_POLICY_H

/* MCPE 1.2.13 ChunkBuildOrderPolicy, Observers register a handle and publish their chunk position, a chunk's
   priority is its squared distance to the nearest published position */

struct ChunkBuildOrderPosition {
    int x;
    int z;
};

struct ChunkBuildOrderEntry {
    unsigned handle;
    ChunkBuildOrderPosition position;
};

struct ChunkBuildOrderPolicy {
    ChunkBuildOrderEntry *entries;
    unsigned entry_count;
    ChunkBuildOrderPosition *snapshot;
    unsigned snapshot_count;
    unsigned capacity;
    unsigned handle_counter;
};

void chunk_build_order_policy_construct(ChunkBuildOrderPolicy *policy);
void chunk_build_order_policy_destroy(ChunkBuildOrderPolicy *policy);
int chunk_build_order_policy_get_chunk_rebuild_priority(const ChunkBuildOrderPolicy *policy,
                                                        const ChunkBuildOrderPosition *position);
unsigned chunk_build_order_policy_register_for_position_updates(ChunkBuildOrderPolicy *policy);
int chunk_build_order_policy_update_position(ChunkBuildOrderPolicy *policy, unsigned handle,
                                             const ChunkBuildOrderPosition *position);
void chunk_build_order_policy_unregister_for_position_updates(ChunkBuildOrderPolicy *policy, unsigned handle);

#endif
