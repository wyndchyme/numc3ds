#include "session_trace.h"

void diagnostic_keyboard_dictionary_loaded(u32 language, int ready, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "keyboard", "dictionary_loaded")) {
        net_log_dec("language", language);
        net_log_dec("ready", ready > 0);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}

void diagnostic_world_settings_text_world_name_completed(u32 saved, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "keyboard", "world_name_completed")) {
        net_log_dec("saved", saved);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}

void diagnostic_chat_session_lifecycle_leave_game(u32 game, u32 exit_session, u32 caller) {
    if (net_log_open(NET_LOG_INFO, "game", "leave_game")) {
        net_log_hex("game", game);
        net_log_dec("exit_session", exit_session);
        net_log_hex("caller", caller);
        net_log_close();
    }
}

void diagnostic_native_text_keyboard_native_import_failed(u32 field, u32 bytes, u32 limit) {
    if (net_log_open(NET_LOG_INFO, "keyboard", "native_import_failed")) {
        net_log_dec("field", field);
        net_log_dec("bytes", bytes);
        net_log_dec("limit", limit);
        net_log_close();
    }
}

void diagnostic_keyboard_history_failed(u32 language, u32 operation) {
    if (net_log_open(NET_LOG_INFO, "keyboard", "history_failed")) {
        net_log_dec("language", language);
        net_log_dec("operation", operation);
        net_log_close();
    }
}
