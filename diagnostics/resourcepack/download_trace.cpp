#include "download_trace.h"

void diagnostic_pack_archive_archive_failed(const char *entry, u32 method, u32 written, u32 expected, u32 crc,
                                            u32 expected_crc) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "archive_failed")) {
        net_log_text("entry", entry);
        net_log_dec("method", method);
        net_log_dec("written", written);
        net_log_dec("expected", expected);
        net_log_hex("crc", crc);
        net_log_hex("expected_crc", expected_crc);
        net_log_close();
    }
}

void diagnostic_pack_cache_cache_failed(u32 stage, u32 read, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "cache_failed")) {
        net_log_dec("stage", stage);
        net_log_dec("read", read);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}
