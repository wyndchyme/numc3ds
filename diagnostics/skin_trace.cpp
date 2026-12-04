#include "skin_trace.h"

void diagnostic_skin_wire_texture_rejected(const char *path, u32 length) {
    if (net_log_open(NET_LOG_INFO, "skin_wire", "texture_rejected")) {
        net_log_text("path", path);
        net_log_dec("length", length);
        net_log_close();
    }
}

void diagnostic_skin_wire_native_begin(u32 skin, const char *id) {
    if (net_log_open(NET_LOG_INFO, "skin_wire", "native_begin")) {
        net_log_hex("skin", skin);
        net_log_text("id", id);
        net_log_close();
    }
}

void diagnostic_skin_wire_native_source(const char *path, u32 platform) {
    if (net_log_open(NET_LOG_INFO, "skin_wire", "native_source")) {
        net_log_text("path", path);
        net_log_hex("platform", platform);
        net_log_close();
    }
}

void diagnostic_skin_wire_mapped(const char *path) {
    if (net_log_open(NET_LOG_INFO, "skin_wire", "mapped")) {
        net_log_text("path", path);
        net_log_close();
    }
}

void diagnostic_skin_wire_native_result(const char *path, s32 result) {
    if (net_log_open(NET_LOG_INFO, "skin_wire", "native_result")) {
        net_log_text("path", path);
        net_log_signed("result", result);
        net_log_close();
    }
}
