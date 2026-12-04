#include <atomic>
#include "../../../diagnostics/resourcepack/download_trace.h"
#include "../pack_storage_cache.h"
#include "../pack_work.h"
#include "pack_cache.h"
#include "pack_archive.h"
#include "../storage/pack_store.h"
#include "pack_decrypt.h"
#include "../conversion/pack_convert.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/progress_trace.h"

enum { PACK_CACHE_REVISION = 7, CACHE_READ_BYTES = 16384 };

struct CacheMarker {
    u32 magic;
    u32 revision;
    u8 key[32];
};

struct PackCacheJob {
    PackCacheJob *next;
    int listed;
    PackWork work;
    int work_result;
    char archive_path[WT_FS_MAX_PATH];
    char directory[PACK_CACHE_PATH_BYTES];
    char uuid[64];
    char version[64];
    u8 checksum[32];
    u8 content_key[64];
    u32 key_length;
    CacheMarker marker;
    WtFsFile archive_file;
    Sha256Context digest;
    u32 archive_length;
    u32 archive_offset;
    PackArchive *extractor;
    PackConversion *conversion;
    PackDecrypt *decryption;
    int stage;
    int committed;
    u32 operations, last_report;
    int reported_stage;
    u8 bytes[CACHE_READ_BYTES];
};
constinit static PackCacheJob *active_jobs{};
constinit static std::atomic_flag jobs_lock{};
static void lock_jobs() {
    while (std::atomic_flag_test_and_set_explicit(&jobs_lock, std::memory_order_acquire)) {
        pack_work_sleep();
    }
}

static int older_job_active(PackCacheJob *job) {
    int busy = 0;
    lock_jobs();
    for (PackCacheJob *other = job->next; other; other = other->next) {
        if (streq(other->directory, job->directory)) {
            busy = 1;
            break;
        }
    }
    std::atomic_flag_clear_explicit(&jobs_lock, std::memory_order_release);
    return busy;
}

