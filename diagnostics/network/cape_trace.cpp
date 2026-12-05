#include "cape_trace.h"

void diagnostic_player_list_skin(const u8 *uuid, u32 bytes, int has_cape, int accepted) {
    if (net_log_open(NET_LOG_INFO, "skin", "player_list")) {
        net_log_bytes("uuid", uuid, 16);
        net_log_dec("bytes", bytes);
        net_log_flag("cape", has_cape);
        net_log_flag("accepted", accepted);
        net_log_close();
    }
}

void diagnostic_remote_skin_cape(const char *registered_name, const char *event) {
    if (net_log_open(NET_LOG_INFO, "skin", "remote_cape")) {
        net_log_text("name", registered_name);
        net_log_text("event", event);
        net_log_close();
    }
}

void diagnostic_skin_info_cape(const char *registered_name, u32 cape_geometry, int applied) {
    if (net_log_open(NET_LOG_INFO, "skin", "skin_info_cape")) {
        net_log_text("name", registered_name);
        net_log_hex("cape_geometry", cape_geometry);
        net_log_flag("applied", applied);
        net_log_close();
    }
}
