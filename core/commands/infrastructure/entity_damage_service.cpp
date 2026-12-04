#include "../../seams.h"

#include "../entity_damage_service.h"
#include "../entity_classification.h"
#include "../../internal.h"

enum {
    ENTITY_VTBL_HEALTH = 76,
};

int command_entity_kill(void *entity) {
    u32 source[2];
    if (!entity) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, int)>(SEAM_DamageSource_ctor)(source, 13);
    reinterpret_cast<void (*)(void *, const void *, int, int, int)>(SEAM_Entity_hurt)(entity, source, 0x7fff, 1, 0);
    if (!command_entity_is_player(entity) && !command_entity_is_mob(entity)) {
        if (command_entity_is_alive(entity)) {
            reinterpret_cast<void (*)(void *)>(SEAM_Entity_removeFromLevel)(entity);
        }
    }
    return 1;
}

int command_entity_is_alive(const void *entity) {
    return entity ? reinterpret_cast<int (*)(const void *)>(
                        (*static_cast<void *const *const *>(entity))[ENTITY_VTBL_HEALTH])(entity)
                  : 0;
}
