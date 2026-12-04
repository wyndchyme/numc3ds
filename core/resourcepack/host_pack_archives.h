#ifndef NUMC3DS_HOST_PACK_ARCHIVES_H
#define NUMC3DS_HOST_PACK_ARCHIVES_H
#include "pack_catalogue.h"
struct HostPackFile {
    char archive[WT_FS_MAX_PATH];
    u8 checksum[32];
    u32 size;
};
struct HostPackArchive {
    PackIdentity identity;
    char directory[WT_FS_MAX_PATH];
    u64 source_bytes;
    int behavior;
};
enum HostPackFormat { HOST_PACK_MCPE, HOST_PACK_NATIVE, HOST_PACK_FORMAT_COUNT };
int host_pack_archives_prepare(void *resources, void *behavior);
void host_pack_archives_release();
const HostPackArchive *host_pack_archives_find(const char *uuid, const char *version);
const HostPackArchive *host_pack_archives_get(u32 index);
u32 host_pack_archives_count();
const HostPackFile *host_pack_archives_path(const char *path);
/* only download requests start work, Polling returns zero until the file is ready */
int host_pack_archives_request(const char *uuid, HostPackFormat format, const HostPackFile **file);
u64 host_pack_archives_offer_size(const HostPackArchive *archive, HostPackFormat format);
#endif