static int cache_identity(const char *uuid, const char *version, const u8 checksum[32], CacheMarker *marker,
                          char path[PACK_CACHE_PATH_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    Sha256Context digest;
    char name[65];
    if (!uuid || !version || !checksum) {
        return 0;
    }
    u32 uuid_length = text_len(uuid);
    u32 version_length = text_len(version);
    if (!uuid_length || uuid_length >= 64 || !version_length || version_length >= 64) {
        return 0;
    }
    zero(marker, sizeof(*marker));
    marker->magic = 0x43504D4Eu;
    marker->revision = PACK_CACHE_REVISION;
    sha256_init(&digest);
    sha256_update(&digest, &marker->revision, sizeof(marker->revision));
    sha256_update(&digest, &uuid_length, sizeof(uuid_length));
    sha256_update(&digest, uuid, uuid_length);
    sha256_update(&digest, &version_length, sizeof(version_length));
    sha256_update(&digest, version, version_length);
    sha256_update(&digest, checksum, 32);
    sha256_final(&digest, marker->key);
    for (u32 index = 0; index < 32; index++) {
        name[index * 2] = digits[marker->key[index] >> 4];
        name[index * 2 + 1] = digits[marker->key[index] & 15];
    }
    name[64] = 0;
    return wt_fs_join(path, PACK_CACHE_PATH_BYTES, pack_storage_cache_root(PACK_STORAGE_DOWNLOADS), name);
}

int pack_cache_find(const char *uuid, const char *version, const u8 checksum[32], char path[PACK_CACHE_PATH_BYTES]) {
    CacheMarker expected;
    CacheMarker stored;
    char marker_path[WT_FS_MAX_PATH];
    WtFsFile file;
    long long length;
    if (!cache_identity(uuid, version, checksum, &expected, path) ||
        !wt_fs_join(marker_path, sizeof(marker_path), path, ".assets-ready") ||
        !wt_fs_file_size(marker_path, &length) || length != sizeof(stored) || !wt_fs_open_file(marker_path, 0, &file)) {
        return 0;
    }
    u32 read;
    int valid = wt_fs_read(&file, 0, &stored, sizeof(stored), &read) && read == sizeof(stored);
    wt_fs_close_file(&file);
    if (!valid) {
        return 0;
    }
    for (u32 index = 0; index < sizeof(stored); index++) {
        if (reinterpret_cast<const u8 *>(&stored)[index] != reinterpret_cast<const u8 *>(&expected)[index]) {
            return 0;
        }
    }
    return pack_store_available(path) && wt_fs_join(marker_path, sizeof(marker_path), path, "pack_manifest.json") &&
           wt_fs_file_size(marker_path, &length) && length > 0;
}

int pack_cache_ready_directory(const char *path, const char *name) {
    static const char digits[] = "0123456789abcdef";
    CacheMarker stored;
    char marker_path[WT_FS_MAX_PATH];
    WtFsFile file;
    long long length;
    if (!name || text_len(name) != 64 || !wt_fs_join(marker_path, sizeof(marker_path), path, ".assets-ready") ||
        !wt_fs_file_size(marker_path, &length) || length != sizeof(stored) || !wt_fs_open_file(marker_path, 0, &file)) {
        return 0;
    }
    u32 read;
    int valid = wt_fs_read(&file, 0, &stored, sizeof(stored), &read) && read == sizeof(stored);
    wt_fs_close_file(&file);
    if (!valid || stored.magic != 0x43504D4Eu || stored.revision != PACK_CACHE_REVISION) {
        return 0;
    }
    for (u32 index = 0; index < 32; index++) {
        if (name[index * 2] != digits[stored.key[index] >> 4] ||
            name[index * 2 + 1] != digits[stored.key[index] & 15]) {
            return 0;
        }
    }
    return pack_store_available(path);
}

PackCacheJob *pack_cache_begin(const char *archive, const char *uuid, const char *version, const u8 checksum[32],
                               const u8 *key, u32 key_length) {
    long long length;
    if (!archive || key_length > 64 || (key_length && !key) || !wt_fs_mount_sdmc() ||
        !wt_fs_file_size(archive, &length) || length <= 0 || length > 0x7FFFFFFFLL) {
        return nullptr;
    }
    PackCacheJob *job;
    job = static_cast<PackCacheJob *>(s->host.heap_alloc(sizeof(*job)));
    if (!job) {
        return nullptr;
    }
    zero(job, sizeof(*job));
    job->reported_stage = -1;
    if (!cache_identity(uuid, version, checksum, &job->marker, job->directory) ||
        !wt_fs_copy_text(job->archive_path, sizeof(job->archive_path), archive) ||
        !wt_fs_copy_text(job->uuid, sizeof(job->uuid), uuid) ||
        !wt_fs_copy_text(job->version, sizeof(job->version), version) ||
        !wt_fs_open_file(archive, 0, &job->archive_file)) {
        pack_cache_close(job);
        return nullptr;
    }
    job->archive_length = length;
    cp(job->checksum, checksum, sizeof(job->checksum));
    if (key_length) {
        cp(job->content_key, key, key_length);
    }
    job->key_length = key_length;
    sha256_init(&job->digest);
    lock_jobs();
    job->next = active_jobs;
    active_jobs = job;
    job->listed = 1;
    std::atomic_flag_clear_explicit(&jobs_lock, std::memory_order_release);
    return job;
}

static int commit_cache(PackCacheJob *job) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file;
    if (!pack_store_seal(job->directory) || !wt_fs_join(path, sizeof(path), job->directory, ".assets-ready") ||
        !wt_fs_create_file(path, sizeof(job->marker)) || !wt_fs_open_file(path, 1, &file)) {
        return 0;
    }
    u32 written;
    int success = wt_fs_write(&file, 0, &job->marker, sizeof(job->marker), &written) && written == sizeof(job->marker);
    wt_fs_close_file(&file);
    if (success) {
        job->committed = 1;
    }
    return success;
}

