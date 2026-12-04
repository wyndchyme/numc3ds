#include "quit_screen_panorama.h"
#include "progress_panorama.h"
#include "ui_runtime.h"
#include "hook_manager.h"
#include "seams.h"

namespace {
using Constructor = void *(*)(void *, void *, void *);
using Destructor = void *(*)(void *);
constinit NuMC3DS_Hook constructor{};
constinit NuMC3DS_Hook destructor{};

void *on_construct(void *screen, void *game, void *client) {
    void *result = reinterpret_cast<Constructor>(constructor.trampoline)(screen, game, client);
    progress_panorama_begin(result);
    return result;
}

void *on_destroy(void *screen) {
    progress_panorama_end(screen);
    return reinterpret_cast<Destructor>(destructor.trampoline)(screen);
}

void draw_background(void *component, int x1, int y1, int x2, int y2, const Color *color) {
    void *screen = static_cast<u8 *>(component) - 8;
    if (!progress_panorama_ready(screen)) {
        reinterpret_cast<FillRect>(SEAM_FillRect)(component, x1, y1, x2, y2, color);
    }
}
}  // namespace

int quit_screen_panorama_install() {
    int result =
        hook_install_layer_pair(&constructor, SEAM_QuitWithoutSaveScreen_ctor, on_construct, 0xE92D41F0u, 0xE24DD040u);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&destructor, SEAM_QuitWithoutSaveScreen_dtor, on_destroy, 0xE59F2124u, 0xE92D4070u);
    return result ? result
                  : hook_manager_patch_call(SEAM_QuitWithoutSaveScreen_topBackgroundCall, 0xEB0A7C0Du,
                                            reinterpret_cast<u32>(draw_background));
}
