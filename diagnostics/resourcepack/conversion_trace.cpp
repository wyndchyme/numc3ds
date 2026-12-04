#include "conversion_trace.h"

void diagnostic_pack_asset_reader_native_cache_read_failed(const char *resource, const char *resolved, s32 result) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_cache_read_failed")) {
        net_log_text("resource", resource);
        net_log_text("resolved", resolved);
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_pack_atlas_build_atlas_build_timing(u32 tiles, u32 load_ms, u32 render_ms, u32 write_ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_build_timing")) {
        net_log_dec("tiles", tiles);
        net_log_dec("load_ms", load_ms);
        net_log_dec("render_ms", render_ms);
        net_log_dec("write_ms", write_ms);
        net_log_close();
    }
}

void diagnostic_pack_atlas_sources_atlas_source_inputs(const NativeInput *inputs, unsigned total) {
    unsigned queued = 0;
    for (const NativeInput *input = inputs; input; input = input->next) {
        queued++;
    }
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_source_inputs")) {
        net_log_dec("queued", queued);
        net_log_dec("reused", total - queued);
        net_log_close();
    }
}

void diagnostic_pack_convert_texture_failed(const char *operation, u32 width, u32 height, const char *path) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "texture_failed")) {
        net_log_text("operation", operation);
        net_log_dec("width", width);
        net_log_dec("height", height);
        net_log_text("path", path);
        net_log_close();
    }
}

void diagnostic_pack_convert_conversion_failed(const char *operation, const char *file, const char *path) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "conversion_failed")) {
        net_log_text("operation", operation);
        net_log_text("file", file);
        net_log_text("path", path);
        net_log_close();
    }
}

void diagnostic_pack_image_image_header_failed(const char *reason) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "image_header_failed")) {
        net_log_text("reason", reason);
        net_log_close();
    }
}

void diagnostic_pack_image_image_size_failed(u32 width, u32 height, u32 pixel_limit) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "image_size_failed")) {
        net_log_dec("width", width);
        net_log_dec("height", height);
        net_log_dec("pixel_limit", pixel_limit);
        net_log_close();
    }
}

void diagnostic_pack_image_image_decode_failed(const char *reason) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "image_decode_failed")) {
        net_log_text("reason", reason);
        net_log_close();
    }
}

void diagnostic_pack_input_cache_startup_reads_reused(u32 files, u32 hits, u32 bytes) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "startup_reads_reused")) {
        net_log_dec("files", files);
        net_log_dec("hits", hits);
        net_log_dec("bytes", bytes);
        net_log_close();
    }
}

void diagnostic_pack_input_reader_input_readers(u32 count, u32 active) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "input_readers")) {
        net_log_dec("count", count);
        net_log_dec("active", active);
        net_log_close();
    }
}

void diagnostic_pack_json_inputs_native_json_timing(u32 files, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_json_timing")) {
        net_log_dec("files", files);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_pack_manifest_manifest_failed(const char *reason, const char *uuid) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "manifest_failed")) {
        net_log_text("reason", reason);
        net_log_text("uuid", uuid);
        net_log_close();
    }
}

void diagnostic_pack_native_digest_native_hash_timing(u32 bytes, u32 cpu_ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_hash_timing")) {
        net_log_dec("bytes", bytes);
        net_log_dec("cpu_ms", cpu_ms);
        net_log_close();
    }
}

void diagnostic_pack_native_geometry_native_geometry_timing(u32 textures, u32 cpu_ms, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_geometry_timing")) {
        net_log_dec("textures", textures);
        net_log_dec("cpu_ms", cpu_ms);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_pack_native_prepare_native_prepare_failed(const char *operation, const char *path) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_prepare_failed")) {
        net_log_text("operation", operation);
        net_log_text("path", path);
        net_log_close();
    }
}

void diagnostic_pack_native_prepare_native_prepare_cache_hit(u32 inputs, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_prepare_cache_hit")) {
        net_log_dec("inputs", inputs);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_pack_native_prepare_native_prepare_ready(u32 inputs, u32 ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "native_prepare_ready")) {
        net_log_dec("inputs", inputs);
        net_log_dec("ms", ms);
        net_log_close();
    }
}

void diagnostic_pack_stack_atlas_atlas_failed(const char *operation, const char *metadata, const char *path,
                                              u32 layer) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_failed")) {
        net_log_text("operation", operation);
        net_log_text("metadata", metadata);
        net_log_text("path", path);
        net_log_dec("layer", layer);
        net_log_close();
    }
}

void diagnostic_pack_stack_atlas_atlas_timing(u32 ms, u32 sources_ms, u32 layout_ms, u32 build_ms) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_timing")) {
        net_log_dec("ms", ms);
        net_log_dec("sources_ms", sources_ms);
        net_log_dec("layout_ms", layout_ms);
        net_log_dec("build_ms", build_ms);
        net_log_close();
    }
}

void diagnostic_pack_stack_cache_stack_cache_hit(const char *directory) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "stack_cache_hit")) {
        net_log_text("directory", directory);
        net_log_close();
    }
}

void diagnostic_pack_stack_cache_stack_compile_begin(u32 layers, u32 geometry) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "stack_compile_begin")) {
        net_log_dec("layers", layers);
        net_log_dec("geometry", geometry);
        net_log_close();
    }
}

void diagnostic_pack_stack_cache_atlas_ready(u32 stage) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "atlas_ready")) {
        net_log_dec("stage", stage);
        net_log_close();
    }
}

void diagnostic_pack_stack_fingerprint_fingerprint_cache_hit() {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "fingerprint_cache_hit")) {
        net_log_close();
    }
}

void diagnostic_pack_stack_fingerprint_fingerprint_ready(u32 ms, u32 indexed, u32 reads, u32 paths) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "fingerprint_ready")) {
        net_log_dec("ms", ms);
        net_log_dec("indexed", indexed);
        net_log_dec("reads", reads);
        net_log_dec("paths", paths);
        net_log_close();
    }
}

void diagnostic_pack_stack_fingerprint_fingerprint_failed(const char *operation, u32 stage, u32 layer, u32 layers,
                                                          u32 paths, s32 result, const char *path) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "fingerprint_failed")) {
        net_log_text("operation", operation);
        net_log_dec("stage", stage);
        net_log_dec("layer", layer);
        net_log_dec("layers", layers);
        net_log_dec("paths", paths);
        net_log_signed("result", result);
        net_log_text("path", path);
        net_log_close();
    }
}

void diagnostic_pack_texture_resize_texture_resized(u32 source_width, u32 source_height, u32 width, u32 height) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "texture_resized")) {
        net_log_dec("source_width", source_width);
        net_log_dec("source_height", source_height);
        net_log_dec("width", width);
        net_log_dec("height", height);
        net_log_close();
    }
}

void diagnostic_stack_cache_failure(const char *operation, int present, unsigned stage, const char *directory) {
    if (net_log_open(NET_LOG_INFO, "resource_pack", "stack_cache_failed")) {
        net_log_text("operation", operation);
        if (present) {
            net_log_dec("stage", stage);
            net_log_text("directory", directory);
        }
        net_log_close();
    }
}
