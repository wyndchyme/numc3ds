#include "ui/framework/ui_types.h"
#include "../../../diagnostics/messages.h"
#include "../../seams.h"
#include "ui_text_style.h"
#include "hook_manager.h"
#include "ui_disabled_style.h"
#include "ui_text_shadow.h"
#include "ui_button_pack_colors.h"
#include "../vanilla/inventory_slot_feedback.h"
#include "../inventory/chest_layout.h"

enum {
    INVENTORY_LABEL_COMPONENT_WORD = 2,
    INVENTORY_LABEL_FONT_WORD = 0x19,
    INVENTORY_LABEL_TEXT_WORD = 0x31,
    INVENTORY_LABEL_X_WORD = 0x32,
    INVENTORY_LABEL_Y_WORD = 0x33
};

enum {
    INVENTORY_SCREEN_VTBL_DRAW_LABELS = 164,
    INVENTORY_SCREEN_VTBL_DRAW_TOOLTIPS = 163,
    TEXT_SHADOW_DARK = 1,
    TEXT_SHADOW_EMBOSSED = 2,
};

constinit static NuMC3DS_Hook state_ui_text{};
constinit static NuMC3DS_Hook state_ui_centered_text{};
constinit static NuMC3DS_Hook state_ui_centered_at_text{};
constinit static NuMC3DS_Hook state_container_labels{};
constinit static NuMC3DS_Hook state_option_item_render{};

using UiTextFn = void (*)(void *, void *, const void *, int, int, const Color *, int);
using OptionItemRenderFn = void (*)(void *, void *, u32, u32);

constinit static void *rendering_container{};
constinit static unsigned container_render_mask{};
constinit static NuMC3DS_Hook container_render{};
constinit static void *rendering_option_item{};
constinit static void *shadow_components[48]{};
constinit static unsigned shadow_component_count{};

void ui_text_style_set_shadow(void *component, int enabled) {
    if (!component) {
        return;
    }
    for (unsigned i = 0; i < shadow_component_count; i++) {
        if (shadow_components[i] == component) {
            if (!enabled) {
                shadow_components[i] = shadow_components[--shadow_component_count];
            }
            return;
        }
    }
    if (enabled && shadow_component_count < sizeof(shadow_components) / sizeof(shadow_components[0])) {
        shadow_components[shadow_component_count++] = component;
    }
}

static int option_is_locked(void *item) {
    UiShared *child = (static_cast<UiOptionItemChildrenView *>(item))->children.begin;
    UiShared *end = (static_cast<UiOptionItemChildrenView *>(item))->children.end;
    for (; child && child < end; child++) {
        if (child->object && !(static_cast<UiElementView *>(child->object))->active) {
            return 1;
        }
    }
    return 0;
}

static int is_pure_black(const Color *color) {
    return color && color->r == 0.0f && color->g == 0.0f && color->b == 0.0f;
}

