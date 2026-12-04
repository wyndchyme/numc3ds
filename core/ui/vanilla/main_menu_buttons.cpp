#include "main_menu_buttons.h"
#include "update_restart_popup.h"
#include "hook_manager.h"

#include "seams.h"
#include "state.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"

/* IconButton layout from IconButton_setTexture and IconButton_drawLabel: the icon sprite and its offset and size
   within the button */
enum {
    ICON_SPRITE_OFFSET = 0xA4,
    ICON_X_OFFSET = 0xA8,
    ICON_Y_OFFSET = 0xAC,
    ICON_WIDTH_OFFSET = 0xB0,
    ICON_HEIGHT_OFFSET = 0xB4,
    BUTTON_ENABLED_OFFSET = 0x08,
    STOCK_BUTTON_COUNT = 7,
    LABEL_CAPACITY = 32
};

using LayoutLoadFn = void (*)(void *);
using ButtonPressedFn = void (*)(void *, void *);
using IconButtonDrawLabelFn = void (*)(void *, int, int);
using ScreenDestroyFn = void *(*)(void *);

struct MenuOverride {
    u32 action;
    char label[LABEL_CAPACITY];
    void *context;
    void (*draw_icon)(void *context, void *screen, const NuMC3DS_UiMenuButtonFrame *frame);
    void (*pressed)(void *context, void *screen);
};

constinit static NuMC3DS_Hook layout_hook{};
constinit static NuMC3DS_Hook pressed_hook{};
constinit static NuMC3DS_Hook draw_label_hook{};
constinit static NuMC3DS_Hook destroy_hook{};
constinit static MenuOverride overrides[STOCK_BUTTON_COUNT]{};
constinit static void *menu_screen{};

static const MenuOverride *override_for(int stock_id) {
    if (stock_id < 0 || stock_id >= STOCK_BUTTON_COUNT || !overrides[stock_id].action) {
        return nullptr;
    }
    return &overrides[stock_id];
}

s32 main_menu_buttons_set(const NuMC3DS_UiMenuButton *button) {
    u32 length = 0;
    if (!button || button->size < sizeof(*button) || button->stock_id < 0 || button->stock_id >= STOCK_BUTTON_COUNT) {
        return 1;
    }
    if (button->action != NUMC3DS_MENU_BUTTON_REPLACE && button->action != NUMC3DS_MENU_BUTTON_REMOVE) {
        return 1;
    }
    if (button->action == NUMC3DS_MENU_BUTTON_REPLACE) {
        if (!button->label) {
            return 1;
        }
        while (button->label[length]) {
            if (++length == LABEL_CAPACITY) {
                return 1;
            }
        }
    }
    MenuOverride *slot = &overrides[button->stock_id];
    zero(slot, sizeof(*slot));
    cp(slot->label, button->label ? button->label : "", length + 1);
    slot->context = button->context;
    slot->draw_icon = button->draw_icon;
    slot->pressed = button->pressed;
    slot->action = button->action;
    return 0;
}

static void replace_button(UiButtonView *button, const MenuOverride *entry, void *font) {
    ui_seam_string_set(&button->label, entry->label);
    if (font) {
        button->cached_label_width = ui_seam_text_width(font, &button->label, 1.0f);
    }
    if (entry->draw_icon) {
        u8 *sprite = *reinterpret_cast<u8 **>(reinterpret_cast<u8 *>(button) + ICON_SPRITE_OFFSET);
        if (sprite) {
            *sprite = 0; /* sprite visibility flag, the replacement draws the icon */
        }
    }
}

/* moves the remaining buttons, in their current top-to-bottom order, into the
   topmost stock slots so a removed button leaves no gap. slots is sorted */
static void close_gaps(UiScreenView *screen, const int *slots) {
    UiButtonView *remaining[STOCK_BUTTON_COUNT];
    int count = 0;
    for (UiShared *entry = screen->buttons.begin; entry < screen->buttons.end && count < STOCK_BUTTON_COUNT; entry++) {
        UiButtonView *button = static_cast<UiButtonView *>(entry->object);
        if (!button) {
            continue;
        }
        int at = count++;
        while (at > 0 && remaining[at - 1]->element.y > button->element.y) {
            remaining[at] = remaining[at - 1];
            at--;
        }
        remaining[at] = button;
    }
    for (int i = 0; i < count; i++) {
        remaining[i]->element.y = slots[i];
    }
}

