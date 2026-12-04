#include "ui_heap.h"
#include "../screens/chat/chat_ui.h"
#include "ui_screen_vtables.h"

#include "internal.h"
#include "seams.h"
#include "state.h"
#include "ui_native_vtable.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"
#include "../../game_views.h"

/* Screen has a primary vtable at +0x00 and a ButtonOwner interface vtable at
   +0x0C, clone both with their RTTI prefixes so native casts keep working */
enum {
    SCREEN_PRIMARY_VTABLE_PREFIX_BYTES = 8,
    SCREEN_PRIMARY_VTABLE_BYTES = 0x1A0,
    SCREEN_OWNER_VTABLE_PREFIX_BYTES = 8,
    SCREEN_OWNER_VTABLE_BYTES = 0x98,
    SCREEN_ALLOC_SIZE = 0x90,
};

enum ButtonOwnerVtableIndex { BUTTON_OWNER_VTBL_BUTTON_PRESSED = 2 };

struct UiScreenVtables {
    UiNativeVtable primary;
    UiNativeVtable owner;
};

static void default_owner_press(void *owner, void *button) {
    void *screen = static_cast<u8 *>(owner) - SCREEN_BUTTON_OWNER_OFFSET;
    void (**vtable)(void *, void *) = *reinterpret_cast<void (***)(void *, void *)>(screen);
    if (vtable && vtable[SCREEN_VTBL_BUTTON_PRESSED]) {
        vtable[SCREEN_VTBL_BUTTON_PRESSED](screen, button);
    }
}

static void default_noop(void *) {
}

static int default_on_back(void *screen, int reason) {
    if (reason == 0) {
        ui_play_button_sound(screen);
    }
    ui_screen_close(screen);
    return 1;
}

static void default_mapped(void *screen, int button, int event) {
    (reinterpret_cast<void (*)(void *, int, int)>(SEAM_Screen_handleMappedButton))(screen, button, event);
}

static void default_move(void *screen, int, int direction) {
    ui_screen_navigate(screen, direction);
}

static void default_next(void *screen) {
    ui_screen_navigate(screen, UI_NAV_RIGHT);
}

static void default_previous(void *screen) {
    ui_screen_navigate(screen, UI_NAV_LEFT);
}

void *ui_screen_vtables_create(void *screen, void *owner_press) {
    if (!screen || !owner_press) {
        return nullptr;
    }

    void *primary = *static_cast<void **>(screen);
    void *owner = *reinterpret_cast<void **>(static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET);
    if (!primary || !owner) {
        return nullptr;
    }

    UiScreenVtables *vtables;
    vtables = static_cast<UiScreenVtables *>(ui_heap_alloc(sizeof(*vtables)));
    if (!vtables) {
        return nullptr;
    }
    zero(vtables, sizeof(*vtables));

    if (!ui_native_vtable_clone(&vtables->primary, primary, SCREEN_PRIMARY_VTABLE_BYTES,
                                SCREEN_PRIMARY_VTABLE_PREFIX_BYTES) ||
        !ui_native_vtable_clone(&vtables->owner, owner, SCREEN_OWNER_VTABLE_BYTES, SCREEN_OWNER_VTABLE_PREFIX_BYTES) ||
        !ui_native_vtable_patch(&vtables->owner, BUTTON_OWNER_VTBL_BUTTON_PRESSED, owner_press, nullptr)) {
        ui_native_vtable_destroy(&vtables->primary);
        ui_native_vtable_destroy(&vtables->owner);
        ui_heap_free(vtables);
        return nullptr;
    }

    return vtables;
}

void ui_screen_vtables_destroy(void *vtables) {
    UiScreenVtables *screen_vtables = static_cast<UiScreenVtables *>(vtables);
    if (!screen_vtables) {
        return;
    }
    ui_native_vtable_destroy(&screen_vtables->primary);
    ui_native_vtable_destroy(&screen_vtables->owner);
    ui_heap_free(screen_vtables);
}

void ui_screen_vtables_apply(void *screen, void *vtables) {
    UiScreenVtables *screen_vtables = static_cast<UiScreenVtables *>(vtables);

    if (!screen || !vtables) {
        return;
    }
    ui_native_vtable_apply(screen, 0, &screen_vtables->primary);
    ui_native_vtable_apply(screen, SCREEN_BUTTON_OWNER_OFFSET, &screen_vtables->owner);
}

void ui_screen_close(void *screen) {
    void *game = ui_screen_game(screen);
    if (game) {
        (reinterpret_cast<MinecraftGameSchedulePopScreenFn>(SEAM_MinecraftGame_schedulePopScreen))(game, 1);
    }
}

