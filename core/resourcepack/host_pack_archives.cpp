#include "../../diagnostics/timing.h"
#include "../../diagnostics/resourcepack/service_trace.h"
#include "host_pack_archives.h"
#include "host_pack_upload.h"
#include "host_pack_source.h"
#include "world_pack_selection.h"
#include "pack_storage_cache.h"
#include "download/pack_archive_writer.h"
#include "server_pack_packets.h"
#include "server_pack_resources.h"
#include "pack_work.h"
#include "../state.h"
#include "../network/auth/crypto.h"
#include "../../diagnostics/network_debug.h"

struct ArchiveEntry;
struct ArchiveJob {
    PackWork work;
    ArchiveEntry *entry;
    HostPackFile file;
    HostPackFormat format;
    int ready;
    int rotate_textures;
};
struct ArchiveEntry {
    HostPackArchive pack;
    u8 digest[32];
    int has_digest, builtin;
    ArchiveJob jobs[HOST_PACK_FORMAT_COUNT];
};
constinit static ArchiveEntry *archives{};
constinit static u32 archive_count{};

enum { NATIVE_ARCHIVE_REVISION = 1, MCPE_ARCHIVE_REVISION = 2 };

void host_pack_archives_release() {
    host_pack_upload_cancel();
    for (u32 i = 0; i < archive_count; i++) {
        for (u32 format = 0; format < HOST_PACK_FORMAT_COUNT; format++) {
            pack_work_close(&archives[i].jobs[format].work);
        }
    }
    if (archives) {
        s->host.heap_free(archives);
    }
    archives = nullptr;
    archive_count = 0;
}

const HostPackArchive *host_pack_archives_find(const char *uuid, const char *version) {
    for (u32 i = 0; uuid && i < archive_count; i++) {
        const HostPackArchive *pack = &archives[i].pack;
        if (streq(pack->identity.uuid, uuid) && (!version || streq(pack->identity.version, version))) {
            return pack;
        }
    }
    return nullptr;
}

u32 host_pack_archives_count() {
    return archive_count;
}
const HostPackArchive *host_pack_archives_get(u32 index) {
    return index < archive_count ? &archives[index].pack : nullptr;
}
const HostPackFile *host_pack_archives_path(const char *path) {
    for (u32 i = 0; path && i < archive_count; i++) {
        for (u32 format = 0; format < HOST_PACK_FORMAT_COUNT; format++) {
            ArchiveJob *job = &archives[i].jobs[format];
            if (job->ready && streq(job->file.archive, path)) {
                return &job->file;
            }
        }
    }
    return nullptr;
}

struct ArchiveMarker {
    u32 revision, size;
    u8 checksum[32];
};

static void digest_key(const u8 digest[32], char key[65]) {
    static const char digits[] = "0123456789abcdef";
    for (u32 j = 0; j < 32; j++) {
        key[j * 2] = digits[digest[j] >> 4];
        key[j * 2 + 1] = digits[digest[j] & 15];
    }
    key[64] = 0;
}

static int archive_directory(const u8 digest[32], char directory[WT_FS_MAX_PATH]) {
    char key[65];
    digest_key(digest, key);
    return wt_fs_join(directory, WT_FS_MAX_PATH, pack_storage_cache_root(PACK_STORAGE_HOST), key);
}

static int write_marker(const char *path, const ArchiveMarker *marker) {
    WtFsFile file = {};
    if (!wt_fs_create_file(path, sizeof(*marker)) || !wt_fs_open_file(path, 1, &file)) {
        return 0;
    }
    u32 count;
    int written = wt_fs_write(&file, 0, marker, sizeof(*marker), &count) && count == sizeof(*marker);
    wt_fs_close_file(&file);
    if (!written) {
        wt_fs_delete_file(path);
    }
    return written;
}