static void apply_overrides(UiScreenView *screen) {
    void *removed[STOCK_BUTTON_COUNT];
    int slots[STOCK_BUTTON_COUNT];
    int removed_count = 0;
    int slot_count = 0;
    void *font = screen->font;

    for (UiShared *entry = screen->buttons.begin; entry < screen->buttons.end; entry++) {
        UiButtonView *button = static_cast<UiButtonView *>(entry->object);
        if (!button) {
            continue;
        }
        if (slot_count < STOCK_BUTTON_COUNT) {
            int y = button->element.y;
            int at = slot_count++;
            while (at > 0 && slots[at - 1] > y) {
                slots[at] = slots[at - 1];
                at--;
            }
            slots[at] = y;
        }
        const MenuOverride *override = override_for(button->id);
        if (!override) {
            continue;
        }
        if (override->action == NUMC3DS_MENU_BUTTON_REMOVE) {
            if (removed_count < STOCK_BUTTON_COUNT) {
                removed[removed_count++] = button;
            }
        } else {
            replace_button(button, override, font);
        }
    }
    for (int i = 0; i < removed_count; i++) {
        ui_screen_remove_button(screen, removed[i]);
    }
    if (removed_count) {
        close_gaps(screen, slots);
    }
}

static void on_layout_load(void *screen) {
    (reinterpret_cast<LayoutLoadFn>(layout_hook.trampoline))(screen);
    menu_screen = screen;
    apply_overrides(static_cast<UiScreenView *>(screen));
}

static void *on_menu_destroy(void *screen) {
    if (menu_screen == screen) {
        menu_screen = nullptr;
    }
    return (reinterpret_cast<ScreenDestroyFn>(destroy_hook.trampoline))(screen);
}

static void on_button_pressed(void *screen, void *control) {
    if (update_restart_popup_locked()) {
        return;
    }
    const MenuOverride *override = control ? override_for((static_cast<UiButtonView *>(control))->id) : nullptr;
    if (!override || override->action != NUMC3DS_MENU_BUTTON_REPLACE || !override->pressed) {
        (reinterpret_cast<ButtonPressedFn>(pressed_hook.trampoline))(screen, control);
        return;
    }
    ui_seam_play_click_sound((static_cast<UiScreenView *>(screen))->game);
    override->pressed(override->context, screen);
}

static int is_menu_button(void *screen, void *button) {
    if (!screen || !button) {
        return 0;
    }
    UiSharedVector *buttons = &(static_cast<UiScreenView *>(screen))->buttons;
    for (UiShared *entry = buttons->begin; entry < buttons->end; entry++) {
        if (entry->object == button) {
            return 1;
        }
    }
    return 0;
}

static void on_icon_button_draw_label(void *self, int touch_x, int touch_y) {
    UiButtonView *button = static_cast<UiButtonView *>(self);
    NuMC3DS_UiMenuButtonFrame frame;

    (reinterpret_cast<IconButtonDrawLabelFn>(draw_label_hook.trampoline))(self, touch_x, touch_y);
    if (!is_menu_button(menu_screen, self)) {
        return;
    }
    const MenuOverride *override = override_for(button->id);
    if (!override || override->action != NUMC3DS_MENU_BUTTON_REPLACE || !override->draw_icon) {
        return;
    }
    /* IconButton_drawLabel offsets the label by one pixel while pressed, the replacement icon follows it */
    int pressed = *(static_cast<u8 *>(self) + BUTTON_ENABLED_OFFSET) &&
                  (reinterpret_cast<ButtonIsPressedFn>(SEAM_BaseButton_isPressed))(self, touch_x, touch_y);
    frame.x = button->element.x;
    frame.y = button->element.y;
    frame.width = button->element.width;
    frame.height = button->element.height;
    frame.icon_x = frame.x + *reinterpret_cast<int *>(static_cast<u8 *>(self) + ICON_X_OFFSET) + (pressed ? 1 : 0);
    frame.icon_y = frame.y + *reinterpret_cast<int *>(static_cast<u8 *>(self) + ICON_Y_OFFSET) + (pressed ? 1 : 0);
    frame.icon_width = *reinterpret_cast<int *>(static_cast<u8 *>(self) + ICON_WIDTH_OFFSET);
    frame.icon_height = *reinterpret_cast<int *>(static_cast<u8 *>(self) + ICON_HEIGHT_OFFSET);
    frame.pressed = pressed;
    frame.selected = button->element.selected;
    override->draw_icon(override->context, menu_screen, &frame);
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second) {
    zero(hook, sizeof(*hook));
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    return s->host.install_hook(hook);
}

int main_menu_buttons_install() {
    if (install(&layout_hook, SEAM_MainMenuLayoutLoadCallback, reinterpret_cast<u32>(on_layout_load), 0xE92D4FF0u,
                0xE24DD094u)) {
        return -1;
    }
    if (install(&pressed_hook, SEAM_MainMenuScreen_buttonPressed, reinterpret_cast<u32>(on_button_pressed), 0xE92D4070u,
                0xE1A04000u)) {
        return -2;
    }
    if (hook_install_layer_pair(&draw_label_hook, SEAM_IconButton_drawLabel, on_icon_button_draw_label, 0xE92D47F0u,
                                0xE1A04000u)) {
        return -3;
    }
    if (install(&destroy_hook, SEAM_MainMenuScreen_dtor, reinterpret_cast<u32>(on_menu_destroy), 0xE59F2090u,
                0xE92D4070u)) {
        return -4;
    }
    return 0;
}
