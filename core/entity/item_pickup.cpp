#include "item_pickup.h"

#include "../hook_manager.h"
#include "../seams.h"

namespace {

constexpr u32 item_entity_type = 0x40;
constinit NuMC3DS_Hook item_touch_hook{};
constinit NuMC3DS_Hook entity_type_filter_hook{};

bool is_removed(const void *entity) {
    return reinterpret_cast<bool (*)(const void *)>(SEAM_Entity_isRemoved)(entity);
}

void on_player_touch(void *item, void *player) {
    if (!is_removed(item)) {
        reinterpret_cast<void (*)(void *, void *)>(item_touch_hook.trampoline)(item, player);
    }
}

int matches_entity_type(void *entity, u32 type) {
    // removed items stay in the chunk's entity list until cleanup
    if (type == item_entity_type && is_removed(entity)) {
        return 0;
    }
    return reinterpret_cast<int (*)(void *, u32)>(entity_type_filter_hook.trampoline)(entity, type);
}

}  // namespace

int item_pickup_install() {
    int result = hook_install_pair(&item_touch_hook, SEAM_ItemEntity_onPlayerTouch, on_player_touch, 0xE92D4070u,
                                   0xE1A05001u);
    if (result) {
        return result;
    }
    return hook_install_pair(&entity_type_filter_hook, SEAM_Entity_matchesTypeOrCategory, matches_entity_type,
                             0xE92D4010u, 0xE1A04001u);
}