static int is_selection_yellow(const Color *color) {
    return color && color->r == 1.0f && color->g == 1.0f && color->b == 0.0f;
}
static int is_dropdown_component(void *component) {
    return component && *static_cast<void **>(component) == reinterpret_cast<void *>(SEAM_DropdownButton_vtable);
}
static int styled_shadow(void *component, int shadow, const Color *color) {
    if (is_dropdown_component(component)) {
        return 0;
    }
    for (unsigned i = 0; i < shadow_component_count; i++) {
        if (shadow_components[i] == component) {
            return TEXT_SHADOW_DARK;
        }
    }
    constexpr float light_text_channel_sum = 1.5f;
    if (shadow == TEXT_SHADOW_EMBOSSED && color && color->r + color->g + color->b >= light_text_channel_sum) {
        return TEXT_SHADOW_DARK;
    }
    return shadow;
}
static int is_creative_container_component(void *component) {
    return component && reinterpret_cast<u32>(component) >= SEAM_Process_imageBase + 8u &&
           *reinterpret_cast<void **>(static_cast<u8 *>(component) - 8) ==
               reinterpret_cast<void *>(SEAM_ContainerCreativeScreen_vtable);
}
static int is_container_inventory_component(void *component) {
    return component && reinterpret_cast<u32>(component) >= SEAM_Process_imageBase + 8u &&
           *reinterpret_cast<void **>(static_cast<u8 *>(component) - 8) ==
               reinterpret_cast<void *>(SEAM_ContainerInventoryScreen_vtable);
}
static const Color *styled_color(void *component, const Color *color) {
    if (component && color) {
        auto *button = static_cast<UiButtonView *>(component);
        if (color->r == color->g && color->g == color->b) {
            if (const Color *current = ui_button_pack_color(component)) {
                return current;
            }
            if (color == &button->normal_label) {
                return ui_pack_color(UiPackColor::Button);
            }
            if (color == &button->pressed_label) {
                return ui_pack_color(UiPackColor::ButtonPressed);
            }
            if (color == &button->inactive_label) {
                return ui_pack_color(UiPackColor::ButtonLocked);
            }
        }
    }
    if (rendering_container && color && !is_selection_yellow(color) && color->r == color->g && color->g == color->b) {
        return container_render_mask & UI_SCREEN_TOP ? ui_pack_color(UiPackColor::DarkBody) : &ui_reference_text_color;
    }
    if (is_dropdown_component(component)) {
        if (is_selection_yellow(color)) {
            return color;
        }
        if (color && (color->r != color->g || color->g != color->b)) {
            return color;
        }
        if (color && color->r > 0.6f && color->r < 0.65f) {
            return ui_pack_color(UiPackColor::DarkButton);
        }
        return &ui_reference_text_color;
    }
    if ((is_creative_container_component(component) || is_container_inventory_component(component)) &&
        !is_selection_yellow(color)) {
        return &ui_reference_text_color;
    }
    if (component && component == rendering_option_item && !is_selection_yellow(color)) {
        return option_is_locked(component) ? ui_pack_color(UiPackColor::DarkButtonLocked)
                                           : ui_pack_color(UiPackColor::DarkButton);
    }
    return is_pure_black(color) ? &ui_reference_text_color : color;
}
static void on_ui_text(void *component, void *font, const void *text, int x, int y, const Color *color, int shadow) {
    const Color *resolved = styled_color(component, color);
    int use_shadow = styled_shadow(component, shadow, resolved);
    (reinterpret_cast<UiTextFn>(state_ui_text.trampoline))(component, font, text, x, y, resolved, use_shadow);
}
static void on_ui_centered_text(void *component, void *font, const void *text, int x, int y, const Color *color,
                                int shadow) {
    const Color *resolved = styled_color(component, color);
    int use_shadow = styled_shadow(component, shadow, resolved);
    (reinterpret_cast<UiTextFn>(state_ui_centered_text.trampoline))(component, font, text, x, y, resolved, use_shadow);
}
static void on_ui_centered_at_text(void *component, void *font, const void *text, int x, int y, const Color *color,
                                   int shadow) {
    const Color *resolved = styled_color(component, color);
    int use_shadow = styled_shadow(component, shadow, resolved);
    (reinterpret_cast<UiTextFn>(state_ui_centered_at_text.trampoline))(component, font, text, x, y, resolved,
                                                                       use_shadow);
}
static void on_option_item_render(void *item, void *game, u32 param3, u32 param4) {
    void *previous_item = rendering_option_item;

    rendering_option_item = item;
    (reinterpret_cast<OptionItemRenderFn>(state_option_item_render.trampoline))(item, game, param3, param4);
    rendering_option_item = previous_item;
}

static void on_container_labels(int *screen, u32 use_screen) {
    void **vtable = *reinterpret_cast<void ***>(screen);
    int top = (use_screen & UI_SCREEN_TOP) != 0;
    (reinterpret_cast<UiTextFn>(state_ui_text.trampoline))(
        screen + INVENTORY_LABEL_COMPONENT_WORD, reinterpret_cast<void *>(screen[INVENTORY_LABEL_FONT_WORD]),
        screen + INVENTORY_LABEL_TEXT_WORD, screen[INVENTORY_LABEL_X_WORD], screen[INVENTORY_LABEL_Y_WORD],
        top ? ui_pack_color(UiPackColor::DarkBody) : &ui_reference_text_color, top);
    (reinterpret_cast<void (*)(int *, u32)>(vtable[INVENTORY_SCREEN_VTBL_DRAW_LABELS]))(screen, use_screen);
    (reinterpret_cast<void (*)(int *, int)>(vtable[INVENTORY_SCREEN_VTBL_DRAW_TOOLTIPS]))(screen, 1);
}

