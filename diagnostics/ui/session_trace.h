#ifndef NUMC3DS_DIAGNOSTIC_UI_SESSION_TRACE_H
#define NUMC3DS_DIAGNOSTIC_UI_SESSION_TRACE_H

#include "../network_debug.h"

void diagnostic_world_settings_text_world_name_completed(u32 saved, u32 bytes);
void diagnostic_chat_session_lifecycle_leave_game(u32 game, u32 exit_session, u32 caller);
void diagnostic_native_text_keyboard_native_import_failed(u32 field, u32 bytes, u32 limit);
void diagnostic_keyboard_dictionary_loaded(u32 language, int ready, u32 bytes);

enum { KEYBOARD_HISTORY_LEARN = 1, KEYBOARD_HISTORY_SAVE = 2 };
void diagnostic_keyboard_history_failed(u32 language, u32 operation);

#endif
