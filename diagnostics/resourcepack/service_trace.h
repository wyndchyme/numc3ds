#ifndef NUMC3DS_DIAGNOSTIC_RESOURCEPACK_SERVICE_TRACE_H
#define NUMC3DS_DIAGNOSTIC_RESOURCEPACK_SERVICE_TRACE_H

#include "../network_debug.h"

void diagnostic_host_pack_archives_event(const char *event, u32 ms, u32 bytes);
void diagnostic_host_pack_archives_failure(const char *stage, const char *directory);
void diagnostic_host_pack_upload_host_upload_initialized(int success);
void diagnostic_host_pack_upload_host_upload_requested(const char *uuid, int archive, u32 is_zip);
void diagnostic_pack_catalogue_catalogue_timing(u32 reads, u32 reused, u32 ms);
void diagnostic_pack_work_worker_started(u32 slot, s32 core);
void diagnostic_pack_work_worker_create_failed(u32 result, u32 slot);
void diagnostic_resource_pack_startup_startup_sources_joined(s32 result, u32 wait_ms, u32 elapsed_ms);
void diagnostic_resource_pack_startup_startup_prepared(u32 prepared, u32 failed, u32 ms);
void diagnostic_resource_read_cache_definition_reads_reused(u32 files, u32 hits, u32 bytes);
void diagnostic_server_pack_session_offer_cache_hit(const char *uuid);
void diagnostic_server_pack_session_offer_local(const char *uuid);
void diagnostic_server_pack_session_data_info(int matched, u32 bytes, u32 bytes_hi, u32 offered, u32 chunk_size,
                                              u32 chunks, u32 checksum_length);
void diagnostic_server_pack_texture_atlas_texture_load(const char *path, int loaded);

void diagnostic_server_pack_failure(int present, unsigned stage, unsigned packs, unsigned converted);

#endif
