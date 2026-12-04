#include "ui/framework/ui_types.h"
#include "../../render/map/client_minimap.h"
#include "../../render/map/minimap_markers.h"
#include "../../render/map/minimap_range.h"
#include "../../hook_manager.h"
#include "../components/ui_sprite.h"
#include "../../item/map_upload_guard.h"

using RenderBottomFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, int, float);
using GetMapFn = void *(*)(void *, u32, u32, u32);
using HasMapFn = int (*)(void *, u32, u32, u32);

constinit static NuMC3DS_Hook update_hook{}, render_hook{}, upload_hook{}, initialize_hook{}, destroy_hook{},
    markers_hook{};
constinit static NuMC3DS_Hook get_hook{}, exists_hook{};

static void on_update(void *screen) {
    minimap_range_update(screen);
    int active = client_minimap_begin(screen);
    if (active) {
        client_minimap_tick();
    }
    (reinterpret_cast<void (*)(void *)>(update_hook.trampoline))(screen);
    minimap_markers_update(screen, active);
    if (active) {
        client_minimap_end();
    }
}

[[gnu::pcs("aapcs-vfp")]] static void on_render(void *screen, int x, int y, float tick) {
    int active = client_minimap_begin(screen);
    (reinterpret_cast<RenderBottomFn>(render_hook.trampoline))(screen, x, y, tick);
    if (active) {
        client_minimap_end();
    }
}

static void on_upload(void *screen) {
    int active = client_minimap_begin(screen);
    (reinterpret_cast<void (*)(void *)>(upload_hook.trampoline))(screen);
    if (active) {
        client_minimap_end();
    }
}

static void on_markers(void *screen) {
    int active = client_minimap_begin(screen);
    (reinterpret_cast<void (*)(void *)>(markers_hook.trampoline))(screen);
    if (active) {
        client_minimap_end();
    }
}

static void on_initialize(void *screen) {
    map_upload_guard_reset(screen);
    if (client_minimap_begin(screen)) {
        /* resource reloads can leave sprites pointing at removed textures. updateMapData rebuilds them from the
           local terrain it kept */
        void **sprites = (static_cast<UiInGamePlayScreenView *>(screen))->map_sprites;
        for (unsigned i = 0; i < 32; i++) {
            ui_sprite_destroy(sprites[i]);
            sprites[i] = nullptr;
        }
        client_minimap_end();
        return;
    }
    (reinterpret_cast<void (*)(void *)>(initialize_hook.trampoline))(screen);
}

static void *on_destroy(void *screen) {
    map_upload_guard_reset(screen);
    minimap_range_reset(screen);
    if (client_minimap_close(screen)) {
        /* the native destructor releases only the first 16 sector sprites */
        void **sprites = (static_cast<UiInGamePlayScreenView *>(screen))->map_sprites;
        for (unsigned i = 16; i < 32; i++) {
            ui_sprite_destroy(sprites[i]);
            sprites[i] = nullptr;
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(destroy_hook.trampoline))(screen);
}

static void *on_get_map(void *level, u32 unused, u32 low, u32 high) {
    void *data;
    if (client_minimap_lookup(level, low, high, &data)) {
        return data;
    }
    return (reinterpret_cast<GetMapFn>(get_hook.trampoline))(level, unused, low, high);
}

static int on_has_map(void *level, u32 unused, u32 low, u32 high) {
    void *data;
    if (client_minimap_lookup(level, low, high, &data)) {
        return data != nullptr;
    }
    return (reinterpret_cast<HasMapFn>(exists_hook.trampoline))(level, unused, low, high);
}

int client_minimap_install() {
    int result = hook_install_layer_pair(&render_hook, SEAM_InGamePlayScreen_renderBottomScreen, on_render, 0xE92D4FF0u,
                                         0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&upload_hook, SEAM_InGamePlayScreen_uploadMapTexture, on_upload, 0xE92D40F0u,
                                     0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&update_hook, SEAM_InGamePlayScreen_updateMapData, on_update, 0xE92D4FF0u, 0xE1A08000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&initialize_hook, SEAM_InGamePlayScreen_createSectorSprites, on_initialize, 0xE92D4FF0u,
                               0xE24DD04Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&destroy_hook, SEAM_HudScreen_destructor, on_destroy, 0xE59F23D4u, 0xE92D41F0u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&get_hook, SEAM_Level_getMapSavedData, on_get_map, 0xE92D407Fu, 0xE2801A01u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&exists_hook, SEAM_Level_doesMapExist, on_has_map, 0xE92D407Fu, 0xE2801A01u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&markers_hook, SEAM_InGamePlayScreen_renderHeldMaps,
                                     reinterpret_cast<void *>(on_markers), 0xE92D4FF0u, 0xE1A07000u);
    if (result) {
        return result;
    }
    return client_minimap_install_sampling();
}
