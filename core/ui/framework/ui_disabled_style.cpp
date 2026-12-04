#include "ui/framework/ui_types.h"
#include "ui_disabled_style.h"
#include "hook_manager.h"
#include "ui_types.h"
#include "seams.h"

constinit static NuMC3DS_Hook switch_render{};
constinit static NuMC3DS_Hook shader_color{};
constinit static NuMC3DS_Hook switch_confirm{};
constinit static NuMC3DS_Hook switch_refresh{};
constinit static const UiElementView *rendering_switch{};

/* the reference settings_common.json draws locked toggles with alpha 0.5, replace native inactive tint
   (001906B0/B4) while preserving switch geometry */
static void on_shader_color(void *shader, const Color *color) {
    Color locked;
    if (rendering_switch && !rendering_switch->active && color) {
        bool background_tint = shader == reinterpret_cast<void *>(SEAM_UiShaderColorGlobal) && color->a == 0.75f;
        locked =
            background_tint ? (reinterpret_cast<const UiSwitchButtonView *>(rendering_switch))->locked_color : *color;
        locked.a *= 0.5f;
        color = &locked;
    }
    (reinterpret_cast<GuiShaderColorFn>(shader_color.trampoline))(shader, color);
}

static void on_switch_render(void *button, void *game, int x, int y) {
    const UiElementView *previous = rendering_switch;
    rendering_switch = static_cast<const UiElementView *>(button);
    (reinterpret_cast<void (*)(void *, void *, int, int)>(switch_render.trampoline))(button, game, x, y);
    rendering_switch = previous;
    (reinterpret_cast<GuiShaderColorFn>(shader_color.trampoline))(reinterpret_cast<void *>(SEAM_UiShaderColorGlobal),
                                                                  reinterpret_cast<const Color *>(SEAM_UiWhiteColor));
}

static void on_switch_confirm(void *button, void *game, int binding) {
    if ((static_cast<UiElementView *>(button))->active) {
        (reinterpret_cast<void (*)(void *, void *, int)>(switch_confirm.trampoline))(button, game, binding);
    }
}

static void on_switch_refresh(void *button, void *game) {
    /* Unbound switches keep the access state set by their screen */
    if (!(static_cast<UiElementView *>(button))->active && !(static_cast<UiSwitchButtonView *>(button))->option_key) {
        return;
    }
    (reinterpret_cast<void (*)(void *, void *)>(switch_refresh.trampoline))(button, game);
}

int ui_disabled_style_install_hooks() {
    int result =
        hook_install_pair(&switch_render, SEAM_BaseSwitchButton_render, on_switch_render, 0xE92D40F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&switch_confirm, SEAM_BaseSwitchButton_confirm, on_switch_confirm, 0xE92D43F0u, 0xE24DD00Cu);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&switch_refresh, SEAM_BaseSwitchButton_refresh, on_switch_refresh, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&shader_color, SEAM_GuiComponent_setShaderColor, on_shader_color, 0xEC910A04u,
                             0xE3A01001u);
}
