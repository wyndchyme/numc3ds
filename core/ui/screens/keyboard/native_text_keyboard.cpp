#include "ui/framework/ui_types.h"
#include "ui_heap.h"
#include "ui_screen_vtables.h"
#include "../../../../diagnostics/ui/session_trace.h"
#include "../../vanilla/world_settings_ui.h"
#include "native_text_keyboard.h"
#include "keyboard_ui.h"
#include "internal.h"
#include "ui_widgets.h"
#include "ui_seam_bridge.h"
#include "hook_manager.h"
#include "network_debug.h"
#include "../../../../shared/keyboard/keyboard_editor.h"
#include "../../vanilla/world_settings_text.h"

enum {
    TEXT_INPUT_LISTENER_VTBL_UPDATED = 2,
};

constinit static NuMC3DS_Hook begin_edit{};
constinit static void *owner{}, *text_control{};
constinit static UiShared *owner_field{};

static void text_action(void *, int action) {
    if (!owner || !owner_field || !owner_field->control || owner_field->object != text_control) {
        return;
    }
    if (action == UI_KEYBOARD_DRAW) {
        void **vtable = *static_cast<void ***>(owner);
        (reinterpret_cast<void (*)(void *, int, int, int, float)>(vtable[SCREEN_VTBL_RENDER]))(owner, -1, -1,
                                                                                               UI_SCREEN_TOP, 0.f);
    } else if (action == UI_KEYBOARD_SUBMIT || action == UI_KEYBOARD_CANCEL) {
        void *control = text_control;
        void *completed_owner = owner;
        owner = text_control = nullptr;
        owner_field = nullptr;
        if (action == UI_KEYBOARD_SUBMIT) {
            u32 value = 0;
            ui_seam_string_init(&value, ui_keyboard_state().text);
            ui_seam_string_assign(reinterpret_cast<u8 *>(&(static_cast<UiTextInputView *>(control))->text), &value);
            /* native text-control completion passes its field ID and a string reference */
            void *listener = (static_cast<UiTextInputView *>(control))->listener;
            if (listener) {
                void **vtable = *static_cast<void ***>(listener);
                (reinterpret_cast<void (*)(void *, int, const u32 *)>(vtable[TEXT_INPUT_LISTENER_VTBL_UPDATED]))(
                    listener, (static_cast<UiTextInputView *>(control))->id, &value);
            }
            world_settings_text_completed(completed_owner, control);
            ui_seam_string_destroy(&value);
        }
    }
}

static void begin_text(void *control, void *game) {
    void *screen = game ? (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getScreen))(game) : nullptr;
    UiShared *field = nullptr;
    unsigned flags = UI_KEYBOARD_CHARACTER_LIMIT;
    if (screen && screen == world_settings_current_screen()) {
        UiWorldSettingsScreenView *world = static_cast<UiWorldSettingsScreenView *>(screen);
        if (world->seed.control && world->seed.object == control) {
            field = &world->seed;
            flags |= UI_KEYBOARD_DICTIONARY_OFF;
        } else if (world->world_name.control && world->world_name.object == control) {
            field = &world->world_name;
        }
    } else if (screen && *static_cast<u32 *>(screen) == SEAM_NewAnvilScreen_vtable) {
        UiShared *name = &(static_cast<UiAnvilScreenView *>(screen))->name;
        if (name->control && name->object == control) {
            field = name;
        }
    }
    if (!field || game != ui_screen_game(screen)) {
        (reinterpret_cast<void (*)(void *, void *)>(begin_edit.trampoline))(control, game);
        return;
    }
    if (!(static_cast<UiElementView *>(control))->active || ui_keyboard_active()) {
        return;
    }
    const char *native_text = reinterpret_cast<const char *>((static_cast<UiTextInputView *>(control))->text);
    unsigned bytes = native_text ? *reinterpret_cast<const unsigned *>(native_text - 4) : 0;
    if (bytes > KEYBOARD_EDITOR_CAPACITY) {
        return;
    }
    char *initial = static_cast<char *>(ui_heap_alloc(bytes + 1));
    if (!initial) {
        return;
    }
    if (bytes) {
        cp(initial, native_text, bytes);
    }
    initial[bytes] = 0;
    unsigned limit = (static_cast<UiTextInputView *>(control))->limit;
    if (flags & UI_KEYBOARD_DICTIONARY_OFF) {
        /* MCPE 1.1.5 level_seed_selector inherits the 30-character text-edit limit */
        limit = 30;
        (static_cast<UiTextInputView *>(control))->limit = limit;
    }
    owner = screen;
    owner_field = field;
    text_control = control;
    int opened = ui_keyboard_open(screen, initial, limit, flags, text_action);
    ui_heap_free(initial);
    if (!opened) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_native_text_keyboard_native_import_failed(
                                                static_cast<UiTextInputView *>(control)->id, bytes, limit));
        owner = text_control = nullptr;
        owner_field = nullptr;
    }
}

int native_text_keyboard_install() {
    return hook_install_pair(&begin_edit, SEAM_TextInputControl_beginEdit, begin_text, 0xE92D47F0u, 0xE1A04000u);
}
