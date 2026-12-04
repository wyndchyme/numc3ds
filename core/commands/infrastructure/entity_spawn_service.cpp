#include "../entity_spawn_service.h"
#include "../native_types.h"
#include "../block_mutation_service.h"
#include "../entity_classification.h"
#include "../../internal.h"
#include "../../eventing/entity_spawn_event.h"

enum {
    ENTITY_VTABLE_REMOVE_BYTE_OFFSET = 0x24,
    ENTITY_VTABLE_TYPE_ID = 0x1D4 / sizeof(void *),
};

enum class MobSpawnMethod : int { Command = 2 };

struct MobSpawnStateView {
    u8 reserved00[0x1144];
    MobSpawnMethod method;
};
static_assert(offsetof(MobSpawnStateView, method) == 0x1144);
static_assert(sizeof(MobSpawnStateView) == 0x1148);

using EntityFactoryCreateFn = void (*)(void **out, const void *def, void *source, const float *pos, const float *rot,
                                       bool bypass_capacity);
using LevelAddEntityFn = void *(*)(void *level, void *source, void **entity_ptr);

static void *add_summoned_entity(void *level, void *source, void **entity) {
    u32 address = SEAM_Level_addEntity;
    if (reinterpret_cast<int (*)(void *)>(SEAM_Entity_isAutonomous)(*entity)) {
        address = SEAM_Level_addAutonomousEntity;
    } else if (reinterpret_cast<int (*)(void *)>(SEAM_Entity_isGlobal)(*entity)) {
        address = SEAM_Level_addGlobalEntity;
    }
    return (reinterpret_cast<LevelAddEntityFn>(address))(level, source, entity);
}

static bool is_mob_type(u32 type) {
    return (type & 0x100u) != 0 || type - 10u < 54u;
}

void *command_spawn_entity_by_id(void *level, void *source, int entity_id, const float position[3]) {
    u32 definition[3];
    void *entity = nullptr;
    const float rot[2] = {0.0f, 0.0f};

    if (!level || !source || !position || entity_id <= 0) {
        return nullptr;
    }

    reinterpret_cast<EntityDefinitionInitByIdFn>(SEAM_EntityDefinition_InitById)(definition,
                                                                                 static_cast<unsigned int>(entity_id));

    reinterpret_cast<EntityFactoryCreateFn>(SEAM_EntityFactory_Create)(&entity, definition, nullptr, position, rot, true);

    if (!entity) {
        return nullptr;
    }

    void *added = add_summoned_entity(level, source, &entity);
    if (entity) {
        reinterpret_cast<void (*)(void *)>(
            *reinterpret_cast<u32 *>(*static_cast<u32 *>(entity) + ENTITY_VTABLE_REMOVE_BYTE_OFFSET))(entity);
    }
    if (added && is_mob_type(static_cast<u32>(entity_id))) {
        reinterpret_cast<void (*)(void *)>(SEAM_Entity_setPersistent)(added);
    }
    return added;
}

void command_mark_summoned_entity(void *entity, void *origin_entity) {
    if (!entity || !command_entity_is_player(origin_entity)) {
        return;
    }
    auto type = reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(entity))[ENTITY_VTABLE_TYPE_ID])(entity);
    if (is_mob_type(type)) {
        static_cast<MobSpawnStateView *>(entity)->method = MobSpawnMethod::Command;
        minecraft_eventing_entity_spawned(origin_entity, entity, static_cast<u32>(MobSpawnMethod::Command));
    }
}

int command_spawn_source_has_block(void *source, const int position[3]) {
    return position && command_source_has_block(source, position);
}
