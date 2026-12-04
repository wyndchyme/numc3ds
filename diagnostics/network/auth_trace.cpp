#include "auth_trace.h"

void diagnostic_login_builder_skin_upload(const char *id, u32 bytes, u32 slim, u32 custom_3d) {
    if (net_log_open(NET_LOG_INFO, "login_builder", "skin_upload")) {
        net_log_text("id", id);
        net_log_dec("bytes", bytes);
        net_log_dec("slim", slim);
        net_log_dec("custom_3d", custom_3d);
        net_log_close();
    }
}

void diagnostic_login_builder_built_payload(u32 length) {
    if (net_log_open(NET_LOG_INFO, "login_builder", "built_payload")) {
        net_log_dec("length", length);
        net_log_close();
    }
}

void diagnostic_login_builder_failed() {
    if (net_log_open(NET_LOG_INFO, "login_builder", "failed")) {
        net_log_close();
    }
}

void diagnostic_login_reader_event(const char *event, u32 protocol) {
    if (net_log_open(NET_LOG_INFO, "login", event)) {
        net_log_dec("protocol", protocol);
        net_log_close();
    }
}
