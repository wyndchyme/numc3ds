#include "../internal.h"
#include "../game_views.h"
#include "entity_teleport.h"
#include "entity_classification.h"
#include "infrastructure/teleport_sync.h"

int native_entity_dimension_id(const void *entity) {
    constexpr unsigned dimension_slot = 0x1f8u / sizeof(void *);
    const auto *actor = static_cast<const EntityView *>(entity);
    return reinterpret_cast<int (*)(const void *)>(actor->vtable[dimension_slot])(actor);
}

static int teleport(void *entity, const float position[3], int item) {
    if (!entity || !position) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(entity);
    if (!vtable) {
        return 0;
    }
    EntityTeleport teleport =
        reinterpret_cast<EntityTeleport>(vtable[SEAM_Entity_teleportVtableOffset / sizeof(*vtable)]);
    if (!teleport) {
        return 0;
    }
    teleport(entity, position, 3, item);
    return !command_entity_is_player(entity) || command_player_broadcast_teleport(entity, position);
}

int native_entity_teleport(void *entity, const float position[3]) {
    return teleport(entity, position, 0);
}

int native_entity_teleport_to_coordinates(void *entity, const int position[3]) {
    float target[3];
    if (!position) {
        return 0;
    }
    target[0] = static_cast<float>(position[0]) + 0.5f;
    target[1] = static_cast<float>(position[1]);
    target[2] = static_cast<float>(position[2]) + 0.5f;
    return teleport(entity, target, 1);
}

unsigned native_entity_teleport_multiple(void **entities, unsigned count, const float position[3],
                                         void **successful_out) {
    unsigned success = 0;
    if (!entities || !count || !position) {
        return 0;
    }
    for (unsigned int index = 0; index < count; index++) {
        if (entities[index] && native_entity_teleport(entities[index], position)) {
            if (successful_out) {
                successful_out[success] = entities[index];
            }
            success++;
        }
    }
    return success;
}

unsigned native_entity_teleport_multiple_to_coordinates(void **entities, unsigned count, const int position[3],
                                                        void **successful_out) {
    unsigned success = 0;
    if (!entities || !count || !position) {
        return 0;
    }
    for (unsigned int index = 0; index < count; index++) {
        if (entities[index] && native_entity_teleport_to_coordinates(entities[index], position)) {
            if (successful_out) {
                successful_out[success] = entities[index];
            }
            success++;
        }
    }
    return success;
}
