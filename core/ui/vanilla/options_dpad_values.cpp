#include "options_dpad_values.h"
#include "hook_manager.h"
#include "ui_runtime.h"
#include "ui_types.h"
#include "seams.h"

/* send held D-pad left and right through slider input, sliders swallow the release so they keep focus, on switches,
   the release triggers the confirm action */

enum {
    CONTROL_SELECTED = 0x30,
    PANE_ROWS = 0x38,
    ROW_CHILDREN = 0x38,
    CONTROL_UPDATE_SLOT = 0x18 / 4,
    SWITCH_CONFIRM_SLOT = 0x3C / 4,
    SLIDER_LEFT = 3,
    SLIDER_RIGHT = 4,
};

using MenuReleaseFn = void (*)(void *, int);
using MenuButtonFn = void (*)(void *, int, int);

constinit static NuMC3DS_Hook release_hook{}, button_down_hook{}, button_up_hook{};
static int held_binding = -1;
constinit static int held_direction{};

static void on_button_down(void *client, int binding, int source) {
    if (binding >= 0) {
        if (binding == ui_client_input_binding(client, "button.menu_left")) {
            held_binding = binding;
            held_direction = SLIDER_LEFT;
        } else if (binding == ui_client_input_binding(client, "button.menu_right")) {
            held_binding = binding;
            held_direction = SLIDER_RIGHT;
        }
    }
    (reinterpret_cast<MenuButtonFn>(button_down_hook.trampoline))(client, binding, source);
}

static void on_button_up(void *client, int binding, int source) {
    if (binding == held_binding) {
        held_binding = -1;
        held_direction = 0;
    }
    (reinterpret_cast<MenuButtonFn>(button_up_hook.trampoline))(client, binding, source);
}

static int slider_direction(int controller) {
    int direction = (reinterpret_cast<int (*)(int)>(SEAM_Slider_mapAxisToDirection))(controller);
    return direction == SLIDER_LEFT || direction == SLIDER_RIGHT || !held_direction ? direction : held_direction;
}

static void *selected_control(void *screen) {
    void *pane = *reinterpret_cast<void **>(static_cast<u8 *>(screen) + SEAM_OptionsScreen_paneOffset);
    if (!pane) {
        return nullptr;
    }
    const UiSharedVector *rows = reinterpret_cast<const UiSharedVector *>(static_cast<u8 *>(pane) + PANE_ROWS);
    for (const UiShared *row = rows->begin; row && row < rows->end; row++) {
        if (!row->object) {
            continue;
        }
        const UiSharedVector *children =
            reinterpret_cast<const UiSharedVector *>(static_cast<u8 *>(row->object) + ROW_CHILDREN);
        for (const UiShared *child = children->begin; child && child < children->end; child++) {
            if (child->object && (static_cast<const signed char *>(child->object))[CONTROL_SELECTED]) {
                return child->object;
            }
        }
    }
    return nullptr;
}

static void *method(void *control, unsigned slot) {
    return (*static_cast<void ***>(control))[slot];
}

static int is_slider(void *control) {
    return method(control, CONTROL_UPDATE_SLOT) == reinterpret_cast<void *>(SEAM_Slider_updateFromTouch);
}

static int is_switch(void *control) {
    return method(control, SWITCH_CONFIRM_SLOT) == reinterpret_cast<void *>(SEAM_BaseSwitchButton_confirm);
}

static void set_switch(void *button, void *screen, void *game, int enabled) {
    if (((static_cast<const UiSwitchButtonView *>(button))->enabled != 0) == enabled) {
        return;
    }
    int binding = ui_input_binding(screen, "button.menu_ok");
    if (binding >= 0) {
        (reinterpret_cast<void (*)(void *, void *, int)>(method(button, SWITCH_CONFIRM_SLOT)))(button, game, binding);
    }
}

static void on_release(void *screen, int binding) {
    int left = binding == ui_input_binding(screen, "button.menu_left");
    int right = binding == ui_input_binding(screen, "button.menu_right");
    void *control = (left || right) ? selected_control(screen) : nullptr;
    void *game = ui_screen_game(screen);
    if (control && is_slider(control)) {
        return;
    }
    if (control && game && is_switch(control)) {
        set_switch(control, screen, game, right);
        return;
    }
    (reinterpret_cast<MenuReleaseFn>(release_hook.trampoline))(screen, binding);
}

/* continuous sliders accelerate by the signed stick X, a held D-pad reads as a full push */
static float slider_axis(int controller) {
    float axis = (reinterpret_cast<float (*)(int)>(SEAM_Slider_stickAxis))(controller);
    if (held_direction && axis > -0.5f && axis < 0.5f) {
        return held_direction == SLIDER_RIGHT ? 1.0f : -1.0f;
    }
    return axis;
}

int options_dpad_values_install() {
    int result = hook_install_layer_pair(&button_down_hook, SEAM_ClientInput_menuButtonDown, on_button_down,
                                         0xE92D4070u, 0xE1A04002u);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&button_up_hook, SEAM_ClientInput_menuButtonUp, on_button_up, 0xE92D4070u, 0xE1A04002u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Slider_directionalInputAxisCall, 0xEBEDE958u,
                                     reinterpret_cast<u32>(slider_direction));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Slider_continuousAxisCall, 0xEBEDE93Bu, reinterpret_cast<u32>(slider_axis));
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&release_hook, SEAM_OptionsScreen_buttonPressed, on_release, 0xE92D4070u,
                                   0xE1A04000u);
}
