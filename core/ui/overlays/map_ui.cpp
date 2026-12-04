#include "ui_types.h"
#include "item/map_saved_data_view.h"
#include "../../seams.h"
#include "../../hook_manager.h"
#include "map_ui.h"
#include "map_preview_texture.h"
#include "util/string_util.h"
#include "item/map_item.h"
#include "rt.h"

constinit static NuMC3DS_Hook state_render_bottom_screen{};

using RenderBottomScreenFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, int, float);

using PlayerGetPlayerFn = void *(*)(void *);
using PlayerGetSelectedItemFn = void *(*)(void *);
using ItemInstanceGetIdFn = int (*)(void *);
using PlayerGetSectorArrayFn = void *(*)(void *);

constinit static int held_map_active{};

static void *map_player_level(void *player) {
    return map_player_server_level(player);
}

[[gnu::pcs("aapcs-vfp")]] static void on_render_bottom_screen(void *screen, int x, int y, float tick) {
    if (!screen) {
        return;
    }

    void *mc = (static_cast<UiScreenView *>(screen))->game;
    void *player = mc ? (reinterpret_cast<PlayerGetPlayerFn>(SEAM_Player_getPlayer))(mc) : nullptr;
    void *held = player ? (reinterpret_cast<PlayerGetSelectedItemFn>(SEAM_Player_getSelectedItemId))(player) : nullptr;
    if (reinterpret_cast<u32>(held) < SEAM_Process_imageBase) {
        held = nullptr;
    }
    int held_id = held ? (reinterpret_cast<ItemInstanceGetIdFn>(SEAM_ItemInstance_getId))(held) : 0;
    if (held_id < 0) {
        held_id = 0;
    }

    if (held_map_active && held_id != 395 && held_id != 358) {
        map_preview_texture_reset();
        (reinterpret_cast<void (*)(void *)>(SEAM_InGamePlayScreen_uploadMapTexture))(screen);
        held_map_active = 0;
    }
    if (held_id == 395 || held_id == 358) {
        held_map_active = 1;
    }

    if (held_id == 395 && player) {
        /* Holding Empty Map / Empty Locator Map: blank parchment */
        void *sectorBase = (reinterpret_cast<PlayerGetSectorArrayFn>(SEAM_Player_getSectorArray))(player);
        if (sectorBase) {
            int sector = (static_cast<UiInGamePlayScreenView *>(screen))->map_sector;
            if (sector < 0 || sector >= 32) {
                sector = 0;
            }
            void *sectorItem = static_cast<char *>(sectorBase) + sector * 48;
            void **pSprite = &(static_cast<UiInGamePlayScreenView *>(screen))->map_sprites[sector];
            void *origSprite = pSprite ? *pSprite : nullptr;
            if (origSprite) {
                MapPreviewTexture binding;
                char saved[48];
                char blank[48];
                zero(blank, sizeof(blank));
                cp(saved, sectorItem, 48);
                cp(sectorItem, blank, 48);
                map_preview_texture_begin(&binding, mc, origSprite, nullptr);
                (reinterpret_cast<RenderBottomScreenFn>(state_render_bottom_screen.trampoline))(screen, x, y, tick);
                map_preview_texture_end(&binding);
                cp(sectorItem, saved, 48);
                return;
            }
        }
    }

    if (held_id == 358 && player) {
        /* Holding Filled Map: display held map's pixels and tracking markers on bottom screen */
        void *level = map_player_level(player);
        void *sectorBase = (reinterpret_cast<PlayerGetSectorArrayFn>(SEAM_Player_getSectorArray))(player);
        if (held && level && sectorBase) {
            int sector = (static_cast<UiInGamePlayScreenView *>(screen))->map_sector;
            if (sector < 0 || sector >= 32) {
                sector = 0;
            }
            void *sectorItem = static_cast<char *>(sectorBase) + sector * 48;
            void *heldData = map_savedata_for(level, held);
            void **pSprite = &(static_cast<UiInGamePlayScreenView *>(screen))->map_sprites[sector];
            void *origSprite = pSprite ? *pSprite : nullptr;

            if (heldData && origSprite) {
                MapPreviewTexture binding;
                char saved[48];

                int is_locator = is_locator_map(held);

                MapSavedDataDecorationsView *decorations = static_cast<MapSavedDataDecorationsView *>(heldData);
                u8 *orig_dec_end = decorations->decorations_end;

                map_preview_texture_begin(&binding, mc, origSprite, heldData);

                if (!is_locator) {
                    /* Plain maps don't show the player marker, like Bedrock */
                    decorations->decorations_end = decorations->decorations_begin;
                }

                cp(saved, sectorItem, 48);
                cp(sectorItem, held, 48);
                (reinterpret_cast<RenderBottomScreenFn>(state_render_bottom_screen.trampoline))(screen, x, y, tick);
                map_preview_texture_end(&binding);
                cp(sectorItem, saved, 48);

                decorations->decorations_end = orig_dec_end;

                return;
            }

            if (origSprite) {
                /* display blank parchment while map data is pending */
                MapPreviewTexture binding;
                char saved[48];
                char blank[48];
                zero(blank, sizeof(blank));
                cp(saved, sectorItem, 48);
                cp(sectorItem, blank, 48);
                map_preview_texture_begin(&binding, mc, origSprite, nullptr);
                (reinterpret_cast<RenderBottomScreenFn>(state_render_bottom_screen.trampoline))(screen, x, y, tick);
                map_preview_texture_end(&binding);
                cp(sectorItem, saved, 48);
                return;
            }
        }
    }

    (reinterpret_cast<RenderBottomScreenFn>(state_render_bottom_screen.trampoline))(screen, x, y, tick);
}

int map_ui_install_hooks() {
    return hook_install_layer_pair(&state_render_bottom_screen, SEAM_InGamePlayScreen_renderBottomScreen,
                                   reinterpret_cast<void *>(on_render_bottom_screen), 0xE92D4FF0u, 0xE1A05000u);
}
