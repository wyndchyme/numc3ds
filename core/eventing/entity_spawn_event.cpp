#include "entity_spawn_event.h"
#include "native_event.h"
#include "../native_string.h"
#include "../seams.h"
#include <cstddef>

namespace {

enum {
    PLAYER_IS_LOCAL_SLOT = 0x548 / sizeof(void *),
    PLAYER_EVENTING_SLOT = 0x560 / sizeof(void *),
    ENTITY_TYPE_SLOT = 0x1D4 / sizeof(void *),
};

}  // namespace

void minecraft_eventing_entity_spawned(void *player, void *mob, u32 method) {
    if (!player) {
        return;
    }
    auto **methods = *static_cast<void ***>(player);
    if (!reinterpret_cast<int (*)(void *)>(methods[PLAYER_IS_LOCAL_SLOT])(player)) {
        return;
    }
    void *eventing = reinterpret_cast<void *(*)(void *)>(methods[PLAYER_EVENTING_SLOT])(player);
    if (!eventing) {
        return;
    }
    void *manager = *reinterpret_cast<void **>(static_cast<u8 *>(eventing) + 8);
    NativeGstdString key{};
    native_string_construct(&key, "EntitySpawned");
    NativeEvent event;
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, void *, u32)>(
        SEAM_MinecraftEvent_construct)(&event, &key, static_cast<u8 *>(manager) + 0x28, 0);
    native_string_release(&key);
    event.native_gameplay = 1;

    native_string_construct(&key, "MobType");
    u32 type = reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(mob))[ENTITY_TYPE_SLOT])(mob);
    int legacy_type = static_cast<int>(type & 0xFFu);
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, const int *)>(
        SEAM_MinecraftEvent_addSignedProperty)(&event, &key, &legacy_type);
    native_string_release(&key);

    native_string_construct(&key, "SpawnType");
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, const u32 *)>(
        SEAM_MinecraftEvent_addUnsignedProperty)(&event, &key, &method);
    native_string_release(&key);

    NativeEvent copy;
    reinterpret_cast<void (*)(NativeEvent *, const NativeEvent *)>(SEAM_MinecraftEvent_copyConstruct)(&copy, &event);
    reinterpret_cast<void (*)(void *, NativeEvent *)>(SEAM_MinecraftEvent_record)(manager, &copy);
    reinterpret_cast<void (*)(NativeEvent *)>(SEAM_MinecraftEvent_destroy)(&copy);
    reinterpret_cast<void (*)(NativeEvent *)>(SEAM_MinecraftEvent_destroy)(&event);
}
