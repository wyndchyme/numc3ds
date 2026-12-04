#include "item/map_saved_data_view.h"

#include "world/world_views.h"
#include "item/item_instance_view.h"
#include "game_views.h"
#include "client_minimap.h"
#include "client_minimap_cache.h"
#include "map_update_batch.h"
#include "../../hook_manager.h"
#include "../../state.h"
#include "../../ui/overlays/map_preview_texture.h"
#include "../../runtime/thread_identity.h"
#include "../../../diagnostics/minimap_trace.h"
#include "../../../diagnostics/network_debug.h"
#include "../../ui/framework/ui_runtime.h"

enum {
    MAP_DATA_SCALE = 0x1C,
    MAP_DATA_LOCKED = 0x38,
};

enum {
    PLAYER_VTBL_DIMENSION = 126,
};

enum {
    MAP_COUNT = 32,
    MAPS_PER_DIMENSION = 16,
    GRID_WIDTH = 4,
    MAP_SPAN = 512,
    MAP_SCALE = 2,
    MAP_BYTES = 0x60,
    MAP_PIXEL_BYTES = 128 * 128 * 4,
    ITEM_BYTES = 0x30,
    SAMPLE_INTERVAL_MS = 50,
    LOCAL_ID_BASE = 0x80000000u
};

constinit static struct {
    void *screen, *level, *player, *items;
    void *maps[MAP_COUNT];
    int origin_x, origin_z;
    unsigned depth, last_sample, sampled, sampling;
    ClientMinimapCacheKey cache;
} bank{};
constinit static void *hud_thread{};

static void *sample_loaded_chunk(void *source, const void *position) {
    if (runtime_thread_identity() == hud_thread && bank.sampling) {
        /* the player's chunk view contains only received chunks, the native
           map tracker's separate view starts empty on multiplayer clients */
        void *region = static_cast<EntityView *>(bank.player)->region;
        source = static_cast<BlockSourceView *>(region)->chunk_source;
    }
    void *chunk =
        reinterpret_cast<void *(*)(void *, const void *)>(SEAM_ChunkSource_getAvailableChunk)(source, position);
    if (bank.sampling) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, minimap_trace_chunk(chunk));
    }
    return chunk;
}

int client_minimap_install_sampling() {
    return hook_manager_patch_call(SEAM_MapItem_updateMapData_getChunkCall, 0xEBE947D6u,
                                   reinterpret_cast<u32>(sample_loaded_chunk));
}

static u32 map_id(unsigned slot) {
    return LOCAL_ID_BASE + slot;
}

int client_minimap_close(void *screen) {
    if (!screen || bank.screen != screen) {
        return 0;
    }
    map_preview_texture_reset();
    for (unsigned i = 0; i < MAP_COUNT; i++) {
        if (bank.maps[i]) {
            client_minimap_cache_save(bank.cache, static_cast<const MapSavedDataView *>(bank.maps[i]));
            reinterpret_cast<void (*)(void *)>(SEAM_MapItemSavedData_destructor)(bank.maps[i]);
            s->host.heap_free(bank.maps[i]);
        }
    }
    zero(&bank, sizeof(bank));
    minimap_trace_reset();
    hud_thread = nullptr;
    return 1;
}

static void bind_items() {
    u32 identity[MAP_BYTES / sizeof(u32)] = {};
    identity[0x4c / sizeof(u32)] = ~0u;
    for (unsigned i = 0; i < MAP_COUNT; i++) {
        /* these map identities belong to the HUD's scoped lookup, separate from saved-map storage and network
           packets */
        identity[0x48 / sizeof(u32)] = map_id(i);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_MapItem_setMapSavedData)(
            static_cast<u8 *>(bank.items) + i * ITEM_BYTES, identity);
    }
}

static void bind_grid() {
    int spawn_chunk[2];
    u32 center[6] = {};
    reinterpret_cast<void (*)(int *, const void *)>(SEAM_ChunkPos_ctorBlockPos)(
        spawn_chunk, reinterpret_cast<u8 *>((static_cast<LevelView *>(bank.level))->data.spawn));
    /* match Player::initializeMapItems: start 1024 blocks before the spawn
       chunk, then let the native scale projection choose the page center */
    using CenterFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, float, float, float);
    reinterpret_cast<CenterFn>(SEAM_MapItemSavedData_init)(center, MAP_SCALE, spawn_chunk[0] * 16.0f - 1024.0f, 0,
                                                           spawn_chunk[1] * 16.0f - 1024.0f);
    bank.origin_x = static_cast<int>(center[3]);
    bank.origin_z = static_cast<int>(center[5]);
}