int ui_custom_screen_push(void *game, void *client, void **vtable_cache, const UiCustomScreenHooks *hooks,
                          UiShared *held) {
    if (!game) {
        game = chat_ui_session_game() ? chat_ui_session_game() : s->host.minecraft_game;
        if (!game) {
            return 0;
        }
    }

    if (!client) {
        void **clients = (static_cast<MinecraftGameView *>(game))->clients_begin;
        client = clients ? *clients : nullptr;
    }

    if (held && held->object && held->control) {
        (reinterpret_cast<MinecraftGamePushScreenFn>(SEAM_MinecraftGame_pushScreen))(
            game, reinterpret_cast<Shared *>(held), 0);
        return 1;
    }

    if (!client || !vtable_cache || !hooks) {
        return 0;
    }

    void *memory = ui_seam_heap_alloc(SCREEN_ALLOC_SIZE);
    if (!memory) {
        return 0;
    }

    void *screen = (reinterpret_cast<ScreenCtorFn>(SEAM_Screen_ctor))(memory, game, client);
    if (!screen) {
        ui_heap_free(memory);
        return 0;
    }

    if (hooks->created) {
        hooks->created(screen);
    }

    if (!*vtable_cache) {
        void *owner_press = reinterpret_cast<void *>(hooks->owner_press ? hooks->owner_press : default_owner_press);
        UiScreenVtables *vtables = static_cast<UiScreenVtables *>(ui_screen_vtables_create(screen, owner_press));
        if (!vtables) {
            release_obj(screen);
            return 0;
        }

        u32 *primary_vtable = static_cast<u32 *>(vtables->primary.entries);
        primary_vtable[SCREEN_VTBL_CLOSED] =
            hooks->closed ? reinterpret_cast<u32>(hooks->closed) : reinterpret_cast<u32>(default_noop);
        primary_vtable[SCREEN_VTBL_ON_BACK] =
            hooks->on_back ? reinterpret_cast<u32>(hooks->on_back) : reinterpret_cast<u32>(default_on_back);
        primary_vtable[SCREEN_VTBL_RENDER] = reinterpret_cast<u32>(hooks->render);
        primary_vtable[SCREEN_VTBL_SETUP] = reinterpret_cast<u32>(hooks->setup);
        primary_vtable[SCREEN_VTBL_HANDLE_MAPPED] =
            hooks->mapped ? reinterpret_cast<u32>(hooks->mapped) : reinterpret_cast<u32>(default_mapped);
        if (hooks->mapped_down) {
            primary_vtable[SCREEN_VTBL_HANDLE_MAPPED_DOWN] = reinterpret_cast<u32>(hooks->mapped_down);
        }
        primary_vtable[SCREEN_VTBL_BUTTON_PRESSED] = reinterpret_cast<u32>(hooks->press);
        primary_vtable[SCREEN_VTBL_POINTER_RELEASE] = reinterpret_cast<u32>(default_noop);
        if (hooks->touch_down) {
            primary_vtable[SCREEN_VTBL_TOUCH_DOWN] = reinterpret_cast<u32>(hooks->touch_down);
        }
        if (hooks->touch_release) {
            primary_vtable[SCREEN_VTBL_TOUCH_RELEASE] = reinterpret_cast<u32>(hooks->touch_release);
        }
        primary_vtable[SCREEN_VTBL_NAVIGATE_DIR1] =
            hooks->move ? reinterpret_cast<u32>(hooks->move) : reinterpret_cast<u32>(default_move);
        primary_vtable[SCREEN_VTBL_NAVIGATE_DIR2] =
            hooks->move ? reinterpret_cast<u32>(hooks->move) : reinterpret_cast<u32>(default_move);
        primary_vtable[SCREEN_VTBL_NAVIGATE_NEXT] =
            hooks->next ? reinterpret_cast<u32>(hooks->next) : reinterpret_cast<u32>(default_next);
        primary_vtable[SCREEN_VTBL_NAVIGATE_PREV] =
            hooks->previous ? reinterpret_cast<u32>(hooks->previous) : reinterpret_cast<u32>(default_previous);
        primary_vtable[SCREEN_VTBL_TICK] = reinterpret_cast<u32>(default_noop);

        *vtable_cache = vtables;
    }

    ui_screen_vtables_apply(screen, *vtable_cache);

    if (held) {
        if (!ui_shared_from_object(screen, held)) {
            return 0;
        }
        (reinterpret_cast<MinecraftGamePushScreenFn>(SEAM_MinecraftGame_pushScreen))(
            game, reinterpret_cast<Shared *>(held), 0);
    } else {
        UiShared temp = {nullptr, nullptr};
        if (!ui_shared_from_object(screen, &temp)) {
            return 0;
        }
        (reinterpret_cast<MinecraftGamePushScreenFn>(SEAM_MinecraftGame_pushScreen))(
            game, reinterpret_cast<Shared *>(&temp), 0);
        ui_shared_release(&temp);
    }

    return 1;
}
