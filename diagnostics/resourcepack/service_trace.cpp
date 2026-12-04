#include "service_trace.h"

void diagnostic_host_pack_archives_event(const char *event, u32 ms, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", event)) {
        net_log_dec("ms", ms);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}

void diagnostic_host_pack_upload_host_upload_initialized(int success) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "host_upload_initialized")) {
        net_log_flag("success", success);
        net_log_close();
    }
}

void diagnostic_host_pack_upload_host_upload_requested(const char *uuid, int archive, u32 is_zip) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "host_upload_requested")) {
        net_log_text("uuid", uuid);
        net_log_flag("archive", archive);
        net_log_dec("is_zip", is_zip);
        net_log_close();
    }
}

void diagnostic_pack_catalogue_catalogue_timing(u32 reads, u32 reused, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "catalogue_timing")) {
        net_log_dec("reads", reads);
        net_log_dec("reused", reused);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_pack_work_worker_started(u32 slot, s32 core) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "worker_started")) {
        net_log_dec("slot", slot);
        net_log_signed("core", core);
        net_log_close();
    }
}

void diagnostic_pack_work_worker_create_failed(u32 result, u32 slot) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "worker_create_failed")) {
        net_log_hex("result", result);
        net_log_dec("slot", slot);
        net_log_close();
    }
}

void diagnostic_resource_pack_startup_startup_sources_joined(s32 result, u32 wait_ms, u32 elapsed_ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "startup_sources_joined")) {
        net_log_signed("result", result);
        net_log_dec("wait_ms", wait_ms);
        net_log_dec("elapsed_ms", elapsed_ms);
        net_log_close();
    }
}

void diagnostic_resource_pack_startup_startup_prepared(u32 prepared, u32 failed, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "startup_prepared")) {
        net_log_dec("prepared", prepared);
        net_log_dec("failed", failed);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_resource_read_cache_definition_reads_reused(u32 files, u32 hits, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "definition_reads_reused")) {
        net_log_dec("files", files);
        net_log_dec("hits", hits);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}

void diagnostic_server_pack_session_offer_cache_hit(const char *uuid) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "offer_cache_hit")) {
        net_log_text("uuid", uuid);
        net_log_close();
    }
}

void diagnostic_server_pack_session_offer_local(const char *uuid) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "offer_local")) {
        net_log_text("uuid", uuid);
        net_log_close();
    }
}

void diagnostic_server_pack_session_data_info(int matched, u32 bytes, u32 bytes_hi, u32 offered, u32 chunk_size,
                                              u32 chunks, u32 checksum_length) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "data_info")) {
        net_log_flag("matched", matched);
        net_log_dec("bytes", bytes);
        net_log_dec("bytes_hi", bytes_hi);
        net_log_dec("offered", offered);
        net_log_dec("chunk_size", chunk_size);
        net_log_dec("chunks", chunks);
        net_log_dec("checksum_length", checksum_length);
        net_log_close();
    }
}

void diagnostic_server_pack_texture_atlas_texture_load(const char *path, int loaded) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_texture_load")) {
        net_log_text("path", path);
        net_log_flag("loaded", loaded);
        net_log_close();
    }
}

void diagnostic_host_pack_archives_failure(const char *stage, const char *directory) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "host_archive_failed")) {
        net_log_text("stage", stage);
        net_log_text("directory", directory);
        net_log_close();
    }
}

void diagnostic_server_pack_failure(int present, unsigned stage, unsigned packs, unsigned converted) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "failed")) {
        if (present) {
            net_log_dec("stage", stage);
            net_log_dec("packs", packs);
            net_log_dec("converted", converted);
        }
        net_log_close();
    }
}
