#ifndef NUMC3DS_KEYBOARD_UI_H
#define NUMC3DS_KEYBOARD_UI_H
#include "keyboard_state.h"
enum {
    UI_KEYBOARD_ALLOW_TAB = 1,
    UI_KEYBOARD_ALLOW_COMMAND = 2,
    UI_KEYBOARD_CHAT = 4,
    UI_KEYBOARD_EXTERNAL_TEXT = 8,
    UI_KEYBOARD_DICTIONARY_OFF = 16,
    UI_KEYBOARD_CHARACTER_LIMIT = 64,
    UI_KEYBOARD_FULL_TEXT_DISPLAY = 128,
    UI_KEYBOARD_ENTER_SUBMITS = 256
};
enum {
    UI_KEYBOARD_CHANGED,
    UI_KEYBOARD_TAB,
    UI_KEYBOARD_COMMAND,
    UI_KEYBOARD_UP,
    UI_KEYBOARD_DOWN,
    UI_KEYBOARD_PAGE_PREV,
    UI_KEYBOARD_PAGE_NEXT,
    UI_KEYBOARD_SUBMIT,
    UI_KEYBOARD_CANCEL,
    UI_KEYBOARD_DRAW
};
using UiKeyboardAction = void (*)(void *screen, int action);
UiKeyboardState *ui_keyboard_session();
const UiKeyboardState &ui_keyboard_state();
int ui_keyboard_active();
int ui_keyboard_open(void *owner, const char *initial, unsigned limit, unsigned flags, UiKeyboardAction callback);
int ui_keyboard_owned_by(void *owner);
int ui_keyboard_cursor_visible();
void ui_keyboard_set_text(const char *text);
void ui_keyboard_set_cursor(unsigned byte_offset);
void ui_keyboard_reset();
void ui_keyboard_cancel();
void ui_keyboard_invalidate_resources();
void ui_keyboard_refresh_resources();
#endif
