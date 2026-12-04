#ifndef NUMC3DS_DIAGNOSTIC_RESOURCEPACK_DOWNLOAD_TRACE_H
#define NUMC3DS_DIAGNOSTIC_RESOURCEPACK_DOWNLOAD_TRACE_H

#include "../network_debug.h"

void diagnostic_pack_archive_archive_failed(const char *entry, u32 method, u32 written, u32 expected, u32 crc,
                                            u32 expected_crc);
void diagnostic_pack_cache_cache_failed(u32 stage, u32 read, u32 bytes);

#endif
