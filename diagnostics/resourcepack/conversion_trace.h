#ifndef NUMC3DS_DIAGNOSTIC_RESOURCEPACK_CONVERSION_TRACE_H
#define NUMC3DS_DIAGNOSTIC_RESOURCEPACK_CONVERSION_TRACE_H

#include "../network_debug.h"
#include "../../core/resourcepack/conversion/pack_input_reader.h"

void diagnostic_pack_asset_reader_native_cache_read_failed(const char *resource, const char *resolved, s32 result);
void diagnostic_pack_atlas_build_atlas_build_timing(u32 tiles, u32 load_ms, u32 render_ms, u32 write_ms);
void diagnostic_pack_atlas_sources_atlas_source_inputs(const NativeInput *inputs, unsigned total);
void diagnostic_pack_convert_texture_failed(const char *operation, u32 width, u32 height, const char *path);
void diagnostic_pack_convert_conversion_failed(const char *operation, const char *file, const char *path);
void diagnostic_pack_image_image_header_failed(const char *reason);
void diagnostic_pack_image_image_size_failed(u32 width, u32 height, u32 pixel_limit);
void diagnostic_pack_image_image_decode_failed(const char *reason);
void diagnostic_pack_input_cache_startup_reads_reused(u32 files, u32 hits, u32 bytes);
void diagnostic_pack_input_reader_input_readers(u32 count, u32 active);
void diagnostic_pack_json_inputs_native_json_timing(u32 files, u32 ms);
void diagnostic_pack_manifest_manifest_failed(const char *reason, const char *uuid);
void diagnostic_pack_native_digest_native_hash_timing(u32 bytes, u32 cpu_ms);
void diagnostic_pack_native_geometry_native_geometry_timing(u32 textures, u32 cpu_ms, u32 ms);
void diagnostic_pack_native_prepare_native_prepare_failed(const char *operation, const char *path);
void diagnostic_pack_native_prepare_native_prepare_cache_hit(u32 inputs, u32 ms);
void diagnostic_pack_native_prepare_native_prepare_ready(u32 inputs, u32 ms);
void diagnostic_pack_stack_atlas_atlas_failed(const char *operation, const char *metadata, const char *path, u32 layer);
void diagnostic_pack_stack_atlas_atlas_timing(u32 ms, u32 sources_ms, u32 layout_ms, u32 build_ms);
void diagnostic_pack_stack_cache_stack_cache_hit(const char *directory);
void diagnostic_pack_stack_cache_stack_compile_begin(u32 layers, u32 geometry);
void diagnostic_pack_stack_cache_atlas_ready(u32 stage);
void diagnostic_pack_stack_fingerprint_fingerprint_cache_hit();
void diagnostic_pack_stack_fingerprint_fingerprint_ready(u32 ms, u32 indexed, u32 reads, u32 paths);
void diagnostic_pack_stack_fingerprint_fingerprint_failed(const char *operation, u32 stage, u32 layer, u32 layers,
                                                          u32 paths, s32 result, const char *path);
void diagnostic_pack_texture_resize_texture_resized(u32 source_width, u32 source_height, u32 width, u32 height);

void diagnostic_stack_cache_failure(const char *operation, int present, unsigned stage, const char *directory);

#endif
