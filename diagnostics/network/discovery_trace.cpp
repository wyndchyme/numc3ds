#include "discovery_trace.h"

void diagnostic_discovery_ui_screen_open(u32 saved) {
    if (net_log_open(NET_LOG_INFO, "online", "screen_open")) {
        net_log_dec("saved", saved);
        net_log_close();
    }
}

void diagnostic_discovery_ui_access_wait(s32 state, u32 error) {
    if (net_log_open(NET_LOG_INFO, "online", "access_wait")) {
        net_log_signed("state", state);
        net_log_hex("error", error);
        net_log_close();
    }
}

void diagnostic_discovery_ui_services_started(s32 result, u32 saved) {
    if (net_log_open(NET_LOG_INFO, "online", "services_started")) {
        net_log_signed("result", result);
        net_log_dec("saved", saved);
        net_log_close();
    }
}

void diagnostic_discovery_ui_access_lost(u32 error) {
    if (net_log_open(NET_LOG_INFO, "online", "access_lost")) {
        net_log_hex("error", error);
        net_log_close();
    }
}

void diagnostic_discovery_ui_access_ready() {
    if (net_log_open(NET_LOG_INFO, "online", "access_ready")) {
        net_log_close();
    }
}

void diagnostic_discovery_ui_update_failed(s32 result) {
    if (net_log_open(NET_LOG_INFO, "locator", "update_failed")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_discovery_ui_list_changed(u32 count) {
    if (net_log_open(NET_LOG_INFO, "locator", "list_changed")) {
        net_log_dec("count", count);
        net_log_close();
    }
}

void diagnostic_discovery_ui_row_selected(s32 id, int connection) {
    if (net_log_open(NET_LOG_INFO, "online", "row_selected")) {
        net_log_signed("id", id);
        net_log_flag("connection", connection);
        net_log_close();
    }
}

void diagnostic_discovery_ui_selection_failed(s32 id) {
    if (net_log_open(NET_LOG_INFO, "online", "selection_failed")) {
        net_log_signed("id", id);
        net_log_close();
    }
}

void diagnostic_discovery_ui_screen_close() {
    if (net_log_open(NET_LOG_INFO, "online", "screen_close")) {
        net_log_close();
    }
}

void diagnostic_ip_announcement_pong_failed(s32 result) {
    if (net_log_open(NET_LOG_INFO, "host", "pong_failed")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_server_locator_server_found(u32 count, const char *name, const char *world, u32 protocol, u32 players,
                                            int saved) {
    if (net_log_open(NET_LOG_INFO, "locator", "server_found")) {
        net_log_dec("count", count);
        net_log_text("name", name);
        net_log_text("world", world);
        net_log_dec("protocol", protocol);
        net_log_dec("players", players);
        net_log_flag("saved", saved);
        net_log_close();
    }
}

void diagnostic_server_locator_activate(u32 port4, s32 ipv4, u32 port6, s32 ipv6) {
    if (net_log_open(NET_LOG_INFO, "locator", "activate")) {
        net_log_dec("port4", port4);
        net_log_signed("ipv4", ipv4);
        net_log_dec("port6", port6);
        net_log_signed("ipv6", ipv6);
        net_log_close();
    }
}

void diagnostic_server_locator_find_started(s32 result, u32 saved) {
    if (net_log_open(NET_LOG_INFO, "locator", "find_started")) {
        net_log_signed("result", result);
        net_log_dec("saved", saved);
        net_log_close();
    }
}

void diagnostic_server_repository_loaded(u32 index, const char *name, const char *address, u32 port) {
    if (net_log_open(NET_LOG_INFO, "servers", "loaded")) {
        net_log_dec("index", index);
        net_log_text("name", name);
        net_log_text("address", address);
        net_log_dec("port", port);
        net_log_close();
    }
}

void diagnostic_server_repository_load_begin() {
    if (net_log_open(NET_LOG_INFO, "servers", "load_begin")) {
        net_log_close();
    }
}

void diagnostic_server_repository_load_empty() {
    if (net_log_open(NET_LOG_INFO, "servers", "load_empty")) {
        net_log_close();
    }
}

void diagnostic_server_repository_load_failed(s32 size) {
    if (net_log_open(NET_LOG_INFO, "servers", "load_failed")) {
        net_log_signed("size", size);
        net_log_close();
    }
}

void diagnostic_server_repository_read_failed(u32 expected, u32 read) {
    if (net_log_open(NET_LOG_INFO, "servers", "read_failed")) {
        net_log_dec("expected", expected);
        net_log_dec("read", read);
        net_log_close();
    }
}

void diagnostic_server_repository_load_done(u32 count, u32 rejected, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "servers", "load_done")) {
        net_log_dec("count", count);
        net_log_dec("rejected", rejected);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}
