#include <memory>
#include "level_chunk_builder_data.h"
#include "../../seams.h"
#include "../../runtime/game_heap.h"
#include "../../util/string_util.h"

enum { INITIAL_CAPACITY = 64 };

static void *allocate(unsigned bytes) {
    return game_heap_try_allocate_default(bytes, 4, 0);
}

static void release(void *allocation) {
    if (allocation) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(allocation);
    }
}

/* the reference's std::hash<ChunkPos>, modular multiplication is intended */
static unsigned hash_position(const ChunkBuildOrderPosition *position) {
    return static_cast<unsigned>(position->x) * 0x1F1F1F1Fu ^ static_cast<unsigned>(position->z);
}

static int same_position(const ChunkBuildOrderPosition *a, const ChunkBuildOrderPosition *b) {
    return a->x == b->x && a->z == b->z;
}

/* keep power-of-two capacities without overflowing the native allocation size */
static unsigned grown_capacity(unsigned capacity, unsigned required, unsigned element_size) {
    unsigned limit = ~0u / element_size;
    if (required > limit) {
        return 0;
    }
    unsigned grown = capacity ? capacity : static_cast<int>(INITIAL_CAPACITY);
    while (grown < required) {
        if (grown > limit / 2) {
            return 0;
        }
        grown *= 2;
    }
    return grown;
}

/* returns 1 when the position was added, 0 when it was already present */
static int set_insert_unique(ChunkPositionSet *set, const ChunkBuildOrderPosition *position) {
    unsigned mask = set->capacity - 1;
    for (unsigned index = hash_position(position) & mask;; index = (index + 1) & mask) {
        if (!set->occupied[index]) {
            set->slots[index] = *position;
            set->occupied[index] = 1;
            set->count++;
            return 1;
        }
        if (same_position(&set->slots[index], position)) {
            return 0;
        }
    }
}

/* keeps the load factor at or below one half so probing always finds a slot */
static int set_reserve(ChunkPositionSet *set, unsigned additional) {
    if (additional > (~0u / sizeof(*set->slots)) / 2 - set->count) {
        return 0;
    }
    unsigned required = (set->count + additional) * 2;
    if (required <= set->capacity) {
        return 1;
    }
    unsigned capacity = grown_capacity(set->capacity, required, sizeof(*set->slots));
    if (!capacity) {
        return 0;
    }
    ChunkBuildOrderPosition *slots = static_cast<ChunkBuildOrderPosition *>(allocate(capacity * sizeof(*slots)));
    unsigned char *occupied = static_cast<unsigned char *>(allocate(capacity));
    if (!slots || !occupied) {
        release(slots);
        release(occupied);
        return 0;
    }
    zero(occupied, capacity);
    ChunkPositionSet grown = {slots, occupied, capacity, 0};
    for (unsigned index = 0; index < set->capacity; index++) {
        if (set->occupied[index]) {
            set_insert_unique(&grown, &set->slots[index]);
        }
    }
    release(set->slots);
    release(set->occupied);
    *set = grown;
    return 1;
}

/* Backward-shift removal preserves the linear-probing chain */
static void set_erase(ChunkPositionSet *set, const ChunkBuildOrderPosition *position) {
    if (!set->capacity) {
        return;
    }
    unsigned mask = set->capacity - 1;
    unsigned hole = hash_position(position) & mask;
    while (set->occupied[hole] && !same_position(&set->slots[hole], position)) {
        hole = (hole + 1) & mask;
    }
    if (!set->occupied[hole]) {
        return;
    }
    set->occupied[hole] = 0;
    set->count--;
    for (unsigned next = (hole + 1) & mask; set->occupied[next]; next = (next + 1) & mask) {
        unsigned home = hash_position(&set->slots[next]) & mask;
        int home_between = hole <= next ? (home > hole && home <= next) : (home > hole || home <= next);
        if (home_between) {
            continue;
        }
        set->slots[hole] = set->slots[next];
        set->occupied[hole] = 1;
        set->occupied[next] = 0;
        hole = next;
    }
}

void level_chunk_builder_data_construct(LevelChunkBuilderData *data) {
    std::construct_at(data);
}

void level_chunk_builder_data_destroy(LevelChunkBuilderData *data) {
    release(data->ready.slots);
    release(data->ready.occupied);
    release(data->sorted);
    std::destroy_at(data);
}