int client_minimap_begin(void *screen) {
    void *game = ui_screen_game(screen);
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
    void *level = player ? static_cast<EntityView *>(player)->level : nullptr;
    if (!level || !reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, minimap_trace_scope(screen, level, 0, hud_thread));
        return 0;
    }

    if (bank.screen != screen || bank.level != level || bank.player != player) {
        client_minimap_close(bank.screen);
        bank.screen = screen;
        bank.level = level;
        bank.player = player;
        bank.cache = client_minimap_cache_current();
        hud_thread = runtime_thread_identity();
        bank.items = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getSectorArray)(player);
        bind_items();
        bind_grid();
    }
    bank.depth++;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, minimap_trace_scope(screen, level, 1, hud_thread));
    return 1;
}

void client_minimap_end() {
    bank.depth--;
}

int client_minimap_lookup(void *level, u32 low, u32 high, void **data) {
    unsigned slot = low - LOCAL_ID_BASE;
    if (runtime_thread_identity() != hud_thread || !bank.depth || level != bank.level || high != ~0u ||
        slot >= MAP_COUNT) {
        return 0;
    }
    *data = bank.maps[slot];
    return 1;
}

static int tile_at(float coordinate, int origin) {
    return fast_floor((coordinate - origin + static_cast<int>(MAP_SPAN) / 2) / static_cast<int>(MAP_SPAN));
}

static void *prepare_map(unsigned slot, int x, int z, int dimension) {
    u8 *data = static_cast<u8 *>(bank.maps[slot]);
    if (!data) {
        data = static_cast<u8 *>(s->host.heap_alloc(MAP_BYTES));
        if (!data) {
            return nullptr;
        }
        reinterpret_cast<void (*)(void *, u32, u32, u32)>(SEAM_MapItemSavedData_constructor)(data, 0, map_id(slot),
                                                                                             ~0u);
        data[MAP_DATA_SCALE] = MAP_SCALE;
        data[MAP_DATA_LOCKED] = 1;
        bank.maps[slot] = data;
    } else if (reinterpret_cast<MapSavedDataView *>(data)->center_x == x &&
               reinterpret_cast<MapSavedDataView *>(data)->center_z == z) {
        return data;
    } else {
        client_minimap_cache_save(bank.cache, reinterpret_cast<const MapSavedDataView *>(data));
        zero(reinterpret_cast<MapSavedDataView *>(data)->pixels, MAP_PIXEL_BYTES);
    }
    reinterpret_cast<MapSavedDataView *>(data)->center_x = x;
    reinterpret_cast<MapSavedDataView *>(data)->center_z = z;
    reinterpret_cast<MapSavedDataView *>(data)->dimension = dimension;
    client_minimap_cache_load(bank.cache, reinterpret_cast<MapSavedDataView *>(data));
    data[4] = 1;
    map_update_batch_notify(data);
    return data;
}

void client_minimap_tick() {
    unsigned now = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    if (bank.sampled && now - bank.last_sample < SAMPLE_INTERVAL_MS) {
        return;
    }
    bank.sampled = 1;
    bank.last_sample = now;

    void *player = bank.player;
    int dimension = reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_DIMENSION])(player);
    if (dimension != 0 && dimension != 2) {
        return;
    }
    int tile_x = tile_at(*static_cast<EntityView *>(player)->position, bank.origin_x);
    int tile_z = tile_at(static_cast<const EntityView *>(player)->position[2], bank.origin_z);
    unsigned grid = (static_cast<unsigned>(tile_x) & (GRID_WIDTH - 1)) +
                    (static_cast<unsigned>(tile_z) & (GRID_WIDTH - 1)) * GRID_WIDTH;
    unsigned slot = grid + (dimension == 2 ? static_cast<int>(MAPS_PER_DIMENSION) : 0);
    int x = bank.origin_x + tile_x * MAP_SPAN;
    int z = bank.origin_z + tile_z * MAP_SPAN;
    /* the native End selector first compares the matching overworld center */
    if (dimension == 2 && !prepare_map(grid, x, z, 0)) {
        return;
    }
    void *data = prepare_map(slot, x, z, dimension);
    if (!data) {
        return;
    }
    void *item = static_cast<u8 *>(bank.items) + slot * ITEM_BYTES;
    bank.sampling = 1;
    reinterpret_cast<void (*)(void *, void *, void *, void *)>(SEAM_MapItem_updateMapData)(
        static_cast<ItemInstanceView *>(item)->item, bank.level, player, data);
    bank.sampling = 0;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, minimap_trace_sample(data));
}