static int advance_cache(PackCacheJob *job) {
    int result;
    if (!job) {
        return -1;
    }
    if (job->committed) {
        return 1;
    }
    if (job->stage == 0) {
        u32 remaining = job->archive_length - job->archive_offset;
        u32 count = remaining < static_cast<int>(CACHE_READ_BYTES) ? remaining : static_cast<int>(CACHE_READ_BYTES);
        u32 read;
        u8 digest[32];
        if (!wt_fs_read(&job->archive_file, job->archive_offset, job->bytes, count, &read) || read != count) {
            return -1;
        }
        sha256_update(&job->digest, job->bytes, count);
        job->archive_offset += count;
        if (job->archive_offset != job->archive_length) {
            return 0;
        }
        wt_fs_close_file(&job->archive_file);
        job->archive_file.handle = nullptr;
        sha256_final(&job->digest, digest);
        for (u32 index = 0; index < sizeof(digest); index++) {
            if (digest[index] != job->checksum[index]) {
                return -1;
            }
        }
        /* recursive cleanup accepts digest-generated cache paths, valid caches remain available */
        if (pack_cache_find(job->uuid, job->version, job->checksum, job->directory)) {
            job->committed = 1;
            return 1;
        }
        job->stage = 1;
        job->decryption = pack_decrypt_begin(job->archive_path, job->content_key, job->key_length);
        return job->decryption ? 0 : -1;
    }
    if (job->stage == 1) {
        result = pack_decrypt_step(job->decryption);
        if (result <= 0) {
            return result;
        }
        if (!wt_fs_delete_tree(job->directory) || !wt_fs_mkdirs(job->directory)) {
            return -1;
        }
        job->extractor = pack_archive_open(pack_decrypt_path(job->decryption), job->directory);
        job->stage = 2;
        return job->extractor ? 0 : -1;
    }
    if (job->stage == 2) {
        result = pack_archive_step(job->extractor);
        if (result <= 0) {
            return result;
        }
        pack_archive_close(job->extractor);
        job->extractor = nullptr;
        pack_decrypt_close(job->decryption);
        job->decryption = nullptr;
        job->conversion =
            pack_convert_begin(job->directory, job->uuid, job->version, job->content_key, job->key_length);
        job->stage = 3;
        return job->conversion ? 0 : -1;
    }
    result = pack_convert_step(job->conversion);
    if (result <= 0) {
        return result;
    }
    pack_convert_close(job->conversion);
    job->conversion = nullptr;
    return commit_cache(job) ? 1 : -1;
}

static int prepare_cache(void *context) {
    PackCacheJob *job = static_cast<PackCacheJob *>(context);
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    static const char *const phases[] = {"verify", "decrypt-archive", "extract", "convert"};
    if (job->reported_stage != job->stage || static_cast<u32>(now - job->last_report) >= 2000) {
        progress_trace("pack", phases[job->stage], job->uuid, job->stage ? job->operations : job->archive_offset,
                       job->archive_length, 0);
        job->last_report = now;
        job->reported_stage = job->stage;
    }
    int result = advance_cache(job);
    job->operations++;
    if (result) {
        progress_trace("pack", result > 0 ? "prepared" : "prepare-failed", job->uuid, job->operations,
                       job->archive_length, result);
    }
    return result;
}

int pack_cache_step(PackCacheJob *job) {
    if (!job) {
        return -1;
    }
    if (job->work_result) {
        return job->work_result;
    }
    /* a canceled attempt may still be deleting this content directory on a
       worker, wait before occupying a worker or touching the same directory */
    if (!job->work.task && older_job_active(job)) {
        return 0;
    }
    int result = pack_work_poll(&job->work, prepare_cache, job);
    if (result) {
        job->work_result = result;
    }
    if (result < 0 && job) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_cache_cache_failed(job->stage, job->archive_offset, job->archive_length));
    }
    return result;
}

const char *pack_cache_path(const PackCacheJob *job) {
    return job && job->committed ? job->directory : nullptr;
}

static int dispose_cache(void *context) {
    PackCacheJob *job = static_cast<PackCacheJob *>(context);
    if (!job->committed && job->stage && job->directory[0]) {
        progress_trace("pack", "cleanup", job->uuid, 0, 0, 0);
        int removed = wt_fs_delete_tree(job->directory);
        progress_trace("pack", "cleanup-done", job->uuid, 0, 0, removed);
    }
    if (job->listed) {
        lock_jobs();
        PackCacheJob **at = &active_jobs;
        while (*at && *at != job) {
            at = &(*at)->next;
        }
        if (*at) {
            *at = job->next;
        }
        std::atomic_flag_clear_explicit(&jobs_lock, std::memory_order_release);
    }
    zero(job->content_key, sizeof(job->content_key));
    s->host.heap_free(job);
    return 1;
}

void pack_cache_close(PackCacheJob *job) {
    if (job) {
        pack_work_close(&job->work);
        if (job->archive_file.handle) {
            wt_fs_close_file(&job->archive_file);
        }
        pack_archive_close(job->extractor);
        pack_convert_close(job->conversion);
        pack_decrypt_close(job->decryption);
        if (!job->committed && job->stage && job->directory[0]) {
            pack_work_defer(dispose_cache, job);
        } else {
            dispose_cache(job);
        }
    }
}
