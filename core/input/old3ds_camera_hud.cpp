#include "old3ds_camera_hud.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../ui/framework/ui_runtime.h"

using RenderBottomFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, int, float);

constinit static NuMC3DS_Hook bottom_hook{}, destroy_hook{};
constinit static void *hud{};

int camera_hud_gameplay_active() {
    void *screen = hud;
    void *game = screen ? ui_screen_game(screen) : nullptr;
    return game && reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getScreen)(game) == screen &&
           ui_ingame_hud_ready(screen);
}

[[gnu::pcs("aapcs-vfp")]] static void on_render_bottom(void *screen, int x, int y, float partial_tick) {
    reinterpret_cast<RenderBottomFn>(bottom_hook.trampoline)(screen, x, y, partial_tick);
    hud = screen;
}

static void *on_hud_destroy(void *screen) {
    if (hud == screen) {
        hud = nullptr;
    }
    return (reinterpret_cast<void *(*)(void *)>(destroy_hook.trampoline))(screen);
}

int camera_hud_install() {
    int result = hook_install_layer_pair(&bottom_hook, SEAM_InGamePlayScreen_renderBottomScreen, on_render_bottom,
                                         0xE92D4FF0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&destroy_hook, SEAM_HudScreen_destructor, on_hud_destroy, 0xE59F23D4u, 0xE92D41F0u);
}
