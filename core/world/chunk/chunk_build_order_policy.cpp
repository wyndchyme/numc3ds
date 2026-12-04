#include "chunk_build_order_policy.h"
#include "../../seams.h"
#include "../../util/string_util.h"

static void release(void *allocation) {
    if (allocation) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(allocation);
    }
}

static int reserve(ChunkBuildOrderPolicy *policy) {
    if (policy->entry_count < policy->capacity) {
        return 1;
    }
    unsigned capacity = policy->capacity ? policy->capacity * 2 : 4;
    if (capacity < policy->capacity || capacity > ~0u / sizeof(*policy->entries)) {
        return 0;
    }
    ChunkBuildOrderEntry *entries = static_cast<ChunkBuildOrderEntry *>(
        reinterpret_cast<void *(*)(unsigned)>(SEAM_operator_new)(capacity * sizeof(*entries)));
    ChunkBuildOrderPosition *snapshot = static_cast<ChunkBuildOrderPosition *>(
        reinterpret_cast<void *(*)(unsigned)>(SEAM_operator_new)(capacity * sizeof(*snapshot)));
    if (!entries || !snapshot) {
        release(entries);
        release(snapshot);
        return 0;
    }
    if (policy->entry_count) {
        cp(entries, policy->entries, policy->entry_count * sizeof(*entries));
    }
    if (policy->snapshot_count) {
        cp(snapshot, policy->snapshot, policy->snapshot_count * sizeof(*snapshot));
    }
    release(policy->entries);
    release(policy->snapshot);
    policy->entries = entries;
    policy->snapshot = snapshot;
    policy->capacity = capacity;
    return 1;
}

static int find_entry(const ChunkBuildOrderPolicy *policy, unsigned handle) {
    for (unsigned index = 0; index < policy->entry_count; index++) {
        if (policy->entries[index].handle == handle) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void chunk_build_order_policy_construct(ChunkBuildOrderPolicy *policy) {
    zero(policy, sizeof(*policy));
}

void chunk_build_order_policy_destroy(ChunkBuildOrderPolicy *policy) {
    release(policy->entries);
    release(policy->snapshot);
    zero(policy, sizeof(*policy));
}

int chunk_build_order_policy_get_chunk_rebuild_priority(const ChunkBuildOrderPolicy *policy,
                                                        const ChunkBuildOrderPosition *position) {
    int nearest = 0x7FFFFFFF;
    for (unsigned index = 0; index < policy->snapshot_count; index++) {
        long long dx = static_cast<long long>(position->x) - policy->snapshot[index].x;
        long long dz = static_cast<long long>(position->z) - policy->snapshot[index].z;
        int distance = 0x7FFFFFFF;
        /* beyond sqrt(INT_MAX), the squared distance already saturates */
        if (dx >= -46340 && dx <= 46340 && dz >= -46340 && dz <= 46340) {
            unsigned x = static_cast<unsigned>(dx);
            unsigned z = static_cast<unsigned>(dz);
            // each squared component fits in 31 bits, their unsigned sum fits in 32 bits
            unsigned squared = x * x + z * z;
            if (squared < static_cast<unsigned>(distance)) {
                distance = static_cast<int>(squared);
            }
        }
        if (distance < nearest) {
            nearest = distance;
        }
    }
    return policy->snapshot_count ? nearest : 0;
}

unsigned chunk_build_order_policy_register_for_position_updates(ChunkBuildOrderPolicy *policy) {
    return ++policy->handle_counter;
}

/* rebuilds the snapshot from every registered position, as the reference does
   after each update */
int chunk_build_order_policy_update_position(ChunkBuildOrderPolicy *policy, unsigned handle,
                                             const ChunkBuildOrderPosition *position) {
    int index = find_entry(policy, handle);
    if (index < 0) {
        if (!reserve(policy)) {
            return 0;
        }
        index = static_cast<int>(policy->entry_count++);
        policy->entries[index].handle = handle;
    }
    policy->entries[index].position = *position;
    for (unsigned entry = 0; entry < policy->entry_count; entry++) {
        policy->snapshot[entry] = policy->entries[entry].position;
    }
    policy->snapshot_count = policy->entry_count;
    return 1;
}

/* Erases the observer only, the snapshot keeps its last position until the
   next update, matching the reference */
void chunk_build_order_policy_unregister_for_position_updates(ChunkBuildOrderPolicy *policy, unsigned handle) {
    int index = find_entry(policy, handle);
    if (index < 0) {
        return;
    }
    policy->entries[index] = policy->entries[--policy->entry_count];
}
