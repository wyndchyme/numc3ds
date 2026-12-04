#include "pause_players.h"
#include "ui/screens/player_list/player_list_screen.h"
#include "ui_localize.h"
#include "ui_native_vtable.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "state.h"
#include "network/session/ip_host_service.h"

enum {
    PAUSE_PLAYERS_ID = 0x3FA,
    PAUSE_OPTIONS_ID = 0x2F0,
    PAUSE_VTABLE_PREFIX_BYTES = 8,
    PAUSE_PRIMARY_VTABLE_BYTES = 0x1A8,
    PAUSE_OWNER_VTABLE_BYTES = 0x0C,
    PAUSE_BUTTON_PRESSED_SLOT = 0x164 / 4,
    PAUSE_OWNER_BUTTON_PRESSED_SLOT = 2
};

constinit static NuMC3DS_Hook setup_hook{};
constinit static UiNativeVtable primary_vtable{};
constinit static UiNativeVtable owner_vtable{};

static void pause_press(void *screen, void *button) {
    if (button && ui_button_id(button) == PAUSE_PLAYERS_ID) {
        ui_play_button_sound(screen);
        player_list_screen_show(screen);
        return;
    }
    (reinterpret_cast<void (*)(void *, void *)>(SEAM_PauseScreen_buttonPressed))(screen, button);
}

static void pause_owner_press(void *owner, void *button) {
    pause_press(static_cast<u8 *>(owner) - SCREEN_BUTTON_OWNER_OFFSET, button);
}

static int prepare_pause_vtables(void *screen) {
    if (primary_vtable.entries && owner_vtable.entries) {
        return 1;
    }

    void *primary_source = *static_cast<void **>(screen);
    void *owner_source = *reinterpret_cast<void **>(static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET);
    if (!ui_native_vtable_clone(&primary_vtable, primary_source, PAUSE_PRIMARY_VTABLE_BYTES,
                                PAUSE_VTABLE_PREFIX_BYTES) ||
        !ui_native_vtable_clone(&owner_vtable, owner_source, PAUSE_OWNER_VTABLE_BYTES, PAUSE_VTABLE_PREFIX_BYTES) ||
        !ui_native_vtable_patch(&primary_vtable, PAUSE_BUTTON_PRESSED_SLOT, reinterpret_cast<void *>(pause_press),
                                nullptr) ||
        !ui_native_vtable_patch(&owner_vtable, PAUSE_OWNER_BUTTON_PRESSED_SLOT,
                                reinterpret_cast<void *>(pause_owner_press), nullptr)) {
        ui_native_vtable_destroy(&primary_vtable);
        ui_native_vtable_destroy(&owner_vtable);
        return 0;
    }
    return 1;
}

static void resize_button(void *object, int y, int height) {
    UiButtonView *button = static_cast<UiButtonView *>(object);
    void *layers[3] = {button->normal_background, button->pressed_background, button->inactive_background};
    button->element.y = y;
    button->element.height = height;
    for (unsigned index = 0; index < 3; index++) {
        if (layers[index]) {
            (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(
                layers[index], static_cast<float>(button->element.width), static_cast<float>(height));
        }
    }
}

static void after_pause_setup(void *screen) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);

    (reinterpret_cast<void (*)(void *)>(setup_hook.trampoline))(screen);
    void *client = ui_screen_client(screen);
    void *level = client ? (reinterpret_cast<GetLevel>(SEAM_ClientInstance_getLevel))(client) : nullptr;
    int remote_world = level && (reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide))(level);
    if (!remote_world && !ip_host_service_is_host()) {
        return;
    }
    u32 label = 0;
    if (!ui_localized_string("menu.players", "menu.players", &label)) {
        return;
    }
    (reinterpret_cast<void (*)(void *, int, const u32 *, int, int)>(SEAM_PauseScreen_addButton))(
        screen, PAUSE_PLAYERS_ID, &label, 50, 36);
    ui_seam_string_destroy(&label);
    void *players = nullptr;
    for (UiShared *entry = view->buttons.begin; entry < view->buttons.end; entry++) {
        if (ui_button_id(entry->object) == PAUSE_PLAYERS_ID) {
            players = entry->object;
            break;
        }
    }
    if (!players) {
        return;
    }
    (static_cast<UiButtonView *>(players))->owner = ui_screen_button_owner(screen);
    ui_element_set_screen(players, UI_SCREEN_BOTTOM);
    /* the stock helper registers it in both pause navigation vectors */
    for (UiShared *entry = view->tabs.begin; entry < view->tabs.end; entry++) {
        if (ui_button_id(entry->object) == PAUSE_OPTIONS_ID) {
            UiShared added = view->tabs.end[-1];
            for (UiShared *move = view->tabs.end - 1; move > entry + 1; move--) {
                *move = move[-1];
            }
            entry[1] = added;
            break;
        }
    }
    unsigned int count = static_cast<unsigned>(view->buttons.end - view->buttons.begin);
    int row_height = (192 - (static_cast<int>(count) - 1) * 3) / static_cast<int>(count);
    if (row_height > 29) {
        row_height = 29;
    }
    int y = 36 + (192 - (static_cast<int>(count) * row_height + (static_cast<int>(count) - 1) * 3)) / 2;
    for (UiShared *entry = view->buttons.begin; entry < view->buttons.end; entry++) {
        if (entry->object == players) {
            continue;
        }
        resize_button(entry->object, y, row_height);
        y += row_height + 3;
        if (ui_button_id(entry->object) == PAUSE_OPTIONS_ID) {
            resize_button(players, y, row_height);
            y += row_height + 3;
        }
    }

    /* PauseScreen has two more primary slots than base Screen, its layout lives here, and cloning and bounds checks
       stay in the shared helper */
    if (!prepare_pause_vtables(screen)) {
        return;
    }
    ui_native_vtable_apply(screen, 0, &primary_vtable);
    ui_native_vtable_apply(screen, SCREEN_BUTTON_OWNER_OFFSET, &owner_vtable);
}

int pause_players_install() {
    setup_hook.target = SEAM_PauseScreen_setupComponents;
    setup_hook.replacement = reinterpret_cast<u32>(after_pause_setup);
    setup_hook.expected[0] = 0xE92D47F0u;
    setup_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&setup_hook);
}
