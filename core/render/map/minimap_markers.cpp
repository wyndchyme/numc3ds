#include "ui/framework/ui_types.h"

#include "game_views.h"
#include "minimap_markers.h"
#include "../../item/map_item.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../network/session/transport_selector.h"
#include "../../ui/framework/ui_runtime.h"

enum {
    PLAYER_VTBL_DIMENSION = 126,
    PLAYER_VTBL_YAW = 154,
};

using PlayerYawFn = float(__attribute__((pcs("aapcs-vfp"))) *)(void *);

void minimap_markers_update(void *screen, int client) {
    if (transport_selector_kind() != TRANSPORT_IP) {
        return;
    }
    void *game = ui_screen_game(screen);
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
    int dimension = reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_DIMENSION])(player);
    unsigned slot = static_cast<UiInGamePlayScreenView *>(screen)->map_sector;
    if ((dimension != 0 && dimension != 2) || slot >= 32) {
        return;
    }
    void *items = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getSectorArray)(player);
    void *item = static_cast<u8 *>(items) + slot * 0x30;
    void *level = map_player_server_level(player);
    void *data = map_savedata_for(level, item);
    if (!data) {
        return;
    }

    if (client) {
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_MapItemSavedData_updateTrackedDecorations)(data, player,
                                                                                                           item);
    }

    /* the local arrow follows local input, the native tracker normally reads
       the matching server entity, which can trail the rendered player */
    u32 key[8] = {};
    cp(key + 2, reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getUniqueID)(player), 8);
    float coordinates[3] = {*static_cast<EntityView *>(player)->position,
                            reinterpret_cast<PlayerYawFn>((*static_cast<void ***>(player))[PLAYER_VTBL_YAW])(player),
                            static_cast<const EntityView *>(player)->position[2]};
    Color color = {1, 1, 1, 1};
    u32 label = SEAM_default_resource_handle;
    reinterpret_cast<void (*)(void *, int, void *, const void *, const float *, const u32 *, const Color *)>(
        SEAM_MapItemSavedData_addDecoration)(data, 0, level, key, coordinates, &label, &color);
}