static int prepare_archive_job(void *context) {
    ArchiveJob *job = static_cast<ArchiveJob *>(context);
    ArchiveEntry *entry = job->entry;
    HostPackFile *archive = &job->file;
    u8 source_digest[32];
    char directory[WT_FS_MAX_PATH], marker_path[WT_FS_MAX_PATH], temporary[WT_FS_MAX_PATH];
    ArchiveMarker marker;
    WtFsFile file = {};
    long long length;
    u32 count;
    u32 started = diagnostic_clock_milliseconds();
    if (entry->has_digest) {
        cp(source_digest, entry->digest, sizeof(source_digest));
    } else if (!(entry->builtin ? host_pack_source_key(entry->pack.directory, &entry->pack.identity,
                                                       entry->pack.source_bytes, source_digest)
                                : pack_archive_directory_digest(entry->pack.directory, source_digest))) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_host_pack_archives_failure("source_digest", entry->pack.directory));
        return -1;
    }
    int mcpe = job->format == HOST_PACK_MCPE;
    u32 archive_revision = mcpe ? MCPE_ARCHIVE_REVISION : NATIVE_ARCHIVE_REVISION;
    if (mcpe) {
        Sha256Context key;
        sha256_init(&key);
        sha256_update(&key, source_digest, sizeof(source_digest));
        sha256_update(&key, &archive_revision, sizeof(archive_revision));
        sha256_update(&key, &job->rotate_textures, sizeof(job->rotate_textures));
        sha256_final(&key, source_digest);
    }
    if (!archive_directory(source_digest, directory) ||
        !wt_fs_join(archive->archive, sizeof(archive->archive), directory, mcpe ? "mcpe.zip" : "pack.zip") ||
        !wt_fs_join(marker_path, sizeof(marker_path), directory, mcpe ? ".mcpe-ready" : ".archive-ready") ||
        !wt_fs_join(temporary, sizeof(temporary), directory, mcpe ? ".mcpe-building.zip" : ".building.zip")) {
        return -1;
    }
    int hit = wt_fs_open_file(marker_path, 0, &file);
    if (hit) {
        hit = wt_fs_get_file_size(&file, &length) && length == sizeof(marker) &&
              wt_fs_read(&file, 0, &marker, sizeof(marker), &count) && count == sizeof(marker);
        wt_fs_close_file(&file);
        hit = hit && marker.revision == archive_revision && marker.size && wt_fs_file_size(archive->archive, &length) &&
              length == marker.size;
    }
    if (!hit) {
        int ok = wt_fs_mkdirs(directory) && wt_fs_delete_tree(marker_path) && wt_fs_delete_tree(temporary);
        if (ok && mcpe) {
            ok = pack_archive_write_mcpe(entry->pack.directory, temporary, marker.checksum, &marker.size,
                                         job->rotate_textures);
        } else if (ok) {
            ok = pack_archive_write_directory(entry->pack.directory, temporary, marker.checksum, &marker.size);
        }
        if (!ok || !wt_fs_delete_tree(archive->archive) || !wt_fs_rename(temporary, archive->archive)) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                  diagnostic_host_pack_archives_failure("archive", entry->pack.directory));
            wt_fs_delete_file(temporary);
            return -1;
        }
        marker.revision = archive_revision;
        if (!write_marker(marker_path, &marker)) {
            return -1;
        }
    }
    archive->size = marker.size;
    cp(archive->checksum, marker.checksum, 32);
    const char *event = hit ? "host_archive_cache_hit" : "host_archive_created";
    if (mcpe) {
        event = hit ? "host_mcpe_archive_cache_hit" : "host_mcpe_archive_created";
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_host_pack_archives_event(
                                            event, diagnostic_clock_milliseconds() - started, archive->size));
    return 1;
}

int host_pack_archives_prepare(void *resources, void *behavior) {
    const WorldPackStackEntry *entries[2];
    u32 counts[] = {world_pack_stack_entries(resources, &entries[0]), world_pack_stack_entries(behavior, &entries[1])};
    u32 count = counts[0] + counts[1];
    host_pack_archives_release();
    if (!count) {
        return 1;
    }
    archives = static_cast<ArchiveEntry *>(s->host.heap_alloc(sizeof(*archives) * count));
    if (!archives) {
        return 0;
    }
    for (u32 group = 0; group < 2; group++) {
        for (u32 i = 0; i < counts[group]; i++) {
            const PackCatalogueEntry *pack = pack_catalogue_pack(entries[group][i].pack);
            if (!pack) {
                goto failed;
            }
            if (pack->base || host_pack_archives_find(pack->identity.uuid, pack->identity.version)) {
                continue;
            }
            ArchiveEntry *entry = &archives[archive_count++];
            zero(entry, sizeof(*entry));
            entry->pack.identity = pack->identity;
            entry->pack.source_bytes = pack->bytes;
            entry->pack.behavior = (pack->modules & PACK_MODULE_DATA) != 0;
            entry->builtin = pack->builtin_index >= 0;
            entry->has_digest = server_pack_resources_prepared_digest(pack->pack, entry->digest);
            if (!host_pack_source_directory(pack, entry->pack.directory, sizeof(entry->pack.directory))) {
                goto failed;
            }
            for (u32 format = 0; format < HOST_PACK_FORMAT_COUNT; format++) {
                entry->jobs[format].entry = entry;
                entry->jobs[format].format = static_cast<HostPackFormat>(format);
            }
        }
    }
    return 1;
failed:
    host_pack_archives_release();
    return 0;
}

int host_pack_archives_request(const char *uuid, HostPackFormat format, const HostPackFile **file) {
    *file = nullptr;
    if (static_cast<u32>(format) >= HOST_PACK_FORMAT_COUNT) {
        return -1;
    }
    for (u32 i = 0; i < archive_count; i++) {
        if (!streq(archives[i].pack.identity.uuid, uuid)) {
            continue;
        }
        ArchiveJob *job = &archives[i].jobs[format];
        if (format == HOST_PACK_MCPE && !job->work.task) {
            int rotate = *reinterpret_cast<const u8 *>(SEAM_BlockTessellator_textureRotationEnabled) != 0;
            if (job->rotate_textures != rotate) {
                job->ready = 0;
            }
            job->rotate_textures = rotate;
        }
        long long bytes;
        if (job->ready && (!wt_fs_file_size(job->file.archive, &bytes) || bytes != job->file.size)) {
            job->ready = 0;
        }
        int result = job->ready ? 1 : pack_work_poll(&job->work, prepare_archive_job, job);
        if (result == 1) {
            job->ready = 1;
            *file = &job->file;
        }
        return result;
    }
    return -1;
}

u64 host_pack_archives_offer_size(const HostPackArchive *archive, HostPackFormat format) {
    for (u32 i = 0; i < archive_count && static_cast<u32>(format) < HOST_PACK_FORMAT_COUNT; i++) {
        if (&archives[i].pack == archive) {
            const ArchiveJob *job = &archives[i].jobs[format];
            return job->ready ? job->file.size : archive->source_bytes;
        }
    }
    return 0;
}
