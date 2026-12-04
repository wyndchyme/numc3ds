#include "ui_button_pack_colors.h"
#include "ui_types.h"
#include "hook_manager.h"
#include "seams.h"

namespace {
using DrawLabel = void (*)(void *, int, int);
constinit NuMC3DS_Hook icon_label{};
constinit void *rendering_button{};
constinit UiPackColor rendering_role{};

void draw_icon_label(void *button, int x, int y) {
    void *previous_button = rendering_button;
    UiPackColor previous_role = rendering_role;
    rendering_button = button;
    rendering_role = UiPackColor::ButtonLocked;
    if (static_cast<const UiElementView *>(button)->active) {
        bool pressed = reinterpret_cast<int (*)(void *, int, int)>(SEAM_BaseButton_isPressed)(button, x, y);
        rendering_role = pressed ? UiPackColor::ButtonPressed : UiPackColor::Button;
    }
    reinterpret_cast<DrawLabel>(icon_label.trampoline)(button, x, y);
    rendering_button = previous_button;
    rendering_role = previous_role;
}
}  // namespace

const Color *ui_button_pack_color(void *component) {
    return component && component == rendering_button ? ui_pack_color(rendering_role) : nullptr;
}

int ui_button_pack_colors_install() {
    return hook_install_layer_pair(&icon_label, SEAM_IconButton_drawLabel, draw_icon_label, 0xE92D47F0u, 0xE1A04000u);
}
