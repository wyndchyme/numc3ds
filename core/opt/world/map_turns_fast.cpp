#include <3ds.h>
#include "map_turns_fast.h"
#include "../../hook_manager.h"
#include "../../item/map_saved_data_view.h"
#include "../../seams.h"
#include "../../game_views.h"

/* every game tick the HUD updates all 32 maps of the world, though the player can only be on one of them. each update
   looks the map up by its text id, finds the tracked players and allocates twice. terrain is drawn onto a map only
   within 80 blocks of the player, and only the map the player is on is shown, so here the maps close enough to be drawn
   on are updated every tick and the rest take turns, one per tick. with more than one player all of them are updated */

enum {
    MAP_COUNT = 32,
    ITEM_BYTES = 0x30,
    MAP_REACH = 256 + 128, /* half a map and more than the 80 blocks */
    PLAYER_VTBL_DIMENSION = 0x1F8 / 4,
    LEVEL_PLAYERS = 0x18,
    PLAYER_MAPS = 0x1268,
    NEW_SESSION_TICKS = SYSCLOCK_ARM11, /* one second */
};

struct MapPlace {
    int known, x, z, dimension;
};

constinit static MapPlace places[MAP_COUNT]{};
constinit static const void *places_level{}, *places_player{};
constinit static unsigned turn{};
constinit static u64 last_tick{};

static int only_player(const void *level) {
    auto *players = reinterpret_cast<void *const *const *>(static_cast<const u8 *>(level) + LEVEL_PLAYERS);
    return players[1] - players[0] == 1;
}

static int in_reach(const MapPlace &place, void *player) {
    const float *position = static_cast<EntityView *>(player)->position;
    const float x = position[0] - static_cast<float>(place.x), z = position[2] - static_cast<float>(place.z);
    constexpr float reach = static_cast<int>(MAP_REACH);
    /* written so that a position that is not a number counts as in reach */
    if (x > reach || x < -reach || z > reach || z < -reach) {
        return 0;
    }
    return place.dimension ==
           reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_DIMENSION])(player);
}

static void remember(MapPlace *place, void *item, void *level) {
    u32 id[2];
    place->known = 0;
    reinterpret_cast<void (*)(u32 *, void *)>(SEAM_GetMapUuid)(id, item);
    if (reinterpret_cast<int (*)(void *, u32, u32, u32)>(SEAM_Level_doesMapExist)(level, 0, id[0], id[1])) {
        const auto *data = reinterpret_cast<const MapSavedDataView *(*)(void *, u32, u32, u32)>(
            SEAM_Level_getMapSavedData)(level, 0, id[0], id[1]);
        if (data) {
            *place = {1, data->center_x, data->center_z, data->dimension};
        }
    }
}

static void tick_map(void *item, void *level, void *player, int slot, int selected) {
    using Tick = void (*)(void *, void *, void *, int, int);
    /* what Player::getSectorArray returned to the caller, asking again would look up another map */
    const u8 *items = static_cast<const u8 *>(player) + PLAYER_MAPS;
    const unsigned map = static_cast<unsigned>(static_cast<const u8 *>(item) - items) / ITEM_BYTES;
    if (map == 0) {
        const u64 now = svcGetSystemTick();
        if (level != places_level || player != places_player || now - last_tick > NEW_SESSION_TICKS) {
            for (MapPlace &place : places) {
                place.known = 0;
            }
            places_level = level;
            places_player = player;
        }
        last_tick = now;
        turn = (turn + 1) % MAP_COUNT;
    }
    MapPlace *place = map < MAP_COUNT ? &places[map] : nullptr;
    if (place && place->known && map != turn && only_player(level) && !in_reach(*place, player)) {
        return;
    }
    reinterpret_cast<Tick>(SEAM_ItemInstance_inventoryTick)(item, level, player, slot, selected);
    if (place && (!place->known || map == turn)) {
        remember(place, item, level);
    }
}

int map_turns_fast_install() {
    return hook_manager_patch_call(SEAM_InGamePlayScreen_updateMapData_tickCall, 0xEBED6C0Cu,
                                   reinterpret_cast<u32>(tick_map));
}
