#include "ui/framework/ui_types.h"
#include "ui_click_sound.h"
#include "hook_manager.h"
#include "rt.h"
#include "seams.h"
#include "ui_types.h"
#include "ui_seam_bridge.h"
#include "keyboard_sound.h"
#include "../inventory/inventory_session.h"
#include "../inventory/inventory_slots.h"

constinit static NuMC3DS_Hook sound_hook{};
constinit static NuMC3DS_Hook controller_down_hook{};
constinit static NuMC3DS_Hook controller_up_hook{};
constinit static NuMC3DS_Hook touch_hook{};
constinit static NuMC3DS_Hook button_down_hook{};
constinit static NuMC3DS_Hook button_up_hook{};
constinit static NuMC3DS_Hook screen_init_hook{};
constinit static NuMC3DS_Hook grid_select_hook{};
constinit static NuMC3DS_Hook key_repeat_hook{};
constinit static NuMC3DS_Hook controller_axis_hook{};
constinit static NuMC3DS_Hook pop_hook{};
constinit static unsigned initializing_screens{};
constinit static int *active_click{};
constinit static int touch_clicked{};
constinit static int touch_down{};
constinit static void *pressed_button{};
constinit static int button_clicked{};
/* native binding IDs are signed 16-bit values (00422A28), keep one bit per
   binding so press/release and repeated callbacks share their sound */
constinit static u32 controller_clicks[2048]{};

using ControllerInputFn = void (*)(void *, int, int);
using TouchInputFn = void (*)(void *, int, int, int);
using ButtonInputFn = void (*)(void *, const UiShared *, int, int);

/* Containers can dispatch buttons directly, bypassing Screen_touchEvent, the native button plays the down sound and
   its ButtonOwner plays the release sound */
static void dispatch_button(NuMC3DS_Hook *hook, void *screen, const UiShared *button, int x, int y, int down) {
    int *parent = active_click;
    void *object = button ? button->object : nullptr;
    int clicked = object == pressed_button ? button_clicked : 0;
    if (parent && *parent) {
        clicked = 1;
    }
    active_click = &clicked;
    if (!inventory_session_button(screen, button, x, y, down)) {
        (reinterpret_cast<ButtonInputFn>(hook->trampoline))(screen, button, x, y);
    }
    /* only the button in Screen's dragged-button slot gets the next release callback */
    if (down && object && (static_cast<UiScreenView *>(screen))->dragging.object == object) {
        pressed_button = object;
        button_clicked = clicked;
    } else if (object == pressed_button) {
        button_clicked = clicked;
    }
    if (parent && clicked) {
        *parent = 1;
    }
    active_click = parent;
    if (!down && object == pressed_button) {
        pressed_button = nullptr;
    }
}

static void on_button_down(void *screen, const UiShared *button, int x, int y) {
    dispatch_button(&button_down_hook, screen, button, x, y, 1);
}

static void on_button_up(void *screen, const UiShared *button, int x, int y) {
    dispatch_button(&button_up_hook, screen, button, x, y, 0);
}

static void on_screen_init(void *screen, int width, int height) {
    /* setup selects the initial grid child through the same sounding setter
       used by navigation, deferred screens otherwise add a second click after
       the activation gesture has finished (e.g. Main Menu -> Play) */
    initializing_screens++;
    (reinterpret_cast<void (*)(void *, int, int)>(screen_init_hook.trampoline))(screen, width, height);
    inventory_session_screen_ready(screen);
    initializing_screens--;
}

static void on_grid_select(void *screen, int selection) {
    int silent = selection < 0 || (!active_click && (static_cast<UiGridScreenView *>(screen))->selected_child < 0);
    /* initial focus and clearing focus are silent, native analog navigation
       can select a grid child outside the button callbacks too */
    initializing_screens += silent;
    (reinterpret_cast<void (*)(void *, int)>(grid_select_hook.trampoline))(screen, selection);
    initializing_screens -= silent;
}

static void on_schedule_pop(void *game, int count) {
    inventory_session_before_pop(game, count);
    if (game && count > 0 && active_click && !*active_click && !initializing_screens) {
        ui_seam_play_click_sound(game);
    }
    (reinterpret_cast<void (*)(void *, int)>(pop_hook.trampoline))(game, count);
}

static u32 on_controller_axis(void *client, void *axes, int source) {
    int clicked = 0;
    int *parent = active_click;
    if (!parent) {
        active_click = &clicked;
    }
    u32 result =
        (reinterpret_cast<u32 (*)(void *, void *, int)>(controller_axis_hook.trampoline))(client, axes, source);
    active_click = parent;
    return result;
}

