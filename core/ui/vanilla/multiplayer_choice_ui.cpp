#include "../../seams.h"
#include "multiplayer_choice_ui.h"
#include "hook_manager.h"
#include "state.h"

enum {
    CHOICE_SCREEN_SKIN_RENDERER = 0x90,
    CHOICE_SCREEN_SELECTION = 0xA8,
};

constinit static NuMC3DS_Hook render_content_hook{};
constinit static NuMC3DS_Hook update_hook{};

static void render_content(void *screen) {
    if (screen) {
        (reinterpret_cast<void (*)(void *)>(SEAM_SkinRenderer_render))(
            *reinterpret_cast<void **>(static_cast<unsigned char *>(screen) + CHOICE_SCREEN_SKIN_RENDERER));
    }
}

static void on_update(void *screen) {
    if (screen) {
        *reinterpret_cast<int *>(static_cast<unsigned char *>(screen) + CHOICE_SCREEN_SELECTION) = 0;
    }
    (reinterpret_cast<void (*)(void *)>(update_hook.trampoline))(screen);
}

int multiplayer_choice_ui_install() {
    zero(&render_content_hook, sizeof(render_content_hook));
    render_content_hook.target = SEAM_MultiplayerChoiceScreen_renderContentHook;
    render_content_hook.replacement = reinterpret_cast<u32>(render_content);
    render_content_hook.expected[0] = 0xE92D40F0u;
    render_content_hook.expected[1] = 0xE1A05000u;
    if (s->host.install_hook(&render_content_hook)) {
        return -1;
    }
    zero(&update_hook, sizeof(update_hook));
    update_hook.target = SEAM_MultiplayerChoiceScreen_update;
    update_hook.replacement = reinterpret_cast<u32>(on_update);
    update_hook.expected[0] = 0xE92D41F0u;
    update_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&update_hook);
}