/* getOrLoadChunk's request, Duplicate requests collapse into one entry */
LevelChunkQueueResult level_chunk_builder_data_queue(LevelChunkBuilderData *data,
                                                     const ChunkBuildOrderPosition *position) {
    if (!set_reserve(&data->ready, 1)) {
        return LEVEL_CHUNK_QUEUE_FAILED;
    }
    return set_insert_unique(&data->ready, position) ? LEVEL_CHUNK_QUEUE_ADDED : LEVEL_CHUNK_QUEUE_ALREADY_PENDING;
}

int level_chunk_builder_data_take_any(LevelChunkBuilderData *data, ChunkBuildOrderPosition *position) {
    for (unsigned index = 0; index < data->ready.capacity; index++) {
        if (data->ready.occupied[index]) {
            *position = data->ready.slots[index];
            set_erase(&data->ready, position);
            return 1;
        }
    }
    return 0;
}

/* Min-heap order: extraction moves the lowest priority to the end each pass */
static int sorts_before(const ChunkReadyForProcessingElement *a, const ChunkReadyForProcessingElement *b) {
    return a->priority < b->priority;
}

static void sift_down(ChunkReadyForProcessingElement *elements, unsigned root, unsigned count) {
    for (;;) {
        unsigned child = root * 2 + 1;
        if (child >= count) {
            return;
        }
        if (child + 1 < count && sorts_before(&elements[child + 1], &elements[child])) {
            child++;
        }
        if (!sorts_before(&elements[child], &elements[root])) {
            return;
        }
        ChunkReadyForProcessingElement swap = elements[root];
        elements[root] = elements[child];
        elements[child] = swap;
        root = child;
    }
}

/* heap sort into descending priority so the nearest request sits at the back,
   where the reference pops it */
static void sort_descending(ChunkReadyForProcessingElement *elements, unsigned count) {
    for (unsigned root = count / 2; root-- > 0;) {
        sift_down(elements, root, count);
    }
    for (unsigned end = count; end > 1; end--) {
        ChunkReadyForProcessingElement swap = elements[0];
        elements[0] = elements[end - 1];
        elements[end - 1] = swap;
        sift_down(elements, 0, end - 1);
    }
}

/* rebuilds the sorted vector from the ready set with current priorities */
int level_chunk_builder_data_sort_ready(LevelChunkBuilderData *data, const ChunkBuildOrderPolicy *policy) {
    data->sorted_count = 0;
    if (data->ready.count > data->sorted_capacity) {
        unsigned capacity = grown_capacity(data->sorted_capacity, data->ready.count, sizeof(*data->sorted));
        if (!capacity) {
            return 0;
        }
        ChunkReadyForProcessingElement *sorted =
            static_cast<ChunkReadyForProcessingElement *>(allocate(capacity * sizeof(*sorted)));
        if (!sorted) {
            return 0;
        }
        release(data->sorted);
        data->sorted = sorted;
        data->sorted_capacity = capacity;
    }
    for (unsigned index = 0; index < data->ready.capacity; index++) {
        if (!data->ready.occupied[index]) {
            continue;
        }
        ChunkReadyForProcessingElement *element = &data->sorted[data->sorted_count++];
        element->position = data->ready.slots[index];
        element->priority = chunk_build_order_policy_get_chunk_rebuild_priority(policy, &element->position);
    }
    sort_descending(data->sorted, data->sorted_count);
    return 1;
}

/* pops the back element and removes it from the ready set */
int level_chunk_builder_data_pop_nearest(LevelChunkBuilderData *data, ChunkBuildOrderPosition *position) {
    if (!data->sorted_count) {
        return 0;
    }
    *position = data->sorted[--data->sorted_count].position;
    set_erase(&data->ready, position);
    return 1;
}

int level_chunk_builder_data_take_position(LevelChunkBuilderData *data, const ChunkBuildOrderPosition *position) {
    for (unsigned index = 0; index < data->sorted_count; index++) {
        if (!same_position(&data->sorted[index].position, position)) {
            continue;
        }
        for (unsigned next = index + 1; next < data->sorted_count; next++) {
            data->sorted[next - 1] = data->sorted[next];
        }
        data->sorted_count--;
        set_erase(&data->ready, position);
        return 1;
    }
    return 0;
}