static void on_key_repeat(void *screen, int source, int direction) {
    int clicked = 0;
    int *parent = active_click;
    if (!parent) {
        active_click = &clicked;
    }
    if (!inventory_session_owns_direction(screen, source)) {
        (reinterpret_cast<ControllerInputFn>(key_repeat_hook.trampoline))(screen, source, direction);
        inventory_session_refresh(screen);
    }
    active_click = parent;
}

[[gnu::pcs("aapcs-vfp")]] static void on_play_sound(void *game, u32 sound, float volume, float pitch) {
    if (sound == SEAM_UiButtonClickSoundHash && (initializing_screens || inventory_slots_updating_focus())) {
        return;
    }
    if (sound == SEAM_UiButtonClickSoundHash && active_click) {
        if (*active_click) {
            return;
        }
        *active_click = 1;
    }
    (reinterpret_cast<GamePlaySoundFn2>(sound_hook.trampoline))(game, keyboard_sound_event(sound), volume, pitch);
}

static void dispatch_controller(NuMC3DS_Hook *hook, void *client, int binding, int source, int pressed) {
    int clicked = 0;
    int *parent = active_click;
    u32 *word = nullptr;
    u32 mask = 0;
    if (static_cast<u16>(binding) != 0xFFFFu) {
        unsigned word_index = static_cast<u16>(binding) / 32;
        unsigned bit_index = static_cast<u16>(binding) % 32;
        word = &controller_clicks[word_index];
        mask = 1u << bit_index;
        /* Repeated down callbacks belong to the held gesture, reset its
           sound ownership only after the release callback has completed */
        clicked = (*word & mask) != 0;
    }
    if (!parent) {
        active_click = &clicked;
    }
    if (!inventory_session_controller(client, binding, source, pressed)) {
        (reinterpret_cast<ControllerInputFn>(hook->trampoline))(client, binding, source);
        inventory_session_refresh((reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreen))(client),
                                  pressed ? binding : -1);
    }
    if (word && *active_click) {
        *word |= mask;
    }
    if (word && !pressed) {
        *word &= ~mask;
    }
    active_click = parent;
}

static void on_controller_down(void *client, int binding, int source) {
    dispatch_controller(&controller_down_hook, client, binding, source, 1);
}

static void on_controller_up(void *client, int binding, int source) {
    dispatch_controller(&controller_up_hook, client, binding, source, 0);
}

static void on_touch(void *screen, int x, int y, int pressed) {
    int *parent = active_click;
    if (pressed && !parent && !touch_down) {
        touch_clicked = 0;
        pressed_button = nullptr;
        inventory_session_touch_begin(screen, x, y);
    }
    if (!parent) {
        touch_down = pressed != 0;
        active_click = &touch_clicked;
    }
    (reinterpret_cast<TouchInputFn>(touch_hook.trampoline))(screen, x, y, pressed);
    active_click = parent;
}

int ui_click_sound_install_hooks() {
    /* capture controller and touch input before virtual screen dispatch so
       nested callbacks share one click-sound decision per input event */
    int result = hook_install_pair(&controller_down_hook, SEAM_ClientInput_menuButtonDown, on_controller_down,
                                   0xE92D4070u, 0xE1A04002u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&controller_up_hook, SEAM_ClientInput_menuButtonUp, on_controller_up, 0xE92D4070u,
                               0xE1A04002u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&touch_hook, SEAM_Screen_dispatchTouch, on_touch, 0xE92D41F0u, 0xE1A05002u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&button_down_hook, SEAM_Screen_handleButtonDown, on_button_down, 0xE92D41F0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&button_up_hook, SEAM_Screen_handleButtonRelease, on_button_up, 0xE92D41F0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&screen_init_hook, SEAM_Screen_init, on_screen_init, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&grid_select_hook, SEAM_ScrollGuiElementsScreen_setSelected, on_grid_select, 0xE92D4070u,
                               0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&key_repeat_hook, SEAM_Screen_onKeyRepeat, on_key_repeat, 0xE92D4010u, 0xE3510001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&controller_axis_hook, SEAM_ClientInput_menuControllerAxis, on_controller_axis,
                               0xE92D4070u, 0xE1A06002u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&pop_hook, SEAM_MinecraftGame_schedulePopScreen, on_schedule_pop, 0xE590006Cu, 0xE1A00000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&sound_hook, SEAM_MinecraftGame_playSound, reinterpret_cast<void *>(on_play_sound),
                             0xE59000DCu, 0xE5902000u);
}
