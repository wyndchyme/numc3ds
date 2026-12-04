#include "ui_input.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"

using ClientInputHandlerFn = void *(*)(void *);

int ui_input_binding(void *screen, const char *name) {
    return ui_client_input_binding(ui_screen_client(screen), name);
}

int ui_client_input_binding(void *client, const char *name) {
    if (!client) {
        return -1;
    }

    void *handler = (reinterpret_cast<ClientInputHandlerFn>(SEAM_ClientInstance_getClientInputHandler))(client);
    if (!handler) {
        return -1;
    }

    u32 key = 0;
    u32 scratch = 0;
    (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&key, name, &scratch);
    int binding = (reinterpret_cast<ClientInputLookupFn>(SEAM_ClientInputHandler_lookupBinding))(handler, &key);
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&key);

    return binding;
}

UiMenuBindings ui_resolve_input_bindings(void *screen) {
    UiMenuBindings menu_bindings{-1, -1, -1, -1, -1, -1};
    if (!screen) {
        return menu_bindings;
    }
    menu_bindings.up = ui_input_binding(screen, "button.menu_up");
    menu_bindings.down = ui_input_binding(screen, "button.menu_down");
    menu_bindings.left = ui_input_binding(screen, "button.menu_left");
    menu_bindings.right = ui_input_binding(screen, "button.menu_right");
    menu_bindings.ok = ui_input_binding(screen, "button.menu_ok");
    menu_bindings.cancel = ui_input_binding(screen, "button.menu_cancel");
    return menu_bindings;
}

int ui_input_navigation_direction(const UiMenuBindings &menu_bindings, int binding) {
    if (binding < 0) {
        return 0;
    }
    if (binding == menu_bindings.up) {
        return UI_NAV_UP;
    }
    if (binding == menu_bindings.down) {
        return UI_NAV_DOWN;
    }
    if (binding == menu_bindings.left) {
        return UI_NAV_LEFT;
    }
    if (binding == menu_bindings.right) {
        return UI_NAV_RIGHT;
    }
    return 0;
}
