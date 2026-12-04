#include "item/map_saved_data_view.h"
#include "game_views.h"
#include "minimap_range.h"
#include "map_update_batch.h"
#include "../../item/map_item.h"
#include "../../state.h"
#include "../../world/world_rules.h"
#include "../../ui/framework/ui_runtime.h"

enum {
    MAP_DATA_CENTER_X = 0xC,
    MAP_DATA_CENTER_Z = 0x14,
};

enum { MAP_SPAN = 512, GRID_WIDTH = 4, MAPS_PER_DIMENSION = 16, ITEM_BYTES = 0x30 };

constinit static struct {
    void *screen;
    void *level;
    void *player;
    int origin_x;
    int origin_z;
} grid{};

static int map_center(float position, int origin, int *tile, int *center) {
    double coordinate = position;
    if (!(coordinate >= -2147483648.0 && coordinate <= 2147483647.0)) {
        return 0;
    }
    double offset =
        (coordinate - static_cast<double>(origin) + static_cast<int>(MAP_SPAN) / 2) / static_cast<int>(MAP_SPAN);
    int index = static_cast<int>(offset);
    if (static_cast<double>(index) > offset) {
        --index;
    }
    long long result = static_cast<long long>(origin) + static_cast<long long>(index) * MAP_SPAN;
    if (result < -2147483648LL || result > 2147483647LL) {
        return 0;
    }
    *tile = index;
    *center = static_cast<int>(result);
    return 1;
}

void minimap_range_reset(void *screen) {
    if (grid.screen == screen) {
        zero(&grid, sizeof(grid));
    }
}

static void recenter(void *level, void *items, unsigned slot, int x, int z) {
    u8 *data = static_cast<u8 *>(map_savedata_for(level, static_cast<u8 *>(items) + slot * ITEM_BYTES));
    if (!data || (reinterpret_cast<MapSavedDataView *>(data)->center_x == x &&
                  reinterpret_cast<MapSavedDataView *>(data)->center_z == z)) {
        return;
    }
    void *pixels = reinterpret_cast<MapSavedDataView *>(data)->pixels;
    if (!pixels) {
        return;
    }
    zero(pixels, 128 * 128 * sizeof(u32));
    reinterpret_cast<MapSavedDataView *>(data)->center_x = x;
    reinterpret_cast<MapSavedDataView *>(data)->center_z = z;
    data[4] = 1;
    map_update_batch_notify(data);
}

void minimap_range_update(void *screen) {
    void *game = ui_screen_game(screen);
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
    void *level = map_player_server_level(player);
    if (!level || !world_is_infinite(static_cast<LevelView *>(level)->data.world_size,
                                    static_cast<LevelView *>(level)->data.generator) ||
        reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level)) {
        return;
    }
    int dimension = reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[0x1F8 / sizeof(void *)])(player);
    if (dimension != 0 && dimension != 2) {
        return;
    }
    void *items = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getSectorArray)(player);
    if (!items) {
        return;
    }
    if (grid.screen != screen || grid.level != level || grid.player != player) {
        const u8 *first = static_cast<const u8 *>(map_savedata_for(level, items));
        if (!first) {
            return;
        }
        grid.screen = screen;
        grid.level = level;
        grid.player = player;
        grid.origin_x = *reinterpret_cast<const int *>(first + MAP_DATA_CENTER_X);
        grid.origin_z = *reinterpret_cast<const int *>(first + MAP_DATA_CENTER_Z);
    }
    float px = *static_cast<const EntityView *>(player)->position;
    float pz = static_cast<const EntityView *>(player)->position[2];
    int tile_x, tile_z, x, z;
    if (!map_center(px, grid.origin_x, &tile_x, &x) || !map_center(pz, grid.origin_z, &tile_z, &z)) {
        return;
    }
    unsigned slot = (static_cast<unsigned>(tile_x) & (GRID_WIDTH - 1)) +
                    (static_cast<unsigned>(tile_z) & (GRID_WIDTH - 1)) * GRID_WIDTH;
    /* the native End selector first finds its matching Overworld sector */
    recenter(level, items, slot, x, z);
    if (dimension == 2) {
        recenter(level, items, slot + MAPS_PER_DIMENSION, x, z);
    }
}
