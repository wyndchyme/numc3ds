#include "ui/framework/ui_types.h"
#include "item/map_saved_data_view.h"
#include "world/world_views.h"
#include "game_views.h"
#include "../seams.h"
#include "map_upload_guard.h"
#include "map_item.h"
#include "../render/map/map_texture.h"
#include "../resource_lifecycle.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../ui/framework/ui_runtime.h"

enum { GAME_TEXTURE_GROUP_OFFSET = 0x58 };

using MinecraftGameGetPlayerFn = void *(*)(void *);
using PlayerGetSectorArrayFn = void *(*)(void *);
using CreateSectorSpritesFn = void (*)(void *);
using TextureGroupGetTextureFn = void *(*)(void *, const u32 *);

constinit static NuMC3DS_Hook map_texture_upload_hook{};
constinit static struct {
    void *screen, *level, *data, *pixels, *texture;
    unsigned epoch;
    int dirty;
} uploaded{};

void map_upload_guard_dirty(void *data) {
    if (uploaded.data == data) {
        uploaded.dirty = 1;
    }
}

void map_upload_guard_reset(void *screen) {
    if (uploaded.screen == screen) {
        zero(&uploaded, sizeof(uploaded));
    }
}

/* the stock upload writes into the "map/<name>" texture without checking that
   it exists, so a missing texture becomes a write through a null image */
static void *sector_texture(void *game, void *map_data) {
    u32 resource[5];
    void *group = *reinterpret_cast<void **>(static_cast<u8 *>(game) + GAME_TEXTURE_GROUP_OFFSET);
    if (!group || !map_texture_resource(resource, map_data)) {
        return nullptr;
    }
    void *texture = reinterpret_cast<TextureGroupGetTextureFn>(SEAM_TextureGroup_getTexture)(group, resource);
    return texture && texture != group && reinterpret_cast<u32>(texture) >= SEAM_Process_imageBase ? texture : nullptr;
}

static void on_map_texture_upload(void *screen) {
    if (!screen) {
        return;
    }
    void *game = ui_screen_game(screen);
    void *player = game ? reinterpret_cast<MinecraftGameGetPlayerFn>(SEAM_Player_getPlayer)(game) : nullptr;
    void *region;
    region = player ? static_cast<EntityView *>(player)->region : nullptr;
    void *level;
    level = region ? static_cast<BlockSourceView *>(region)->level : nullptr;
    int slot = static_cast<UiInGamePlayScreenView *>(screen)->map_sector;
    if (!player || !level || slot < 0 || slot >= 32) {
        return;
    }

    u8 *items = static_cast<u8 *>((reinterpret_cast<PlayerGetSectorArrayFn>(SEAM_Player_getSectorArray))(player));
    if (!items) {
        return;
    }
    void *map_data = map_savedata_for(level, items + static_cast<u32>(slot) * 0x30u);
    if (!map_data || !static_cast<MapSavedDataView *>(map_data)->pixels) {
        return;
    }
    void *texture = sector_texture(game, map_data);
    if (!texture) {
        /* rebuild sector sprites for dimension changes and map-bank replacements through the native path used
           by InGamePlayScreen_updateTiles */
        reinterpret_cast<CreateSectorSpritesFn>(SEAM_InGamePlayScreen_createSectorSprites)(screen);
        texture = sector_texture(game, map_data);
        if (!texture) {
            return;
        }
    }
    void *pixels = static_cast<MapSavedDataView *>(map_data)->pixels;
    unsigned epoch = resource_lifecycle_epoch();
    /* resolve the texture each time so eviction and resource reloads remain safe
       unchanged maps can reuse the previous upload without scanning 16,384 pixels */
    if (!uploaded.dirty && uploaded.screen == screen && uploaded.level == level && uploaded.data == map_data &&
        uploaded.pixels == pixels && uploaded.texture == texture && uploaded.epoch == epoch &&
        reinterpret_cast<int (*)(const void *)>(SEAM_TextureBase_isCreated)(texture)) {
        return;
    }
    if (map_texture_update(texture, map_data)) {
        uploaded = {screen, level, map_data, pixels, texture, epoch, 0};
    }
}

int map_upload_guard_install() {
    zero(&map_texture_upload_hook, sizeof(map_texture_upload_hook));
    map_texture_upload_hook.target = SEAM_InGamePlayScreen_uploadMapTexture;
    map_texture_upload_hook.replacement = reinterpret_cast<u32>(on_map_texture_upload);
    map_texture_upload_hook.expected[0] = 0xE92D40F0u;
    map_texture_upload_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&map_texture_upload_hook);
}
