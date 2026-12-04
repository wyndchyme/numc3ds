#include "../clone_mutation_service.h"
#include "../block_entity_transfer.h"
#include "../../internal.h"

struct ClonePosition {
    int position[3];
};
struct CloneBlock {
    int destination[3];
    unsigned char id, data;
};
struct CloneBlockEntity {
    int destination[3];
    unsigned char id, data;
    void *tag;
};
struct CloneVector {
    void *values;
    int count, capacity;
    unsigned stride;
};

static void clone_vector_destroy(CloneVector *vector) {
    if (vector->values) {
        s->host.heap_free(vector->values);
    }
    vector->values = nullptr;
    vector->count = vector->capacity = 0;
}

static int clone_vector_append(CloneVector *vector, const void *value) {
    int capacity;
    if (vector->count == vector->capacity) {
        capacity = vector->capacity ? vector->capacity * 2 : 16;
        if (capacity < vector->count + 1) {
            capacity = vector->count + 1;
        }
        void *replacement = s->host.heap_alloc(static_cast<u32>(capacity) * vector->stride);
        if (!replacement) {
            return 0;
        }
        if (vector->values) {
            cp(replacement, vector->values, static_cast<u32>(vector->count) * vector->stride);
            s->host.heap_free(vector->values);
        }
        vector->values = replacement;
        vector->capacity = capacity;
    }
    cp(static_cast<unsigned char *>(vector->values) + static_cast<u32>(vector->count) * vector->stride, value,
       vector->stride);
    vector->count++;
    return 1;
}

static int clone_is_selected(const CloneMutationOptions *options, unsigned char id, unsigned char data) {
    if (options->mask == CLONE_MUTATION_REPLACE) {
        return 1;
    }
    if (options->mask == CLONE_MUTATION_MASKED) {
        return id != 0 || data != 0;
    }
    return id == options->filter_id && (!options->has_filter_data || data == options->filter_data);
}

static int clone_block_is_solid(unsigned char id) {
    return (reinterpret_cast<const unsigned char *>(SEAM_Block_solidById))[id] != 0;
}

static int clone_block_has_property(unsigned char id, unsigned property) {
    void *block = reinterpret_cast<void **>(SEAM_BlockRegistry_byNumericId)[id];
    return block && reinterpret_cast<int (*)(void *, unsigned)>(SEAM_Block_hasProperty)(block, property);
}

static void clone_destroy_block_entity_tags(CloneVector *entities) {
    CloneBlockEntity *records = static_cast<CloneBlockEntity *>(entities->values);
    for (int index = 0; index < entities->count; index++) {
        block_entity_snapshot_destroy(records[index].tag);
    }
}

static int clone_apply_blocks(void *source, const CloneVector *blocks) {
    const CloneBlock *records = static_cast<const CloneBlock *>(blocks->values);
    int copied = 0;
    for (int index = 0; index < blocks->count; index++) {
        if (command_block_set(source, records[index].destination, records[index].id, records[index].data)) {
            copied++;
        }
    }
    return copied;
}

int command_clone_apply(void *source, const CommandRegion *region, const int destination[3],
                        const CloneMutationOptions *options, int *copied_out) {
    CloneVector solid = {nullptr, 0, 0, sizeof(CloneBlock)}, entities = {nullptr, 0, 0, sizeof(CloneBlockEntity)},
                non_solid = {nullptr, 0, 0, sizeof(CloneBlock)}, sources = {nullptr, 0, 0, sizeof(ClonePosition)};
    int copied = 0;
    int result = -1;
    if (copied_out) {
        *copied_out = 0;
    }
    if (!source || !region || !destination || !options) {
        goto done;
    }
    for (int z = 0; z <= region->maximum[2] - region->minimum[2]; z++) {
        for (int y = 0; y <= region->maximum[1] - region->minimum[1]; y++) {
            for (int x = 0; x <= region->maximum[0] - region->minimum[0]; x++) {
                ClonePosition source_position = {
                    {region->minimum[0] + x, region->minimum[1] + y, region->minimum[2] + z}};
                CloneBlock block;
                void *tag = nullptr;
                block.destination[0] = destination[0] + x;
                block.destination[1] = destination[1] + y;
                block.destination[2] = destination[2] + z;
                block.id = command_block_read_id(source, source_position.position);
                block.data = command_block_read_data(source, source_position.position);
                if (!clone_is_selected(options, block.id, block.data)) {
                    continue;
                }
                int snapshot = block_entity_snapshot_save(source, source_position.position, &tag);
                if (snapshot < 0) {
                    goto done;
                }
                if (snapshot) {
                    CloneBlockEntity entity;
                    cp(entity.destination, block.destination, sizeof(entity.destination));
                    entity.id = block.id;
                    entity.data = block.data;
                    entity.tag = tag;
                    if (!clone_vector_append(&entities, &entity)) {
                        block_entity_snapshot_destroy(tag);
                        goto done;
                    }
                } else {
                    const bool place_last =
                        !clone_block_is_solid(block.id) && !clone_block_has_property(block.id, 0x200000u);
                    if (!clone_vector_append(place_last ? &non_solid : &solid, &block)) {
                        goto done;
                    }
                    if (place_last) {
                        continue;
                    }
                }
                if (options->move && !clone_vector_append(&sources, &source_position)) {
                    goto done;
                }
            }
        }
    }
    if (options->move) {
        const auto *late = static_cast<const CloneBlock *>(non_solid.values);
        for (int index = non_solid.count; index > 0; index--) {
            int original[3];
            for (int axis = 0; axis < 3; axis++) {
                original[axis] = region->minimum[axis] + (late[index - 1].destination[axis] - destination[axis]);
            }
            command_block_set(source, original, 0, 0);
        }
        const auto *positions = static_cast<const ClonePosition *>(sources.values);
        for (int index = 0; index < sources.count; index++) {
            command_block_set(source, positions[index].position, 0, 0);
        }
    }
    copied += clone_apply_blocks(source, &solid);
    {
        CloneBlockEntity *records = static_cast<CloneBlockEntity *>(entities.values);
        int index;
        for (index = 0; index < entities.count; index++) {
            if (command_block_set(source, records[index].destination, records[index].id, records[index].data)) {
                copied++;
            }
        }
        copied += clone_apply_blocks(source, &non_solid);
        for (index = 0; index < entities.count; index++) {
            block_entity_snapshot_load(source, records[index].destination, records[index].tag);
            command_block_set(source, records[index].destination, records[index].id, records[index].data);
        }
    }
    result = copied;
done:
    clone_destroy_block_entity_tags(&entities);
    clone_vector_destroy(&sources);
    clone_vector_destroy(&non_solid);
    clone_vector_destroy(&entities);
    clone_vector_destroy(&solid);
    if (copied_out && result >= 0) {
        *copied_out = result;
    }
    return result;
}
