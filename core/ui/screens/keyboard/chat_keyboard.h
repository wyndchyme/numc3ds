#ifndef NUMC3DS_CHAT_KEYBOARD_H
#define NUMC3DS_CHAT_KEYBOARD_H
void chat_keyboard_learning_tick();
#include "keyboard_ui.h"
int chat_keyboard_open(void *, const char *, unsigned, unsigned, UiKeyboardAction);
int chat_keyboard_active();
int chat_keyboard_owned_by(void *);
void chat_keyboard_reset();
void chat_keyboard_cancel();
void chat_keyboard_set_text(const char *);
void chat_keyboard_set_command_access(int allowed);
void chat_keyboard_import();
void chat_keyboard_invalidate();
void chat_keyboard_refresh();
int chat_keyboard_cursor_visible();
#endif
