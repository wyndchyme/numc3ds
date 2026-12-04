#include "keyboard_ui.h"
#include "chat_keyboard_internal.h"
#include "internal.h"
#include "ui_runtime.h"
#include "../../../../shared/keyboard/keyboard_editor.h"

UiKeyboardState *ui_keyboard_session() {
    return chat_keyboard ? &chat_keyboard->state : nullptr;
}

const UiKeyboardState &ui_keyboard_state() {
    static constexpr UiKeyboardState inactive{};
    return chat_keyboard ? chat_keyboard->state : inactive;
}

int ui_keyboard_active() {
    return chat_keyboard && chat_keyboard->state.active;
}

int ui_keyboard_open(void *owner, const char *initial, unsigned limit, unsigned flags, UiKeyboardAction callback) {
    if (!(flags & UI_KEYBOARD_CHAT)) {
        flags &= ~(UI_KEYBOARD_ALLOW_TAB | UI_KEYBOARD_ALLOW_COMMAND);
    }
    if (ui_keyboard_active() || !limit || limit > KEYBOARD_EDITOR_CAPACITY || !callback) {
        return 0;
    }
    ui_keyboard_reset();
    int opened = chat_keyboard_open(owner, initial, limit, flags, callback);
    if (opened) {
        ui_play_button_sound(owner);
    }
    return opened;
}

void ui_keyboard_set_text(const char *text) {
    chat_keyboard_set_text(text);
}

void ui_keyboard_set_cursor(unsigned byte_offset) {
    if (!ui_keyboard_active() || !chat_keyboard->state.text) {
        return;
    }
    unsigned cursor = byte_offset < chat_keyboard->state.length ? byte_offset : chat_keyboard->state.length;
    while (cursor && (static_cast<u8>(chat_keyboard->state.text[cursor]) & 0xC0) == 0x80) {
        cursor--;
    }
    chat_keyboard->state.cursor = cursor;
    chat_keyboard_import();
}

void ui_keyboard_reset() {
    chat_keyboard_reset();
}

void ui_keyboard_invalidate_resources() {
    chat_keyboard_invalidate();
}

void ui_keyboard_refresh_resources() {
    chat_keyboard_refresh();
}

void ui_keyboard_cancel() {
    chat_keyboard_cancel();
}

int ui_keyboard_owned_by(void *owner) {
    return chat_keyboard_owned_by(owner);
}

int ui_keyboard_cursor_visible() {
    return chat_keyboard_cursor_visible();
}