[[gnu::pcs("aapcs-vfp")]] static void on_container_render(void *screen, void *x, void *y, unsigned mask,
                                                          float partial_tick) {
    if (chest_layout_close_if_orphaned(screen)) {
        return; /* the chest is gone: draw nothing until the screen pops */
    }
    if (chest_layout_active(screen)) {
        /* two-screen chests draw both screens themselves: no dirt, the world stays visible behind the chest */
        if (mask & UI_SCREEN_TOP) {
            chest_layout_render(screen, mask & ~UI_SCREEN_BOTTOM);
        }
        if (mask & UI_SCREEN_BOTTOM) {
            chest_layout_render(screen, mask & ~UI_SCREEN_TOP);
        }
        return;
    }
    void *previous = rendering_container;
    unsigned previous_mask = container_render_mask;
    rendering_container = screen;
    unsigned screens = mask & (UI_SCREEN_TOP | UI_SCREEN_BOTTOM);
    if (screens == (UI_SCREEN_TOP | UI_SCREEN_BOTTOM)) {
        container_render_mask = (mask & ~UI_SCREEN_BOTTOM);
        inventory_slot_feedback_render(reinterpret_cast<InventoryScreenRenderFn>(container_render.trampoline), screen,
                                       x, y, container_render_mask, partial_tick);
        container_render_mask = (mask & ~UI_SCREEN_TOP);
        inventory_slot_feedback_render(reinterpret_cast<InventoryScreenRenderFn>(container_render.trampoline), screen,
                                       x, y, container_render_mask, partial_tick);
    } else {
        container_render_mask = mask;
        inventory_slot_feedback_render(reinterpret_cast<InventoryScreenRenderFn>(container_render.trampoline), screen,
                                       x, y, mask, partial_tick);
    }
    rendering_container = previous;
    container_render_mask = previous_mask;
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, DiagnosticMessage error,
                   int code) {
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    if (s->host.install_hook(hook)) {
        diagnostic_message(error);
        return code;
    }
    return 0;
}

int ui_text_style_install_hooks() {
    int result = install(&state_ui_text, SEAM_GuiComponent_drawString, reinterpret_cast<u32>(on_ui_text), 0xE92D4038u,
                         0xE1A0C003u, DIAGNOSTIC_UI_TEXT_COLOR_HOOK_FAILED, -20);
    if (result) {
        return result;
    }
    result = install(&state_ui_centered_text, SEAM_GuiComponent_drawCenteredString,
                     reinterpret_cast<u32>(on_ui_centered_text), 0xE92D43F0u, 0xE1A05001u,
                     DIAGNOSTIC_UI_CENTERED_TEXT_COLOR_HOOK_FAILED, -33);
    if (result) {
        return result;
    }
    result = install(&state_ui_centered_at_text, SEAM_GuiComponent_drawCenteredAtString,
                     reinterpret_cast<u32>(on_ui_centered_at_text), 0xE92D41F0u, 0xE1A06001u,
                     DIAGNOSTIC_UI_CENTERED_AT_TEXT_COLOR_HOOK_FAILED, -34);
    if (result) {
        return result;
    }
    result = install(&state_option_item_render, SEAM_OptionItem_render, reinterpret_cast<u32>(on_option_item_render),
                     0xE92D4FFFu, 0xE24DD024u, DIAGNOSTIC_UI_OPTION_TEXT_COLOR_HOOK_FAILED, -35);
    if (result) {
        return result;
    }
    result =
        install(&state_container_labels, SEAM_ContainerScreen_renderLabels, reinterpret_cast<u32>(on_container_labels),
                0xE92D4030u, 0xE1A05001u, DIAGNOSTIC_UI_CONTAINER_LABEL_HOOK_FAILED, -23);
    if (result) {
        return result;
    }
    result = hook_install_pair(&container_render, SEAM_ContainerScreen_render_shared, on_container_render, 0xE92D41F0u,
                               0xE1A04000u);
    if (result) {
        return result;
    }
    result = ui_button_pack_colors_install();
    if (result) {
        return result;
    }
    result = ui_disabled_style_install_hooks();
    return result ? result : ui_text_shadow_install();
}
