#include "../../../diagnostics/messages.h"
#include "hand_visibility.h"

constinit static NuMC3DS_Hook state_item_in_hand_render{};
constinit static NuMC3DS_Hook state_top_hud_render{};
constinit static u32 state_hide_hand{};
constinit static u32 state_hide_top_hud{};

using ItemInHandRenderFn = void (*)(void *, float);
using TopHudRenderFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float);

int hand_visibility_hidden() {
    return state_hide_hand != 0;
}
void hand_visibility_set_hidden(int hidden) {
    state_hide_hand = hidden ? 1u : 0u;
}
int top_hud_visibility_hidden() {
    return state_hide_top_hud != 0;
}
void top_hud_visibility_set_hidden(int hidden) {
    state_hide_top_hud = hidden ? 1u : 0u;
}

static void on_item_in_hand_render(void *renderer, float tick) {
    if (!hand_visibility_hidden()) {
        (reinterpret_cast<ItemInHandRenderFn>(state_item_in_hand_render.trampoline))(renderer, tick);
    }
}

[[gnu::pcs("aapcs-vfp")]] static void on_top_hud_render(void *screen, float tick) {
    if (!top_hud_visibility_hidden()) {
        (reinterpret_cast<TopHudRenderFn>(state_top_hud_render.trampoline))(screen, tick);
    } else {
        (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
            reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
    }
}

int hand_visibility_install_hook() {
    NuMC3DS_Hook *hook = &state_item_in_hand_render;
    hook->target = SEAM_ItemInHandRenderer_render;
    hook->replacement = reinterpret_cast<u32>(on_item_in_hand_render);
    hook->expected[0] = 0xE92D4FF3u;
    hook->expected[1] = 0xE1A04000u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_HAND_RENDERER_HOOK_FAILED);
        return -31;
    }
    hook = &state_top_hud_render;
    hook->target = SEAM_InGamePlayScreen_renderTopHud;
    hook->replacement = reinterpret_cast<u32>(on_top_hud_render);
    hook->expected[0] = 0xE92D4010u;
    hook->expected[1] = 0xE1A04000u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_TOP_HUD_RENDERER_HOOK_FAILED);
        return -32;
    }
    return 0;
}
