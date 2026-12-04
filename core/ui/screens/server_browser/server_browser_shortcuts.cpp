#include "server_browser_shortcuts.h"
#include "server_browser_controls.h"
#include "ui_controller_tips.h"
#include "ui_input.h"
#include "ui_native_vtable.h"
#include "ui_screen_vtables.h"

namespace {
constexpr unsigned button_tips_slot = 103;
constinit UiNativeVtable vtable{};
constinit void *browser_screen{};
constinit const int *tab{};
constinit void (*dispatch_button)(void *, int){};
constinit int add_binding{-1};

template <typename Fn>
Fn original(unsigned slot) {
    return reinterpret_cast<Fn>(static_cast<const u32 *>(vtable.source_entries)[slot]);
}

bool is_add(void *screen, int button) {
    return screen == browser_screen && tab && *tab == 1 && button >= 0 && button == add_binding;
}

void mapped(void *screen, int button, int event) {
    if (is_add(screen, button)) {
        dispatch_button(screen, SERVER_BROWSER_ADD);
        return;
    }
    original<void (*)(void *, int, int)>(SCREEN_VTBL_HANDLE_MAPPED)(screen, button, event);
}

void mapped_down(void *screen, int button, int event) {
    if (!is_add(screen, button)) {
        original<void (*)(void *, int, int)>(SCREEN_VTBL_HANDLE_MAPPED_DOWN)(screen, button, event);
    }
}

void tips(void *screen, int select, int back) {
    if (screen == browser_screen && tab && *tab == 1 && add_binding >= 0) {
        const UiControllerTip prompts[] = {
            {UI_CONTROLLER_BUTTON_SELECT, "controller.buttonTip.select"},
            {2, "selectServer.add"},
            {UI_CONTROLLER_BUTTON_BACK, "gui.back"},
        };
        if (ui_controller_tips_render(screen, prompts, 3)) {
            return;
        }
    }
    original<void (*)(void *, int, int)>(button_tips_slot)(screen, select, back);
}
}  // namespace

void server_browser_shortcuts_attach(void *screen, const int *active_tab, void (*dispatch)(void *, int)) {
    if (!vtable.entries) {
        if (!ui_native_vtable_clone(&vtable, *static_cast<void **>(screen), 116 * sizeof(u32), 8)) {
            return;
        }
        ui_native_vtable_patch(&vtable, SCREEN_VTBL_HANDLE_MAPPED, reinterpret_cast<void *>(mapped), nullptr);
        ui_native_vtable_patch(&vtable, SCREEN_VTBL_HANDLE_MAPPED_DOWN, reinterpret_cast<void *>(mapped_down), nullptr);
        ui_native_vtable_patch(&vtable, button_tips_slot, reinterpret_cast<void *>(tips), nullptr);
    }
    browser_screen = screen;
    tab = active_tab;
    dispatch_button = dispatch;
    add_binding = ui_input_binding(screen, "button.controller_select");
    ui_native_vtable_apply(screen, 0, &vtable);
}

void server_browser_shortcuts_detach(void *screen) {
    if (screen == browser_screen) {
        browser_screen = nullptr;
        tab = nullptr;
        dispatch_button = nullptr;
    }
}
